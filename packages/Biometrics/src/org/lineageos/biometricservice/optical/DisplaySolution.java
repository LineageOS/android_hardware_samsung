/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.optical;

import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Environment;
import android.util.Log;
import android.util.Xml;
import android.view.Display;
import android.view.DisplayAddress;

import org.lineageos.biometricservice.R;
import org.lineageos.biometricservice.config.BiometricsConfig;
import org.lineageos.biometricservice.framework.DisplayBrightnessMonitor;
import org.lineageos.biometricservice.hal.SehFingerprintClient;
import org.xmlpull.v1.XmlPullParser;
import org.xmlpull.v1.XmlPullParserException;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

/**
 * Loads the device's panel luminance LUT (from display device config or resources) and delegates
 * dimming alpha, luminance interpolation, and AOD bucket calculations to {@link AlphaCalculator}.
 */
public class DisplaySolution {
    private static final String TAG = "SB_DisplaySolution";

    private final AlphaCalculator mCalculator;

    public DisplaySolution(Context context) {
        this(context, BiometricsConfig.fromContext(context));
    }

    public DisplaySolution(Context context, BiometricsConfig config) {
        String[] gammaStrings =
                context.getResources().getStringArray(R.array.config_displaySolutionGammaValue);
        int[] aodValues = context.getResources().getIntArray(R.array.config_aodBrightnessValues);

        float[][] lut = loadDisplayConfigLut(context, config.maxBacklightSysfsPath);
        if (lut == null) {
            lut = loadResourceLut(context);
        }

        float[] blLut = (lut != null) ? lut[0] : null;
        float[] nitsLut = (lut != null) ? lut[1] : null;
        float gamma = (gammaStrings != null && gammaStrings.length > 0)
                ? parseFloatOr(gammaStrings[0], AlphaCalculator.DEFAULT_GAMMA)
                : AlphaCalculator.DEFAULT_GAMMA;

        mCalculator = new AlphaCalculator(
                blLut,
                nitsLut,
                gamma,
                aodValues,
                config.maxDimAlpha,
                config.fallbackGamma,
                config.defaultUdfpsBrightness,
                config.defaultOpticalNits);

        Log.i(TAG,
                "Initialized DisplaySolution: lutLen=" + mCalculator.getLutLength()
                        + " maxBacklight=" + mCalculator.getMaxBacklight()
                        + " gamma=" + mCalculator.getGamma()
                        + " aodBuckets=" + mCalculator.getAodBucketCount());
    }

    public DisplaySolution(AlphaCalculator calculator) {
        mCalculator = calculator;
    }

    public float getMaxBacklight() { return mCalculator.getMaxBacklight(); }

    public float getAlphaMaskLevel(
            float currentBrightness, float fingerPrintBrightness, float brCtrl) {
        return mCalculator.getAlphaMaskLevel(currentBrightness, fingerPrintBrightness, brCtrl);
    }

    public float calculateAlphaBlendingValue(
            float currentBrightness, float fingerPrintBrightness, float brCtrl) {
        return mCalculator.calculateAlphaBlendingValue(
                currentBrightness, fingerPrintBrightness, brCtrl);
    }

    public float getNitsForBacklight(float backlight) {
        return mCalculator.getNitsForBacklight(backlight);
    }

    public float getFingerPrintBacklightValue(int requiredNits) {
        return mCalculator.getFingerPrintBacklightValue(requiredNits);
    }

    public float getAodBacklightValue(float rawBrightness) {
        return mCalculator.getAodBacklightValue(rawBrightness);
    }

    public float getUdfpsBrightness() {
        return getUdfpsBrightness(SehFingerprintClient.getTargetNits());
    }

    public float getUdfpsBrightness(int targetNits) {
        float bl = mCalculator.resolveUdfpsBrightness(targetNits);
        Log.i(TAG, "Resolved UDFPS brightness (targetNits=" + targetNits + ") -> backlight " + bl);
        return bl;
    }

    // ---- LUT loading ----

    private static float[][] loadResourceLut(Context context) {
        String[] blStrings = context.getResources().getStringArray(
                R.array.config_screenBrightnessBacklightValue);
        String[] nitsStrings =
                context.getResources().getStringArray(R.array.config_screenBrightnessNitsValue);
        int len = (blStrings != null && nitsStrings != null)
                ? Math.min(blStrings.length, nitsStrings.length)
                : 0;
        if (len < 2) {
            return null;
        }

        float[][] lut = new float[2][len];
        for (int i = 0; i < len; i++) {
            lut[0][i] = parseFloatOr(blStrings[i], i);
            lut[1][i] = parseFloatOr(nitsStrings[i], -1.0f);
        }
        return lut;
    }

    private static final long STABLE_DISPLAY_ID_FLAG = 1L << 62;

    private static float[][] loadDisplayConfigLut(Context context, String maxBacklightSysfsPath) {
        DisplayManager dm = context.getSystemService(DisplayManager.class);
        Display display = dm != null ? dm.getDisplay(Display.DEFAULT_DISPLAY) : null;
        DisplayAddress address = display != null ? display.getAddress() : null;
        if (address == null) {
            Log.w(TAG, "Default display or DisplayAddress is null; cannot load displayconfig LUT");
            return null;
        }

        long physicalDisplayId = address.getPhysicalDisplayId();
        int port = address.getPort();
        if (physicalDisplayId == DisplayAddress.INVALID_DISPLAY_ID
                && port == DisplayAddress.INVALID_PORT) {
            Log.w(TAG, "Non-physical display address (" + address + "); skipping displayconfig");
            return null;
        }

        int maxBacklight = DisplayBrightnessMonitor.readIntFromFile(maxBacklightSysfsPath);
        if (maxBacklight <= 0) {
            Log.w(TAG, "Failed to read max backlight from " + maxBacklightSysfsPath
                    + "; cannot scale displayconfig LUT");
            return null;
        }

        List<String> fileNames = new ArrayList<>();
        if (physicalDisplayId != DisplayAddress.INVALID_DISPLAY_ID) {
            fileNames.add(String.format(Locale.ROOT, "display_id_%d.xml", physicalDisplayId));
            long withoutStableFlag = physicalDisplayId & ~STABLE_DISPLAY_ID_FLAG;
            if (withoutStableFlag != physicalDisplayId) {
                fileNames.add(String.format(Locale.ROOT, "display_%d.xml", withoutStableFlag));
            }
        }
        if (port != DisplayAddress.INVALID_PORT) {
            fileNames.add(String.format(Locale.ROOT, "display_port_%d.xml", port));
        }
        fileNames.add("default.xml");

        File[] dirs = {Environment.getProductDirectory(), Environment.getVendorDirectory()};

        for (File dir : dirs) {
            for (String fileName : fileNames) {
                File file = new File(dir, "etc/displayconfig/" + fileName);
                if (!file.exists()) {
                    continue;
                }
                float[][] lut = parseScreenBrightnessMap(file, maxBacklight);
                if (lut != null) {
                    Log.i(TAG, "Loaded " + lut[0].length + " LUT points from " + file);
                    return lut;
                }
            }
        }
        Log.w(TAG, "No matching displayconfig XML with screenBrightnessMap found for " + address);
        return null;
    }

    private static float[][] parseScreenBrightnessMap(File file, int maxBacklight) {
        List<float[]> points = new ArrayList<>();
        try (InputStream in = new FileInputStream(file)) {
            XmlPullParser parser = Xml.newPullParser();
            parser.setInput(in, null);

            boolean inMap = false;
            float value = Float.NaN;
            float nits = Float.NaN;
            String tag = null;
            for (int type = parser.getEventType(); type != XmlPullParser.END_DOCUMENT;
                    type = parser.next()) {
                if (type == XmlPullParser.START_TAG) {
                    tag = parser.getName();
                    if ("screenBrightnessMap".equals(tag)) {
                        inMap = true;
                    } else if (inMap && "point".equals(tag)) {
                        value = Float.NaN;
                        nits = Float.NaN;
                    }
                } else if (type == XmlPullParser.TEXT && inMap && tag != null) {
                    if ("value".equals(tag)) {
                        value = parseFloatOr(parser.getText(), Float.NaN);
                    } else if ("nits".equals(tag)) {
                        nits = parseFloatOr(parser.getText(), Float.NaN);
                    }
                } else if (type == XmlPullParser.END_TAG) {
                    String name = parser.getName();
                    if ("screenBrightnessMap".equals(name)) {
                        break;
                    } else if (inMap && "point".equals(name)
                            && !Float.isNaN(value) && !Float.isNaN(nits)) {
                        points.add(new float[] {value * maxBacklight, nits});
                    }
                    tag = null;
                }
            }
        } catch (IOException | XmlPullParserException e) {
            Log.w(TAG, "Failed to parse " + file, e);
            return null;
        }

        if (points.size() < 2) {
            return null;
        }

        float[][] lut = new float[2][points.size()];
        for (int i = 0; i < points.size(); i++) {
            lut[0][i] = points.get(i)[0];
            lut[1][i] = points.get(i)[1];
        }
        return lut;
    }

    private static float parseFloatOr(String s, float fallback) {
        if (s == null)
            return fallback;
        try {
            return Float.parseFloat(s.trim());
        } catch (NumberFormatException e) {
            return fallback;
        }
    }
}
