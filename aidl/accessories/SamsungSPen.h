/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/vendor/lineage/accessories/Accessory.h>
#include <android-base/unique_fd.h>

#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace aidl {
namespace vendor {
namespace lineage {
namespace accessories {

class SamsungSPen : public Accessory {
  public:
    SamsungSPen();
    SamsungSPen(const SamsungSPen&) = delete;
    ~SamsungSPen();

    ::ndk::ScopedAStatus setEnabled(bool enabled) override;

    // Reported by SPenActions through ISPen, -1 if unknown
    void setBatteryLevel(int32_t level);

    // Reported by SPenActions through ISPen
    void setFirmwareVersion(const std::string& version);

  protected:
    void onDataLinkStatusUpdated(const std::optional<DataLinkStatus>& dataLinkStatus) override;

  private:
    void inputThread();
    void updateLocked(bool isAttached, const std::optional<std::string>& address);
    // Recomputes the accessory information from the current state and publishes it
    void updateInfoLocked();

    bool mEnabled = true;
    bool mIsAttached = false;
    std::optional<std::string> mAddress;
    // Reported by SPenActions, preferred over the data link values
    int32_t mBatteryLevel = BatteryInfo::BATTERY_LEVEL_UNKNOWN;
    std::optional<std::string> mFirmwareVersion;
    std::optional<DataLinkStatus> mDataLinkStatus;

    std::mutex mMutex;
    ::android::base::unique_fd mInputFd;
    ::android::base::unique_fd mStopFd;
    std::thread mThread;
};

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
