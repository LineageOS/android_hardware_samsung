/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SamsungAccessories.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::lineage::accessories::SamsungAccessories;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    std::shared_ptr<SamsungAccessories> accessories =
            ndk::SharedRefBase::make<SamsungAccessories>();

    const std::string instance = std::string(SamsungAccessories::descriptor) + "/default";
    binder_status_t status =
            AServiceManager_addService(accessories->asBinder().get(), instance.c_str());
    CHECK_EQ(status, STATUS_OK);

    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
