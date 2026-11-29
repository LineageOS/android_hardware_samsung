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

  private:
    void inputThread();
    bool setEnabledLocked(bool enabled);
    void updateLocked(bool isAttached, const std::optional<std::string>& address);
    void updateBatteryLocked(int32_t level);

    std::mutex mMutex;
    ::android::base::unique_fd mInputFd;
    ::android::base::unique_fd mStopFd;
    std::thread mThread;
};

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
