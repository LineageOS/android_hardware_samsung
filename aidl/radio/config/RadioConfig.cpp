/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungConfig"

#include "config/RadioConfig.h"

#include "RadioSlot.h"
#include "config/HybridSlots.h"
#include "sim/UiccSlots.h"

#include <algorithm>
#include <array>
#include <memory>

namespace aidl::android::hardware::radio::samsung {

using ::ndk::ScopedAStatus;

namespace {

// libsec-ril's answer when the modem never reports slot status, unlike a radio still starting.
bool slotStatusUnsupported(RIL_Errno e) {
    return e == RIL_E_INTERNAL_ERR || e == RIL_E_REQUEST_NOT_SUPPORTED;
}

}  // namespace

RadioConfig::RadioConfig() {
    HybridSlots::get().setCallbacks([this](const auto& slots) { indicateSlotStatus(slots); },
                                    [this] { probeSlotStatus(); });
}

void RadioConfig::indicateSlotStatus(const std::vector<config::SimSlotStatus>& slots) {
    if (const auto indication = indicate()) {
        indication->simSlotsStatusChanged(kUnsolicited, slots);
    }
}

void RadioConfig::probeSlotStatus() {
    // Card status arrives on libsec-ril's response thread, which must not send requests.
    RadioSlot::VendorRil::get().post([this] {
        request(SEC_REQUEST_GET_SLOT_STATUS, nullptr, 0, [this](auto e, auto data, auto length) {
            std::optional<std::vector<config::SimSlotStatus>> slots;
            if (const auto* list = e == RIL_E_SUCCESS ? slotStatusList(data, length) : nullptr) {
                UiccSlots::get().update(*list);
                slots = HybridSlots::get().present(convertSlotStatus(list));
            } else if (slotStatusUnsupported(e)) {
                slots = HybridSlots::get().slotStatusUnsupported();
            } else {
                HybridSlots::get().slotStatusProbeInconclusive();
            }
            if (slots) {
                indicateSlotStatus(*slots);
            }
        });
    });
}

ScopedAStatus RadioConfig::setResponseFunctions(
        const std::shared_ptr<config::IRadioConfigResponse>& response,
        const std::shared_ptr<config::IRadioConfigIndication>& indication) {
    setCallbacks(response, indication);
    return ok();
}

ScopedAStatus RadioConfig::getHalDeviceCapabilities(int32_t serial) {
    LOG_CALL;
    request(SEC_REQUEST_GET_HAL_DEVICE_CAPABILITIES, nullptr, 0,
            [this, serial](auto e, auto data, auto length) {
                const auto reduced = responseInt(data, length);
                sendResponse(&config::IRadioConfigResponse::getHalDeviceCapabilitiesResponse,
                             responseInfo(serial, e, reduced.has_value()),
                             reduced.value_or(0) == 1);
            });
    return ok();
}

ScopedAStatus RadioConfig::getNumOfLiveModems(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&config::IRadioConfigResponse::getNumOfLiveModemsResponse, notSupported(serial),
                 0);
    return ok();
}

ScopedAStatus RadioConfig::getPhoneCapability(int32_t serial) {
    LOG_CALL;
    request(SEC_REQUEST_GET_PHONE_CAPABILITY, nullptr, 0,
            [this, serial](auto e, auto data, auto length) {
                const auto* rilCapability = responseAs<SecPhoneCapability>(data, length);
                config::PhoneCapability capability;
                if (rilCapability != nullptr) {
                    capability.maxActiveData = static_cast<int8_t>(rilCapability->maxActiveData);
                    capability.maxActiveInternetData =
                            static_cast<int8_t>(rilCapability->maxActiveInternetData);
                    capability.isInternetLingeringSupported =
                            rilCapability->isInternetLingeringSupported != 0;
                    if (rilCapability->logicalModemIds != nullptr) {
                        capability.logicalModemIds.assign(
                                rilCapability->logicalModemIds,
                                rilCapability->logicalModemIds +
                                        std::max(rilCapability->numLogicalModems, 0));
                    }
                }
                sendResponse(&config::IRadioConfigResponse::getPhoneCapabilityResponse,
                             responseInfo(serial, e, rilCapability != nullptr), capability);
            });
    return ok();
}

ScopedAStatus RadioConfig::getSimSlotsStatus(int32_t serial) {
    LOG_CALL;
    request(SEC_REQUEST_GET_SLOT_STATUS, nullptr, 0,
            [this, serial](auto e, auto data, auto length) {
                const auto* list = e == RIL_E_SUCCESS ? slotStatusList(data, length) : nullptr;
                if (list != nullptr) {
                    UiccSlots::get().update(*list);
                } else if (slotStatusUnsupported(e)) {
                    if (const auto slots = HybridSlots::get().slotStatusUnsupported()) {
                        sendResponse(&config::IRadioConfigResponse::getSimSlotsStatusResponse,
                                     responseInfo(serial, RIL_E_SUCCESS), *slots);
                        return;
                    }
                }
                sendResponse(&config::IRadioConfigResponse::getSimSlotsStatusResponse,
                             responseInfo(serial, e, list != nullptr),
                             HybridSlots::get().present(convertSlotStatus(list)));
            });
    return ok();
}

ScopedAStatus RadioConfig::setNumOfLiveModems(int32_t serial, int8_t numOfLiveModems) {
    LOG_NOT_SUPPORTED;
    sendResponse(&config::IRadioConfigResponse::setNumOfLiveModemsResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioConfig::setPreferredDataModem(int32_t serial, int8_t modemId) {
    LOG_CALL << ' ' << static_cast<int>(modemId);
    if (modemId < 0 || modemId >= RIL_SOCKET_NUM) {
        sendResponse(&config::IRadioConfigResponse::setPreferredDataModemResponse,
                     responseInfo(serial, RadioError::INVALID_ARGUMENTS));
        return ok();
    }
    int id = modemId;
    request(SEC_REQUEST_SET_PREFERRED_DATA_MODEM, &id, sizeof(id),
            statusResponse(serial, &config::IRadioConfigResponse::setPreferredDataModemResponse));
    return ok();
}

ScopedAStatus RadioConfig::setSimSlotsMapping(int32_t serial,
                                              const std::vector<config::SlotPortMapping>& slotMap) {
    LOG_CALL;
    auto mappings = HybridSlots::get().toRil(slotMap);
    std::vector<SecSlotMapping*> pointers;
    for (auto& mapping : mappings) {
        LOG(INFO) << "Slot mapping: logical " << pointers.size() << " -> physical "
                  << mapping.physicalSlot << " port " << mapping.port;
        pointers.push_back(&mapping);
    }

    const RIL_SOCKET_ID socket = HybridSlots::get().slotMappingSocket(mappings);
    RadioSlot::VendorRil::get().request(
            socket, SEC_REQUEST_SET_LOGICAL_TO_PHYSICAL_SLOT_MAPPING, pointers.data(),
            pointers.size() * sizeof(SecSlotMapping*), [this, serial](auto e, auto, auto) {
                const auto respondWith = [this, serial](RIL_Errno error) {
                    sendResponse(&config::IRadioConfigResponse::setSimSlotsMappingResponse,
                                 responseInfo(serial, error));
                };
                auto actions = HybridSlots::get().switchActions();
                if (e == RIL_E_SUCCESS || actions.empty()) {
                    respondWith(e);
                    return;
                }
                LOG(INFO) << "Slot mapping failed (" << e << "), switching the hybrid slot";
                switchHybridSlot(std::move(actions), respondWith);
            });
    return ok();
}

void RadioConfig::switchHybridSlot(std::vector<uint8_t> actions,
                                   std::function<void(RIL_Errno)> done) {
    // Runs on libsec-ril's response thread, which must not send requests.
    RadioSlot::VendorRil::get().post([actions = std::move(actions), done = std::move(done)] {
        if (actions.empty()) {
            done(RIL_E_SUCCESS);
            return;
        }
        // OEM SIM low level control: main and sub command, total length, type, action.
        auto raw = std::make_shared<std::array<uint8_t, 6>>(
                std::array<uint8_t, 6>{0x15, 0x14, 0x00, 0x06, 0x01, actions.front()});
        RadioSlot::VendorRil::get().request(
                RIL_SOCKET_2, RIL_REQUEST_OEM_HOOK_RAW, raw->data(), raw->size(),
                [raw, actions, done](auto e, auto, auto) {
                    if (e != RIL_E_SUCCESS) {
                        LOG(ERROR) << "Hybrid slot action " << int(actions.front())
                                   << " failed: " << e;
                        done(e);
                        return;
                    }
                    switchHybridSlot({actions.begin() + 1, actions.end()}, done);
                });
    });
}

ScopedAStatus RadioConfig::getSimultaneousCallingSupport(int32_t serial) {
    LOG_CALL;
    // V3+ requires returning an empty list rather than REQUEST_NOT_SUPPORTED when DSDA is inactive.
    sendResponse(&config::IRadioConfigResponse::getSimultaneousCallingSupportResponse,
                 responseInfo(serial, RadioError::NONE), {});
    return ok();
}

ScopedAStatus RadioConfig::getSimTypeInfo(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&config::IRadioConfigResponse::getSimTypeInfoResponse, notSupported(serial), {});
    return ok();
}

ScopedAStatus RadioConfig::setSimType(int32_t serial,
                                      const std::vector<config::SimType>& simTypes) {
    LOG_NOT_SUPPORTED;
    sendResponse(&config::IRadioConfigResponse::setSimTypeResponse, notSupported(serial));
    return ok();
}

ScopedAStatus RadioConfig::rebootModem(int32_t serial) {
    LOG_NOT_SUPPORTED;
    sendResponse(&config::IRadioConfigResponse::rebootModemResponse, notSupported(serial));
    return ok();
}

void RadioConfig::request(int id, const void* data, size_t length,
                          RadioSlot::ResponseCallback callback) {
    RadioSlot::VendorRil::get().request(RIL_SOCKET_1, id, data, length, std::move(callback));
}

const SecSimSlotStatusList* RadioConfig::slotStatusList(const void* data, size_t length) {
    const auto* list = static_cast<const SecSimSlotStatusList*>(data);
    if (list == nullptr || length < offsetof(SecSimSlotStatusList, slots) || list->numSlots < 0 ||
        list->numSlots > kSecMaxSlots ||
        length <
                offsetof(SecSimSlotStatusList, slots) + list->numSlots * sizeof(SecSimSlotStatus)) {
        return nullptr;
    }
    return list;
}

std::vector<config::SimSlotStatus> RadioConfig::convertSlotStatus(
        const SecSimSlotStatusList* list) {
    std::vector<config::SimSlotStatus> slots;
    if (list == nullptr) {
        return slots;
    }
    for (int s = 0; s < list->numSlots; s++) {
        const auto& slot = list->slots[s];
        config::SimSlotStatus status = {
                .cardState = slot.cardState,
                .atr = toString(slot.atr),
                .eid = toString(slot.eid),
        };
        if (slot.mepMode >= static_cast<int>(config::MultipleEnabledProfilesMode::MEP_A1) &&
            slot.mepMode <= static_cast<int>(config::MultipleEnabledProfilesMode::MEP_B)) {
            status.supportedMepMode =
                    static_cast<config::MultipleEnabledProfilesMode>(slot.mepMode);
        }
        for (int p = 0; p < std::clamp(slot.numPorts, 0, kSecMaxPorts); p++) {
            const auto& port = slot.ports[p];
            status.portInfo.push_back({
                    .iccId = toString(port.iccid),
                    .logicalSlotId = port.logicalSlot,
                    .portActive = port.portState != 0,
            });
        }
        slots.push_back(std::move(status));
    }
    return slots;
}

bool RadioConfig::onUnsolicited(int id, const void* data, size_t length, RadioIndicationType type) {
    if (id != SEC_UNSOL_ICC_SLOT_STATUS) {
        LOG(DEBUG) << "Unhandled unsolicited " << id << " (" << length << " bytes)";
        return false;
    }
    const auto* list =
            length == sizeof(SecSimSlotStatusList) ? slotStatusList(data, length) : nullptr;
    if (list == nullptr) {
        LOG(ERROR) << "Invalid slot status (" << length << " bytes)";
        return false;
    }
    UiccSlots::get().update(*list);
    if (const auto indication = indicate()) {
        indication->simSlotsStatusChanged(type,
                                          HybridSlots::get().present(convertSlotStatus(list)));
    }
    return false;
}

}  // namespace aidl::android::hardware::radio::samsung
