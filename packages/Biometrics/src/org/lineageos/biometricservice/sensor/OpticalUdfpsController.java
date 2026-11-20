/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

import android.content.Context;
import android.graphics.Point;
import android.os.Handler;
import android.util.Log;

import org.lineageos.biometricservice.config.BiometricsConfig;
import org.lineageos.biometricservice.framework.DisplayStateListener;
import org.lineageos.biometricservice.hal.SehFingerprintClient;
import org.lineageos.biometricservice.optical.SamsungOpticalUdfpsService;

/**
 * Controller for optical under-display fingerprint sensors.
 *
 * <p>Coordinates {@link FodController} with the optical overlay/HBM/illumination pipeline
 * ({@link SamsungOpticalUdfpsService}) and asynchronously refreshes HAL display geometry, sensor
 * info, light-source mode, and target mask brightness on every HAL connect or display config
 * change.
 */
public final class OpticalUdfpsController implements UdfpsModeController {
    private static final String TAG = "SB_OpticalController";

    private final SehFingerprintClient mClient;
    private final Handler mMain;
    private final Handler mBgHandler;
    private final FodController mFod;
    private final SamsungOpticalUdfpsService mOptical;
    private Point mDisplaySize;
    private float mXDpi;
    private volatile boolean mStopped;
    private int mSyncGeneration;

    public OpticalUdfpsController(Context context, SehFingerprintClient client, Handler main,
            Handler bgHandler, DisplayStateListener displayStateListener, BiometricsConfig config,
            Point initialDisplaySize, float initialXDpi) {
        mClient = client;
        mMain = main;
        mBgHandler = bgHandler;
        mDisplaySize = initialDisplaySize;
        mXDpi = initialXDpi;

        mFod = new FodController(context, client, main, displayStateListener, config);

        // Start immediately with default fallback geometry so startup never blocks the main
        // looper; syncHalDisplayAndSensorInfoAsync() immediately refreshes from HAL if connected.
        FingerprintSensorInfo fallback =
                FingerprintSensorInfo.createDefault(mDisplaySize.x, mDisplaySize.y, mXDpi);
        mOptical = new SamsungOpticalUdfpsService(
                context, mFod, displayStateListener, fallback, config);
    }

    @Override
    public void start() {
        mFod.start();
        if (mClient.isConnected()) {
            syncHalDisplayAndSensorInfoAsync();
        }
    }

    @Override
    public void stop() {
        mStopped = true;
        mOptical.destroy();
        mFod.stop();
    }

    @Override
    public void onDisplayGeometryChanged(Point naturalSize, float naturalXDpi) {
        mDisplaySize = naturalSize;
        mXDpi = naturalXDpi;
        syncHalDisplayAndSensorInfoAsync();
    }

    @Override
    public void onBiometricStateChanged(int newState) {
        mFod.onBiometricStateChanged(newState);
        mOptical.onBiometricStateChanged(newState);
    }

    @Override
    public void onAuthenticationAcquired(int acquiredInfo) {
        mOptical.onAuthenticationAcquired(acquiredInfo);
    }

    @Override
    public void onAuthenticationFailed() {
        mOptical.onAuthenticationFailed();
    }

    @Override
    public void onAuthenticationError(int errorCode, String errString) {
        mOptical.onAuthenticationError(errorCode, errString);
    }

    @Override
    public void onAuthenticationSucceeded() {
        mFod.onAuthenticationSucceeded();
        mOptical.onAuthenticationSucceeded();
    }

    @Override
    public void onConnected() {
        syncHalDisplayAndSensorInfoAsync();
        mFod.onConnected();
    }

    @Override
    public void onDisconnected() {
        mFod.onDisconnected();
        mOptical.onHalDisconnected();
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
    public void onOpticalCaptureStarted() {
        mFod.onOpticalCaptureStarted();
    }

    @Override
    public void onOpticalCaptureFinished() {
        mFod.onOpticalCaptureFinished();
    }

    @Override
    public void onHbmChanged(boolean enabled) {
        mFod.onHbmChanged(enabled);
    }

    /**
     * Offloads non-timing-critical HAL setup I/O (updateDisplayInfo -> set_fod_rect, sensor info,
     * light-source capability, target nits, and mask_brightness write) to {@link #mBgHandler}.
     */
    private void syncHalDisplayAndSensorInfoAsync() {
        if (mStopped || !mClient.isConnected() || mDisplaySize == null)
            return;

        final int gen = ++mSyncGeneration;
        final int width = mDisplaySize.x;
        final int height = mDisplaySize.y;
        final float xdpi = mXDpi;

        mBgHandler.post(() -> {
            if (mStopped || !mClient.isConnected())
                return;

            mClient.updateDisplayInfo(width, height, xdpi);
            FingerprintSensorInfo info = mClient.getSensorInfo();
            boolean hwLightSource = mClient.isHwLightSourceSupported();
            int targetNits = mClient.getSensorTargetNits();

            mMain.post(() -> {
                if (mStopped || gen != mSyncGeneration)
                    return;
                if (info != null && info.sensorRadius > 0) {
                    mOptical.updateSensorInfo(info);
                } else {
                    Log.w(TAG, "HAL returned invalid sensor info; keeping previous geometry");
                }
                int maskBrightness = mOptical.applyHalOpticalConfig(hwLightSource, targetNits);
                mBgHandler.post(() -> {
                    if (!mStopped && mClient.isConnected()) {
                        mClient.setMaskBrightness(maskBrightness);
                    }
                });
            });
        });
    }
}
