/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

import android.content.Context;
import android.graphics.Point;
import android.os.Handler;

import org.lineageos.biometricservice.config.BiometricsConfig;
import org.lineageos.biometricservice.framework.DisplayStateListener;
import org.lineageos.biometricservice.hal.SehFingerprintClient;

/**
 * Controller for ultrasonic under-display fingerprint sensors.
 *
 * <p>Drives touchscreen FoD enable modes, icon visibility, and display geometry updates without
 * any optical overlay or HBM machinery.
 */
public final class UltrasonicUdfpsController implements UdfpsModeController {
    private final SehFingerprintClient mClient;
    private final Handler mBgHandler;
    private final FodController mFod;
    private Point mDisplaySize;
    private float mXDpi;
    private volatile boolean mStopped;

    public UltrasonicUdfpsController(Context context, SehFingerprintClient client, Handler main,
            Handler bgHandler, DisplayStateListener displayStateListener, BiometricsConfig config,
            Point initialDisplaySize, float initialXDpi) {
        mClient = client;
        mBgHandler = bgHandler;
        mFod = new FodController(context, client, main, displayStateListener, config);
        mDisplaySize = initialDisplaySize;
        mXDpi = initialXDpi;
    }

    @Override
    public void start() {
        syncDisplayInfoAsync();
        mFod.start();
    }

    @Override
    public void stop() {
        mStopped = true;
        mFod.stop();
    }

    @Override
    public void onDisplayGeometryChanged(Point naturalSize, float naturalXDpi) {
        mDisplaySize = naturalSize;
        mXDpi = naturalXDpi;
        syncDisplayInfoAsync();
    }

    @Override
    public void onBiometricStateChanged(int newState) {
        mFod.onBiometricStateChanged(newState);
    }

    @Override
    public void onAuthenticationAcquired(int acquiredInfo) {}

    @Override
    public void onAuthenticationFailed() {}

    @Override
    public void onAuthenticationError(int errorCode, String errString) {}

    @Override
    public void onAuthenticationSucceeded() {
        mFod.onAuthenticationSucceeded();
    }

    @Override
    public void onConnected() {
        syncDisplayInfoAsync();
        mFod.onConnected();
    }

    @Override
    public void onDisconnected() {
        mFod.onDisconnected();
    }

    @Override
    public void onFingerDown(int x, int y) {
        mFod.onFingerDown(x, y);
    }

    @Override
    public void onFingerUp() {
        mFod.onFingerUp();
    }

    @Override
    public void onOpticalCaptureStarted() {}

    @Override
    public void onOpticalCaptureFinished() {}

    @Override
    public void onHbmChanged(boolean enabled) {}

    private void syncDisplayInfoAsync() {
        if (mStopped || !mClient.isConnected() || mDisplaySize == null)
            return;
        final int width = mDisplaySize.x;
        final int height = mDisplaySize.y;
        final float xdpi = mXDpi;
        mBgHandler.post(() -> {
            if (!mStopped && mClient.isConnected()) {
                mClient.updateDisplayInfo(width, height, xdpi);
            }
        });
    }
}
