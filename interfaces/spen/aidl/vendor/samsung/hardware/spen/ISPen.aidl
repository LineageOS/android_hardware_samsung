/*
 * SPDX-FileCopyrightText: 2022-2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package vendor.samsung.hardware.spen;

@VintfStability
interface ISPen {
    boolean isCharging();
    boolean setCharging(boolean charge);
    String getMACAddress();
    void setMACAddress(String mac);
    // Battery level in percent, or -1 if unknown
    void setBatteryLevel(int level);
    // Firmware version reported by the S Pen
    void setFirmwareVersion(String version);
}
