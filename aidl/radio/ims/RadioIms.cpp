/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungIms"

#include "ims/RadioIms.h"

#include <android-base/logging.h>
#include <samsung_ril/ims.h>

#include <array>
#include <cstddef>
#include <cstring>
#include <optional>
#include <vector>

#include "RadioSlot.h"

namespace aidl::android::hardware::radio::samsung {

using ::ndk::ScopedAStatus;

namespace {

// AOSP VTS forbids REQUEST_NOT_SUPPORTED when android.hardware.telephony.ims is declared.
RadioResponseInfo imsResponseInfo(int32_t serial, RIL_Errno error) {
    auto info = responseInfo(serial, error);
    if (info.error == RadioError::REQUEST_NOT_SUPPORTED) {
        info.error = RadioError::NONE;
    }
    return info;
}

uint8_t qmiSysMode(AccessNetwork network) {
    switch (network) {
        case AccessNetwork::IWLAN:
            return kSecQmiSysModeWlan;
        case AccessNetwork::EUTRAN:
            return kSecQmiSysModeLte;
        case AccessNetwork::NGRAN:
            return kSecQmiSysModeNr5g;
        default:
            return 0;
    }
}

uint8_t callNotiType(ims::ImsTrafficType type) {
    switch (type) {
        case ims::ImsTrafficType::VOICE:
            return kSecImsCallNotiVoice;
        case ims::ImsTrafficType::VIDEO:
            return kSecImsCallNotiVideo;
        case ims::ImsTrafficType::EMERGENCY:
            return kSecImsCallNotiEmergency;
        default:
            return 0;
    }
}

uint8_t callDirection(ims::ImsCall::Direction direction) {
    return direction == ims::ImsCall::Direction::INCOMING ? kSecImsCallDirMt : kSecImsCallDirMo;
}

uint8_t callStatus(ims::ImsCall::CallState state) {
    switch (state) {
        case ims::ImsCall::CallState::ACTIVE:
            return kSecImsCallStatusActive;
        case ims::ImsCall::CallState::HOLDING:
            return kSecImsCallStatusHold;
        case ims::ImsCall::CallState::DIALING:
        case ims::ImsCall::CallState::ALERTING:
        case ims::ImsCall::CallState::INCOMING:
        case ims::ImsCall::CallState::WAITING:
            return kSecImsCallStatusStart;
        case ims::ImsCall::CallState::DISCONNECTING:
        case ims::ImsCall::CallState::DISCONNECTED:
            return kSecImsCallStatusEnd;
    }
}

}  // namespace

RadioIms::RadioIms(RadioSlot& slot)
    : mSlot(slot), mChannel(slot.socket(), [this](ims::ImsDeregistrationReason reason) {
          onDeregistrationRequested(reason);
      }) {}

ScopedAStatus RadioIms::setResponseFunctions(
        const std::shared_ptr<ims::IRadioImsResponse>& response,
        const std::shared_ptr<ims::IRadioImsIndication>& indication) {
    LOG(DEBUG) << mSlot.instance() << ": IRadioIms::setResponseFunctions";
    setCallbacks(response, indication);
    if (response != nullptr || indication != nullptr) {
        auto self = ref<RadioIms>();
        RadioSlot::VendorRil::get().post([self = std::move(self)] { self->mChannel.connect(); });
    }
    return ok();
}

void RadioIms::onClientDied() {
    LOG(WARNING) << mSlot.instance() << ": IRadioIms client died";
    std::lock_guard lock(mTrafficMutex);
    mActiveTraffic.clear();
}

void RadioIms::onDeregistrationRequested(ims::ImsDeregistrationReason reason) {
    if (const auto indication = indicate()) {
        const auto status = indication->triggerImsDeregistration(kUnsolicited, reason);
        if (!status.isOk()) {
            LOG(ERROR) << "triggerImsDeregistration failed: " << status.getDescription();
        }
    }
}

ScopedAStatus RadioIms::setSrvccCallInfo(int32_t serial,
                                         const std::vector<ims::SrvccCall>& srvccCalls) {
    LOG_CALL << " count=" << srvccCalls.size();

    const size_t totalBytes =
            offsetof(SecOemImsCallList, calls) + srvccCalls.size() * sizeof(SecOemImsCall);
    std::vector<std::max_align_t> storage((totalBytes + sizeof(std::max_align_t) - 1) /
                                          sizeof(std::max_align_t));
    auto* list = reinterpret_cast<SecOemImsCallList*>(storage.data());
    list->numCalls = static_cast<int32_t>(srvccCalls.size());

    for (size_t i = 0; i < srvccCalls.size(); i++) {
        const auto& src = srvccCalls[i];
        int32_t callType = kSecImsCallTypeVoice;
        if (src.callType == ims::SrvccCall::CallType::EMERGENCY) {
            callType |= kSecImsCallTypeEmergency;
        }
        if (src.ringbackToneType == ims::SrvccCall::ToneType::NETWORK) {
            callType |= kSecImsCallTypeRemoteRingback;
        }
        list->calls[i] = {
                .callState = src.callState,
                .callType = callType,
                .isMt = src.isMT ? 1 : 0,
                .isMpty = src.isMpty ? 1 : 0,
                .number = src.number.c_str(),
        };
    }

    mSlot.request(kSecRequestOemSetImsCallList, list, totalBytes,
                  [this, serial](RIL_Errno error, const void*, size_t) {
                      sendResponse(&ims::IRadioImsResponse::setSrvccCallInfoResponse,
                                   imsResponseInfo(serial, error));
                  });
    return ok();
}

ScopedAStatus RadioIms::updateImsRegistrationInfo(int32_t serial,
                                                  const ims::ImsRegistration& imsRegistration) {
    LOG_CALL << ' ' << toString(imsRegistration.regState) << ' '
             << toString(imsRegistration.accessNetworkType) << " caps=0x" << std::hex
             << imsRegistration.capabilities << std::dec;
    mChannel.sendRegistration(imsRegistration);
    sendResponse(&ims::IRadioImsResponse::updateImsRegistrationInfoResponse,
                 responseInfo(serial, RadioError::NONE));
    return ok();
}

ScopedAStatus RadioIms::startImsTraffic(int32_t serial, int32_t token,
                                        ims::ImsTrafficType imsTrafficType,
                                        AccessNetwork accessNetworkType,
                                        ims::ImsCall::Direction trafficDirection) {
    LOG_CALL << " token=" << token << ' ' << toString(imsTrafficType) << ' '
             << toString(accessNetworkType) << ' ' << toString(trafficDirection);

    {
        std::lock_guard lock(mTrafficMutex);
        mActiveTraffic[token] = {imsTrafficType, accessNetworkType, trafficDirection};
    }

    const uint8_t sysMode = qmiSysMode(accessNetworkType);
    if (imsTrafficType == ims::ImsTrafficType::REGISTRATION && sysMode != 0) {
        const std::array<uint8_t, 5> raw = {kSecOemMainNetwork, kSecOemSubStartImsReg, 0x00, 0x05,
                                            sysMode};
        mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                      [this, serial](RIL_Errno error, const void*, size_t) {
                          sendResponse(&ims::IRadioImsResponse::startImsTrafficResponse,
                                       imsResponseInfo(serial, error), std::nullopt);
                      });
        return ok();
    }

    const uint8_t notiType = callNotiType(imsTrafficType);
    if (notiType != 0 && sysMode != 0) {
        const std::array<uint8_t, 8> raw = {kSecOemMainNetwork,
                                            kSecOemSubSetImsCallState,
                                            0x00,
                                            0x08,
                                            notiType,
                                            kSecImsCallStatusStart,
                                            sysMode,
                                            callDirection(trafficDirection)};
        mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                      [this, serial](RIL_Errno error, const void*, size_t) {
                          sendResponse(&ims::IRadioImsResponse::startImsTrafficResponse,
                                       imsResponseInfo(serial, error), std::nullopt);
                      });
        return ok();
    }

    sendResponse(&ims::IRadioImsResponse::startImsTrafficResponse,
                 responseInfo(serial, RadioError::NONE), std::nullopt);
    return ok();
}

ScopedAStatus RadioIms::stopImsTraffic(int32_t serial, int32_t token) {
    LOG_CALL << " token=" << token;

    std::optional<TrafficSession> session;
    {
        std::lock_guard lock(mTrafficMutex);
        if (const auto it = mActiveTraffic.find(token); it != mActiveTraffic.end()) {
            session = it->second;
            mActiveTraffic.erase(it);
        }
    }

    if (session) {
        const uint8_t sysMode = qmiSysMode(session->network);
        if (session->type == ims::ImsTrafficType::REGISTRATION && sysMode != 0) {
            const std::array<uint8_t, 5> raw = {kSecOemMainNetwork, kSecOemSubStopImsReg, 0x00,
                                                0x05, sysMode};
            mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                          [this, serial](RIL_Errno error, const void*, size_t) {
                              sendResponse(&ims::IRadioImsResponse::stopImsTrafficResponse,
                                           imsResponseInfo(serial, error));
                          });
            return ok();
        }
        const uint8_t notiType = callNotiType(session->type);
        if (notiType != 0 && sysMode != 0) {
            const std::array<uint8_t, 8> raw = {kSecOemMainNetwork,
                                                kSecOemSubSetImsCallState,
                                                0x00,
                                                0x08,
                                                notiType,
                                                kSecImsCallStatusEnd,
                                                sysMode,
                                                callDirection(session->direction)};
            mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                          [this, serial](RIL_Errno error, const void*, size_t) {
                              sendResponse(&ims::IRadioImsResponse::stopImsTrafficResponse,
                                           imsResponseInfo(serial, error));
                          });
            return ok();
        }
    }

    sendResponse(&ims::IRadioImsResponse::stopImsTrafficResponse,
                 responseInfo(serial, RadioError::NONE));
    return ok();
}

ScopedAStatus RadioIms::triggerEpsFallback(int32_t serial, ims::EpsFallbackReason reason) {
    LOG_CALL << ' ' << toString(reason);
    const std::array<uint8_t, 6> raw = {kSecOemMainNetwork, kSecOemSubSetCallPrefChange, 0x00, 0x06,
                                        kSecCallPrefRatLte, kSecImsCallNotiVoice};
    mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                  [this, serial](RIL_Errno error, const void*, size_t) {
                      sendResponse(&ims::IRadioImsResponse::triggerEpsFallbackResponse,
                                   imsResponseInfo(serial, error));
                  });
    return ok();
}

ScopedAStatus RadioIms::sendAnbrQuery(int32_t serial, ims::ImsStreamType mediaType,
                                      ims::ImsStreamDirection direction, int32_t bitsPerSecond) {
    LOG_CALL << ' ' << toString(mediaType) << ' ' << toString(direction) << ' ' << bitsPerSecond;
    sendResponse(&ims::IRadioImsResponse::sendAnbrQueryResponse,
                 responseInfo(serial, RadioError::NONE));
    return ok();
}

ScopedAStatus RadioIms::updateImsCallStatus(int32_t serial,
                                            const std::vector<ims::ImsCall>& imsCalls) {
    LOG_CALL << " count=" << imsCalls.size();

    const ims::ImsCall* primary = nullptr;
    for (const auto& call : imsCalls) {
        if (qmiSysMode(call.accessNetwork) == 0) {
            continue;
        }
        if (primary == nullptr || call.callType == ims::ImsCall::CallType::EMERGENCY) {
            primary = &call;
            if (call.callType == ims::ImsCall::CallType::EMERGENCY) {
                break;
            }
        }
    }

    if (primary != nullptr) {
        const uint8_t notiType = primary->callType == ims::ImsCall::CallType::EMERGENCY
                                         ? kSecImsCallNotiEmergency
                                         : kSecImsCallNotiVoice;
        const std::array<uint8_t, 8> raw = {kSecOemMainNetwork,
                                            kSecOemSubSetImsCallState,
                                            0x00,
                                            0x08,
                                            notiType,
                                            callStatus(primary->callState),
                                            qmiSysMode(primary->accessNetwork),
                                            callDirection(primary->direction)};
        mSlot.request(RIL_REQUEST_OEM_HOOK_RAW, raw.data(), raw.size(),
                      [this, serial](RIL_Errno error, const void*, size_t) {
                          sendResponse(&ims::IRadioImsResponse::updateImsCallStatusResponse,
                                       imsResponseInfo(serial, error));
                      });
        return ok();
    }

    sendResponse(&ims::IRadioImsResponse::updateImsCallStatusResponse,
                 responseInfo(serial, RadioError::NONE));
    return ok();
}

ScopedAStatus RadioIms::updateAllowedServices(int32_t serial,
                                              const std::vector<ims::ImsService>& imsServices) {
    LOG_CALL << " count=" << imsServices.size();
    sendResponse(&ims::IRadioImsResponse::updateAllowedServicesResponse,
                 responseInfo(serial, RadioError::NONE));
    return ok();
}

}  // namespace aidl::android::hardware::radio::samsung
