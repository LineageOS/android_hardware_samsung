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
    ::ndk::ScopedAStatus setEnabled(bool enabled) override;

  private:
    void inputThread();
    void updateLocked(bool isAttached, const std::optional<std::string>& address);

    bool mIsAttached = false;
    std::optional<std::string> mAddress;

    std::mutex mMutex;
    ::android::base::unique_fd mInputFd;
    ::android::base::unique_fd mStopFd;
    std::thread mThread;
};

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
