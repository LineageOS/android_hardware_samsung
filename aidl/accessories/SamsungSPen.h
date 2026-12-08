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

    ::ndk::ScopedAStatus setCallback(
            const ::std::shared_ptr<IAccessoryCallback>& callback) override;
    ::ndk::ScopedAStatus setDataLinkStatus(
            const std::optional<DataLinkStatus>& dataLinkStatus) override;
    ::ndk::ScopedAStatus setEnabled(bool enabled) override;

    // Reported by SPenActions through ISPen, -1 if unknown
    void setBatteryLevel(int32_t level);

    // Reported by SPenActions through ISPen
    void setFirmwareVersion(const std::string& version);

  protected:
    void onDataLinkStatusUpdated() override;

  private:
    void inputThread();
    void updateLocked(bool isAttached, const std::optional<std::string>& address);
    // Recomputes the status from the data link and enabled states, returns true if changed
    bool updateStatusLocked();
    // Recomputes the battery and firmware version from both sources, returns true if changed
    bool updateInfoLocked();

    bool mEnabled = true;
    bool mIsAttached = false;
    std::optional<std::string> mAddress;
    // Reported by SPenActions, preferred over the data link values
    int32_t mBatteryLevel = BatteryInfo::BATTERY_LEVEL_UNKNOWN;
    std::optional<std::string> mFirmwareVersion;

    std::mutex mMutex;
    ::android::base::unique_fd mInputFd;
    ::android::base::unique_fd mStopFd;
    std::thread mThread;
};

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
