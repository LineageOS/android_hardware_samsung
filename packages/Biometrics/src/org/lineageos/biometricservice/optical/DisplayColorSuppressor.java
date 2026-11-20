/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

/**
 * Pure-Java state machine that temporarily suppresses global display color transforms (Night Light
 * and Extra Dim) during optical UDFPS HBM and restores them without leaving temperature/strength
 * drift or toggling {@code Settings.Secure} activation state.
 *
 * <p>Suppression clears SurfaceFlinger's global color matrix immediately (0 ms, next VSYNC).
 * Because AOSP's {@code DisplayTransformManager.setColorMatrix()} skips pushing identical matrices,
 * restoration nudges the active transform's intensity by a tiny immediate step so
 * {@code ColorDisplayService} recomposes and pushes the full matrix stack (including any combined
 * accessibility transforms), then restores the exact original value after a short settle delay.
 */
public final class DisplayColorSuppressor {
    private static final int NOT_SET = Integer.MIN_VALUE;
    private static final int NIGHT_TEMP_NUDGE_STEP = 1;
    private static final int RBC_STRENGTH_MIN = 0;
    private static final int RBC_STRENGTH_MAX = 100;
    // Extra Dim maps 0..100 onto a narrower device range (e.g. 25..90), so a step of 2 guarantees
    // the integer device strength changes by at least 1.
    private static final int RBC_STRENGTH_NUDGE_STEP = 2;

    /** Platform backend abstraction for unit testing without Android framework dependencies. */
    public interface Backend {
        boolean isNightDisplayActivated();
        int getNightDisplayColorTemperature();
        int getMinNightDisplayColorTemperature();
        int getMaxNightDisplayColorTemperature();
        void setNightDisplayColorTemperature(int temperature);

        boolean isReduceBrightColorsActivated();
        int getReduceBrightColorsLevel();
        void setReduceBrightColorsStrength(int strength);

        boolean clearSurfaceFlingerColorMatrix();
        void scheduleRestoreStep(Runnable action, long delayMs);
        void cancelScheduledRestore();

        void logDebug(String message);
        void logWarn(String message);
    }

    private final Backend mBackend;
    private final long mRestoreSettleDelayMs;

    private boolean mSuppressed;
    private int mPendingNightTempRestore = NOT_SET;
    private int mLastNudgedNightTemp = NOT_SET;
    private int mPendingRbcStrengthRestore = NOT_SET;
    private int mLastNudgedRbcStrength = NOT_SET;

    public DisplayColorSuppressor(Backend backend, long restoreSettleDelayMs) {
        mBackend = backend;
        mRestoreSettleDelayMs = Math.max(0L, restoreSettleDelayMs);
    }

    public boolean isSuppressed() {
        return mSuppressed;
    }

    /**
     * Immediately clears SurfaceFlinger's global color matrix if Night Light or Extra Dim is
     * currently active. No-op if neither is active.
     */
    public void suppress() {
        // Cancel any in-flight settle timer, but keep pending target values so rapid
        // suppress -> restore -> suppress cycles never drift user settings.
        mBackend.cancelScheduledRestore();

        boolean nightActive = mBackend.isNightDisplayActivated();
        boolean rbcActive = mBackend.isReduceBrightColorsActivated();
        if (!nightActive && !rbcActive) {
            clearPendingNightTemp();
            clearPendingRbcStrength();
            return;
        }

        if (mBackend.clearSurfaceFlingerColorMatrix()) {
            mSuppressed = true;
            mBackend.logDebug("Suppressed display color transforms (night=" + nightActive
                    + ", extraDim=" + rbcActive + ")");
        }
    }

    /**
     * Re-clears SurfaceFlinger's global color matrix while suppressed (guards against an in-flight
     * {@code ColorDisplayService} fade animation overwriting identity before capture).
     */
    public void reassertSuppressed() {
        if (mSuppressed) {
            mBackend.clearSurfaceFlingerColorMatrix();
        }
    }

    /**
     * Restores active display color transforms immediately via {@code ColorDisplayService} if
     * previously suppressed.
     */
    public void restore() {
        if (!mSuppressed) {
            return;
        }
        mSuppressed = false;
        mBackend.cancelScheduledRestore();

        boolean nightActive = mBackend.isNightDisplayActivated();
        boolean rbcActive = mBackend.isReduceBrightColorsActivated();

        if (nightActive) {
            restoreNightDisplay();
            // Flush any interrupted Extra Dim nudge from an earlier cycle so the slider stays exact.
            flushPendingRbcIfUnchanged(rbcActive);
        } else if (rbcActive) {
            clearPendingNightTemp();
            restoreReduceBrightColors();
        } else {
            clearPendingNightTemp();
            clearPendingRbcStrength();
        }
    }

    private void restoreNightDisplay() {
        int current = mBackend.getNightDisplayColorTemperature();
        if (mPendingNightTempRestore != NOT_SET && current == mLastNudgedNightTemp) {
            int target = mPendingNightTempRestore;
            clearPendingNightTemp();
            mBackend.logDebug("Restoring Night Light directly to " + target + "K");
            mBackend.setNightDisplayColorTemperature(target);
            return;
        }
        clearPendingNightTemp();

        int min = mBackend.getMinNightDisplayColorTemperature();
        int max = mBackend.getMaxNightDisplayColorTemperature();
        int nudged = computeNudgedValue(current, min, max, NIGHT_TEMP_NUDGE_STEP);
        if (nudged == current) {
            mBackend.logWarn("Cannot nudge Night Light temp=" + current
                    + " within [" + min + ", " + max + "]");
            return;
        }

        mPendingNightTempRestore = current;
        mLastNudgedNightTemp = nudged;
        mBackend.logDebug("Restoring Night Light via immediate nudge " + current + "K -> "
                + nudged + "K");
        mBackend.setNightDisplayColorTemperature(nudged);

        mBackend.scheduleRestoreStep(() -> {
            if (mSuppressed || mPendingNightTempRestore == NOT_SET) {
                return;
            }
            int restoreTo = mPendingNightTempRestore;
            int expectedNudged = mLastNudgedNightTemp;
            clearPendingNightTemp();
            if (mBackend.isNightDisplayActivated()
                    && mBackend.getNightDisplayColorTemperature() == expectedNudged) {
                mBackend.setNightDisplayColorTemperature(restoreTo);
            }
        }, mRestoreSettleDelayMs);
    }

    private void restoreReduceBrightColors() {
        int current = mBackend.getReduceBrightColorsLevel();
        if (current < RBC_STRENGTH_MIN || current > RBC_STRENGTH_MAX) {
            clearPendingRbcStrength();
            return;
        }

        if (mPendingRbcStrengthRestore != NOT_SET && current == mLastNudgedRbcStrength) {
            int target = mPendingRbcStrengthRestore;
            clearPendingRbcStrength();
            mBackend.logDebug("Restoring Extra Dim directly to " + target + "%");
            mBackend.setReduceBrightColorsStrength(target);
            return;
        }
        clearPendingRbcStrength();

        int nudged = computeNudgedValue(
                current, RBC_STRENGTH_MIN, RBC_STRENGTH_MAX, RBC_STRENGTH_NUDGE_STEP);
        if (nudged == current) {
            return;
        }

        mPendingRbcStrengthRestore = current;
        mLastNudgedRbcStrength = nudged;
        mBackend.logDebug("Restoring Extra Dim via immediate nudge " + current + "% -> "
                + nudged + "%");
        mBackend.setReduceBrightColorsStrength(nudged);

        mBackend.scheduleRestoreStep(() -> {
            if (mSuppressed || mPendingRbcStrengthRestore == NOT_SET) {
                return;
            }
            int restoreTo = mPendingRbcStrengthRestore;
            int expectedNudged = mLastNudgedRbcStrength;
            clearPendingRbcStrength();
            if (mBackend.isReduceBrightColorsActivated()
                    && mBackend.getReduceBrightColorsLevel() == expectedNudged) {
                mBackend.setReduceBrightColorsStrength(restoreTo);
            }
        }, mRestoreSettleDelayMs);
    }

    private void flushPendingRbcIfUnchanged(boolean rbcActive) {
        if (mPendingRbcStrengthRestore == NOT_SET) {
            return;
        }
        int target = mPendingRbcStrengthRestore;
        int expectedNudged = mLastNudgedRbcStrength;
        clearPendingRbcStrength();
        if (rbcActive && mBackend.getReduceBrightColorsLevel() == expectedNudged) {
            mBackend.setReduceBrightColorsStrength(target);
        }
    }

    private void clearPendingNightTemp() {
        mPendingNightTempRestore = NOT_SET;
        mLastNudgedNightTemp = NOT_SET;
    }

    private void clearPendingRbcStrength() {
        mPendingRbcStrengthRestore = NOT_SET;
        mLastNudgedRbcStrength = NOT_SET;
    }

    /**
     * Picks a nearby distinct value within {@code [min, max]} for triggering an immediate
     * {@code DisplayTransformManager} re-push.
     */
    public static int computeNudgedValue(int current, int min, int max, int step) {
        if (max <= min || step <= 0) {
            return current;
        }
        int clamped = Math.max(min, Math.min(max, current));
        if (clamped + step <= max) {
            return clamped + step;
        }
        if (clamped - step >= min) {
            return clamped - step;
        }
        return clamped == max ? min : max;
    }
}
