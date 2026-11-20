/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

import android.graphics.Point;

import org.lineageos.biometricservice.hal.SehFingerprintClient;

/**
 * Mode-specific under-display fingerprint controller (optical or ultrasonic).
 *
 * <p>All methods are invoked on the main looper.
 */
public interface UdfpsModeController extends SehFingerprintClient.Listener {
    void start();
    void stop();
    void onDisplayGeometryChanged(Point naturalSize, float naturalXDpi);
    void onBiometricStateChanged(int newState);
    void onAuthenticationAcquired(int acquiredInfo);
    void onAuthenticationFailed();
    void onAuthenticationError(int errorCode, String errString);
    void onAuthenticationSucceeded();
}
