/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/radio/RadioError.h>
#include <aidl/android/hardware/radio/RadioIndicationType.h>
#include <aidl/android/hardware/radio/RadioResponseInfo.h>
#include <android-base/logging.h>
#include <android/binder_auto_utils.h>
#include <android/binder_ibinder.h>
#include <samsung_ril/structs.h>

#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "WakeLock.h"

namespace aidl::android::hardware::radio::samsung {

class RadioSlot;

RadioResponseInfo responseInfo(int32_t serial, RadioError error);
RadioResponseInfo responseInfo(int32_t serial, RIL_Errno error, bool valid = true);
RadioResponseInfo notSupported(int32_t serial);

constexpr RadioIndicationType kUnsolicited = RadioIndicationType::UNSOLICITED;

std::string toString(const char* str);

template <size_t N>
std::string fixedString(const char (&str)[N]) {
    return std::string(str, strnlen(str, N));
}

inline char* cString(const std::string& str) {
    return str.empty() ? nullptr : const_cast<char*>(str.c_str());
}

template <typename T>
const T* responseAs(const void* data, size_t length) {
    if (data == nullptr) {
        return nullptr;
    }
    if (length != sizeof(T)) {
        LOG(ERROR) << "Payload is " << length << " bytes, expected " << sizeof(T);
        return nullptr;
    }
    return static_cast<const T*>(data);
}

std::optional<int32_t> responseInt(const void* data, size_t length);
std::vector<int32_t> responseInts(const void* data, size_t length);

inline ::ndk::ScopedAStatus ok() {
    return ::ndk::ScopedAStatus::ok();
}

using ResponseCallback = std::function<void(RIL_Errno error, const void* data, size_t length)>;

template <typename Response, typename Indication, bool kAckResponses = false>
class RadioService {
  public:
    virtual ~RadioService() {
        std::lock_guard lock(mMutex);
        unlinkDeathLocked();
        if (mDeathRecipient != nullptr) {
            AIBinder_DeathRecipient_delete(mDeathRecipient);
            mDeathRecipient = nullptr;
        }
    }

  protected:
    template <typename T>
    struct NonDeduced {
        using type = T;
    };

    template <typename First, typename... Rest>
    void sendResponse(::ndk::ScopedAStatus (Response::*method)(First, Rest...),
                      typename NonDeduced<First>::type first,
                      typename NonDeduced<Rest>::type... rest) {
        const auto response = respond();
        if (!response) {
            return;
        }
        if constexpr (kAckResponses && std::is_same_v<std::decay_t<First>, RadioResponseInfo>) {
            auto info = first;
            info.type = RadioResponseType::SOLICITED_ACK_EXP;
            WakeLock::get().acquire();
            const auto status = (response.get()->*method)(info, std::forward<Rest>(rest)...);
            if (!status.isOk()) {
                WakeLock::get().release();
                LOG(ERROR) << "Response callback failed: " << status.getDescription();
            }
            return;
        }
        const auto status =
                (response.get()->*method)(std::forward<First>(first), std::forward<Rest>(rest)...);
        if (!status.isOk()) {
            LOG(ERROR) << "Response callback failed: " << status.getDescription();
        }
    }

    template <typename Method>
    ResponseCallback statusResponse(int32_t serial, Method method) {
        return [this, serial, method](RIL_Errno error, const void*, size_t) {
            sendResponse(method, responseInfo(serial, error));
        };
    }

    template <typename Value, typename Method>
    ResponseCallback intResponse(int32_t serial, Method method) {
        return [this, serial, method](RIL_Errno error, const void* data, size_t length) {
            const auto value = responseInt(data, length);
            sendResponse(method, responseInfo(serial, error, value.has_value()),
                         static_cast<Value>(value.value_or(0)));
        };
    }

    std::shared_ptr<Response> respond() {
        std::lock_guard lock(mMutex);
        return mResponse;
    }

    std::shared_ptr<Indication> indicate() {
        std::lock_guard lock(mMutex);
        return mIndication;
    }

    virtual void onClientDied() {}

    void setCallbacks(const std::shared_ptr<Response>& response,
                      const std::shared_ptr<Indication>& indication) {
        std::lock_guard lock(mMutex);
        unlinkDeathLocked();
        mResponse = response;
        mIndication = indication;
        if (auto* binder = clientBinderLocked()) {
            if (mDeathRecipient == nullptr) {
                mDeathRecipient = AIBinder_DeathRecipient_new(&onBinderDied);
            }
            if (mDeathRecipient != nullptr) {
                AIBinder_linkToDeath(binder, mDeathRecipient, this);
            }
        }
    }

  private:
    static void onBinderDied(void* cookie) {
        auto* self = static_cast<RadioService*>(cookie);
        bool cleared = false;
        {
            std::lock_guard lock(self->mMutex);
            auto* binder = self->clientBinderLocked();
            if (binder != nullptr && !AIBinder_isAlive(binder)) {
                self->mResponse.reset();
                self->mIndication.reset();
                cleared = true;
            }
        }
        if (cleared) {
            self->onClientDied();
        }
    }

    AIBinder* clientBinderLocked() const {
        if (mResponse != nullptr) {
            return mResponse->asBinder().get();
        }
        if (mIndication != nullptr) {
            return mIndication->asBinder().get();
        }
        return nullptr;
    }

    void unlinkDeathLocked() {
        if (mDeathRecipient == nullptr) {
            return;
        }
        if (auto* binder = clientBinderLocked()) {
            AIBinder_unlinkToDeath(binder, mDeathRecipient, this);
        }
    }

    std::mutex mMutex;
    std::shared_ptr<Response> mResponse;
    std::shared_ptr<Indication> mIndication;
    AIBinder_DeathRecipient* mDeathRecipient = nullptr;
};

}  // namespace aidl::android::hardware::radio::samsung

#define LOG_CALL LOG(VERBOSE) << '[' << serial << "] " << __func__
#define LOG_NOT_SUPPORTED LOG(DEBUG) << '[' << serial << "] " << __func__ << " (not supported)"
