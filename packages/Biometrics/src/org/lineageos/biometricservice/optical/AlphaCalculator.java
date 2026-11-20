/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

/**
 * Pure optical UDFPS luminance interpolation, dimming alpha calculation, and AOD brightness
 * quantization logic.
 *
 * <p>Framework-free so it can run in host-side unit tests.
 */
public final class AlphaCalculator {
    public static final float DEFAULT_GAMMA = 2.2f;
    public static final float DEFAULT_MAX_BACKLIGHT = 255.0f;

    private final float[] mBacklightLut;
    private final float[] mNitsLut;
    private final float mGamma;
    private final float mMaxBacklight;
    private final int[] mAodBrightnessValues;
    private final float mMaxAlpha;
    private final float mFallbackGamma;
    private final float mDefaultUdfpsBrightness;
    private final float mDefaultOpticalNits;

    public AlphaCalculator(
            float[] backlightLut,
            float[] nitsLut,
            float gamma,
            int[] aodBrightnessValues,
            float maxAlpha,
            float fallbackGamma,
            float defaultUdfpsBrightness,
            float defaultOpticalNits) {
        int len = (backlightLut != null && nitsLut != null)
                ? Math.min(backlightLut.length, nitsLut.length)
                : 0;
        if (len > 1) {
            mBacklightLut = new float[len];
            mNitsLut = new float[len];
            System.arraycopy(backlightLut, 0, mBacklightLut, 0, len);
            System.arraycopy(nitsLut, 0, mNitsLut, 0, len);
            float lastBl = mBacklightLut[len - 1];
            mMaxBacklight = lastBl > 0.0f ? lastBl : DEFAULT_MAX_BACKLIGHT;
        } else {
            mBacklightLut = new float[0];
            mNitsLut = new float[0];
            mMaxBacklight = DEFAULT_MAX_BACKLIGHT;
        }

        mGamma = gamma > 0.0f ? gamma : DEFAULT_GAMMA;
        if (aodBrightnessValues != null && aodBrightnessValues.length >= 2) {
            mAodBrightnessValues = new int[aodBrightnessValues.length];
            System.arraycopy(
                    aodBrightnessValues, 0, mAodBrightnessValues, 0, aodBrightnessValues.length);
        } else {
            mAodBrightnessValues = null;
        }
        mMaxAlpha = maxAlpha;
        mFallbackGamma = fallbackGamma > 0.0f ? fallbackGamma : 1.85f;
        mDefaultUdfpsBrightness = defaultUdfpsBrightness;
        mDefaultOpticalNits = defaultOpticalNits;
    }

    public int getLutLength() { return mBacklightLut.length; }

    public float getGamma() { return mGamma; }

    public float getMaxBacklight() { return mMaxBacklight; }

    public int getAodBucketCount() {
        return mAodBrightnessValues != null ? mAodBrightnessValues.length : 0;
    }

    /**
     * Computes compensating dim-layer alpha in {@code [0.0f, maxAlpha]} for the given current
     * backlight level and optical HBM target backlight level.
     */
    public float getAlphaMaskLevel(
            float currentBrightness, float fingerPrintBrightness, float brCtrl) {
        float alpha = calculateAlphaBlendingValue(currentBrightness, fingerPrintBrightness, brCtrl);
        return Math.min(mMaxAlpha, Math.max(0.0f, alpha));
    }

    public float calculateAlphaBlendingValue(
            float currentBrightness, float fingerPrintBrightness, float brCtrl) {
        float currentNits = getNitsForBacklight(currentBrightness);
        float targetNits = getNitsForBacklight(fingerPrintBrightness);

        if (currentNits > 0.0f && targetNits > 0.0f) {
            float ratio = (currentNits * brCtrl) / targetNits;
            if (ratio >= 1.0f) {
                return 0.0f;
            }
            return (float) (1.0d - Math.pow(ratio, 1.0d / mGamma));
        }

        // Fallback piecewise luminance estimate when no panel LUT is configured.
        float b = Math.max(0.0f, currentBrightness);
        float linear = 1.644f * b;
        float corr;
        if (b <= 128.0f) {
            corr = 0.23f * b - 2.0f;
        } else if (b <= 255.0f) {
            corr = (255.0f - b) * 0.215f;
        } else {
            corr = 0.0f;
        }
        float estNit = Math.max(0.0f, linear - corr);
        float hbmNit = targetNits > 0.0f ? targetNits : mDefaultOpticalNits;
        if (estNit >= hbmNit) {
            return 0.0f;
        }
        return (float) (1.0d - Math.pow(estNit / hbmNit, 1.0d / mFallbackGamma));
    }

    /**
     * Piecewise-linear lookup of panel nits for a given backlight value in the LUT.
     * Returns {@code -1.0f} if the LUT is unconfigured.
     */
    public float getNitsForBacklight(float backlight) {
        int len = mBacklightLut.length;
        if (len < 2) {
            return -1.0f;
        }

        if (backlight <= mBacklightLut[0]) {
            return mNitsLut[0];
        }
        if (backlight >= mBacklightLut[len - 1]) {
            return mNitsLut[len - 1];
        }

        int lo = 0;
        int hi = len - 1;
        while (lo + 1 < hi) {
            int mid = (lo + hi) >>> 1;
            if (mBacklightLut[mid] <= backlight) {
                lo = mid;
            } else {
                hi = mid;
            }
        }

        float bl0 = mBacklightLut[lo];
        float bl1 = mBacklightLut[hi];
        float n0 = mNitsLut[lo];
        float n1 = mNitsLut[hi];
        if (bl1 <= bl0) {
            return n0;
        }
        float t = (backlight - bl0) / (bl1 - bl0);
        return n0 + t * (n1 - n0);
    }

    /**
     * Finds the lowest backlight value in the LUT whose luminance is at least {@code requiredNits}.
     */
    public float getFingerPrintBacklightValue(int requiredNits) {
        for (int i = 0; i < mNitsLut.length; i++) {
            if (mNitsLut[i] >= 0.0f && requiredNits <= Math.round(mNitsLut[i])) {
                return mBacklightLut[i];
            }
        }
        return -1.0f;
    }

    /**
     * Quantizes raw brightness into discrete AOD luminance buckets (2, 10, 30, 60 nits) and
     * returns the corresponding LUT backlight value.
     */
    public float getAodBacklightValue(float rawBrightness) {
        int nitBucket = 2;
        if (mAodBrightnessValues != null) {
            for (int idx = mAodBrightnessValues.length - 1; idx >= 0; idx--) {
                if (idx == 0) {
                    nitBucket = 2;
                    break;
                }
                int threshold = mAodBrightnessValues[idx];
                if (threshold > 0 && rawBrightness >= threshold) {
                    if (idx == 1) {
                        nitBucket = 10;
                    } else if (idx == 2) {
                        nitBucket = 30;
                    } else {
                        nitBucket = 60;
                    }
                    break;
                }
            }
        } else {
            nitBucket = rawBrightness > 90.0f ? 60 : 2;
        }

        float bl = getFingerPrintBacklightValue(nitBucket);
        return bl >= 0.0f ? bl : rawBrightness;
    }

    /**
     * Resolves the target optical UDFPS backlight level for an explicit {@code targetNits} value,
     * falling back to configured optical defaults.
     */
    public float resolveUdfpsBrightness(int targetNits) {
        if (targetNits > 0) {
            float bl = getFingerPrintBacklightValue(targetNits);
            if (bl > 0.0f) {
                return bl;
            }
        }

        float defaultNitsBl = getFingerPrintBacklightValue(Math.round(mDefaultOpticalNits));
        if (defaultNitsBl > 0.0f) {
            return defaultNitsBl;
        }

        return mDefaultUdfpsBrightness;
    }
}
