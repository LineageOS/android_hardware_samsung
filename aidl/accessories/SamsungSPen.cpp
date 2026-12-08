/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "SamsungSPen"

#include "SamsungSPen.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>

using ::android::base::ReadFileToString;
using ::android::base::Trim;
using ::android::base::unique_fd;
using ::android::base::WriteStringToFile;

namespace aidl {
namespace vendor {
namespace lineage {
namespace accessories {

namespace {

constexpr const char* kInsertPath = "/sys/class/sec/sec_epen/epen_insert";
constexpr const char* kInserted = "1";

// Write only, blocks the pen input while keeping the insert detection
constexpr const char* kDisablePath = "/sys/class/sec/sec_epen/epen_disable_mode";

// SPenActions keeps the address up to date in the vendor copy after rediscovering the pen.
constexpr const char* kAddressPaths[] = {
        "/mnt/vendor/efs/spen/blespen_addr",
        "/efs/spen/blespen_addr",
};
constexpr const char* kAddressUnset = "00:00:00:00:00:00";

constexpr const char* kInputDir = "/dev/input";
constexpr const char* kInputName = "sec_e-pen";

bool readAttached() {
    std::string value;
    if (!ReadFileToString(kInsertPath, &value)) {
        PLOG(ERROR) << "Failed to read " << kInsertPath;
        return false;
    }
    return Trim(value) == kInserted;
}

std::optional<std::string> readAddress() {
    for (const auto* path : kAddressPaths) {
        std::string value;
        if (!ReadFileToString(path, &value)) {
            continue;
        }
        value = Trim(value);
        if (value.size() == strlen(kAddressUnset) && value != kAddressUnset) {
            return value;
        }
    }
    return std::nullopt;
}

unique_fd openInput() {
    std::unique_ptr<DIR, decltype(&closedir)> dir(opendir(kInputDir), closedir);
    if (!dir) {
        PLOG(ERROR) << "Failed to open " << kInputDir;
        return {};
    }

    while (auto entry = readdir(dir.get())) {
        if (strncmp(entry->d_name, "event", strlen("event")) != 0) {
            continue;
        }

        std::string path = std::string(kInputDir) + "/" + entry->d_name;
        unique_fd fd(open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
        if (fd < 0) {
            continue;
        }

        char name[64] = {};
        if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) >= 0 && !strcmp(name, kInputName)) {
            return fd;
        }
    }

    LOG(ERROR) << "Failed to find the " << kInputName << " input device";
    return {};
}

}  // anonymous namespace

SamsungSPen::SamsungSPen() : mInputFd(openInput()), mStopFd(eventfd(0, EFD_CLOEXEC)) {
    updateAccessoryInfo([](AccessoryInfo& info) {
        info = {
                .id = "active_pen:internal:1",
                .type = AccessoryType::ACTIVE_PEN,
                .supportsToggling = true,
                .status = AccessoryStatus::DISCONNECTED,
                .displayName = "S Pen",
        };
    });

    std::lock_guard lock(mMutex);

    // Switch events received while reading the initial state are applied after it
    if (mInputFd >= 0) {
        mThread = std::thread(&SamsungSPen::inputThread, this);
    }

    updateLocked(readAttached(), readAddress());
}

SamsungSPen::~SamsungSPen() {
    if (mThread.joinable()) {
        eventfd_write(mStopFd, 1);
        mThread.join();
    }
}

::ndk::ScopedAStatus SamsungSPen::setEnabled(bool enabled) {
    std::lock_guard lock(mMutex);

    if (!WriteStringToFile(enabled ? "0" : "1", kDisablePath)) {
        PLOG(ERROR) << "Failed to write " << kDisablePath;
        return ::ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    if (enabled != mEnabled) {
        mEnabled = enabled;
        LOG(INFO) << "S Pen " << (enabled ? "enabled" : "disabled");
    }
    updateInfoLocked();

    return ::ndk::ScopedAStatus::ok();
}

void SamsungSPen::setBatteryLevel(int32_t level) {
    std::lock_guard lock(mMutex);

    mBatteryLevel = (level >= 0 && level <= 100) ? level : BatteryInfo::BATTERY_LEVEL_UNKNOWN;
    updateInfoLocked();
}

void SamsungSPen::setFirmwareVersion(const std::string& version) {
    std::lock_guard lock(mMutex);

    mFirmwareVersion = version.empty() ? std::nullopt : std::make_optional(version);
    updateInfoLocked();
}

void SamsungSPen::onDataLinkStatusUpdated(const std::optional<DataLinkStatus>& /*dataLinkStatus*/) {
    std::lock_guard lock(mMutex);
    updateInfoLocked();
}

void SamsungSPen::inputThread() {
    struct pollfd fds[] = {
            {.fd = mInputFd, .events = POLLIN},
            {.fd = mStopFd, .events = POLLIN},
    };

    while (true) {
        if (poll(fds, std::size(fds), -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            PLOG(ERROR) << "Failed to poll the " << kInputName << " input device";
            return;
        }
        if (fds[1].revents) {
            return;
        }

        struct input_event events[16];
        ssize_t size = read(mInputFd, events, sizeof(events));
        if (size < 0) {
            continue;
        }

        bool isSwitchChanged = false;
        for (size_t i = 0; i < size / sizeof(events[0]); i++) {
            if (events[i].type == EV_SW && events[i].code == SW_PEN_INSERTED) {
                isSwitchChanged = true;
            }
        }
        if (!isSwitchChanged) {
            continue;
        }

        // The driver reports SW_PEN_INSERTED inverted, so use the sysfs state instead
        bool isAttached = readAttached();
        std::lock_guard lock(mMutex);
        updateLocked(isAttached, isAttached ? readAddress() : std::nullopt);
    }
}

void SamsungSPen::updateLocked(bool isAttached, const std::optional<std::string>& address) {
    // Keep the last known address while detached, the pen keeps working over Bluetooth
    bool isAddressChanged = isAttached && address && address != mAddress;
    bool isReattached = isAttached && !mIsAttached;
    if (isAttached == mIsAttached && !isAddressChanged) {
        return;
    }

    mIsAttached = isAttached;
    if (isAddressChanged) {
        mAddress = address;
    }

    LOG(INFO) << "S Pen " << (isAttached ? "attached" : "detached")
              << (mAddress ? ", address " + *mAddress : "");

    // The charging status follows the attach state, and the address must be published before
    // requesting the connection
    updateInfoLocked();

    // Request the connection on every attach, to get the pen paired again if it was forgotten or
    // lost its keys. Without a callback, the request is replayed once the framework registers one.
    if (mAddress && (isAddressChanged || isReattached)) {
        onRequestDataLinkConnection();
    }
}

void SamsungSPen::updateInfoLocked() {
    const std::optional<DataLinkStatus> dataLinkStatus = getDataLinkStatus();

    // The pen is only reported as connected once its Bluetooth LE link is up
    AccessoryStatus status = !dataLinkStatus ? AccessoryStatus::DISCONNECTED
                             : mEnabled      ? AccessoryStatus::ENABLED
                                             : AccessoryStatus::DISABLED;

    std::optional<DataLinkInfo> dataLinkInfo;
    if (mAddress) {
        dataLinkInfo = DataLinkInfo{
                .type = DataLinkType::BLUETOOTH_LE,
                .id = *mAddress,
        };
    }

    int32_t level = mBatteryLevel;
    if (level == BatteryInfo::BATTERY_LEVEL_UNKNOWN && dataLinkStatus &&
        dataLinkStatus->batteryInfo) {
        level = dataLinkStatus->batteryInfo->levelPercentage;
    }
    if (level < 0 || level > 100) {
        level = BatteryInfo::BATTERY_LEVEL_UNKNOWN;
    }

    // The pen charges whenever it's attached, report it even before its level is known
    std::optional<BatteryInfo> batteryInfo;
    if (mIsAttached) {
        batteryInfo = BatteryInfo{
                .status = BatteryStatus::CHARGING,
                .levelPercentage = level,
        };
    } else if (level != BatteryInfo::BATTERY_LEVEL_UNKNOWN) {
        batteryInfo = BatteryInfo{
                .status = BatteryStatus::DISCHARGING,
                .levelPercentage = level,
        };
    }

    std::optional<std::string> firmwareVersion = mFirmwareVersion;
    if (!firmwareVersion && dataLinkStatus) {
        firmwareVersion = dataLinkStatus->firmwareVersion;
    }

    // Published while holding mMutex to keep the updates ordered, the callback is oneway
    updateAccessoryInfo([&](AccessoryInfo& info) {
        if (status != info.status) {
            LOG(INFO) << "S Pen status " << toString(status);
        }
        if (batteryInfo != info.batteryInfo || firmwareVersion != info.firmwareVersion) {
            LOG(INFO) << "S Pen battery "
                      << (batteryInfo ? std::to_string(batteryInfo->levelPercentage) + "% " +
                                                toString(batteryInfo->status)
                                      : "unknown")
                      << ", firmware version " << firmwareVersion.value_or("unknown");
        }

        info.status = status;
        info.dataLinkInfo = dataLinkInfo;
        info.batteryInfo = batteryInfo;
        info.firmwareVersion = firmwareVersion;
    });
}

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
