/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

import android.content.Context;
import android.content.Intent;
import android.database.ContentObserver;
import android.hardware.biometrics.BiometricStateListener;
import android.net.Uri;
import android.os.Handler;
import android.os.PowerManager;
import android.os.UserHandle;
import android.provider.Settings;
import android.util.Log;
import android.view.Display;

import org.lineageos.biometricservice.config.BiometricsConfig;
import org.lineageos.biometricservice.framework.DisplayStateListener;
import org.lineageos.biometricservice.hal.SehFingerprintClient;
import org.lineageos.biometricservice.sensor.FodModePolicy.FodMode;

/**
 * Manages touchscreen FoD (fingerprint-on-display) gesture modes and touch event forwarding for
 * both optical and ultrasonic sensors via {@link SehFingerprintClient}.
 */
public class FodController implements SehFingerprintClient.Listener,
                                      DisplayStateListener.OnDisplayStateChangedListener {
    private static final String TAG = "SB_FodController";

    private static final String SETTING_SCREEN_OFF_UDFPS = "screen_off_udfps_enabled";

    /** Unified listener for TSP FoD touch events, AoD transitions, and HBM updates. */
    public interface FodListener {
        void onFingerDown(int x, int y);
        void onFingerUp();
        default void onAodStateChanged(boolean armed, boolean fast) {}
        default void onWokeFromAod() {}
        default void onOpticalCaptureStarted() {}
        default void onOpticalCaptureFinished() {}
        default void onHbmChanged(boolean enabled) {}
    }

    private final Context mContext;
    private final SehFingerprintClient mClient;
    private final Handler mHandler;
    private final BiometricsConfig mConfig;
    private final DisplayStateListener mDisplayStateListener;
    private final PowerManager.WakeLock mWakeLock;

    private FodMode mCurrentMode = FodMode.DISABLED;
    private boolean mScreenOffUdfpsEnabled;
    private int mBiometricState = BiometricStateListener.STATE_IDLE;
    private boolean mRunning;
    private Boolean mLastIconVisible;

    private ContentObserver mUdfpsObserver;
    private FodListener mFodListener;

    private final Runnable mEvaluateRunnable = this::evaluateState;

    private final Runnable mAodFastTimeout = () -> {
        if (mCurrentMode == FodMode.AOD_FAST) {
            Log.d(TAG, "AoD fast mode timeout expired, reverting to strict");
            transitionToState(FodMode.AOD_STRICT);
        }
    };

    public FodController(Context context, SehFingerprintClient client, Handler handler,
            DisplayStateListener displayStateListener, BiometricsConfig config) {
        mContext = context;
        mClient = client;
        mHandler = handler;
        mDisplayStateListener = displayStateListener;
        mConfig = config;
        PowerManager pm = context.getSystemService(PowerManager.class);
        if (pm != null) {
            mWakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, TAG + ":AodFast");
            mWakeLock.setReferenceCounted(false);
        } else {
            mWakeLock = null;
        }
    }

    // ---- Listeners & AoD ----

    public SehFingerprintClient getClient() { return mClient; }

    /** Registers the FoD listener and immediately reports current state. */
    public void setFodListener(FodListener listener) {
        mFodListener = listener;
        notifyAod();
    }

    /**
     * An AoD press was detected: start the AOD_FAST window, or restart its timer if already active.
     */
    public void onAodPress() {
        if (!mCurrentMode.isAodArmed()) {
            Log.d(TAG, "AoD press ignored (mode " + mCurrentMode + ")");
            return;
        }
        Log.i(TAG, "AoD press — AOD_FAST window (re)started");
        mHandler.removeCallbacks(mAodFastTimeout);

        if (mWakeLock != null) {
            mWakeLock.acquire(mConfig.fodAodFastTimeoutMs);
        }

        transitionToState(FodMode.AOD_FAST);
        mHandler.postDelayed(mAodFastTimeout, mConfig.fodAodFastTimeoutMs);
    }

    private void notifyAod() {
        FodListener l = mFodListener;
        if (l == null)
            return;
        l.onAodStateChanged(mCurrentMode.isAodArmed(), mCurrentMode == FodMode.AOD_FAST);
    }

    // ---- DisplayStateListener.OnDisplayStateChangedListener ----

    @Override
    public void onDisplayStateChanged(int displayState) {
        evaluateState();
    }

    @Override
    public void onScreenBroadcast(String action) {
        switch (action) {
            case Intent.ACTION_SCREEN_ON:
            case Intent.ACTION_USER_PRESENT:
                mHandler.removeCallbacks(mEvaluateRunnable);
                evaluateState();
                break;
            case Intent.ACTION_SCREEN_OFF:
                mHandler.removeCallbacks(mEvaluateRunnable);
                mHandler.postDelayed(mEvaluateRunnable, mConfig.fodScreenOffSettleMs);
                break;
        }
    }

    @Override
    public void onKeyguardLockedChanged(boolean isKeyguardLocked) {
        evaluateState();
    }

    // ---- SehFingerprintClient.Listener ----

    @Override
    public void onConnected() {
        if (!mRunning)
            return;
        // Force re-sending icon visibility to the new HAL instance.
        mLastIconVisible = null;
        sendFodState(mCurrentMode);
        updateIconVisibility();
    }

    @Override
    public void onDisconnected() {
        mLastIconVisible = null;
    }

    public void onAuthenticationSucceeded() {
        Log.i(TAG, "onAuthenticationSucceeded: immediately hiding FoD icon");
        if (Boolean.TRUE.equals(mLastIconVisible)) {
            mLastIconVisible = false;
            mClient.setFodIconVisible(false);
        }
    }

    @Override
    public void onFingerDown(int x, int y) {
        if (!mRunning)
            return;
        Log.d(TAG, "onFingerDown (" + x + ", " + y + ") in mode=" + mCurrentMode);
        if (mCurrentMode.isAodArmed()) {
            onAodPress();
        }
        if (mFodListener != null) {
            mFodListener.onFingerDown(x, y);
        }
    }

    @Override
    public void onFingerUp() {
        if (!mRunning)
            return;
        Log.d(TAG, "onFingerUp");
        if (mFodListener != null) {
            mFodListener.onFingerUp();
        }
    }

    @Override
    public void onOpticalCaptureStarted() {
        if (!mRunning)
            return;
        Log.d(TAG, "onOpticalCaptureStarted in mode=" + mCurrentMode);
        if (mCurrentMode.isAodArmed()) {
            onAodPress();
        }
        if (mFodListener != null) {
            mFodListener.onOpticalCaptureStarted();
        }
    }

    @Override
    public void onOpticalCaptureFinished() {
        if (!mRunning)
            return;
        Log.d(TAG, "onOpticalCaptureFinished");
        if (mFodListener != null) {
            mFodListener.onOpticalCaptureFinished();
        }
    }

    @Override
    public void onHbmChanged(boolean enabled) {
        if (!mRunning)
            return;
        if (mFodListener != null) {
            mFodListener.onHbmChanged(enabled);
        }
    }

    // ---- Lifecycle ----

    public void start() {
        if (mRunning)
            return;
        mRunning = true;

        mDisplayStateListener.addListener(this);

        Uri udfpsUri = Settings.Secure.getUriFor(SETTING_SCREEN_OFF_UDFPS);
        mUdfpsObserver = new ContentObserver(mHandler) {
            @Override
            public void onChange(boolean selfChange) {
                onUdfpsSettingChanged();
            }
        };
        mContext.getContentResolver().registerContentObserver(
                udfpsUri, false, mUdfpsObserver, UserHandle.USER_ALL);

        mScreenOffUdfpsEnabled = isScreenOffUdfpsEnabled();

        evaluateState();
        Log.i(TAG, "started");
    }

    public void stop() {
        if (!mRunning)
            return;
        mRunning = false;

        mHandler.removeCallbacks(mAodFastTimeout);
        mHandler.removeCallbacks(mEvaluateRunnable);

        if (mWakeLock != null && mWakeLock.isHeld()) {
            mWakeLock.release();
        }

        mCurrentMode = FodMode.DISABLED;
        sendFodState(FodMode.DISABLED);
        notifyAod();

        mLastIconVisible = false;
        mClient.setFodIconVisible(false);

        mDisplayStateListener.removeListener(this);

        if (mUdfpsObserver != null) {
            mContext.getContentResolver().unregisterContentObserver(mUdfpsObserver);
            mUdfpsObserver = null;
        }

        Log.i(TAG, "stopped");
    }

    public void onBiometricStateChanged(int newState) {
        Log.i(TAG, "Biometric state changed: " + newState);
        mBiometricState = newState;
        evaluateState();
    }

    private void onUdfpsSettingChanged() {
        boolean enabled = isScreenOffUdfpsEnabled();
        Log.i(TAG, "Screen-Off UDFPS setting changed: " + enabled);
        mScreenOffUdfpsEnabled = enabled;

        if (!enabled && mCurrentMode.isAodArmed()
                && mDisplayStateListener.getLiveDisplayState() == Display.STATE_OFF) {
            transitionToState(FodMode.DISABLED);
        } else {
            evaluateState();
        }
    }

    // ---- State machine ----

    private void evaluateState() {
        if (!mRunning)
            return;

        updateIconVisibility();

        boolean biometricActive = mBiometricState != BiometricStateListener.STATE_IDLE;
        FodMode desired = FodModePolicy.computeDesiredMode(
                mDisplayStateListener.getLiveDisplayState(),
                mDisplayStateListener.isInteractive(),
                biometricActive,
                mScreenOffUdfpsEnabled);
        FodMode next = FodModePolicy.resolveEvaluation(mCurrentMode, desired);
        if (next == mCurrentMode)
            return;

        transitionToState(next);
    }

    private void updateIconVisibility() {
        if (!mRunning || !mClient.isConnected())
            return;

        boolean biometricActive = mBiometricState != BiometricStateListener.STATE_IDLE;
        boolean visible = FodModePolicy.computeIconVisible(
                mDisplayStateListener.getLiveDisplayState(), biometricActive, mCurrentMode);
        if (mLastIconVisible == null || mLastIconVisible != visible) {
            mLastIconVisible = visible;
            Log.i(TAG, "updateIconVisibility: " + visible);
            mClient.setFodIconVisible(visible);
        }
    }

    private void transitionToState(FodMode newMode) {
        FodMode oldMode = mCurrentMode;
        mCurrentMode = newMode;

        if (oldMode == FodMode.AOD_FAST && newMode != FodMode.AOD_FAST) {
            mHandler.removeCallbacks(mAodFastTimeout);
            if (mWakeLock != null && mWakeLock.isHeld()) {
                mWakeLock.release();
            }
        }

        Log.i(TAG, "FoD: " + oldMode + " -> " + newMode);
        sendFodState(newMode);

        if (newMode == FodMode.SCREEN_ON_FAST && oldMode.isAodArmed() && mFodListener != null) {
            mFodListener.onWokeFromAod();
        }
        notifyAod();
        updateIconVisibility();
    }

    // ---- HAL & system helpers ----

    private void sendFodState(FodMode mode) {
        mClient.setFodEnable(mode.halMode);
    }

    private boolean isScreenOffUdfpsEnabled() {
        return Settings.Secure.getIntForUser(mContext.getContentResolver(),
                       SETTING_SCREEN_OFF_UDFPS, 0, UserHandle.USER_CURRENT)
                != 0;
    }
}
