/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "SamsungSPen"

#include "SamsungSPen.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android-base/strings.h>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>

using ::android::base::GetBoolProperty;
using ::android::base::ReadFileToString;
using ::android::base::SetProperty;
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
constexpr const char* kEnabledProp = "persist.vendor.spen.enabled";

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
    mAccessoryInfo = {
            .id = "active_pen:internal:1",
            .type = AccessoryType::ACTIVE_PEN,
            .isPersistent = true,
            .displayName = "S Pen",
            .supportsToggling = true,
            .supportsBatteryQuerying = true,
            .isCharging = false,
            .dataLink = std::nullopt,
    };
    mAccessoryStatus = AccessoryStatus::ENABLED;
    mBatteryInfo = {
            .status = BatteryStatus::UNKNOWN,
            .levelPercentage = BatteryInfo::BATTERY_LEVEL_UNKNOWN,
    };

    std::lock_guard lock(mMutex);

    // Switch events received while reading the initial state are applied after it
    if (mInputFd >= 0) {
        mThread = std::thread(&SamsungSPen::inputThread, this);
    }

    updateLocked(readAttached(), readAddress());

    // The kernel boots with the pen enabled
    if (!GetBoolProperty(kEnabledProp, true)) {
        setEnabledLocked(false);
    }
}

SamsungSPen::~SamsungSPen() {
    if (mThread.joinable()) {
        eventfd_write(mStopFd, 1);
        mThread.join();
    }
}

::ndk::ScopedAStatus SamsungSPen::setEnabled(bool enabled) {
    std::lock_guard lock(mMutex);

    if (!setEnabledLocked(enabled)) {
        return ::ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    if (!SetProperty(kEnabledProp, enabled ? "true" : "false")) {
        LOG(ERROR) << "Failed to set " << kEnabledProp;
    }

    return ::ndk::ScopedAStatus::ok();
}

bool SamsungSPen::setEnabledLocked(bool enabled) {
    if (!WriteStringToFile(enabled ? "0" : "1", kDisablePath)) {
        PLOG(ERROR) << "Failed to write " << kDisablePath;
        return false;
    }

    AccessoryStatus status = enabled ? AccessoryStatus::ENABLED : AccessoryStatus::DISABLED;
    if (status != mAccessoryStatus) {
        mAccessoryStatus = status;
        LOG(INFO) << "S Pen " << (enabled ? "enabled" : "disabled");
        onAccessoryStatusUpdated();
    }

    return true;
}

void SamsungSPen::setFirmwareVersion(const std::string& version) {
    std::lock_guard lock(mMutex);

    std::optional<std::string> firmwareVersion =
            version.empty() ? std::nullopt : std::make_optional(version);
    if (firmwareVersion == mAccessoryInfo.firmwareVersion) {
        return;
    }

    mAccessoryInfo.firmwareVersion = firmwareVersion;
    LOG(INFO) << "S Pen firmware version " << version;
    onAccessoryInfoUpdated();
}

void SamsungSPen::setBatteryLevel(int32_t level) {
    std::lock_guard lock(mMutex);
    updateBatteryLocked(level);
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
    bool isAddressChanged = isAttached && address &&
                            (!mAccessoryInfo.dataLink || mAccessoryInfo.dataLink->id != *address);
    if (isAttached == mAccessoryInfo.isCharging && !isAddressChanged) {
        return;
    }

    mAccessoryInfo.isCharging = isAttached;
    if (isAddressChanged) {
        mAccessoryInfo.dataLink = DataLinkInfo{
                .type = DataLinkType::BLUETOOTH,
                .id = *address,
        };
    }

    LOG(INFO) << "S Pen " << (isAttached ? "attached" : "detached")
              << (mAccessoryInfo.dataLink ? ", address " + mAccessoryInfo.dataLink->id : "");
    onAccessoryInfoUpdated();

    // The charging status follows the attach state
    updateBatteryLocked(mBatteryInfo.levelPercentage);
}

void SamsungSPen::updateBatteryLocked(int32_t level) {
    BatteryInfo batteryInfo = {
            .status = BatteryStatus::UNKNOWN,
            .levelPercentage = BatteryInfo::BATTERY_LEVEL_UNKNOWN,
    };
    if (level >= 0 && level <= 100) {
        batteryInfo.levelPercentage = level;
        if (!mAccessoryInfo.isCharging) {
            batteryInfo.status = BatteryStatus::DISCHARGING;
        } else if (level < 100) {
            batteryInfo.status = BatteryStatus::CHARGING;
        } else {
            batteryInfo.status = BatteryStatus::NOT_CHARGING;
        }
    }

    if (batteryInfo.status == mBatteryInfo.status &&
        batteryInfo.levelPercentage == mBatteryInfo.levelPercentage) {
        return;
    }

    mBatteryInfo = batteryInfo;
    LOG(INFO) << "S Pen battery level " << mBatteryInfo.levelPercentage << ", status "
              << toString(mBatteryInfo.status);
    onBatteryInfoUpdated();
}

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
