/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ProTosSensor.h"

#include <android-base/logging.h>
#include <android-base/stringprintf.h>
#include <dirent.h>
#include <fcntl.h>
#include <hardware/sensors.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <utils/SystemClock.h>

#include <cerrno>
#include <cstring>
#include <vector>

namespace android {
namespace hardware {
namespace sensors {
namespace V2_0 {
namespace subhal {
namespace implementation {
namespace protos {

namespace {

using ::android::hardware::sensors::V1_0::MetaDataEventType;
using ::android::hardware::sensors::V1_0::SensorFlagBits;
using ::android::hardware::sensors::V1_0::SensorType;

constexpr const char* kTspCmdPath = "/sys/class/sec/tsp/cmd";
constexpr const char* kTspInputEnabledPath = "/sys/class/sec/tsp/input/enabled";
constexpr const char* kProxInputName = "sec_touchproximity";
constexpr const char* kTouchInputName = "sec_touchscreen";
constexpr const char* kSensorEventSymlinkDir = "/sys/class/sensor_event/symlink/";
constexpr const char* kDevInputDir = "/dev/input";

// Samsung touchscreen custom ABS code for hover/ear-detect events.
constexpr uint16_t kAbsMtCustom = 0x3e;
constexpr int kMaxValidHoverLevel = 9;
constexpr int kLpmPollTimeoutMs = 100;

bool testBit(const unsigned long* bits, size_t bit) {
    return (bits[bit / (sizeof(unsigned long) * 8)] &
            (1UL << (bit % (sizeof(unsigned long) * 8)))) != 0;
}

bool matchInputDeviceName(int fd, const char* targetName) {
    char name[80] = {};
    if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) < 0) {
        return false;
    }
    return std::strcmp(name, targetName) == 0;
}

}  // namespace

ProTosSensor::ProTosSensor(int32_t sensorHandle, EventCallback callback)
    : mEventCallback(std::move(callback)), mSensorHandle(sensorHandle) {
    if (pipe2(mWakePipeFd, O_NONBLOCK | O_CLOEXEC) < 0) {
        PLOG(ERROR) << "Failed to create wake pipe";
        mWakePipeFd[0] = -1;
        mWakePipeFd[1] = -1;
    }

    {
        std::lock_guard<std::mutex> lock(mMutex);
        ensureInputDevicesLocked();
    }

    mWorkerThread = std::thread(&ProTosSensor::run, this);
}

ProTosSensor::~ProTosSensor() {
    {
        std::lock_guard<std::mutex> lock(mMutex);
        mStopThread = true;
        mEnabled = false;
        writeEarDetectModeLocked(kEarDetectDisable);
    }
    wakeWorker();
    mWaitCV.notify_all();

    if (mWorkerThread.joinable()) {
        mWorkerThread.join();
    }

    if (mProxFd >= 0) {
        close(mProxFd);
    }
    if (mTouchFd >= 0) {
        close(mTouchFd);
    }
    if (mWakePipeFd[0] >= 0) {
        close(mWakePipeFd[0]);
    }
    if (mWakePipeFd[1] >= 0) {
        close(mWakePipeFd[1]);
    }
}

void ProTosSensor::setHandle(int32_t sensorHandle) {
    std::lock_guard<std::mutex> lock(mMutex);
    mSensorHandle = sensorHandle;
}

int32_t ProTosSensor::getHandle() const {
    std::lock_guard<std::mutex> lock(mMutex);
    return mSensorHandle;
}

SensorInfo ProTosSensor::getSensorInfo() const {
    SensorInfo info = {};
    info.sensorHandle = getHandle();
    info.name = "Ear Hover Proximity Sensor (ProToS)";
    info.vendor = "The LineageOS Project";
    info.version = 1;
    info.type = SensorType::PROXIMITY;
    info.typeAsString = SENSOR_STRING_TYPE_PROXIMITY;
    info.maxRange = 1.0f;
    info.resolution = 1.0f;
    info.power = 0.75f;
    info.minDelay = 0;
    info.fifoReservedEventCount = 0;
    info.fifoMaxEventCount = 0;
    info.requiredPermission = "";
    info.maxDelay = 0;
    info.flags = static_cast<uint32_t>(SensorFlagBits::WAKE_UP) |
                 static_cast<uint32_t>(SensorFlagBits::ON_CHANGE_MODE);
    return info;
}

Result ProTosSensor::activate(bool enabled) {
    {
        std::lock_guard<std::mutex> lock(mMutex);
        ensureInputDevicesLocked();

        if (mEnabled == enabled) {
            if (!enabled && mCurrentEarDetectMode != kEarDetectDisable) {
                writeEarDetectModeLocked(kEarDetectDisable);
            }
            return Result::OK;
        }

        mEnabled = enabled;
        mPendingRaw = -1;

        if (enabled) {
            drainInputFd(mProxFd);
            drainInputFd(mTouchFd);
            mInLpm = !isTouchscreenEnabled();
            mScreenTouched = mInLpm ? false : queryInitialTouchState();
            const int desiredMode = mInLpm ? kEarDetectLowSense : kEarDetectHighSense;
            writeEarDetectModeLocked(desiredMode);
            LOG(INFO) << "Activated ProToS proximity (inLpm=" << mInLpm
                      << ", screenTouched=" << mScreenTouched << ", mode=" << desiredMode << ")";
        } else {
            mScreenTouched = false;
            writeEarDetectModeLocked(kEarDetectDisable);
            drainInputFd(mProxFd);
            LOG(INFO) << "Deactivated ProToS proximity";
        }
    }

    wakeWorker();
    mWaitCV.notify_all();
    return Result::OK;
}

Result ProTosSensor::batch(int64_t /* samplingPeriodNs */, int64_t /* maxReportLatencyNs */) {
    return Result::OK;
}

Result ProTosSensor::flush() {
    int32_t handle = -1;
    {
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mEnabled) {
            return Result::BAD_VALUE;
        }
        handle = mSensorHandle;
    }

    Event ev = {};
    ev.timestamp = 0;
    ev.sensorHandle = handle;
    ev.sensorType = SensorType::META_DATA;
    ev.u.meta.what = MetaDataEventType::META_DATA_FLUSH_COMPLETE;
    if (mEventCallback) {
        mEventCallback(ev, false /* wakeup */);
    }
    return Result::OK;
}

void ProTosSensor::reset() {
    activate(false);
}

std::string ProTosSensor::dumpState() const {
    std::lock_guard<std::mutex> lock(mMutex);
    return ::android::base::StringPrintf(
            "ProToS Hover Proximity:\n"
            "  handle: %d\n"
            "  enabled: %d\n"
            "  ear_detect_mode: %d\n"
            "  in_lpm: %d\n"
            "  screen_touched: %d\n"
            "  prox_dev: %s (fd=%d)\n"
            "  touch_dev: %s (fd=%d)\n",
            mSensorHandle, mEnabled ? 1 : 0, mCurrentEarDetectMode, mInLpm ? 1 : 0,
            mScreenTouched ? 1 : 0, mProxPath.empty() ? "<none>" : mProxPath.c_str(), mProxFd,
            mTouchPath.empty() ? "<none>" : mTouchPath.c_str(), mTouchFd);
}

int ProTosSensor::openInputByName(const char* targetName, std::string* resolvedPath) {
    std::string symlinkDir = std::string(kSensorEventSymlinkDir) + targetName;
    if (DIR* dir = opendir(symlinkDir.c_str()); dir != nullptr) {
        while (struct dirent* entry = readdir(dir)) {
            if (std::strncmp(entry->d_name, "event", 5) != 0) {
                continue;
            }
            std::string devPath = std::string(kDevInputDir) + "/" + entry->d_name;
            int fd = open(devPath.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd >= 0) {
                if (matchInputDeviceName(fd, targetName)) {
                    closedir(dir);
                    if (resolvedPath != nullptr) {
                        *resolvedPath = devPath;
                    }
                    return fd;
                }
                close(fd);
            }
        }
        closedir(dir);
    }

    DIR* dir = opendir(kDevInputDir);
    if (dir == nullptr) {
        PLOG(ERROR) << "Failed to open " << kDevInputDir;
        return -1;
    }

    while (struct dirent* entry = readdir(dir)) {
        if (std::strncmp(entry->d_name, "event", 5) != 0) {
            continue;
        }
        std::string devPath = std::string(kDevInputDir) + "/" + entry->d_name;
        int fd = open(devPath.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            continue;
        }
        if (matchInputDeviceName(fd, targetName)) {
            closedir(dir);
            if (resolvedPath != nullptr) {
                *resolvedPath = devPath;
            }
            return fd;
        }
        close(fd);
    }

    closedir(dir);
    return -1;
}

void ProTosSensor::ensureInputDevicesLocked() {
    if (mProxFd < 0) {
        mProxFd = openInputByName(kProxInputName, &mProxPath);
        if (mProxFd >= 0) {
            LOG(INFO) << "Opened " << kProxInputName << " at " << mProxPath;
        } else {
            LOG(WARNING) << "Could not open input device " << kProxInputName;
        }
    }

    if (mTouchFd < 0) {
        mTouchFd = openInputByName(kTouchInputName, &mTouchPath);
        if (mTouchFd >= 0) {
            LOG(INFO) << "Opened " << kTouchInputName << " at " << mTouchPath;
        } else {
            LOG(WARNING) << "Could not open input device " << kTouchInputName
                         << " (finger-touch suppression disabled)";
        }
    }
}

void ProTosSensor::drainInputFd(int fd) {
    if (fd < 0) {
        return;
    }
    struct input_event events[16];
    while (read(fd, events, sizeof(events)) > 0) {
    }
}

bool ProTosSensor::queryInitialTouchState() const {
    if (mTouchFd < 0) {
        return false;
    }
    unsigned long keyBits[(KEY_MAX + sizeof(unsigned long) * 8) / (sizeof(unsigned long) * 8)] = {};
    if (ioctl(mTouchFd, EVIOCGKEY(sizeof(keyBits)), keyBits) < 0) {
        return false;
    }
    return testBit(keyBits, BTN_TOUCH);
}

bool ProTosSensor::isTouchscreenEnabled() const {
    int fd = open(kTspInputEnabledPath, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return true;
    }
    char buf[8] = {};
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    close(fd);
    if (n <= 0) {
        return true;
    }
    return buf[0] != '0';
}

bool ProTosSensor::writeEarDetectModeLocked(int mode) {
    if (mCurrentEarDetectMode == mode) {
        return true;
    }

    int fd = open(kTspCmdPath, O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        PLOG(ERROR) << "Failed to open " << kTspCmdPath;
        return false;
    }

    std::string cmd = ::android::base::StringPrintf("ear_detect_enable,%d\n", mode);
    ssize_t written = write(fd, cmd.data(), cmd.size());
    int savedErrno = errno;
    close(fd);

    if (written < 0) {
        if (savedErrno == EBUSY) {
            LOG(INFO) << "Queued " << cmd.substr(0, cmd.size() - 1)
                      << " while previous TSP command was running";
            mCurrentEarDetectMode = mode;
            return true;
        }
        LOG(ERROR) << "Failed to write '" << cmd.substr(0, cmd.size() - 1) << "' to " << kTspCmdPath
                   << ": " << std::strerror(savedErrno);
        return false;
    }

    mCurrentEarDetectMode = mode;
    LOG(INFO) << "Wrote ear_detect_enable," << mode << " to " << kTspCmdPath;
    return true;
}

void ProTosSensor::updateEarDetectForDisplayStateLocked() {
    if (!mEnabled) {
        return;
    }

    const bool inLpm = !isTouchscreenEnabled();
    if (inLpm == mInLpm) {
        return;
    }

    mInLpm = inLpm;
    if (mInLpm) {
        mScreenTouched = false;
        writeEarDetectModeLocked(kEarDetectLowSense);
    } else {
        mScreenTouched = queryInitialTouchState();
        writeEarDetectModeLocked(kEarDetectHighSense);
    }
}

void ProTosSensor::wakeWorker() {
    if (mWakePipeFd[1] >= 0) {
        const char byte = 'W';
        (void)write(mWakePipeFd[1], &byte, sizeof(byte));
    }
}

void ProTosSensor::drainWakePipe() {
    if (mWakePipeFd[0] < 0) {
        return;
    }
    char buf[32];
    while (read(mWakePipeFd[0], buf, sizeof(buf)) > 0) {
    }
}

void ProTosSensor::handleTouchEvents() {
    struct input_event events[32];
    for (;;) {
        ssize_t n = read(mTouchFd, events, sizeof(events));
        if (n <= 0) {
            break;
        }
        size_t count = static_cast<size_t>(n) / sizeof(struct input_event);
        std::lock_guard<std::mutex> lock(mMutex);
        for (size_t i = 0; i < count; ++i) {
            const auto& ev = events[i];
            if (ev.type == EV_KEY && ev.code == BTN_TOUCH) {
                mScreenTouched = (ev.value != 0);
            }
        }
    }
}

void ProTosSensor::handleProxEvents() {
    struct input_event events[16];
    std::vector<Event> toReport;

    for (;;) {
        ssize_t n = read(mProxFd, events, sizeof(events));
        if (n <= 0) {
            break;
        }
        size_t count = static_cast<size_t>(n) / sizeof(struct input_event);
        std::lock_guard<std::mutex> lock(mMutex);
        if (!mEnabled) {
            mPendingRaw = -1;
            continue;
        }

        for (size_t i = 0; i < count; ++i) {
            const auto& ev = events[i];
            if (ev.type == EV_ABS) {
                if (ev.code == kAbsMtCustom && ev.value >= 0 && ev.value <= kMaxValidHoverLevel) {
                    mPendingRaw = ev.value;
                } else {
                    mPendingRaw = -1;
                }
            } else if (ev.type == EV_SYN) {
                if (ev.code == SYN_REPORT && mPendingRaw >= 0 &&
                    mPendingRaw <= kMaxValidHoverLevel) {
                    updateEarDetectForDisplayStateLocked();
                    if (mInLpm || !mScreenTouched) {
                        const float distance =
                                (mPendingRaw == 0 || mPendingRaw == 5) ? 1.0f : 0.0f;
                        Event out = {};
                        out.timestamp = ::android::elapsedRealtimeNano();
                        out.sensorHandle = mSensorHandle;
                        out.sensorType = SensorType::PROXIMITY;
                        out.u.scalar = distance;
                        toReport.push_back(out);
                        LOG(INFO) << "ProToS proximity raw=" << mPendingRaw
                                  << " -> distance=" << distance << " (inLpm=" << mInLpm << ")";
                    } else {
                        LOG(DEBUG) << "Skipped ProToS proximity raw=" << mPendingRaw
                                   << " while screen is touched";
                    }
                    mPendingRaw = -1;
                } else if (ev.code == SYN_REPORT || ev.code == SYN_DROPPED) {
                    mPendingRaw = -1;
                }
            }
        }
    }

    if (mEventCallback) {
        for (const auto& ev : toReport) {
            mEventCallback(ev, true /* wakeup */);
        }
    }
}

void ProTosSensor::run() {
    for (;;) {
        int proxFd = -1;
        int touchFd = -1;
        {
            std::unique_lock<std::mutex> lock(mMutex);
            mWaitCV.wait(lock, [this] { return mStopThread || (mEnabled && mProxFd >= 0); });
            if (mStopThread) {
                return;
            }
            proxFd = mProxFd;
            touchFd = mTouchFd;
        }

        struct pollfd fds[3] = {};
        nfds_t nfds = 0;

        const nfds_t wakeIdx = nfds;
        if (mWakePipeFd[0] >= 0) {
            fds[nfds++] = {.fd = mWakePipeFd[0], .events = POLLIN, .revents = 0};
        }

        const nfds_t proxIdx = nfds;
        fds[nfds++] = {.fd = proxFd, .events = POLLIN, .revents = 0};

        nfds_t touchIdx = 3;
        if (touchFd >= 0) {
            touchIdx = nfds;
            fds[nfds++] = {.fd = touchFd, .events = POLLIN, .revents = 0};
        }

        int rc = poll(fds, nfds, kLpmPollTimeoutMs);
        if (rc < 0) {
            if (errno == EINTR) {
                continue;
            }
            PLOG(ERROR) << "poll() failed";
            continue;
        }

        if (mWakePipeFd[0] >= 0 && (fds[wakeIdx].revents & POLLIN)) {
            drainWakePipe();
        }

        if (touchIdx < nfds && (fds[touchIdx].revents & POLLIN)) {
            handleTouchEvents();
        }

        if (fds[proxIdx].revents & POLLIN) {
            handleProxEvents();
        }

        {
            std::lock_guard<std::mutex> lock(mMutex);
            updateEarDetectForDisplayStateLocked();
        }
    }
}

}  // namespace protos
}  // namespace implementation
}  // namespace subhal
}  // namespace V2_0
}  // namespace sensors
}  // namespace hardware
}  // namespace android
