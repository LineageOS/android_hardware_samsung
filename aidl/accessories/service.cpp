/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SPen.h"
#include "SamsungAccessories.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::lineage::accessories::SamsungAccessories;
using aidl::vendor::lineage::accessories::SamsungSPen;
using aidl::vendor::samsung::hardware::spen::SPen;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    std::shared_ptr<SamsungAccessories> accessories =
            ndk::SharedRefBase::make<SamsungAccessories>();

    const std::string instance = std::string(SamsungAccessories::descriptor) + "/default";
    binder_status_t status =
            AServiceManager_addService(accessories->asBinder().get(), instance.c_str());
    CHECK_EQ(status, STATUS_OK);

    // Serve ISPen here so that SPenActions can report the battery level and the firmware version
    // to the S Pen accessory
    std::shared_ptr<SamsungSPen> samsungSPen = accessories->getSPen();
    std::shared_ptr<SPen> spen = ndk::SharedRefBase::make<SPen>(
            [samsungSPen](int32_t level) { samsungSPen->setBatteryLevel(level); },
            [samsungSPen](const std::string& version) {
                samsungSPen->setFirmwareVersion(version);
            });

    const std::string spenInstance = std::string(SPen::descriptor) + "/default";
    status = AServiceManager_addService(spen->asBinder().get(), spenInstance.c_str());
    CHECK_EQ(status, STATUS_OK);

    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
