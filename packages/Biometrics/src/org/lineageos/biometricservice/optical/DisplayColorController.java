/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

import android.content.Context;
import android.hardware.display.ColorDisplayManager;
import android.os.Handler;
import android.os.IBinder;
import android.os.Parcel;
import android.os.RemoteException;
import android.os.ServiceManager;
import android.os.UserHandle;
import android.provider.Settings;
import android.util.Log;

import org.lineageos.biometricservice.config.BiometricsConfig;

/**
 * Android framework adapter for {@link DisplayColorSuppressor}.
 *
 * <p>Clears SurfaceFlinger's global color matrix via transaction {@code 1015}
 * ({@code SURFACE_FLINGER_TRANSACTION_COLOR_MATRIX}, permitted for {@code android.uid.system})
 * while optical UDFPS HBM is active, and triggers {@link ColorDisplayManager} to immediately
 * recompute and re-push the user's Night Light / Extra Dim color matrix on restore.
 */
public final class DisplayColorController implements DisplayColorSuppressor.Backend {
    private static final String TAG = "SB_DisplayColor";
    private static final String SURFACE_FLINGER_SERVICE = "SurfaceFlinger";
    private static final String SURFACE_COMPOSER_DESCRIPTOR = "android.ui.ISurfaceComposer";
    private static final int SURFACE_FLINGER_TRANSACTION_COLOR_MATRIX = 1015;
    private static final int DEFAULT_RBC_PERCENTAGE = 50;

    private final Context mContext;
    private final Handler mHandler;
    private final ColorDisplayManager mColorDisplayManager;
    private final DisplayColorSuppressor mSuppressor;
    private final boolean mEnabled;
    private final int mMinNightTemp;
    private final int mMaxNightTemp;

    private IBinder mSurfaceFlinger;
    private Runnable mScheduledRestore;

    public DisplayColorController(Context context, Handler handler, BiometricsConfig config) {
        mContext = context;
        mHandler = handler;
        mEnabled = config.disableColorTransformsDuringHbm;

        ColorDisplayManager cdm = null;
        int minTemp = 2596;
        int maxTemp = 4082;
        try {
            cdm = context.getSystemService(ColorDisplayManager.class);
            minTemp = ColorDisplayManager.getMinimumColorTemperature(context);
            maxTemp = ColorDisplayManager.getMaximumColorTemperature(context);
        } catch (RuntimeException e) {
            Log.w(TAG, "ColorDisplayManager unavailable; color transform suppression disabled", e);
        }
        mColorDisplayManager = cdm;
        mMinNightTemp = minTemp;
        mMaxNightTemp = maxTemp;
        mSuppressor = new DisplayColorSuppressor(this, config.colorTransformRestoreSettleMs);
    }

    public void suppress() {
        if (!mEnabled || mColorDisplayManager == null) {
            return;
        }
        mSuppressor.suppress();
    }

    public void reassertSuppressed() {
        if (!mEnabled || mColorDisplayManager == null) {
            return;
        }
        mSuppressor.reassertSuppressed();
    }

    public void restore() {
        if (!mEnabled || mColorDisplayManager == null) {
            return;
        }
        mSuppressor.restore();
    }

    // ---- DisplayColorSuppressor.Backend ----

    @Override
    public boolean isNightDisplayActivated() {
        try {
            return mColorDisplayManager != null && mColorDisplayManager.isNightDisplayActivated();
        } catch (RuntimeException e) {
            Log.w(TAG, "isNightDisplayActivated failed", e);
            return false;
        }
    }

    @Override
    public int getNightDisplayColorTemperature() {
        try {
            return mColorDisplayManager != null
                    ? mColorDisplayManager.getNightDisplayColorTemperature()
                    : mMinNightTemp;
        } catch (RuntimeException e) {
            Log.w(TAG, "getNightDisplayColorTemperature failed", e);
            return mMinNightTemp;
        }
    }

    @Override
    public int getMinNightDisplayColorTemperature() {
        return mMinNightTemp;
    }

    @Override
    public int getMaxNightDisplayColorTemperature() {
        return mMaxNightTemp;
    }

    @Override
    public void setNightDisplayColorTemperature(int temperature) {
        if (mColorDisplayManager == null) {
            return;
        }
        try {
            mColorDisplayManager.setNightDisplayColorTemperature(temperature);
        } catch (RuntimeException e) {
            Log.w(TAG, "setNightDisplayColorTemperature(" + temperature + ") failed", e);
        }
    }

    @Override
    public boolean isReduceBrightColorsActivated() {
        try {
            return mColorDisplayManager != null
                    && mColorDisplayManager.isReduceBrightColorsActivated();
        } catch (RuntimeException e) {
            Log.w(TAG, "isReduceBrightColorsActivated failed", e);
            return false;
        }
    }

    @Override
    public int getReduceBrightColorsLevel() {
        try {
            // Read the raw 0..100 slider setting rather than getReduceBrightColorsStrength(),
            // which returns the device-mapped range (e.g. 25..90) and would skew the slider
            // if written back via setReduceBrightColorsStrength().
            int level = Settings.Secure.getIntForUser(
                    mContext.getContentResolver(),
                    Settings.Secure.REDUCE_BRIGHT_COLORS_LEVEL,
                    -1,
                    UserHandle.USER_CURRENT);
            if (level >= 0) {
                return Math.min(100, level);
            }
            int min = ColorDisplayManager.getMinimumReduceBrightColorsStrength(mContext);
            int max = ColorDisplayManager.getMaximumReduceBrightColorsStrength(mContext);
            int def = mContext.getResources().getInteger(
                    com.android.internal.R.integer.config_reduceBrightColorsStrengthDefault);
            if (max > min) {
                int pct = Math.round((def - min) * 100.0f / (max - min));
                return Math.max(0, Math.min(100, pct));
            }
            return DEFAULT_RBC_PERCENTAGE;
        } catch (RuntimeException e) {
            Log.w(TAG, "getReduceBrightColorsLevel failed", e);
            return -1;
        }
    }

    @Override
    public void setReduceBrightColorsStrength(int strength) {
        if (mColorDisplayManager == null) {
            return;
        }
        try {
            mColorDisplayManager.setReduceBrightColorsStrength(strength);
        } catch (RuntimeException e) {
            Log.w(TAG, "setReduceBrightColorsStrength(" + strength + ") failed", e);
        }
    }

    @Override
    public boolean clearSurfaceFlingerColorMatrix() {
        IBinder flinger = getSurfaceFlinger();
        if (flinger == null) {
            Log.w(TAG, "SurfaceFlinger service unavailable");
            return false;
        }
        Parcel data = Parcel.obtain();
        try {
            data.writeInterfaceToken(SURFACE_COMPOSER_DESCRIPTOR);
            data.writeInt(0); // null -> identity matrix
            boolean ok = flinger.transact(
                    SURFACE_FLINGER_TRANSACTION_COLOR_MATRIX, data, null, 0);
            if (!ok) {
                Log.w(TAG, "SurfaceFlinger color matrix clear transaction returned false");
            }
            return ok;
        } catch (RemoteException | SecurityException e) {
            Log.w(TAG, "Failed to clear SurfaceFlinger color matrix", e);
            mSurfaceFlinger = null;
            return false;
        } finally {
            data.recycle();
        }
    }

    @Override
    public void scheduleRestoreStep(Runnable action, long delayMs) {
        cancelScheduledRestore();
        mScheduledRestore = action;
        mHandler.postDelayed(action, delayMs);
    }

    @Override
    public void cancelScheduledRestore() {
        if (mScheduledRestore != null) {
            mHandler.removeCallbacks(mScheduledRestore);
            mScheduledRestore = null;
        }
    }

    @Override
    public void logDebug(String message) {
        Log.d(TAG, message);
    }

    @Override
    public void logWarn(String message) {
        Log.w(TAG, message);
    }

    private IBinder getSurfaceFlinger() {
        if (mSurfaceFlinger == null || !mSurfaceFlinger.pingBinder()) {
            mSurfaceFlinger = ServiceManager.getService(SURFACE_FLINGER_SERVICE);
        }
        return mSurfaceFlinger;
    }
}
