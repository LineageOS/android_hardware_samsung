/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/gnss/BnAGnssRil.h>
#include <log/log.h>
#include <mutex>
#include "GnssBackend.h"
#include "GnssProtocol.h"

namespace aidl::android::hardware::gnss {

/*
 * gpsd only downloads its predicted orbit (SGEE) data while it knows a data
 * network is up, so pass on the network state like the stock HAL did.
 */
struct AGnssRil : public BnAGnssRil {
    ndk::ScopedAStatus setCallback(const std::shared_ptr<IAGnssRilCallback>&) override {
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus setRefLocation(const AGnssRefLocation&) override {
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus setSetId(SetIdType, const std::string&) override {
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus updateNetworkState(const NetworkAttributes& attributes) override {
        ALOGD("updateNetworkState. connected:%d, capabilities:%d", attributes.isConnected,
              attributes.capabilities);
        std::lock_guard lock(mMutex);
        mConnected = attributes.isConnected;
        mRoaming = !(attributes.capabilities & NETWORK_CAPABILITY_NOT_ROAMING);
        mStateSet = true;
        sendNetworkState();
        return ndk::ScopedAStatus::ok();
    }

    ndk::ScopedAStatus injectNiSuplMessageData(const std::vector<uint8_t>&, int) override {
        return ndk::ScopedAStatus::ok();
    }

    // gpsd forgets the network state when it restarts
    void resend() {
        std::lock_guard lock(mMutex);
        if (mStateSet) sendNetworkState();
    }

  private:
    void sendNetworkState() {
        // Strings go on the wire NUL terminated, these are empty like in the stock HAL

        // Network state: connected, type, roaming, reserved, string
        protocol::Writer state;
        state.u16(mConnected).u16(0).u16(mRoaming).u32(0).u8(0);
        GnssBackend::get().send(0x6803, state.data());

        // Network availability: available, APN
        protocol::Writer availability;
        availability.u16(mConnected).u8(0);
        GnssBackend::get().send(0x6903, availability.data());
    }

    std::mutex mMutex;
    bool mConnected = false;
    bool mRoaming = false;
    bool mStateSet = false;
};

}  // namespace aidl::android::hardware::gnss
