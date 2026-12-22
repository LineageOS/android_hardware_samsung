/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungModem"

#include "modem/RadioModem.h"

#include "RadioSlot.h"
#include "WakeLock.h"

namespace aidl::android::hardware::radio::samsung {

using ::ndk::ScopedAStatus;

namespace {

bool convertHardwareConfig(const void* data, size_t length,
                           std::vector<modem::HardwareConfig>& out) {
    if ((data == nullptr && length != 0) || length % sizeof(RIL_HardwareConfig) != 0) {
        return false;
    }
    const auto* configs = static_cast<const RIL_HardwareConfig*>(data);
    const size_t count = length / sizeof(RIL_HardwareConfig);
    out.reserve(count);
    for (size_t i = 0; i < count; i++) {
        const auto& hc = configs[i];
        modem::HardwareConfig entry = {
                .type = static_cast<int32_t>(hc.type),
                .uuid = std::string(hc.uuid, strnlen(hc.uuid, sizeof(hc.uuid))),
                .state = static_cast<int32_t>(hc.state),
        };
        if (hc.type == RIL_HARDWARE_CONFIG_MODEM) {
            entry.modem.push_back({
                    .rilModel = hc.cfg.modem.rilModel,
                    .rat = static_cast<RadioTechnology>(hc.cfg.modem.rat),
                    .maxVoiceCalls = hc.cfg.modem.maxVoice,
                    .maxDataCalls = hc.cfg.modem.maxData,
                    .maxStandby = hc.cfg.modem.maxStandby,
            });
        } else if (hc.type == RIL_HARDWARE_CONFIG_SIM) {
            entry.sim.push_back({
                    .modemUuid = std::string(
                            hc.cfg.sim.modemUuid,
                            strnlen(hc.cfg.sim.modemUuid, sizeof(hc.cfg.sim.modemUuid))),
            });
        }
        out.push_back(std::move(entry));
    }
    return true;
}

modem::RadioCapability convertRadioCapability(const RIL_RadioCapability& rc) {
    return {
            .session = rc.session,
            .phase = rc.phase,
            .raf = rc.rat,
            .logicalModemUuid = std::string(rc.logicalModemUuid,
                                            strnlen(rc.logicalModemUuid, sizeof(rc.logicalModemUuid))),
            .status = rc.status,
    };
}

}  // namespace

RadioModem::RadioModem(RadioSlot& slot) : mSlot(slot) {}

ScopedAStatus RadioModem::setResponseFunctions(
        const std::shared_ptr<modem::IRadioModemResponse>& response,
        const std::shared_ptr<modem::IRadioModemIndication>& indication) {
    setCallbacks(response, indication);
    mSlot.onClientRegistered(RadioSlot::ClientService::Modem,
                             response != nullptr || indication != nullptr);
    return ok();
}

void RadioModem::notifyConnected() {
    if (const auto indication = indicate()) {
        indication->rilConnected(kUnsolicited);
        indication->radioStateChanged(kUnsolicited, radioState());
    }
}

void RadioModem::onClientDied() {
    mSlot.onClientDied(RadioSlot::ClientService::Modem);
}

ScopedAStatus RadioModem::responseAcknowledgement() {
    WakeLock::get().release();
    return ok();
}

ScopedAStatus RadioModem::enableModem(int32_t serial, bool on) {
    LOG_CALL << ' ' << on;
    mSlot.requestInts(SEC_REQUEST_ENABLE_MODEM, {on},
                      statusResponse(serial, &modem::IRadioModemResponse::enableModemResponse));
    return ok();
}

ScopedAStatus RadioModem::getBasebandVersion(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_BASEBAND_VERSION, [this, serial](auto e, auto data, auto) {
        sendResponse(&modem::IRadioModemResponse::getBasebandVersionResponse,
                     responseInfo(serial, e), toString(static_cast<const char*>(data)));
    });
    return ok();
}

ScopedAStatus RadioModem::getDeviceIdentity(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_DEVICE_IDENTITY, [this, serial](auto e, auto data, auto length) {
        const auto* ids = static_cast<char* const*>(data);
        const bool valid = ids != nullptr && length == 4 * sizeof(char*);
        sendResponse(&modem::IRadioModemResponse::getDeviceIdentityResponse,
                     responseInfo(serial, e, valid), valid ? toString(ids[0]) : "",
                     valid ? toString(ids[1]) : "", valid ? toString(ids[2]) : "",
                     valid ? toString(ids[3]) : "");
    });
    return ok();
}

ScopedAStatus RadioModem::getHardwareConfig(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_GET_HARDWARE_CONFIG, [this, serial](auto e, auto data, auto length) {
        std::vector<modem::HardwareConfig> configs;
        const bool valid = convertHardwareConfig(data, length, configs);
        sendResponse(&modem::IRadioModemResponse::getHardwareConfigResponse,
                     responseInfo(serial, e, valid), configs);
    });
    return ok();
}

ScopedAStatus RadioModem::getModemActivityInfo(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_GET_ACTIVITY_INFO, [this, serial](auto e, auto data, auto length) {
        const auto* stats = responseAs<RIL_ActivityStatsInfo>(data, length);
        modem::ActivityStatsInfo info;
        if (stats != nullptr) {
            modem::ActivityStatsTechSpecificInfo tech = {
                    .rat = AccessNetwork::UNKNOWN,
                    .frequencyRange =
                            modem::ActivityStatsTechSpecificInfo::FREQUENCY_RANGE_UNKNOWN,
                    .txmModetimeMs = {stats->tx_mode_time_ms,
                                      stats->tx_mode_time_ms + RIL_NUM_TX_POWER_LEVELS},
                    .rxModeTimeMs = static_cast<int32_t>(stats->rx_mode_time_ms),
            };
            info = {
                    .sleepModeTimeMs = static_cast<int32_t>(stats->sleep_mode_time_ms),
                    .idleModeTimeMs = static_cast<int32_t>(stats->idle_mode_time_ms),
                    .techSpecificInfo = {std::move(tech)},
            };
        }
        sendResponse(&modem::IRadioModemResponse::getModemActivityInfoResponse,
                     responseInfo(serial, e, stats != nullptr), info);
    });
    return ok();
}

ScopedAStatus RadioModem::getModemStackStatus(int32_t serial) {
    LOG_CALL;
    mSlot.request(
            SEC_REQUEST_GET_MODEM_STATUS,
            intResponse<bool>(serial, &modem::IRadioModemResponse::getModemStackStatusResponse));
    return ok();
}

ScopedAStatus RadioModem::getRadioCapability(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_GET_RADIO_CAPABILITY, [this, serial](auto e, auto data, auto length) {
        const auto* rc = responseAs<RIL_RadioCapability>(data, length);
        modem::RadioCapability capability;
        if (rc != nullptr) {
            capability = convertRadioCapability(*rc);
        }
        sendResponse(&modem::IRadioModemResponse::getRadioCapabilityResponse,
                     responseInfo(serial, e, rc != nullptr), capability);
    });
    return ok();
}

ScopedAStatus RadioModem::nvReadItem(int32_t serial, modem::NvItem itemId) {
    LOG_NOT_SUPPORTED;
    sendResponse(&modem::IRadioModemResponse::nvReadItemResponse, notSupported(serial), {});
    return ok();
}

ScopedAStatus RadioModem::nvResetConfig(int32_t serial, modem::ResetNvType resetType) {
    LOG_NOT_SUPPORTED;
    sendResponse(&modem::IRadioModemResponse::nvResetConfigResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioModem::nvWriteCdmaPrl(int32_t serial, const std::vector<uint8_t>& prl) {
    LOG_NOT_SUPPORTED;
    sendResponse(&modem::IRadioModemResponse::nvWriteCdmaPrlResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioModem::nvWriteItem(int32_t serial, const modem::NvWriteItem& item) {
    LOG_NOT_SUPPORTED;
    sendResponse(&modem::IRadioModemResponse::nvWriteItemResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioModem::requestShutdown(int32_t serial) {
    LOG_CALL;
    mSlot.request(RIL_REQUEST_SHUTDOWN,
                  statusResponse(serial, &modem::IRadioModemResponse::requestShutdownResponse));
    return ok();
}

ScopedAStatus RadioModem::sendDeviceState(int32_t serial, modem::DeviceStateType deviceStateType,
                                          bool state) {
    LOG_CALL << ' ' << toString(deviceStateType) << ' ' << state;
    mSlot.requestInts(RIL_REQUEST_SEND_DEVICE_STATE, {static_cast<int>(deviceStateType), state},
                      statusResponse(serial, &modem::IRadioModemResponse::sendDeviceStateResponse));
    return ok();
}

ScopedAStatus RadioModem::setRadioCapability(int32_t serial, const modem::RadioCapability& rc) {
    LOG_NOT_SUPPORTED;
    sendResponse(&modem::IRadioModemResponse::setRadioCapabilityResponse, notSupported(serial), {});
    return ok();
}

ScopedAStatus RadioModem::setRadioPower(int32_t serial, bool powerOn, bool forEmergencyCall,
                                        bool preferredForEmergencyCall) {
    LOG_CALL << ' ' << powerOn << ' ' << forEmergencyCall << ' ' << preferredForEmergencyCall;
    mSlot.requestInts(RIL_REQUEST_RADIO_POWER,
                      {powerOn, forEmergencyCall, preferredForEmergencyCall},
                      statusResponse(serial, &modem::IRadioModemResponse::setRadioPowerResponse));
    return ok();
}

ScopedAStatus RadioModem::getImei(int32_t serial) {
    LOG_CALL;
    mSlot.request(SEC_REQUEST_DEVICE_IMEI, [this, serial](auto e, auto data, auto length) {
        if (e == RIL_E_REQUEST_NOT_SUPPORTED) {
            // Re-dispatch off libsec-ril's response thread.
            RadioSlot::VendorRil::get().post([this, serial] {
                mSlot.request(RIL_REQUEST_DEVICE_IDENTITY, [this, serial](auto idErr, auto idData,
                                                                          auto idLen) {
                    const auto* ids = static_cast<char* const*>(idData);
                    const bool valid = ids != nullptr && idLen == 4 * sizeof(char*);
                    modem::ImeiInfo info;
                    if (valid) {
                        info = {
                                .type = mSlot.socket() == RIL_SOCKET_1
                                                ? modem::ImeiInfo::ImeiType::PRIMARY
                                                : modem::ImeiInfo::ImeiType::SECONDARY,
                                .imei = toString(ids[0]),
                                .svn = toString(ids[1]),
                        };
                    }
                    sendResponse(&modem::IRadioModemResponse::getImeiResponse,
                                 responseInfo(serial, idErr, valid), info);
                });
            });
            return;
        }
        const auto* imei = responseAs<SecImei>(data, length);
        modem::ImeiInfo info;
        if (imei != nullptr) {
            info = {
                    .type = static_cast<modem::ImeiInfo::ImeiType>(imei->type),
                    .imei = std::string(imei->imei, strnlen(imei->imei, sizeof(imei->imei))),
                    .svn = std::string(imei->svn, strnlen(imei->svn, sizeof(imei->svn))),
            };
        }
        sendResponse(&modem::IRadioModemResponse::getImeiResponse,
                     responseInfo(serial, e, imei != nullptr), info);
    });
    return ok();
}

modem::RadioState RadioModem::radioState() {
    return static_cast<modem::RadioState>(RadioSlot::VendorRil::get().radioState(mSlot.socket()));
}

bool RadioModem::onUnsolicited(int id, const void* data, size_t length, RadioIndicationType type) {
    const auto indication = indicate();
    if (indication == nullptr) {
        return false;
    }
    switch (id) {
        case RIL_UNSOL_RESPONSE_RADIO_STATE_CHANGED:
            return indication->radioStateChanged(type, radioState()).isOk();
        case RIL_UNSOL_RIL_CONNECTED:
            return indication->rilConnected(type).isOk();
        case RIL_UNSOL_MODEM_RESTART:
            return indication->modemReset(type, toString(static_cast<const char*>(data))).isOk();
        case RIL_UNSOL_HARDWARE_CONFIG_CHANGED: {
            std::vector<modem::HardwareConfig> configs;
            if (convertHardwareConfig(data, length, configs)) {
                return indication->hardwareConfigChanged(type, configs).isOk();
            }
            return false;
        }
        case RIL_UNSOL_RADIO_CAPABILITY:
            if (const auto* rc = responseAs<RIL_RadioCapability>(data, length)) {
                return indication->radioCapabilityIndication(type, convertRadioCapability(*rc))
                        .isOk();
            }
            return false;
        default:
            LOG(DEBUG) << "Unhandled unsolicited " << id << " (" << length << " bytes)";
    }
    return false;
}

}  // namespace aidl::android::hardware::radio::samsung
