/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungSim"

#include "sim/RadioSim.h"

#include <android-base/properties.h>

#include <algorithm>
#include <cstdio>

#include "RadioSlot.h"
#include "WakeLock.h"
#include "config/HybridSlots.h"
#include "sim/UiccSlots.h"

namespace aidl::android::hardware::radio::samsung {

using ::android::base::GetProperty;
using ::ndk::ScopedAStatus;

RadioSim::RadioSim(RadioSlot& slot) : mSlot(slot) {}

ScopedAStatus RadioSim::setResponseFunctions(
        const std::shared_ptr<sim::IRadioSimResponse>& response,
        const std::shared_ptr<sim::IRadioSimIndication>& indication) {
    setCallbacks(response, indication);
    mSlot.onClientRegistered(RadioSlot::ClientService::Sim,
                             response != nullptr || indication != nullptr);
    return ok();
}

void RadioSim::onClientDied() {
    mSlot.onClientDied(RadioSlot::ClientService::Sim);
}

ScopedAStatus RadioSim::responseAcknowledgement() {
    WakeLock::get().release();
    return ok();
}

ScopedAStatus RadioSim::areUiccApplicationsEnabled(int32_t serial) {
    LOG_CALL;
    mSlot.request(
            SEC_REQUEST_GET_UICC_APPLICATIONS_ENABLEMENT,
            intResponse<bool>(serial, &sim::IRadioSimResponse::areUiccApplicationsEnabledResponse));
    return ok();
}

ScopedAStatus RadioSim::changeIccPin2ForApp(int32_t serial, const std::string& oldPin2,
                                            const std::string& newPin2, const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(RIL_REQUEST_CHANGE_SIM_PIN2, {oldPin2, newPin2, aid},
                         [this, serial](auto e, auto data, auto length) {
                             sendResponse(&sim::IRadioSimResponse::changeIccPin2ForAppResponse,
                                          responseInfo(serial, e),
                                          responseInt(data, length).value_or(-1));
                         });
    return ok();
}

ScopedAStatus RadioSim::changeIccPinForApp(int32_t serial, const std::string& oldPin,
                                           const std::string& newPin, const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(RIL_REQUEST_CHANGE_SIM_PIN, {oldPin, newPin, aid},
                         [this, serial](auto e, auto data, auto length) {
                             sendResponse(&sim::IRadioSimResponse::changeIccPinForAppResponse,
                                          responseInfo(serial, e),
                                          responseInt(data, length).value_or(-1));
                         });
    return ok();
}

ScopedAStatus RadioSim::enableUiccApplications(int32_t serial, bool enable) {
    LOG_CALL << ' ' << enable;
    mSlot.requestInts(SEC_REQUEST_ENABLE_UICC_APPLICATIONS, {enable},
                      [this, serial, enable](auto e, auto, auto) {
                          sendResponse(&sim::IRadioSimResponse::enableUiccApplicationsResponse,
                                       responseInfo(serial, e));
                          if (e == RIL_E_SUCCESS) {
                              updateUiccApplicationsEnabled(enable);
                          }
                      });
    return ok();
}

ScopedAStatus RadioSim::getAllowedCarriers(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::getAllowedCarriersResponse, notSupported(serial), {}, {});
    return ok();
}

ScopedAStatus RadioSim::getCdmaSubscription(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::getCdmaSubscriptionResponse, notSupported(serial), {}, {},
                 {}, {}, {});
    return ok();
}

ScopedAStatus RadioSim::getCdmaSubscriptionSource(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::getCdmaSubscriptionSourceResponse, notSupported(serial),
                 {});
    return ok();
}

ScopedAStatus RadioSim::getFacilityLockForApp(int32_t serial, const std::string& facility,
                                              const std::string& password, int32_t serviceClass,
                                              const std::string& appId) {
    LOG_CALL << ' ' << facility;
    mSlot.requestStrings(RIL_REQUEST_QUERY_FACILITY_LOCK,
                         {facility, password, std::to_string(serviceClass), appId},
                         [this, serial](auto e, auto data, auto length) {
                             const auto response = responseInt(data, length);
                             sendResponse(&sim::IRadioSimResponse::getFacilityLockForAppResponse,
                                          responseInfo(serial, e, response.has_value()),
                                          response.value_or(0));
                         });
    return ok();
}

ScopedAStatus RadioSim::getIccCardStatus(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_GET_SIM_STATUS, [this, serial](auto e, auto data, auto length) {
        const auto* status = responseAs<SecCardStatus>(data, length);
        sim::CardStatus cardStatus;
        const bool valid = status != nullptr && convertCardStatus(*status, cardStatus);
        sendResponse(&sim::IRadioSimResponse::getIccCardStatusResponse,
                     responseInfo(serial, e, valid), cardStatus);
        if (valid) {
            HybridSlots::get().onCardStatus(mSlot.socket(), cardStatus);
        }
    });
    return ok();
}

ScopedAStatus RadioSim::getImsiForApp(int32_t serial, const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(
            RIL_REQUEST_GET_IMSI, {aid},
            [this, serial](auto e, auto data, auto) {
                sendResponse(&sim::IRadioSimResponse::getImsiForAppResponse,
                             responseInfo(serial, e), toString(static_cast<const char*>(data)));
            },
            false);
    return ok();
}

ScopedAStatus RadioSim::getSimPhonebookCapacity(int32_t serial) {
    LOG_CALL;
    mSlot.request(SEC_REQUEST_GET_SIM_PHONEBOOK_CAPACITY,
                  [this, serial](auto e, auto data, auto length) {
                      const auto* cap = responseAs<SecPhonebookCapacity>(data, length);
                      sim::PhonebookCapacity capacity;
                      if (cap != nullptr) {
                          capacity = {
                                  .maxAdnRecords = cap->maxAdnRecords,
                                  .usedAdnRecords = cap->usedAdnRecords,
                                  .maxEmailRecords = cap->maxEmailRecords,
                                  .usedEmailRecords = cap->usedEmailRecords,
                                  .maxAdditionalNumberRecords = cap->maxAdditionalNumberRecords,
                                  .usedAdditionalNumberRecords = cap->usedAdditionalNumberRecords,
                                  .maxNameLen = cap->maxNameLen,
                                  .maxNumberLen = cap->maxNumberLen,
                                  .maxEmailLen = cap->maxEmailLen,
                                  .maxAdditionalNumberLen = cap->maxAdditionalNumberLen,
                          };
                      }
                      sendResponse(&sim::IRadioSimResponse::getSimPhonebookCapacityResponse,
                                   responseInfo(serial, e, cap != nullptr), capacity);
                  });
    return ok();
}

ScopedAStatus RadioSim::getSimPhonebookRecords(int32_t serial) {
    LOG_CALL;
    mSlot.request(SEC_REQUEST_GET_SIM_PHONEBOOK_RECORDS,
                  statusResponse(serial, &sim::IRadioSimResponse::getSimPhonebookRecordsResponse));
    return ok();
}

ScopedAStatus RadioSim::iccCloseLogicalChannel(int32_t serial, int32_t channelId) {
    LOG_CALL << ' ' << channelId;
    mSlot.requestInts(
            RIL_REQUEST_SIM_CLOSE_CHANNEL, {channelId},
            statusResponse(serial, &sim::IRadioSimResponse::iccCloseLogicalChannelResponse));
    return ok();
}

ScopedAStatus RadioSim::iccIoForApp(int32_t serial, const sim::IccIo& iccIo) {
    LOG_CALL << ' ' << iccIo.command << ' ' << iccIo.fileId;
    RIL_SIM_IO_v6 io = {
            .command = iccIo.command,
            .fileid = iccIo.fileId,
            .path = cString(iccIo.path),
            .p1 = iccIo.p1,
            .p2 = iccIo.p2,
            .p3 = iccIo.p3,
            .data = cString(iccIo.data),
            .pin2 = cString(iccIo.pin2),
            .aidPtr = cString(iccIo.aid),
    };
    mSlot.request(RIL_REQUEST_SIM_IO, &io, sizeof(io),
                  [this, serial](auto e, auto data, auto length) {
                      const auto* result = responseAs<RIL_SIM_IO_Response>(data, length);
                      sendResponse(&sim::IRadioSimResponse::iccIoForAppResponse,
                                   responseInfo(serial, e, result != nullptr),
                                   convertIccIoResult(result));
                  });
    return ok();
}

ScopedAStatus RadioSim::iccOpenLogicalChannel(int32_t serial, const std::string& aid, int32_t p2) {
    LOG_CALL << ' ' << aid << ' ' << p2;
    RIL_OpenChannelParams params = {
            .aidPtr = cString(aid),
            .p2 = p2,
    };
    mSlot.request(RIL_REQUEST_SIM_OPEN_CHANNEL, &params, sizeof(params),
                  [this, serial](auto e, auto data, auto length) {
                      const auto ints = responseInts(data, length);
                      std::vector<uint8_t> selectResponse;
                      for (size_t i = 1; i < ints.size(); i++) {
                          selectResponse.push_back(static_cast<uint8_t>(ints[i]));
                      }
                      sendResponse(&sim::IRadioSimResponse::iccOpenLogicalChannelResponse,
                                   responseInfo(serial, e, !ints.empty()),
                                   ints.empty() ? -1 : ints[0], selectResponse);
                  });
    return ok();
}

ScopedAStatus RadioSim::iccTransmitApduBasicChannel(int32_t serial, const sim::SimApdu& message) {
    LOG_CALL;
    transmitApdu(serial, RIL_REQUEST_SIM_TRANSMIT_APDU_BASIC, message, message.data);
    return ok();
}

ScopedAStatus RadioSim::iccTransmitApduLogicalChannel(int32_t serial, const sim::SimApdu& message) {
    LOG_CALL << ' ' << message.sessionId;
    auto apdu = message;
    // libsec-ril session ids exceed the logical channel bits the framework ORs into CLA.
    if (apdu.sessionId > 3 && (apdu.cla & apdu.sessionId) == apdu.sessionId) {
        apdu.cla &= ~apdu.sessionId;
    }
    transmitApdu(serial, RIL_REQUEST_SIM_TRANSMIT_APDU_CHANNEL, apdu,
                 addMepA1Port(apdu.data, apdu.p3));
    return ok();
}

ScopedAStatus RadioSim::reportStkServiceIsRunning(int32_t serial) {
    LOG_CALL;
    mSlot.request(
            RIL_REQUEST_REPORT_STK_SERVICE_IS_RUNNING,
            statusResponse(serial, &sim::IRadioSimResponse::reportStkServiceIsRunningResponse));
    return ok();
}

ScopedAStatus RadioSim::requestIccSimAuthentication(int32_t serial, int32_t authContext,
                                                    const std::string& authData,
                                                    const std::string& aid) {
    LOG_CALL << ' ' << authContext << ' ' << aid;
    RIL_SimAuthentication auth = {
            .authContext = authContext,
            .authData = cString(authData),
            .aid = cString(aid),
    };
    mSlot.request(RIL_REQUEST_SIM_AUTHENTICATION, &auth, sizeof(auth),
                  [this, serial](auto e, auto data, auto length) {
                      const auto* result = responseAs<RIL_SIM_IO_Response>(data, length);
                      sendResponse(&sim::IRadioSimResponse::requestIccSimAuthenticationResponse,
                                   responseInfo(serial, e, result != nullptr),
                                   convertIccIoResult(result));
                  });
    return ok();
}

ScopedAStatus RadioSim::sendEnvelope(int32_t serial, const std::string& contents) {
    LOG_CALL;
    mSlot.requestString(RIL_REQUEST_STK_SEND_ENVELOPE_COMMAND, contents,
                        [this, serial](auto e, auto data, auto) {
                            sendResponse(&sim::IRadioSimResponse::sendEnvelopeResponse,
                                         responseInfo(serial, e),
                                         toString(static_cast<const char*>(data)));
                        });
    return ok();
}

ScopedAStatus RadioSim::sendEnvelopeWithStatus(int32_t serial, const std::string& contents) {
    LOG_CALL;
    mSlot.requestString(RIL_REQUEST_STK_SEND_ENVELOPE_WITH_STATUS, contents,
                        [this, serial](auto e, auto data, auto length) {
                            const auto* result = responseAs<RIL_SIM_IO_Response>(data, length);
                            sendResponse(&sim::IRadioSimResponse::sendEnvelopeWithStatusResponse,
                                         responseInfo(serial, e, result != nullptr),
                                         convertIccIoResult(result));
                        });
    return ok();
}

ScopedAStatus RadioSim::sendTerminalResponseToSim(int32_t serial,
                                                  const std::string& commandResponse) {
    LOG_CALL;
    mSlot.requestString(
            RIL_REQUEST_STK_SEND_TERMINAL_RESPONSE, commandResponse,
            statusResponse(serial, &sim::IRadioSimResponse::sendTerminalResponseToSimResponse));
    return ok();
}

ScopedAStatus RadioSim::setAllowedCarriers(int32_t serial, const sim::CarrierRestrictions& carriers,
                                           sim::SimLockMultiSimPolicy multiSimPolicy) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::setAllowedCarriersResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioSim::setCarrierInfoForImsiEncryption(
        int32_t serial, const sim::ImsiEncryptionInfo& imsiEncryptionInfo) {
    LOG_CALL;
    SecCarrierInfoForImsiEncryption info = {
            .base =
                    {
                            .mcc = cString(imsiEncryptionInfo.mcc),
                            .mnc = cString(imsiEncryptionInfo.mnc),
                            .carrierKey = const_cast<uint8_t*>(
                                    imsiEncryptionInfo.carrierKey.empty()
                                            ? nullptr
                                            : imsiEncryptionInfo.carrierKey.data()),
                            .carrierKeyLength =
                                    static_cast<int32_t>(imsiEncryptionInfo.carrierKey.size()),
                            .keyIdentifier = cString(imsiEncryptionInfo.keyIdentifier),
                            .expirationTime = imsiEncryptionInfo.expirationTime,
                    },
            .publicKeyType = static_cast<int>(imsiEncryptionInfo.keyType),
    };
    mSlot.request(RIL_REQUEST_SET_CARRIER_INFO_IMSI_ENCRYPTION, &info, sizeof(info),
                  statusResponse(serial,
                                 &sim::IRadioSimResponse::setCarrierInfoForImsiEncryptionResponse));
    return ok();
}

ScopedAStatus RadioSim::setCdmaSubscriptionSource(int32_t serial,
                                                  sim::CdmaSubscriptionSource cdmaSub) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::setCdmaSubscriptionSourceResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioSim::setFacilityLockForApp(int32_t serial, const std::string& facility,
                                              bool lockState, const std::string& password,
                                              int32_t serviceClass, const std::string& appId) {
    LOG_CALL << ' ' << facility << ' ' << lockState;
    mSlot.requestStrings(
            RIL_REQUEST_SET_FACILITY_LOCK,
            {facility, lockState ? "1" : "0", password, std::to_string(serviceClass), appId},
            [this, serial](auto e, auto data, auto length) {
                sendResponse(&sim::IRadioSimResponse::setFacilityLockForAppResponse,
                             responseInfo(serial, e), responseInt(data, length).value_or(-1));
            });
    return ok();
}

ScopedAStatus RadioSim::setSimCardPower(int32_t serial, sim::CardPowerState powerUp) {
    LOG_CALL << ' ' << toString(powerUp);
    mSlot.requestInts(RIL_REQUEST_SET_SIM_CARD_POWER, {static_cast<int>(powerUp)},
                      statusResponse(serial, &sim::IRadioSimResponse::setSimCardPowerResponse));
    return ok();
}

ScopedAStatus RadioSim::setUiccSubscription(int32_t serial, const sim::SelectUiccSub& uiccSub) {
    LOG_CALL << ' ' << uiccSub.slot << ' ' << uiccSub.appIndex << ' ' << uiccSub.actStatus;
    RIL_SelectUiccSub sub = {
            .slot = uiccSub.slot,
            .app_index = uiccSub.appIndex,
            .sub_type = static_cast<RIL_SubscriptionType>(uiccSub.subType),
            .act_status = static_cast<RIL_UiccSubActStatus>(uiccSub.actStatus),
    };
    mSlot.request(RIL_REQUEST_SET_UICC_SUBSCRIPTION, &sub, sizeof(sub),
                  statusResponse(serial, &sim::IRadioSimResponse::setUiccSubscriptionResponse));
    return ok();
}

ScopedAStatus RadioSim::supplyIccPin2ForApp(int32_t serial, const std::string& pin2,
                                            const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(RIL_REQUEST_ENTER_SIM_PIN2, {pin2, aid},
                         [this, serial](auto e, auto data, auto length) {
                             sendResponse(&sim::IRadioSimResponse::supplyIccPin2ForAppResponse,
                                          responseInfo(serial, e),
                                          responseInt(data, length).value_or(-1));
                         });
    return ok();
}

ScopedAStatus RadioSim::supplyIccPinForApp(int32_t serial, const std::string& pin,
                                           const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(
            RIL_REQUEST_ENTER_SIM_PIN, {pin, aid}, [this, serial](auto e, auto data, auto length) {
                sendResponse(&sim::IRadioSimResponse::supplyIccPinForAppResponse,
                             responseInfo(serial, e), responseInt(data, length).value_or(-1));
            });
    return ok();
}

ScopedAStatus RadioSim::supplyIccPuk2ForApp(int32_t serial, const std::string& puk2,
                                            const std::string& pin2, const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(RIL_REQUEST_ENTER_SIM_PUK2, {puk2, pin2, aid},
                         [this, serial](auto e, auto data, auto length) {
                             sendResponse(&sim::IRadioSimResponse::supplyIccPuk2ForAppResponse,
                                          responseInfo(serial, e),
                                          responseInt(data, length).value_or(-1));
                         });
    return ok();
}

ScopedAStatus RadioSim::supplyIccPukForApp(int32_t serial, const std::string& puk,
                                           const std::string& pin, const std::string& aid) {
    LOG_CALL;
    mSlot.requestStrings(RIL_REQUEST_ENTER_SIM_PUK, {puk, pin, aid},
                         [this, serial](auto e, auto data, auto length) {
                             sendResponse(&sim::IRadioSimResponse::supplyIccPukForAppResponse,
                                          responseInfo(serial, e),
                                          responseInt(data, length).value_or(-1));
                         });
    return ok();
}

ScopedAStatus RadioSim::supplySimDepersonalization(int32_t serial, sim::PersoSubstate persoType,
                                                   const std::string& controlKey) {
    LOG_NOT_SUPPORTED;
    sendResponse(&sim::IRadioSimResponse::supplySimDepersonalizationResponse, notSupported(serial),
                 {}, 0);
    return ok();
}

ScopedAStatus RadioSim::updateSimPhonebookRecords(int32_t serial,
                                                  const sim::PhonebookRecordInfo& recordInfo) {
    LOG_CALL << ' ' << recordInfo.recordId;
    SecPhonebookRecordInfo record = {
            .recordId = static_cast<uint16_t>(recordInfo.recordId),
            .name = cString(recordInfo.name),
            .number = cString(recordInfo.number),
            .emailCount = static_cast<int32_t>(
                    std::min(recordInfo.emails.size(), kSecMaxPhonebookEmails)),
            .additionalNumberCount = static_cast<int32_t>(std::min(
                    recordInfo.additionalNumbers.size(), kSecMaxPhonebookAdditionalNumbers)),
    };
    for (int i = 0; i < record.emailCount; i++) {
        record.emails[i] = cString(recordInfo.emails[i]);
    }
    for (int i = 0; i < record.additionalNumberCount; i++) {
        record.additionalNumbers[i] = cString(recordInfo.additionalNumbers[i]);
    }
    mSlot.request(SEC_REQUEST_UPDATE_SIM_PHONEBOOK_RECORDS, &record, sizeof(record),
                  [this, serial](auto e, auto data, auto length) {
                      sendResponse(&sim::IRadioSimResponse::updateSimPhonebookRecordsResponse,
                                   responseInfo(serial, e), responseInt(data, length).value_or(0));
                  });
    return ok();
}

ScopedAStatus RadioSim::iccCloseLogicalChannelWithSessionInfo(int32_t serial,
                                                              const sim::SessionInfo& sessionInfo) {
    LOG_CALL << ' ' << sessionInfo.sessionId;
    mSlot.requestInts(
            RIL_REQUEST_SIM_CLOSE_CHANNEL, {sessionInfo.sessionId},
            statusResponse(serial,
                           &sim::IRadioSimResponse::iccCloseLogicalChannelWithSessionInfoResponse));
    return ok();
}

void RadioSim::transmitApdu(int32_t serial, int request, const sim::SimApdu& message,
                            const std::string& apduData) {
    RIL_SIM_APDU apdu = {
            .sessionid = message.sessionId,
            .cla = message.cla,
            .instruction = message.instruction,
            .p1 = message.p1,
            .p2 = message.p2,
            .p3 = message.p3,
            .data = cString(apduData),
    };
    mSlot.request(
            request, &apdu, sizeof(apdu), [this, serial, request](auto e, auto data, auto length) {
                const auto* result = responseAs<RIL_SIM_IO_Response>(data, length);
                const auto info = responseInfo(serial, e, result != nullptr);
                if (request == RIL_REQUEST_SIM_TRANSMIT_APDU_BASIC) {
                    sendResponse(&sim::IRadioSimResponse::iccTransmitApduBasicChannelResponse, info,
                                 convertIccIoResult(result));
                } else {
                    sendResponse(&sim::IRadioSimResponse::iccTransmitApduLogicalChannelResponse,
                                 info, convertIccIoResult(result));
                }
            });
}

std::string RadioSim::addMepA1Port(const std::string& hex, int32_t& p3) {
    if (!hex.starts_with("BF31") ||
        GetProperty("ril.esim.mep_mode", "").find('1') == std::string::npos) {
        return hex;
    }
    const size_t length = hex.size();
    if (length >= 6 && hex.compare(length - 6, 4, "8201") == 0) {
        return hex;
    }
    unsigned contentLength = 0;
    if (length < 6 || sscanf(hex.c_str() + 4, "%2x", &contentLength) != 1 ||
        length != 6 + contentLength * 2 || contentLength + 3 > 0x7f) {
        LOG(WARNING) << "EnableProfile: unexpected length, not adding port";
        return hex;
    }
    // Framework port N is eUICC port N + 1.
    const int port = UiccSlots::get().logicalSlot(mSlot.socket()).port + 1;
    char tail[16];
    snprintf(tail, sizeof(tail), "8201%02X", port);
    char header[8];
    snprintf(header, sizeof(header), "%.4s%02X", hex.c_str(), contentLength + 3);
    LOG(INFO) << "EnableProfile: adding target port " << port;
    p3 = static_cast<int32_t>((length + 6) / 2);
    return header + hex.substr(6) + tail;
}

bool RadioSim::convertCardStatus(const SecCardStatus& status, sim::CardStatus& out) {
    const auto& base = status.base;
    const int numApps = base.num_applications;
    if (numApps < 0 || numApps > RIL_CARD_MAX_APPS ||
        base.gsm_umts_subscription_app_index >= numApps ||
        base.cdma_subscription_app_index >= numApps || base.ims_subscription_app_index >= numApps) {
        return false;
    }

    const auto logical = UiccSlots::get().logicalSlot(mSlot.socket());
    const bool mapped = logical.physicalSlot == status.physicalSlotId;
    std::string eid = toString(status.eid);
    if (eid.empty() && mapped) {
        eid = logical.eid;
    }

    out = {};
    out.cardState = base.card_state;
    out.universalPinState = static_cast<sim::PinState>(base.universal_pin_state);
    out.gsmUmtsSubscriptionAppIndex = base.gsm_umts_subscription_app_index;
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    out.cdmaSubscriptionAppIndex = base.cdma_subscription_app_index;
#pragma clang diagnostic pop
    out.imsSubscriptionAppIndex = base.ims_subscription_app_index;
    out.atr = toString(status.atr);
    out.iccid = toString(status.iccid);
    out.eid = eid;
    out.slotMap = {
            .physicalSlotId = HybridSlots::get().toFramework(status.physicalSlotId),
            .portId = mapped ? logical.port : 0,
    };
    for (int i = 0; i < numApps; i++) {
        const auto& app = base.applications[i];
        out.applications.push_back({
                .appType = app.app_type,
                .appState = app.app_state,
                .persoSubstate = static_cast<sim::PersoSubstate>(app.perso_substate),
                .aidPtr = toString(app.aid_ptr),
                .appLabelPtr = toString(app.app_label_ptr),
                .pin1Replaced = app.pin1_replaced != 0,
                .pin1 = static_cast<sim::PinState>(app.pin1),
                .pin2 = static_cast<sim::PinState>(app.pin2),
        });
    }
    return true;
}

sim::IccIoResult RadioSim::convertIccIoResult(const RIL_SIM_IO_Response* result) {
    if (result == nullptr) {
        return {};
    }
    return {
            .sw1 = result->sw1,
            .sw2 = result->sw2,
            .simResponse = toString(result->simResponse),
    };
}

// libsec-ril only reports enablement changes on One UI 6.1+, so track them here.
void RadioSim::queryUiccApplicationsEnabled() {
    // Runs on libsec-ril's indication thread, which must not send requests.
    RadioSlot::VendorRil::get().post([this] {
        mSlot.request(SEC_REQUEST_GET_UICC_APPLICATIONS_ENABLEMENT,
                      [this](auto e, auto data, auto length) {
                          const auto enabled = responseInt(data, length);
                          if (e == RIL_E_SUCCESS && enabled.has_value()) {
                              updateUiccApplicationsEnabled(*enabled != 0);
                          }
                      });
    });
}

void RadioSim::updateUiccApplicationsEnabled(bool enabled) {
    {
        std::lock_guard lock(mUiccMutex);
        if (mUiccApplicationsEnabled == enabled) {
            return;
        }
        mUiccApplicationsEnabled = enabled;
    }
    if (const auto indication = indicate()) {
        indication->uiccApplicationsEnablementChanged(kUnsolicited, enabled);
    }
}

bool RadioSim::onUnsolicited(int id, const void* data, size_t length, RadioIndicationType type) {
    const auto indication = indicate();
    if (indication == nullptr) {
        return false;
    }
    switch (id) {
        case RIL_UNSOL_RESPONSE_SIM_STATUS_CHANGED: {
            const bool sent = indication->simStatusChanged(type).isOk();
            queryUiccApplicationsEnabled();
            return sent;
        }
        case RIL_UNSOL_SIM_REFRESH:
            if (const auto* refresh = responseAs<RIL_SimRefreshResponse_v7>(data, length)) {
                return indication
                        ->simRefresh(type,
                                     {
                                             .type = refresh->result,
                                             .efId = refresh->ef_id,
                                             .aid = toString(refresh->aid),
                                     })
                        .isOk();
            }
            return false;
        case RIL_UNSOL_STK_SESSION_END:
            return indication->stkSessionEnd(type).isOk();
        case RIL_UNSOL_STK_PROACTIVE_COMMAND:
            return indication->stkProactiveCommand(type, toString(static_cast<const char*>(data)))
                    .isOk();
        case RIL_UNSOL_STK_EVENT_NOTIFY:
            return indication->stkEventNotify(type, toString(static_cast<const char*>(data)))
                    .isOk();
        case RIL_UNSOL_UICC_SUBSCRIPTION_STATUS_CHANGED:
            if (const auto activate = responseInt(data, length)) {
                return indication->subscriptionStatusChanged(type, *activate != 0).isOk();
            }
            return false;
        case RIL_UNSOL_CARRIER_INFO_IMSI_ENCRYPTION:
            return indication->carrierInfoForImsiEncryption(type).isOk();
        case SEC_UNSOL_UICC_APPLICATIONS_ENABLEMENT_CHANGED:
            if (const auto enabled = responseInt(data, length)) {
                updateUiccApplicationsEnabled(*enabled != 0);
            }
            return false;
        case SEC_UNSOL_SIM_PHONEBOOK_CHANGED:
            return indication->simPhonebookChanged(type).isOk();
        case SEC_UNSOL_SIM_PHONEBOOK_RECORDS_RECEIVED: {
            if (data == nullptr || length < sizeof(SecPhonebookRecordsHeader)) {
                return false;
            }
            const auto* header = static_cast<const SecPhonebookRecordsHeader*>(data);
            const size_t maxCount =
                    (length - sizeof(SecPhonebookRecordsHeader)) / sizeof(SecPhonebookRecordInfo);
            if (header->count < 0 || static_cast<size_t>(header->count) > maxCount) {
                return false;
            }
            const auto* rawRecords = reinterpret_cast<const SecPhonebookRecordInfo*>(
                    static_cast<const uint8_t*>(data) + sizeof(SecPhonebookRecordsHeader));
            std::vector<sim::PhonebookRecordInfo> records;
            records.reserve(header->count);
            for (int i = 0; i < header->count; i++) {
                const auto& src = rawRecords[i];
                sim::PhonebookRecordInfo dst = {
                        .recordId = static_cast<int32_t>(src.recordId),
                        .name = toString(src.name),
                        .number = toString(src.number),
                };
                const int emailCount =
                        std::clamp(src.emailCount, 0, static_cast<int>(kSecMaxPhonebookEmails));
                for (int j = 0; j < emailCount; j++) {
                    dst.emails.push_back(toString(src.emails[j]));
                }
                const int anrCount =
                        std::clamp(src.additionalNumberCount, 0,
                                   static_cast<int>(kSecMaxPhonebookAdditionalNumbers));
                for (int j = 0; j < anrCount; j++) {
                    dst.additionalNumbers.push_back(toString(src.additionalNumbers[j]));
                }
                records.push_back(std::move(dst));
            }
            return indication
                    ->simPhonebookRecordsReceived(
                            type, static_cast<sim::PbReceivedStatus>(header->status), records)
                    .isOk();
        }
        default:
            LOG(DEBUG) << "Unhandled unsolicited " << id << " (" << length << " bytes)";
    }
    return false;
}

}  // namespace aidl::android::hardware::radio::samsung
