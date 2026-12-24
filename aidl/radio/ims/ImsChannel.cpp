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

uint8_t featureMask(int32_t capabilities) {
    uint8_t mask = 0;
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_VOICE) {
        mask |= 0x01;
    }
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_SMS) {
        mask |= 0x02;
    }
    if (capabilities & ims::ImsRegistration::IMS_RCS_CAPABILITIES) {
        mask |= 0x04;
    }
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_VIDEO) {
        mask |= 0x08;
    }
    return mask;
}

uint8_t featureTag(int32_t capabilities) {
    uint8_t tag = 0;
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_VOICE) {
        tag |= 0x04 | 0x10;
    }
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_SMS) {
        tag |= 0x02;
    }
    if (capabilities & ims::ImsRegistration::IMS_MMTEL_CAPABILITY_VIDEO) {
        tag |= 0x08 | 0x10;
    }
    return tag;
}

ims::ImsDeregistrationReason deregistrationReason(uint8_t raw) {
    switch (raw) {
        case 5:
            return ims::ImsDeregistrationReason::REASON_ALLOWED_NETWORK_TYPES_CHANGED;
        case 12:
        case 13:
            return ims::ImsDeregistrationReason::REASON_SIM_REFRESH;
        default:
            return ims::ImsDeregistrationReason::REASON_SIM_REMOVED;
    }
}

}  // namespace

ImsChannel::Callback::Callback(ImsChannel& owner) : mOwner(owner) {}

::ndk::ScopedAStatus ImsChannel::Callback::receive(const std::vector<uint8_t>& data) {
    mOwner.onReceive(data);
    return ::ndk::ScopedAStatus::ok();
}

ImsChannel::ImsChannel(RIL_SOCKET_ID socket, Callbacks callbacks)
    : mServiceName(std::string(ISehRadioChannel::descriptor) +
                   (socket == RIL_SOCKET_1 ? "/imsd" : "/imsd2")),
      mCallbacks(std::move(callbacks)),
      mCallback(::ndk::SharedRefBase::make<Callback>(*this)) {}

bool ImsChannel::connect() {
    return getChannel() != nullptr;
}

void ImsChannel::onReceive(const std::vector<uint8_t>& data) {
    if (data.size() < kSecIpcIilHeaderSize || data[4] != kSecIpcMainIil) {
        return;
    }
    switch (data[5]) {
        case kSecIpcSubIilDeregistration:
            if (data.size() >= kSecIpcIilDeregistrationSize) {
                sendGeneralResponse(data, kSecIpcGenErrNone);
                LOG(INFO) << "IMS deregistration requested by vendor RIL, reason=" << int(data[7]);
                if (mCallbacks.onDeregister) {
                    mCallbacks.onDeregister(deregistrationReason(data[7]));
                }
            }
            break;
        case kSecIpcSubIilChangePreferredNetworkType:
            sendGeneralResponse(data, kSecIpcGenErrNone);
            if (mCallbacks.onChangePreferredNetworkType) {
                mCallbacks.onChangePreferredNetworkType();
            }
            break;
        case kSecIpcSubIilSsacInfo:
            if (data.size() >= kSecIpcIilHeaderSize + 6 && mCallbacks.onSsacInfo) {
                const uint8_t voiceFactor = data[7];
                const uint16_t voiceTimeSec =
                        static_cast<uint16_t>(data[8] | (static_cast<uint16_t>(data[9]) << 8));
                const uint8_t videoFactor = data[10];
                const uint16_t videoTimeSec =
                        static_cast<uint16_t>(data[11] | (static_cast<uint16_t>(data[12]) << 8));
                mCallbacks.onSsacInfo(voiceFactor, voiceTimeSec, videoFactor, videoTimeSec);
            }
            break;
        case kSecIpcSubIilPreference:
            if (data[6] == kSecIpcTypeGet && mCallbacks.onGetPreference) {
                mCallbacks.onGetPreference();
            }
            break;
        default:
            break;
    }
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

    {
        std::lock_guard lock(mMutex);
        mChannel = channel;
        mLoggedUnavailable = false;
    }
    LOG(INFO) << "Connected to " << mServiceName;
    if (mCallbacks.onConnected) {
        mCallbacks.onConnected();
    }
    return channel;
}

bool ImsChannel::sendFrame(uint8_t mainCmd, uint8_t subCmd, uint8_t cmdType,
                           const std::vector<uint8_t>& body, uint8_t aSeq) {
    auto channel = getChannel();
    if (channel == nullptr) {
        return false;
    }

    uint8_t mSeq = 0;
    {
        std::lock_guard lock(mMutex);
        mSeq = mNextSeq++;
    }

    const size_t totalLen = kSecIpcIilHeaderSize + body.size();
    std::vector<uint8_t> frame;
    frame.reserve(totalLen);
    frame.push_back(static_cast<uint8_t>(totalLen & 0xff));
    frame.push_back(static_cast<uint8_t>((totalLen >> 8) & 0xff));
    frame.push_back(mSeq);
    frame.push_back(aSeq);
    frame.push_back(mainCmd);
    frame.push_back(subCmd);
    frame.push_back(cmdType);
    frame.insert(frame.end(), body.begin(), body.end());

    const auto status = channel->send(frame);
    if (!status.isOk()) {
        LOG(ERROR) << mServiceName << ": send failed: " << status.getDescription();
        std::lock_guard lock(mMutex);
        if (mChannel == channel) {
            mChannel.reset();
        }
        return false;
    }
    return true;
}

bool ImsChannel::sendGeneralResponse(const std::vector<uint8_t>& request, uint16_t errorCode) {
    if (request.size() < kSecIpcIilHeaderSize) {
        return false;
    }
    const std::vector<uint8_t> body = {
            request[4],
            request[5],
            request[6],
            static_cast<uint8_t>(errorCode & 0xff),
            static_cast<uint8_t>((errorCode >> 8) & 0xff),
    };
    return sendFrame(kSecIpcMainGen, kSecIpcSubGenPhoneRes, kSecIpcTypeResp, body, request[2]);
}

bool ImsChannel::sendRegistration(const ims::ImsRegistration& registration) {
    std::vector<uint8_t> body(kSecIpcIilRegistrationSize - kSecIpcIilHeaderSize, 0);
    const bool registered = registration.regState == ims::ImsRegistrationState::REGISTERED;
    const bool isIwlan = registration.accessNetworkType == AccessNetwork::IWLAN;

    body[0] = registered ? kSecIilRegStatusRegistered : kSecIilRegStatusNotRegistered;
    body[1] = registered ? featureMask(registration.capabilities) : 0;
    body[2] = isIwlan ? 1 : 0;
    body[3] = registered ? featureTag(registration.capabilities) : 0;
    body[4] = 0;  // ecmp
    body[5] = isIwlan ? 1 : 0;
    body[267] = wireRat(registration.accessNetworkType);

    return sendFrame(kSecIpcMainIil, kSecIpcSubIilRegistration, kSecIpcTypeNoti, body);
}

bool ImsChannel::sendPreference(const std::vector<uint8_t>& body, bool isResponse) {
    return sendFrame(kSecIpcMainIil, kSecIpcSubIilPreference,
                     isResponse ? kSecIpcTypeResp : kSecIpcTypeNoti, body);
}

bool ImsChannel::sendChangePreferredNetworkTypeDone() {
    return sendFrame(kSecIpcMainIil, kSecIpcSubIilChangePreferredNetworkType, kSecIpcTypeNoti);
}

}  // namespace aidl::android::hardware::radio::samsung
