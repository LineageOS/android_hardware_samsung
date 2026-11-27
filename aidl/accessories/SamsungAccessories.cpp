/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SamsungAccessories.h"

namespace aidl {
namespace vendor {
namespace lineage {
namespace accessories {

SamsungAccessories::SamsungAccessories() : mSPen(::ndk::SharedRefBase::make<SamsungSPen>()) {
    addAccessory(mSPen);
}

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
