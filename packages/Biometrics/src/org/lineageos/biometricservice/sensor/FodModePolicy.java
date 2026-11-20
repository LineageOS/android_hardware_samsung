/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

/**
 * Pure policy mapping display power state, interactivity, biometric activity, and the
 * {@code screen_off_udfps_enabled} setting to touchscreen FoD modes and icon visibility.
 *
 * <p>Framework-free so it can run in host-side unit tests.
 */
public final class FodModePolicy {
    // Matches android.view.Display.STATE_* integer values.
    public static final int DISPLAY_STATE_UNKNOWN = 0;
    public static final int DISPLAY_STATE_OFF = 1;
    public static final int DISPLAY_STATE_ON = 2;
    public static final int DISPLAY_STATE_DOZE = 3;
    public static final int DISPLAY_STATE_DOZE_SUSPEND = 4;
    public static final int DISPLAY_STATE_VR = 5;

    /** Touchscreen FoD mode sent via {@code ISehFingerprint.setFodEnable(int)}. */
    public enum FodMode {
        DISABLED(0),
        SCREEN_ON_FAST(1),
        AOD_STRICT(2),
        AOD_FAST(3);

        public final int halMode;

        FodMode(int halMode) {
            this.halMode = halMode;
        }

        public boolean isAodArmed() {
            return this == AOD_STRICT || this == AOD_FAST;
        }
    }

    private FodModePolicy() {}

    /** Computes the desired FoD mode for the current system state. */
    public static FodMode computeDesiredMode(int displayState, boolean interactive,
            boolean biometricActive, boolean screenOffUdfpsEnabled) {
        if (!biometricActive) {
            return FodMode.DISABLED;
        }
        switch (displayState) {
            case DISPLAY_STATE_ON:
            case DISPLAY_STATE_VR:
                return interactive ? FodMode.SCREEN_ON_FAST : FodMode.AOD_STRICT;

            case DISPLAY_STATE_DOZE:
            case DISPLAY_STATE_DOZE_SUSPEND:
                return FodMode.AOD_STRICT;

            case DISPLAY_STATE_OFF:
                return screenOffUdfpsEnabled ? FodMode.AOD_STRICT : FodMode.DISABLED;

            case DISPLAY_STATE_UNKNOWN:
            default:
                return FodMode.DISABLED;
        }
    }

    /**
     * Resolves the next FoD mode during state re-evaluation.
     *
     * <p>Only the AoD-fast timeout moves {@link FodMode#AOD_FAST} back to
     * {@link FodMode#AOD_STRICT}; normal re-evaluations hold {@code AOD_FAST}.
     */
    public static FodMode resolveEvaluation(FodMode currentMode, FodMode desiredMode) {
        if (currentMode == FodMode.AOD_FAST && desiredMode == FodMode.AOD_STRICT) {
            return FodMode.AOD_FAST;
        }
        return desiredMode;
    }

    /** Computes whether the TSP driver should treat the FoD icon as visible. */
    public static boolean computeIconVisible(
            int displayState, boolean biometricActive, FodMode currentMode) {
        if (!biometricActive) {
            return false;
        }
        if (currentMode == FodMode.AOD_FAST) {
            return true;
        }
        switch (displayState) {
            case DISPLAY_STATE_ON:
            case DISPLAY_STATE_VR:
            case DISPLAY_STATE_DOZE:
            case DISPLAY_STATE_DOZE_SUSPEND:
                return true;

            case DISPLAY_STATE_OFF:
            case DISPLAY_STATE_UNKNOWN:
            default:
                return false;
        }
    }
}
