/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungIms"

#include "ims/RadioIms.h"

#include <algorithm>

#include "RadioSlot.h"
#include "voice/AudioCallSlot.h"

namespace aidl::android::hardware::radio::samsung {

using ::ndk::ScopedAStatus;

RadioIms::RadioIms(RadioSlot& slot) : mSlot(slot) {}

ScopedAStatus RadioIms::setResponseFunctions(
        const std::shared_ptr<ims::IRadioImsResponse>& response,
        const std::shared_ptr<ims::IRadioImsIndication>& indication) {
    setCallbacks(response, indication);
    return ok();
}

ScopedAStatus RadioIms::sendAnbrQuery(int32_t serial, ims::ImsStreamType, ims::ImsStreamDirection,
                                      int32_t) {
    LOG_NOT_SUPPORTED;
    respond()->sendAnbrQueryResponse(notSupported(serial));
    return ok();
}

ScopedAStatus RadioIms::setSrvccCallInfo(int32_t serial, const std::vector<ims::SrvccCall>&) {
    LOG_NOT_SUPPORTED;
    respond()->setSrvccCallInfoResponse(notSupported(serial));
    return ok();
}

ScopedAStatus RadioIms::startImsTraffic(int32_t serial, int32_t, ims::ImsTrafficType,
                                        AccessNetwork, ims::ImsCall::Direction) {
    LOG_NOT_SUPPORTED;
    respond()->startImsTrafficResponse(notSupported(serial), std::nullopt);
    return ok();
}

ScopedAStatus RadioIms::stopImsTraffic(int32_t serial, int32_t) {
    LOG_NOT_SUPPORTED;
    respond()->stopImsTrafficResponse(notSupported(serial));
    return ok();
}

ScopedAStatus RadioIms::triggerEpsFallback(int32_t serial, ims::EpsFallbackReason) {
    LOG_NOT_SUPPORTED;
    respond()->triggerEpsFallbackResponse(notSupported(serial));
    return ok();
}

ScopedAStatus RadioIms::updateAllowedServices(int32_t serial,
                                              const std::vector<ims::ImsService>&) {
    LOG_NOT_SUPPORTED;
    respond()->updateAllowedServicesResponse(notSupported(serial));
    return ok();
}

ScopedAStatus RadioIms::updateImsCallStatus(int32_t serial,
                                            const std::vector<ims::ImsCall>& imsCalls) {
    LOG_CALL << ' ' << imsCalls.size();
    // Telephony sends all of this SIM's IMS calls on every change.
    const bool inCall = std::any_of(imsCalls.begin(), imsCalls.end(), [](const auto& call) {
        return call.callState != ims::ImsCall::CallState::DISCONNECTING &&
               call.callState != ims::ImsCall::CallState::DISCONNECTED;
    });
    if (inCall) {
        AudioCallSlot::get().setSimSlot(mSlot.socket());
    }
    respond()->updateImsCallStatusResponse(responseInfo(serial, RadioError::NONE));
    return ok();
}

ScopedAStatus RadioIms::updateImsRegistrationInfo(int32_t serial, const ims::ImsRegistration&) {
    LOG_NOT_SUPPORTED;
    respond()->updateImsRegistrationInfoResponse(notSupported(serial));
    return ok();
}

}  // namespace aidl::android::hardware::radio::samsung
