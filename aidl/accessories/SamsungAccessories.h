/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/vendor/lineage/accessories/Accessories.h>

#include "SamsungSPen.h"

namespace aidl {
namespace vendor {
namespace lineage {
namespace accessories {

class SamsungAccessories : public Accessories {
  public:
    SamsungAccessories();

    const std::shared_ptr<SamsungSPen>& getSPen() const { return mSPen; }

  private:
    std::shared_ptr<SamsungSPen> mSPen;
};

}  // namespace accessories
}  // namespace lineage
}  // namespace vendor
}  // namespace aidl
