/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

import android.content.Context;
import android.graphics.PixelFormat;
import android.hardware.display.DisplayManager;
import android.os.Handler;
import android.util.Log;
import android.view.Display;
import android.view.View;
import android.view.WindowManager;

import org.lineageos.biometricservice.config.BiometricsConfig;

/**
 * Manages display refresh-rate locking while optical HBM is active and holds the lock via a
 * zero-size transparent overlay window until hardware HBM exits ({@code actual_mask_brightness ==
 * 0}) or a safety timeout fires, preventing VRR flicker during HBM teardown.
 *
 * <p>All methods must be invoked on the main looper.
 */
public final class RefreshRateController {
    private static final String TAG = "SB_RefreshRateCtrl";
    private static final String RR_LOCK_WINDOW_TITLE = "FP RefreshRateLock";

    private final Context mContext;
    private final WindowManager mWm;
    private final DisplayManager mDisplayManager;
    private final Handler mMain;
    private final BiometricsConfig mConfig;

    private View mHoldView;
    private boolean mHoldAdded;
    private float mLockedRefreshRate;

    private final Runnable mReleaseTimeoutRunnable = this::releaseHold;

    public RefreshRateController(
            Context context, WindowManager wm, DisplayManager dm, Handler main,
            BiometricsConfig config) {
        mContext = context;
        mWm = wm;
        mDisplayManager = dm;
        mMain = main;
        mConfig = config;
    }

    /** Picks and caches the target locked refresh rate for the upcoming HBM session. */
    public float selectLockedRefreshRate() {
        if (mDisplayManager == null) {
            mLockedRefreshRate = 0.0f;
            return 0.0f;
        }
        Display display = mDisplayManager.getDisplay(Display.DEFAULT_DISPLAY);
        if (display == null) {
            mLockedRefreshRate = 0.0f;
            return 0.0f;
        }
        float currentRate = display.getRefreshRate();
        mLockedRefreshRate = currentRate >= mConfig.hbmHighRefreshRateThreshold
                ? mConfig.hbmHighRefreshRate
                : mConfig.hbmLowRefreshRate;
        return mLockedRefreshRate;
    }

    /**
     * Applies both preferred refresh rate and min/max render frame rate constraints to an overlay
     * window's {@link WindowManager.LayoutParams}.
     */
    public static void applyToLayoutParams(WindowManager.LayoutParams lp, float refreshRate) {
        if (refreshRate > 0.0f) {
            lp.preferredRefreshRate = refreshRate;
            lp.preferredMinDisplayRefreshRate = refreshRate;
            lp.preferredMaxDisplayRefreshRate = refreshRate;
        }
    }

    /** Starts holding the last locked refresh rate until {@link #releaseHold()} or timeout. */
    public void acquireHold() {
        if (mHoldAdded || mLockedRefreshRate <= 0.0f || mWm == null)
            return;
        if (mHoldView == null) {
            mHoldView = new View(mContext);
        }
        WindowManager.LayoutParams lp = new WindowManager.LayoutParams(0, 0,
                WindowManager.LayoutParams.TYPE_DISPLAY_OVERLAY,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL,
                PixelFormat.TRANSLUCENT);
        lp.privateFlags = WindowManager.LayoutParams.PRIVATE_FLAG_TRUSTED_OVERLAY;
        applyToLayoutParams(lp, mLockedRefreshRate);
        lp.setTitle(RR_LOCK_WINDOW_TITLE);
        try {
            mWm.addView(mHoldView, lp);
            mHoldAdded = true;
            mMain.removeCallbacks(mReleaseTimeoutRunnable);
            mMain.postDelayed(mReleaseTimeoutRunnable, mConfig.hbmRefreshRateReleaseTimeoutMs);
            Log.d(TAG, "Holding refresh rate " + mLockedRefreshRate + "Hz until HBM exits");
        } catch (Exception e) {
            Log.w(TAG, "Failed to add refresh-rate hold window", e);
        }
    }

    /** Releases the deferred refresh-rate hold window immediately. */
    public void releaseHold() {
        mMain.removeCallbacks(mReleaseTimeoutRunnable);
        if (!mHoldAdded || mHoldView == null || mWm == null)
            return;
        try {
            mWm.removeViewImmediate(mHoldView);
            Log.d(TAG, "Released deferred refresh-rate hold");
        } catch (RuntimeException e) {
            Log.w(TAG, "Removing refresh-rate hold window failed", e);
        } finally {
            mHoldAdded = false;
        }
    }
}
