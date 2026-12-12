/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/radio/ims/BnRadioIms.h>

#include "common.h"

namespace aidl::android::hardware::radio::samsung {

// Only follows IMS calls to select the SIM for call audio. IMS itself runs on the AP.
class RadioIms : public ims::BnRadioIms,
                 public RadioService<ims::IRadioImsResponse, ims::IRadioImsIndication> {
  public:
    explicit RadioIms(RadioSlot& slot);

    ::ndk::ScopedAStatus setResponseFunctions(
            const std::shared_ptr<ims::IRadioImsResponse>& response,
            const std::shared_ptr<ims::IRadioImsIndication>& indication) override;

    ::ndk::ScopedAStatus sendAnbrQuery(int32_t serial, ims::ImsStreamType mediaType,
                                       ims::ImsStreamDirection direction,
                                       int32_t bitsPerSecond) override;
    ::ndk::ScopedAStatus setSrvccCallInfo(int32_t serial,
                                          const std::vector<ims::SrvccCall>& srvccCalls) override;
    ::ndk::ScopedAStatus startImsTraffic(int32_t serial, int32_t token,
                                         ims::ImsTrafficType imsTrafficType,
                                         AccessNetwork accessNetworkType,
                                         ims::ImsCall::Direction trafficDirection) override;
    ::ndk::ScopedAStatus stopImsTraffic(int32_t serial, int32_t token) override;
    ::ndk::ScopedAStatus triggerEpsFallback(int32_t serial,
                                            ims::EpsFallbackReason reason) override;
    ::ndk::ScopedAStatus updateAllowedServices(
            int32_t serial, const std::vector<ims::ImsService>& imsServices) override;
    ::ndk::ScopedAStatus updateImsCallStatus(int32_t serial,
                                             const std::vector<ims::ImsCall>& imsCalls) override;
    ::ndk::ScopedAStatus updateImsRegistrationInfo(
            int32_t serial, const ims::ImsRegistration& imsRegistration) override;

  private:
    RadioSlot& mSlot;
};

}  // namespace aidl::android::hardware::radio::samsung
