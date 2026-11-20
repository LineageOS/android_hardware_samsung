/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

import org.lineageos.biometricservice.sensor.FodModePolicy;

/**
 * Unified optical UDFPS session state machine coordinating dim-layer HBM, illumination circle,
 * delayed touch-down delivery, screen-off HBM failsafes, and post-unlock black mask.
 *
 * <p>Framework-free so all transitions and timers can be verified in host-side unit tests.
 */
public final class OpticalSessionStateMachine {
    // Matches android.hardware.biometrics.BiometricStateListener.STATE_* values.
    public static final int BIO_STATE_IDLE = 0;
    public static final int BIO_STATE_ENROLLING = 1;
    public static final int BIO_STATE_KEYGUARD_AUTH = 2;
    public static final int BIO_STATE_BP_AUTH = 3;
    public static final int BIO_STATE_AUTH_OTHER = 4;

    public enum SessionState {
        IDLE,
        KEYGUARD_DEBOUNCING,
        HBM_ACTIVE,
        SCREEN_OFF_ARMED,
        SCREEN_OFF_HBM_HOLD,
        AWAITING_HBM,
        ILLUMINATING,
        CAPTURE_COMPLETE
    }

    public enum TimerId {
        KEYGUARD_DEBOUNCE,
        HBM_READY_FALLBACK,
        TOUCH_DOWN_DELIVERY,
        CIRCLE_MAX_TIMEOUT,
        CAPTURE_FORCED_TOUCH_UP,
        SCREEN_OFF_HBM_TIMEOUT,
        HBM_OFF_VERIFY,
        WAKELOCK_RELEASE
    }

    /** Timing parameters for {@link OpticalSessionStateMachine}. */
    public static final class TimingConfig {
        public final long keyguardDebounceMs;
        public final long touchDownDelayMs;
        public final long touchDownDelayTabletHwLsMs;
        public final long touchDownHbmFallbackMs;
        public final long hbmReadyFallbackMs;
        public final long hbmOffVerifyDelayMs;
        public final long screenOffHbmTimeoutMs;
        public final long captureCompleteTouchUpTimeoutMs;
        public final long maxCircleTimeoutMs;
        public final long wakeLockTimeoutMs;
        public final long wakeLockReleaseDebounceMs;
        public final boolean isTablet;

        public TimingConfig(
                long keyguardDebounceMs,
                long touchDownDelayMs,
                long touchDownDelayTabletHwLsMs,
                long touchDownHbmFallbackMs,
                long hbmReadyFallbackMs,
                long hbmOffVerifyDelayMs,
                long screenOffHbmTimeoutMs,
                long captureCompleteTouchUpTimeoutMs,
                long maxCircleTimeoutMs,
                long wakeLockTimeoutMs,
                long wakeLockReleaseDebounceMs,
                boolean isTablet) {
            this.keyguardDebounceMs = keyguardDebounceMs;
            this.touchDownDelayMs = touchDownDelayMs;
            this.touchDownDelayTabletHwLsMs = touchDownDelayTabletHwLsMs;
            this.touchDownHbmFallbackMs = touchDownHbmFallbackMs;
            this.hbmReadyFallbackMs = hbmReadyFallbackMs;
            this.hbmOffVerifyDelayMs = hbmOffVerifyDelayMs;
            this.screenOffHbmTimeoutMs = screenOffHbmTimeoutMs;
            this.captureCompleteTouchUpTimeoutMs = captureCompleteTouchUpTimeoutMs;
            this.maxCircleTimeoutMs = maxCircleTimeoutMs;
            this.wakeLockTimeoutMs = wakeLockTimeoutMs;
            this.wakeLockReleaseDebounceMs = wakeLockReleaseDebounceMs;
            this.isTablet = isTablet;
        }
    }

    /** Read-only environment queries. */
    public interface Environment {
        boolean isScreenOnAndInteractive();
        boolean isScreenOn();
        boolean isKeyguardLocked();
        boolean queryHwHbmEnabled();
    }

    /** Timer scheduling abstraction (main Handler in production, fake clock in tests). */
    public interface TimerScheduler {
        void schedule(TimerId id, long delayMs);
        void cancel(TimerId id);
        void cancelAll();
    }

    /** Side-effect sink executed by the state machine. */
    public interface ActionSink {
        void showMask();
        void hideMask(boolean deferRefreshRateRelease);
        void onHbmStateChanged(boolean enabled);
        void showCircle();
        void hideCircle();
        void notifyTouchDown(boolean screenOnInteractive);
        void notifyTouchUp(boolean screenOn);
        void showBlackMask();
        void hideBlackMask();
        void acquireWakeLock(long timeoutMs);
        void releaseWakeLockNow();
        void logDebug(String message);
        void logInfo(String message);
        void logWarn(String message);
    }

    private final TimingConfig mTimings;
    private final Environment mEnv;
    private final TimerScheduler mTimers;
    private final ActionSink mActions;

    private SessionState mState = SessionState.IDLE;
    private int mBiometricState = BIO_STATE_IDLE;
    private boolean mUseHwLightSource;
    private boolean mHbmEnabled;
    private boolean mMaskShowing;
    private boolean mCircleShowing;
    private boolean mTouchDownDelivered;
    private boolean mTouchDownAwaitingHbm;
    private boolean mSkipTouchDownDelivery;
    private boolean mSessionStartedFromScreenOff;
    private boolean mScreenOffHbmActive;
    private boolean mDestroyed;

    public OpticalSessionStateMachine(
            TimingConfig timings,
            Environment env,
            TimerScheduler timers,
            ActionSink actions) {
        mTimings = timings;
        mEnv = env;
        mTimers = timers;
        mActions = actions;
    }

    // ---- Queries & configuration ----

    public SessionState getState() { return mState; }

    public int getBiometricState() { return mBiometricState; }

    public boolean isHbmEnabled() { return mHbmEnabled; }

    public boolean isMaskShowing() { return mMaskShowing; }

    public boolean isCircleShowing() { return mCircleShowing; }

    public boolean isTouchActive() {
        return mState == SessionState.AWAITING_HBM
                || mState == SessionState.ILLUMINATING
                || mState == SessionState.CAPTURE_COMPLETE;
    }

    public void setUseHwLightSource(boolean useHwLightSource) {
        mUseHwLightSource = useHwLightSource;
    }

    // ---- Biometric & authentication events ----

    public void onBiometricStateChanged(int newState) {
        if (mDestroyed)
            return;
        mActions.logInfo("Biometric state: " + mBiometricState + " -> " + newState
                + " (session=" + mState + ")");
        mBiometricState = newState;

        if (newState == BIO_STATE_IDLE) {
            stopSession(false);
            return;
        }

        boolean interactive = mEnv.isScreenOnAndInteractive();
        mSessionStartedFromScreenOff = !interactive;
        mTimers.cancel(TimerId.KEYGUARD_DEBOUNCE);

        if (!interactive) {
            if (!isTouchActive() && mState != SessionState.SCREEN_OFF_HBM_HOLD) {
                hideMaskWithVerify(true);
                transitionTo(SessionState.SCREEN_OFF_ARMED);
            }
            return;
        }

        if (newState == BIO_STATE_KEYGUARD_AUTH) {
            if (!mEnv.isKeyguardLocked()) {
                mActions.logDebug("Ignoring KEYGUARD_AUTH while keyguard is already unlocked");
                return;
            }
            if (mState == SessionState.IDLE) {
                transitionTo(SessionState.KEYGUARD_DEBOUNCING);
                mTimers.schedule(TimerId.KEYGUARD_DEBOUNCE, mTimings.keyguardDebounceMs);
            } else if (mState == SessionState.SCREEN_OFF_ARMED
                    || mState == SessionState.SCREEN_OFF_HBM_HOLD) {
                clearScreenOffHbmLimit();
                mActions.releaseWakeLockNow();
                showMaskIfNeeded();
                transitionTo(SessionState.HBM_ACTIVE);
            }
        } else {
            if (mState == SessionState.IDLE
                    || mState == SessionState.KEYGUARD_DEBOUNCING
                    || mState == SessionState.SCREEN_OFF_ARMED
                    || mState == SessionState.SCREEN_OFF_HBM_HOLD) {
                clearScreenOffHbmLimit();
                mActions.releaseWakeLockNow();
                showMaskIfNeeded();
                transitionTo(SessionState.HBM_ACTIVE);
            }
        }
    }

    public void onAuthenticationAcquired(boolean shouldDisableDisplayMode) {
        if (mDestroyed || !shouldDisableDisplayMode)
            return;
        onOpticalCaptureFinished();
    }

    public void onAuthenticationFailed() {
        if (mDestroyed)
            return;
        mActions.logInfo("Authentication failed; stopping illumination");
        mTimers.cancel(TimerId.HBM_READY_FALLBACK);
        mTimers.cancel(TimerId.TOUCH_DOWN_DELIVERY);
        mTouchDownAwaitingHbm = false;
        hideCircleIfNeeded();
        mActions.hideBlackMask();

        if (mState == SessionState.AWAITING_HBM || mState == SessionState.ILLUMINATING) {
            transitionTo(SessionState.CAPTURE_COMPLETE);
        }
        if (mBiometricState == BIO_STATE_IDLE) {
            stopSession(false);
        }
    }

    public void onAuthenticationError(int errorCode, String errString) {
        if (mDestroyed)
            return;
        mActions.logInfo("Authentication error (" + errorCode + ": " + errString
                + "); stopping session");
        mActions.hideBlackMask();
        stopSession(false);
    }

    public void onAuthenticationSucceeded() {
        if (mDestroyed)
            return;
        mActions.logInfo("Authentication succeeded; stopping illumination and HBM");
        boolean fromScreenOff = mSessionStartedFromScreenOff || !mEnv.isScreenOnAndInteractive();
        stopSession(fromScreenOff);
    }

    // ---- Touch & HAL events ----

    public void onFingerDown() {
        if (mDestroyed)
            return;
        if (mBiometricState == BIO_STATE_IDLE) {
            mActions.logDebug("onFingerDown ignored while biometric state is IDLE");
            return;
        }
        if (isTouchActive()) {
            mActions.logDebug("Ignoring duplicate onFingerDown in state=" + mState);
            return;
        }
        beginTouch(false);
    }

    public void onOpticalCaptureStarted() {
        if (mDestroyed)
            return;
        if (mBiometricState == BIO_STATE_IDLE || isTouchActive())
            return;
        mActions.logDebug("onOpticalCaptureStarted: illuminating without touch-down delivery");
        beginTouch(true);
    }

    public void onOpticalCaptureFinished() {
        if (mDestroyed)
            return;
        mActions.logInfo("Capture finished; stopping illumination");
        mTimers.cancel(TimerId.HBM_READY_FALLBACK);
        mTimers.cancel(TimerId.TOUCH_DOWN_DELIVERY);
        mTouchDownAwaitingHbm = false;
        hideCircleIfNeeded();

        if (mState == SessionState.AWAITING_HBM || mState == SessionState.ILLUMINATING) {
            transitionTo(SessionState.CAPTURE_COMPLETE);
            if (mBiometricState != BIO_STATE_ENROLLING) {
                mTimers.schedule(
                        TimerId.CAPTURE_FORCED_TOUCH_UP, mTimings.captureCompleteTouchUpTimeoutMs);
            }
        }
        if (mBiometricState == BIO_STATE_IDLE) {
            stopSession(false);
        }
    }

    public void onFingerUp() {
        if (mDestroyed)
            return;
        mActions.logDebug("onFingerUp (state=" + mState + ")");
        cancelTouchTimers();
        hideCircleIfNeeded();
        deliverTouchUpIfNeeded();

        if (mBiometricState == BIO_STATE_IDLE) {
            clearScreenOffHbmLimit();
            hideMaskWithVerify(true);
            transitionTo(SessionState.IDLE);
            mTimers.schedule(TimerId.WAKELOCK_RELEASE, mTimings.wakeLockReleaseDebounceMs);
        } else if (mScreenOffHbmActive) {
            transitionTo(SessionState.SCREEN_OFF_HBM_HOLD);
        } else if (isTouchActive()) {
            transitionTo(SessionState.HBM_ACTIVE);
            mTimers.schedule(TimerId.WAKELOCK_RELEASE, mTimings.wakeLockReleaseDebounceMs);
        } else {
            mTimers.schedule(TimerId.WAKELOCK_RELEASE, mTimings.wakeLockReleaseDebounceMs);
        }
    }

    public void onHbmChanged(boolean enabled) {
        if (mDestroyed)
            return;
        mActions.logInfo("HBM changed: " + mHbmEnabled + " -> " + enabled + " (state=" + mState
                + ")");
        mHbmEnabled = enabled;
        mActions.onHbmStateChanged(enabled);

        if (enabled) {
            mTimers.cancel(TimerId.HBM_OFF_VERIFY);
            if (mState == SessionState.AWAITING_HBM) {
                mTimers.cancel(TimerId.HBM_READY_FALLBACK);
                enterIlluminating(true);
            } else if (mState == SessionState.ILLUMINATING && mTouchDownAwaitingHbm) {
                // HBM became active after the fallback already drew the circle; wait the full
                // frame-settle delay so the panel illuminates at HBM brightness before capture.
                mTouchDownAwaitingHbm = false;
                mTimers.schedule(TimerId.TOUCH_DOWN_DELIVERY, getTouchDownSettleDelayMs());
            }
        } else {
            mTimers.cancel(TimerId.HBM_OFF_VERIFY);
            if (mScreenOffHbmActive && !mMaskShowing) {
                clearScreenOffHbmLimit();
                if (mState != SessionState.IDLE) {
                    transitionTo(SessionState.SCREEN_OFF_ARMED);
                }
            }
        }
    }

    public void onHalDisconnected() {
        if (mDestroyed)
            return;
        mTouchDownDelivered = false;
        if (mState == SessionState.AWAITING_HBM || mState == SessionState.ILLUMINATING) {
            cancelTouchTimers();
            hideCircleIfNeeded();
            if (mScreenOffHbmActive) {
                clearScreenOffHbmLimit();
                hideMaskWithVerify(false);
                transitionTo(SessionState.SCREEN_OFF_ARMED);
            } else {
                transitionTo(mBiometricState == BIO_STATE_IDLE
                        ? SessionState.IDLE
                        : SessionState.HBM_ACTIVE);
            }
        }
    }

    // ---- Display events ----

    public void onDisplayStateChanged(int displayState) {
        if (mDestroyed || mState == SessionState.IDLE)
            return;

        if (displayState == FodModePolicy.DISPLAY_STATE_ON && mEnv.isScreenOnAndInteractive()) {
            boolean wasScreenOffHold = mScreenOffHbmActive;
            clearScreenOffHbmLimit();
            if (wasScreenOffHold) {
                mActions.releaseWakeLockNow();
            }
            if (mState == SessionState.SCREEN_OFF_ARMED
                    || mState == SessionState.SCREEN_OFF_HBM_HOLD) {
                showMaskIfNeeded();
                transitionTo(SessionState.HBM_ACTIVE);
            } else if (isTouchActive()) {
                showMaskIfNeeded();
            }
        } else if (!mEnv.isScreenOnAndInteractive()) {
            if (isTouchActive()) {
                return;
            }
            if (mState == SessionState.SCREEN_OFF_HBM_HOLD) {
                // Keep HBM held during non-interactive STATE_ON / STATE_DOZE AoD pulses;
                // tear it down when the panel fully turns off or enters DOZE_SUSPEND.
                if (displayState == FodModePolicy.DISPLAY_STATE_OFF
                        || displayState == FodModePolicy.DISPLAY_STATE_DOZE_SUSPEND) {
                    clearScreenOffHbmLimit();
                    hideMaskWithVerify(true);
                    mActions.releaseWakeLockNow();
                    transitionTo(SessionState.SCREEN_OFF_ARMED);
                }
                return;
            }
            // Covers STATE_OFF, STATE_DOZE, STATE_DOZE_SUSPEND, and AOSP DozeService keeping
            // Display.STATE_ON while non-interactive on AoD.
            mTimers.cancel(TimerId.KEYGUARD_DEBOUNCE);
            clearScreenOffHbmLimit();
            hideMaskWithVerify(true);
            transitionTo(SessionState.SCREEN_OFF_ARMED);
        }
    }

    public void onWokeFromAod() {
        if (mDestroyed || mBiometricState == BIO_STATE_IDLE)
            return;
        onDisplayStateChanged(FodModePolicy.DISPLAY_STATE_ON);
    }

    // ---- Timers ----

    public void onTimerFired(TimerId id) {
        if (mDestroyed)
            return;
        switch (id) {
            case KEYGUARD_DEBOUNCE:
                if (mState == SessionState.KEYGUARD_DEBOUNCING
                        && mBiometricState == BIO_STATE_KEYGUARD_AUTH) {
                    if (mEnv.isKeyguardLocked()) {
                        showMaskIfNeeded();
                        transitionTo(SessionState.HBM_ACTIVE);
                    } else {
                        mActions.logDebug(
                                "Skipping deferred keyguard HBM start: keyguard unlocked");
                        transitionTo(SessionState.IDLE);
                    }
                }
                break;

            case HBM_READY_FALLBACK:
                if (mState == SessionState.AWAITING_HBM) {
                    boolean hwEnabled = mEnv.queryHwHbmEnabled();
                    mActions.logWarn(
                            "HBM ready fallback fired (hwEnabled=" + hwEnabled + ")");
                    if (hwEnabled) {
                        mHbmEnabled = true;
                    }
                    enterIlluminating(mHbmEnabled);
                }
                break;

            case TOUCH_DOWN_DELIVERY:
                mTouchDownAwaitingHbm = false;
                if (mState == SessionState.ILLUMINATING && !mTouchDownDelivered) {
                    mTouchDownDelivered = true;
                    mActions.notifyTouchDown(mEnv.isScreenOnAndInteractive());
                }
                break;

            case CIRCLE_MAX_TIMEOUT:
                hideCircleIfNeeded();
                break;

            case CAPTURE_FORCED_TOUCH_UP:
                if (isTouchActive()) {
                    mActions.logDebug("Capture-completed forced touch-up expired");
                    onFingerUp();
                }
                break;

            case SCREEN_OFF_HBM_TIMEOUT:
                if (mScreenOffHbmActive) {
                    mActions.logWarn("Screen-off HBM failsafe timeout expired ("
                            + mTimings.screenOffHbmTimeoutMs + "ms)");
                    clearScreenOffHbmLimit();
                    cancelTouchTimers();
                    hideCircleIfNeeded();
                    deliverTouchUpIfNeeded();
                    hideMaskWithVerify(false);
                    mActions.releaseWakeLockNow();
                    transitionTo(mBiometricState == BIO_STATE_IDLE
                            ? SessionState.IDLE
                            : SessionState.SCREEN_OFF_ARMED);
                }
                break;

            case HBM_OFF_VERIFY:
                if (!mMaskShowing && mHbmEnabled) {
                    boolean hwEnabled = mEnv.queryHwHbmEnabled();
                    if (!hwEnabled) {
                        mActions.logDebug("HBM-off verify confirmed actual_mask_brightness == 0");
                        onHbmChanged(false);
                    } else {
                        mActions.logWarn(
                                "HBM still active after hiding MaskView; waiting for HW exit");
                    }
                }
                break;

            case WAKELOCK_RELEASE:
                mActions.releaseWakeLockNow();
                break;
        }
    }

    public void destroy() {
        mDestroyed = true;
        mTimers.cancelAll();
        mTouchDownAwaitingHbm = false;
        mSkipTouchDownDelivery = false;
        mScreenOffHbmActive = false;
        hideCircleIfNeeded();
        deliverTouchUpIfNeeded();
        mActions.releaseWakeLockNow();
        mActions.hideBlackMask();
        if (mMaskShowing) {
            mMaskShowing = false;
            mActions.hideMask(false);
        }
        mState = SessionState.IDLE;
    }

    // ---- Internal helpers ----

    private void beginTouch(boolean skipTouchDownDelivery) {
        mTimers.cancel(TimerId.KEYGUARD_DEBOUNCE);
        mTimers.cancel(TimerId.CAPTURE_FORCED_TOUCH_UP);
        mTimers.cancel(TimerId.WAKELOCK_RELEASE);
        mSkipTouchDownDelivery = skipTouchDownDelivery;
        mTouchDownAwaitingHbm = false;

        mActions.acquireWakeLock(mTimings.wakeLockTimeoutMs);

        if (!mEnv.isScreenOnAndInteractive()) {
            mSessionStartedFromScreenOff = true;
            mScreenOffHbmActive = true;
            mTimers.schedule(TimerId.SCREEN_OFF_HBM_TIMEOUT, mTimings.screenOffHbmTimeoutMs);
        }

        showMaskIfNeeded();

        if (isHbmCurrentlyEnabled()) {
            enterIlluminating(true);
        } else {
            transitionTo(SessionState.AWAITING_HBM);
            mTimers.schedule(TimerId.HBM_READY_FALLBACK, mTimings.hbmReadyFallbackMs);
        }
    }

    private void enterIlluminating(boolean hbmConfirmedActive) {
        transitionTo(SessionState.ILLUMINATING);
        showCircleWithTimeout();

        if (mSkipTouchDownDelivery) {
            return;
        }

        if (hbmConfirmedActive) {
            mTouchDownAwaitingHbm = false;
            mTimers.schedule(TimerId.TOUCH_DOWN_DELIVERY, getTouchDownSettleDelayMs());
        } else {
            mTouchDownAwaitingHbm = true;
            mTimers.schedule(TimerId.TOUCH_DOWN_DELIVERY, mTimings.touchDownHbmFallbackMs);
        }
    }

    private void stopSession(boolean showBlackMaskOnExit) {
        mTimers.cancel(TimerId.KEYGUARD_DEBOUNCE);
        clearScreenOffHbmLimit();
        cancelTouchTimers();
        hideCircleIfNeeded();
        deliverTouchUpIfNeeded();
        hideMaskWithVerify(true);
        mSessionStartedFromScreenOff = false;
        transitionTo(SessionState.IDLE);
        if (showBlackMaskOnExit) {
            mActions.showBlackMask();
        } else {
            mActions.releaseWakeLockNow();
        }
    }

    private void cancelTouchTimers() {
        mTimers.cancel(TimerId.HBM_READY_FALLBACK);
        mTimers.cancel(TimerId.TOUCH_DOWN_DELIVERY);
        mTimers.cancel(TimerId.CAPTURE_FORCED_TOUCH_UP);
        mTouchDownAwaitingHbm = false;
        mSkipTouchDownDelivery = false;
    }

    private void clearScreenOffHbmLimit() {
        mScreenOffHbmActive = false;
        mTimers.cancel(TimerId.SCREEN_OFF_HBM_TIMEOUT);
    }

    private boolean isHbmCurrentlyEnabled() {
        if (mHbmEnabled)
            return true;
        boolean hw = mEnv.queryHwHbmEnabled();
        if (hw) {
            mHbmEnabled = true;
        }
        return hw;
    }

    private void showMaskIfNeeded() {
        mTimers.cancel(TimerId.HBM_OFF_VERIFY);
        if (!mMaskShowing) {
            mMaskShowing = true;
            mActions.showMask();
        }
    }

    private void hideMaskWithVerify(boolean deferRefreshRateRelease) {
        boolean holdRr = deferRefreshRateRelease && (mHbmEnabled || mMaskShowing);
        if (mMaskShowing) {
            mMaskShowing = false;
            mActions.hideMask(holdRr);
        }
        if (mHbmEnabled) {
            mTimers.schedule(TimerId.HBM_OFF_VERIFY, mTimings.hbmOffVerifyDelayMs);
        }
    }

    private void showCircleWithTimeout() {
        mCircleShowing = true;
        mActions.showCircle();
        mTimers.schedule(TimerId.CIRCLE_MAX_TIMEOUT, mTimings.maxCircleTimeoutMs);
    }

    private void hideCircleIfNeeded() {
        mTimers.cancel(TimerId.CIRCLE_MAX_TIMEOUT);
        if (mCircleShowing) {
            mCircleShowing = false;
            mActions.hideCircle();
        }
    }

    private void deliverTouchUpIfNeeded() {
        if (mTouchDownDelivered) {
            mTouchDownDelivered = false;
            mActions.notifyTouchUp(mEnv.isScreenOn());
        }
    }

    private long getTouchDownSettleDelayMs() {
        return (mTimings.isTablet && mUseHwLightSource)
                ? mTimings.touchDownDelayTabletHwLsMs
                : mTimings.touchDownDelayMs;
    }

    private void transitionTo(SessionState next) {
        if (mState == next)
            return;
        mActions.logInfo("Optical session: " + mState + " -> " + next);
        mState = next;
    }
}
