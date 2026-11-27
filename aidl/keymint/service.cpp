/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "android.hardware.security.keymint-service.samsung"

#include <dlfcn.h>

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <keymasterV4_1/Keymaster4.h>

#include "km_compat.h"

using ::android::sp;
using ::android::hardware::keymaster::V4_0::IKeymasterDevice;
using ::android::hardware::keymaster::V4_1::support::Keymaster4;
using V4_0_SecurityLevel = ::android::hardware::keymaster::V4_0::SecurityLevel;

namespace {

// Installed by the device (PRODUCT_PACKAGES), not linked, see createKeymasterDevice().
constexpr char kKeymasterLibrary[] = "libskeymaster4device.so";

// skeymaster::CreateSKeymasterDevice(android::hardware::keymaster::V4_0::SecurityLevel)
constexpr char kCreateDeviceSymbol[] =
        "_ZN10skeymaster22CreateSKeymasterDeviceEN7android8hardware9keymaster4V4_013SecurityLevelE";

using CreateDeviceFn = IKeymasterDevice* (*)(V4_0_SecurityLevel);

sp<IKeymasterDevice> createKeymasterDevice() {
    // The Keymaster blob is built against the stock BoringSSL (libcryptx) and has to keep
    // binding to it, while the KeyMint code here uses the platform libcrypto. Loading it with
    // dlopen() makes the linker resolve its symbols in its own dependency tree first, where
    // libcryptx comes before libcrypto, instead of in the executable's.
    void* handle = dlopen(kKeymasterLibrary, RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) {
        LOG(ERROR) << "Failed to load " << kKeymasterLibrary << ": " << dlerror();
        return nullptr;
    }

    auto createDevice = reinterpret_cast<CreateDeviceFn>(dlsym(handle, kCreateDeviceSymbol));
    if (createDevice == nullptr) {
        LOG(ERROR) << "Failed to find CreateSKeymasterDevice: " << dlerror();
        return nullptr;
    }

    // Blocks until the Keymaster TA is reachable.
    return createDevice(V4_0_SecurityLevel::TRUSTED_ENVIRONMENT);
}

void addService(const ndk::SpAIBinder& binder, const char* descriptor) {
    const std::string instance = std::string(descriptor) + "/default";
    auto status = AServiceManager_addService(binder.get(), instance.c_str());
    CHECK_EQ(status, STATUS_OK) << "Failed to register " << instance;
}

}  // namespace

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);

    auto keymasterDevice = createKeymasterDevice();
    CHECK(keymasterDevice) << "Failed to create the Keymaster device";

    sp<Keymaster> keymaster = new Keymaster4(keymasterDevice, "default");

    auto keyMint = ndk::SharedRefBase::make<KeyMintDevice>(
            keymaster, KeyMintSecurityLevel::TRUSTED_ENVIRONMENT);
    addService(keyMint->asBinder(), IKeyMintDevice::descriptor);

    auto secureClock = ndk::SharedRefBase::make<SecureClock>(keymaster);
    addService(secureClock->asBinder(), ISecureClock::descriptor);

    auto sharedSecret = ndk::SharedRefBase::make<SharedSecret>(keymaster);
    addService(sharedSecret->asBinder(), ISharedSecret::descriptor);

    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
