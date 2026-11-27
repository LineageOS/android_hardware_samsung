/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SamsungAccessories.h"

#include "SamsungSPen.h"

namespace aidl {
namespace vendor {
namespace lineage {
namespace accessories {

SamsungAccessories::SamsungAccessories() {
    addAccessory(::ndk::SharedRefBase::make<SamsungSPen>());
}

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
