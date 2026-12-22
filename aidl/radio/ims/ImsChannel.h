/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/radio/ims/ImsDeregistrationReason.h>
#include <aidl/android/hardware/radio/ims/ImsRegistration.h>
#include <aidl/vendor/samsung/hardware/radio/channel/BnSehRadioChannelCallback.h>
#include <aidl/vendor/samsung/hardware/radio/channel/ISehRadioChannel.h>
#include <samsung_ril/ril.h>

#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace aidl::android::hardware::radio::samsung {

// Bridges AOSP IRadioIms registration/deregistration with libsec-ril's
// ISehRadioChannel/imsd{,2} IPC 4.1 channel.
class ImsChannel {
  public:
    using DeregisterCallback = std::function<void(ims::ImsDeregistrationReason)>;

    ImsChannel(RIL_SOCKET_ID socket, DeregisterCallback onDeregister);

    bool connect();
    bool sendRegistration(const ims::ImsRegistration& registration);

  private:
    using ISehRadioChannel = ::aidl::vendor::samsung::hardware::radio::channel::ISehRadioChannel;
    using BnSehRadioChannelCallback =
            ::aidl::vendor::samsung::hardware::radio::channel::BnSehRadioChannelCallback;

    class Callback : public BnSehRadioChannelCallback {
      public:
        explicit Callback(DeregisterCallback onDeregister);
        ::ndk::ScopedAStatus receive(const std::vector<uint8_t>& data) override;

      private:
        DeregisterCallback mOnDeregister;
    };

    std::shared_ptr<ISehRadioChannel> getChannel();

    std::string mServiceName;
    std::shared_ptr<Callback> mCallback;
    std::mutex mMutex;
    std::shared_ptr<ISehRadioChannel> mChannel;
    bool mLoggedUnavailable = false;
};

}  // namespace aidl::android::hardware::radio::samsung
