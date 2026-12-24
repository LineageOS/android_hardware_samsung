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

#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace aidl::android::hardware::radio::samsung {

// Bridges AOSP IRadioIms registration/deregistration with libsec-ril's
// ISehRadioChannel/imsd{,2} IPC 4.1 channel.
class ImsChannel {
  public:
    struct Callbacks {
        std::function<void()> onConnected;
        std::function<void(ims::ImsDeregistrationReason)> onDeregister;
        std::function<void()> onChangePreferredNetworkType;
        std::function<void(uint8_t voiceFactor, uint16_t voiceTimeSec, uint8_t videoFactor,
                           uint16_t videoTimeSec)>
                onSsacInfo;
        std::function<void()> onGetPreference;
    };

    ImsChannel(RIL_SOCKET_ID socket, Callbacks callbacks);

    bool connect();
    bool sendRegistration(const ims::ImsRegistration& registration);
    bool sendPreference(const std::vector<uint8_t>& body, bool isResponse = false);
    bool sendChangePreferredNetworkTypeDone();

  private:
    using ISehRadioChannel = ::aidl::vendor::samsung::hardware::radio::channel::ISehRadioChannel;
    using BnSehRadioChannelCallback =
            ::aidl::vendor::samsung::hardware::radio::channel::BnSehRadioChannelCallback;

    class Callback : public BnSehRadioChannelCallback {
      public:
        explicit Callback(ImsChannel& owner);
        ::ndk::ScopedAStatus receive(const std::vector<uint8_t>& data) override;

      private:
        ImsChannel& mOwner;
    };

    std::shared_ptr<ISehRadioChannel> getChannel();
    bool sendFrame(uint8_t mainCmd, uint8_t subCmd, uint8_t cmdType,
                   const std::vector<uint8_t>& body = {}, uint8_t aSeq = 0);
    bool sendGeneralResponse(const std::vector<uint8_t>& request, uint16_t errorCode);
    void onReceive(const std::vector<uint8_t>& data);

    std::string mServiceName;
    Callbacks mCallbacks;
    std::shared_ptr<Callback> mCallback;
    std::mutex mMutex;
    std::shared_ptr<ISehRadioChannel> mChannel;
    uint8_t mNextSeq = 0;
    bool mLoggedUnavailable = false;
};

}  // namespace aidl::android::hardware::radio::samsung
