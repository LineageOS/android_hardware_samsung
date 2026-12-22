/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/radio/ims/BnRadioIms.h>

#include <mutex>
#include <unordered_map>

#include "common.h"
#include "ims/ImsChannel.h"

namespace aidl::android::hardware::radio::samsung {

class RadioIms : public ims::BnRadioIms,
                 public RadioService<ims::IRadioImsResponse, ims::IRadioImsIndication> {
  public:
    explicit RadioIms(RadioSlot& slot);

    ::ndk::ScopedAStatus setResponseFunctions(
            const std::shared_ptr<ims::IRadioImsResponse>& response,
            const std::shared_ptr<ims::IRadioImsIndication>& indication) override;
    ::ndk::ScopedAStatus setSrvccCallInfo(int32_t serial,
                                          const std::vector<ims::SrvccCall>& srvccCalls) override;
    ::ndk::ScopedAStatus updateImsRegistrationInfo(
            int32_t serial, const ims::ImsRegistration& imsRegistration) override;
    ::ndk::ScopedAStatus startImsTraffic(int32_t serial, int32_t token,
                                         ims::ImsTrafficType imsTrafficType,
                                         AccessNetwork accessNetworkType,
                                         ims::ImsCall::Direction trafficDirection) override;
    ::ndk::ScopedAStatus stopImsTraffic(int32_t serial, int32_t token) override;
    ::ndk::ScopedAStatus triggerEpsFallback(int32_t serial,
                                            ims::EpsFallbackReason reason) override;
    ::ndk::ScopedAStatus sendAnbrQuery(int32_t serial, ims::ImsStreamType mediaType,
                                       ims::ImsStreamDirection direction,
                                       int32_t bitsPerSecond) override;
    ::ndk::ScopedAStatus updateImsCallStatus(int32_t serial,
                                             const std::vector<ims::ImsCall>& imsCalls) override;
    ::ndk::ScopedAStatus updateAllowedServices(
            int32_t serial, const std::vector<ims::ImsService>& imsServices) override;

  private:
    struct TrafficSession {
        ims::ImsTrafficType type;
        AccessNetwork network;
        ims::ImsCall::Direction direction;
    };

    void onClientDied() override;
    void onDeregistrationRequested(ims::ImsDeregistrationReason reason);

    RadioSlot& mSlot;
    ImsChannel mChannel;
    std::mutex mTrafficMutex;
    std::unordered_map<int32_t, TrafficSession> mActiveTraffic;
};

}  // namespace aidl::android::hardware::radio::samsung
