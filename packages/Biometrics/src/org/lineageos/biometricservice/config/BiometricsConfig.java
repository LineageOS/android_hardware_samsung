/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.config;

import android.content.Context;
import android.content.res.Resources;
import android.os.Build;

import org.lineageos.biometricservice.R;

/**
 * Overlay-backed configuration for optical and ultrasonic UDFPS timings, refresh rates,
 * luminance defaults, and sysfs paths.
 */
public final class BiometricsConfig {
    private static final String QCOM_BRIGHTNESS_PATH =
            "/sys/class/backlight/panel0-backlight/brightness";
    private static final String QCOM_MAX_BRIGHTNESS_PATH =
            "/sys/class/backlight/panel0-backlight/max_brightness";
    private static final String SEC_BRIGHTNESS_PATH =
            "/sys/class/lcd/panel/device/backlight/panel/brightness";
    private static final String SEC_MAX_BRIGHTNESS_PATH =
            "/sys/class/lcd/panel/device/backlight/panel/max_brightness";
    private static final String SURFACE_NAME_AUTO = "auto";
    private static final String EXYNOS_SURFACE_OVERRIDE_NAME = "UdfpsControllerOverlay";

    public final String backlightSysfsPath;
    public final String maxBacklightSysfsPath;
    public final String lightSourceSurfaceName;

    public final float maxDimAlpha;
    public final float defaultUdfpsBrightness;
    public final float defaultOpticalNits;
    public final float fallbackGamma;
    public final int defaultBrightness;

    public final float hbmHighRefreshRateThreshold;
    public final float hbmHighRefreshRate;
    public final float hbmLowRefreshRate;
    public final long hbmRefreshRateReleaseTimeoutMs;

    public final boolean disableColorTransformsDuringHbm;
    public final long colorTransformRestoreSettleMs;

    public final long keyguardSessionStartDebounceMs;
    public final long touchDownDeliveryDelayMs;
    public final long touchDownDeliveryDelayTabletHwLsMs;
    public final long touchDownHbmFallbackMs;
    public final long hbmReadyFallbackMs;
    public final long hbmOffVerifyDelayMs;
    public final long screenOffHbmTimeoutMs;
    public final long captureCompleteTouchUpTimeoutMs;
    public final long maxCircleTimeoutMs;
    public final long wakeLockTimeoutMs;
    public final long wakeLockReleaseDebounceMs;

    public final long blackMaskInitialTimeoutMs;
    public final long blackMaskAodExtendMs;
    public final long blackMaskMaxTotalTimeoutMs;

    public final long fodAodFastTimeoutMs;
    public final long fodScreenOffSettleMs;

    public BiometricsConfig(
            String backlightSysfsPath,
            String maxBacklightSysfsPath,
            String lightSourceSurfaceName,
            float maxDimAlpha,
            float defaultUdfpsBrightness,
            float defaultOpticalNits,
            float fallbackGamma,
            int defaultBrightness,
            float hbmHighRefreshRateThreshold,
            float hbmHighRefreshRate,
            float hbmLowRefreshRate,
            long hbmRefreshRateReleaseTimeoutMs,
            boolean disableColorTransformsDuringHbm,
            long colorTransformRestoreSettleMs,
            long keyguardSessionStartDebounceMs,
            long touchDownDeliveryDelayMs,
            long touchDownDeliveryDelayTabletHwLsMs,
            long touchDownHbmFallbackMs,
            long hbmReadyFallbackMs,
            long hbmOffVerifyDelayMs,
            long screenOffHbmTimeoutMs,
            long captureCompleteTouchUpTimeoutMs,
            long maxCircleTimeoutMs,
            long wakeLockTimeoutMs,
            long wakeLockReleaseDebounceMs,
            long blackMaskInitialTimeoutMs,
            long blackMaskAodExtendMs,
            long blackMaskMaxTotalTimeoutMs,
            long fodAodFastTimeoutMs,
            long fodScreenOffSettleMs) {
        this.backlightSysfsPath = backlightSysfsPath;
        this.maxBacklightSysfsPath = maxBacklightSysfsPath;
        this.lightSourceSurfaceName = lightSourceSurfaceName;
        this.maxDimAlpha = maxDimAlpha;
        this.defaultUdfpsBrightness = defaultUdfpsBrightness;
        this.defaultOpticalNits = defaultOpticalNits;
        this.fallbackGamma = fallbackGamma;
        this.defaultBrightness = defaultBrightness;
        this.hbmHighRefreshRateThreshold = hbmHighRefreshRateThreshold;
        this.hbmHighRefreshRate = hbmHighRefreshRate;
        this.hbmLowRefreshRate = hbmLowRefreshRate;
        this.hbmRefreshRateReleaseTimeoutMs = hbmRefreshRateReleaseTimeoutMs;
        this.disableColorTransformsDuringHbm = disableColorTransformsDuringHbm;
        this.colorTransformRestoreSettleMs = colorTransformRestoreSettleMs;
        this.keyguardSessionStartDebounceMs = keyguardSessionStartDebounceMs;
        this.touchDownDeliveryDelayMs = touchDownDeliveryDelayMs;
        this.touchDownDeliveryDelayTabletHwLsMs = touchDownDeliveryDelayTabletHwLsMs;
        this.touchDownHbmFallbackMs = touchDownHbmFallbackMs;
        this.hbmReadyFallbackMs = hbmReadyFallbackMs;
        this.hbmOffVerifyDelayMs = hbmOffVerifyDelayMs;
        this.screenOffHbmTimeoutMs = screenOffHbmTimeoutMs;
        this.captureCompleteTouchUpTimeoutMs = captureCompleteTouchUpTimeoutMs;
        this.maxCircleTimeoutMs = maxCircleTimeoutMs;
        this.wakeLockTimeoutMs = wakeLockTimeoutMs;
        this.wakeLockReleaseDebounceMs = wakeLockReleaseDebounceMs;
        this.blackMaskInitialTimeoutMs = blackMaskInitialTimeoutMs;
        this.blackMaskAodExtendMs = blackMaskAodExtendMs;
        this.blackMaskMaxTotalTimeoutMs = blackMaskMaxTotalTimeoutMs;
        this.fodAodFastTimeoutMs = fodAodFastTimeoutMs;
        this.fodScreenOffSettleMs = fodScreenOffSettleMs;
    }

    /** Loads configuration from package resources (respecting device RRO/overlays). */
    public static BiometricsConfig fromContext(Context context) {
        Resources res = context.getResources();
        boolean isQcom = "qcom".equals(Build.HARDWARE);

        String blPath = res.getString(R.string.config_backlightSysfsPath).trim();
        if (blPath.isEmpty()) {
            blPath = isQcom ? QCOM_BRIGHTNESS_PATH : SEC_BRIGHTNESS_PATH;
        }
        String maxBlPath = res.getString(R.string.config_maxBacklightSysfsPath).trim();
        if (maxBlPath.isEmpty()) {
            maxBlPath = isQcom ? QCOM_MAX_BRIGHTNESS_PATH : SEC_MAX_BRIGHTNESS_PATH;
        }
        String lightSurfaceName = res.getString(R.string.config_lightSourceSurfaceName).trim();
        if (SURFACE_NAME_AUTO.equals(lightSurfaceName)) {
            lightSurfaceName = isQcom ? "" : EXYNOS_SURFACE_OVERRIDE_NAME;
        }

        return new BiometricsConfig(
                blPath,
                maxBlPath,
                lightSurfaceName,
                res.getFloat(R.dimen.config_opticalMaxDimAlpha),
                res.getFloat(R.dimen.config_opticalDefaultUdfpsBrightness),
                res.getFloat(R.dimen.config_opticalDefaultTargetNits),
                res.getFloat(R.dimen.config_opticalFallbackGamma),
                res.getInteger(R.integer.config_opticalDefaultBrightness),
                res.getFloat(R.dimen.config_hbmHighRefreshRateThreshold),
                res.getFloat(R.dimen.config_hbmHighRefreshRate),
                res.getFloat(R.dimen.config_hbmLowRefreshRate),
                res.getInteger(R.integer.config_hbmRefreshRateReleaseTimeoutMs),
                res.getBoolean(R.bool.config_disableColorTransformsDuringHbm),
                res.getInteger(R.integer.config_colorTransformRestoreSettleMs),
                res.getInteger(R.integer.config_keyguardSessionStartDebounceMs),
                res.getInteger(R.integer.config_touchDownDeliveryDelayMs),
                res.getInteger(R.integer.config_touchDownDeliveryDelayTabletHwLsMs),
                res.getInteger(R.integer.config_touchDownHbmFallbackMs),
                res.getInteger(R.integer.config_hbmReadyFallbackMs),
                res.getInteger(R.integer.config_hbmOffVerifyDelayMs),
                res.getInteger(R.integer.config_screenOffHbmTimeoutMs),
                res.getInteger(R.integer.config_captureCompleteTouchUpTimeoutMs),
                res.getInteger(R.integer.config_maxCircleTimeoutMs),
                res.getInteger(R.integer.config_wakeLockTimeoutMs),
                res.getInteger(R.integer.config_wakeLockReleaseDebounceMs),
                res.getInteger(R.integer.config_blackMaskInitialTimeoutMs),
                res.getInteger(R.integer.config_blackMaskAodExtendMs),
                res.getInteger(R.integer.config_blackMaskMaxTotalTimeoutMs),
                res.getInteger(R.integer.config_fodAodFastTimeoutMs),
                res.getInteger(R.integer.config_fodScreenOffSettleMs));
    }

    /** Creates a config with stock default values (useful in unit tests). */
    public static BiometricsConfig defaults() {
        return new BiometricsConfig(
                QCOM_BRIGHTNESS_PATH,
                QCOM_MAX_BRIGHTNESS_PATH,
                "",
                0.93f,
                319.0f,
                525.0f,
                1.85f,
                127,
                90.0f,
                120.0f,
                60.0f,
                350L,
                true,
                50L,
                50L,
                34L,
                66L,
                500L,
                150L,
                300L,
                10_000L,
                1_000L,
                1_500L,
                11_000L,
                1_500L,
                70L,
                35L,
                350L,
                5_000L,
                500L);
    }
}
