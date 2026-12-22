/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungImsChannel"

#include "ims/ImsChannel.h"

#include <android-base/logging.h>
#include <android/binder_ibinder.h>
#include <android/binder_manager.h>
#include <samsung_ril/ims.h>

#include <vector>

namespace aidl::android::hardware::radio::samsung {

namespace {

uint8_t wireRat(AccessNetwork network) {
    switch (network) {
        case AccessNetwork::GERAN:
            return kSecIilWireRatGsm;
        case AccessNetwork::UTRAN:
            return kSecIilWireRatUmts;
        case AccessNetwork::EUTRAN:
            return kSecIilWireRatLte;
        case AccessNetwork::IWLAN:
            return kSecIilWireRatIwlan;
        case AccessNetwork::NGRAN:
            return kSecIilWireRatNr;
        default:
            return kSecIilWireRatUnknown;
    }
}

ims::ImsDeregistrationReason deregistrationReason(uint8_t raw) {
    switch (raw) {
        case 1:
            return ims::ImsDeregistrationReason::REASON_SIM_REMOVED;
        case 2:
            return ims::ImsDeregistrationReason::REASON_SIM_REFRESH;
        default:
            return ims::ImsDeregistrationReason::REASON_ALLOWED_NETWORK_TYPES_CHANGED;
    }
}

}  // namespace

ImsChannel::Callback::Callback(DeregisterCallback onDeregister)
    : mOnDeregister(std::move(onDeregister)) {}

::ndk::ScopedAStatus ImsChannel::Callback::receive(const std::vector<uint8_t>& data) {
    if (data.size() >= kSecIpcIilDeregistrationSize && data[4] == kSecIpcMainIil &&
        data[5] == kSecIpcSubIilDeregistration) {
        LOG(INFO) << "IMS deregistration requested by vendor RIL, reason=" << int(data[7]);
        if (mOnDeregister) {
            mOnDeregister(deregistrationReason(data[7]));
        }
    }
    return ::ndk::ScopedAStatus::ok();
}

ImsChannel::ImsChannel(RIL_SOCKET_ID socket, DeregisterCallback onDeregister)
    : mServiceName(std::string(ISehRadioChannel::descriptor) +
                   (socket == RIL_SOCKET_1 ? "/imsd" : "/imsd2")),
      mCallback(::ndk::SharedRefBase::make<Callback>(std::move(onDeregister))) {}

bool ImsChannel::connect() {
    return getChannel() != nullptr;
}

std::shared_ptr<ImsChannel::ISehRadioChannel> ImsChannel::getChannel() {
    {
        std::lock_guard lock(mMutex);
        if (mChannel != nullptr && AIBinder_isAlive(mChannel->asBinder().get())) {
            return mChannel;
        }
        mChannel.reset();
    }

    ::ndk::SpAIBinder binder(AServiceManager_checkService(mServiceName.c_str()));
    if (binder.get() == nullptr) {
        std::lock_guard lock(mMutex);
        if (!mLoggedUnavailable) {
            LOG(INFO) << mServiceName << " is not available yet";
            mLoggedUnavailable = true;
        }
        return nullptr;
    }

    auto channel = ISehRadioChannel::fromBinder(binder);
    if (channel == nullptr) {
        return nullptr;
    }

    const auto cbStatus = channel->setCallback(mCallback);
    if (!cbStatus.isOk()) {
        LOG(ERROR) << mServiceName << ": setCallback failed: " << cbStatus.getDescription();
        return nullptr;
    }

    const std::vector<uint8_t> connected = {
            static_cast<uint8_t>(kSecIpcIilHeaderSize),
            0x00,
            0x00,
            0x00,
            kSecIpcMainIil,
            kSecIpcSubIilConnected,
            kSecIpcTypeNoti,
    };
    const auto sendStatus = channel->send(connected);
    if (!sendStatus.isOk()) {
        LOG(ERROR) << mServiceName << ": connect handshake failed: " << sendStatus.getDescription();
        return nullptr;
    }

    std::lock_guard lock(mMutex);
    mChannel = channel;
    mLoggedUnavailable = false;
    LOG(INFO) << "Connected to " << mServiceName;
    return channel;
}

bool ImsChannel::sendRegistration(const ims::ImsRegistration& registration) {
    auto channel = getChannel();
    if (channel == nullptr) {
        return false;
    }

    std::vector<uint8_t> packet(kSecIpcIilRegistrationSize, 0);
    packet[0] = static_cast<uint8_t>(kSecIpcIilRegistrationSize & 0xff);
    packet[1] = static_cast<uint8_t>((kSecIpcIilRegistrationSize >> 8) & 0xff);
    packet[4] = kSecIpcMainIil;
    packet[5] = kSecIpcSubIilRegistration;
    packet[6] = kSecIpcTypeNoti;

    const bool registered = registration.regState == ims::ImsRegistrationState::REGISTERED;
    packet[7] = registered ? kSecIilRegStatusRegistered : kSecIilRegStatusNotRegistered;
    packet[8] = registered ? static_cast<uint8_t>(registration.capabilities & 0x0f) : 0;
    packet[9] = 0;

    const bool isIwlan = registration.accessNetworkType == AccessNetwork::IWLAN;
    packet[0x0b] = isIwlan ? 1 : 0;
    packet[0x0c] = isIwlan ? 1 : 0;
    packet[0x112] = wireRat(registration.accessNetworkType);

    const auto status = channel->send(packet);
    if (!status.isOk()) {
        LOG(ERROR) << mServiceName << ": send registration failed: " << status.getDescription();
        std::lock_guard lock(mMutex);
        if (mChannel == channel) {
            mChannel.reset();
        }
        return false;
    }
    return true;
}

}  // namespace aidl::android::hardware::radio::samsung
