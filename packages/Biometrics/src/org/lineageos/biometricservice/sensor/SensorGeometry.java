/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

/**
 * Pure optical fingerprint sensor geometry, rotation transforms, and light-color parsing.
 *
 * <p>Framework-free so it can run in host-side unit tests.
 */
public final class SensorGeometry {
    // Matches android.view.Surface.ROTATION_* constants.
    public static final int ROTATION_0 = 0;
    public static final int ROTATION_90 = 1;
    public static final int ROTATION_180 = 2;
    public static final int ROTATION_270 = 3;

    public static final int COLOR_WHITE = 0xFFFFFFFF;

    public final int sensorX;
    public final int sensorY;
    public final int sensorRadius;
    public final int sensorImageSize;
    public final String lightColor;

    public SensorGeometry(int x, int y, int radius, int imageSize, String lightColor) {
        this.sensorX = x;
        this.sensorY = y;
        this.sensorRadius = radius;
        this.sensorImageSize = imageSize > 0 ? imageSize : radius * 2;
        this.lightColor =
                (lightColor != null && !lightColor.trim().isEmpty()) ? lightColor.trim() : "FFFFFF";
    }

    /** Builds fallback sensor geometry from typical physical metrics. */
    public static SensorGeometry createDefault(
            int displayWidth, int displayHeight, float xdpi, String lightColor) {
        double mmToPx = (xdpi > 0.0f) ? (xdpi / 25.4) : (420.0 / 25.4);
        int sensorX = displayWidth / 2;
        int sensorY = (int) (displayHeight - (14.31 * mmToPx) - ((9.10 / 2.0) * mmToPx));
        int imageSize = (int) (12.00 * mmToPx);
        int radius = imageSize / 2;
        return new SensorGeometry(sensorX, sensorY, radius, imageSize, lightColor);
    }

    /**
     * Returns {@code {x, y}} for the top-left corner of the sensor illumination bounding box in
     * the given display dimensions and surface rotation.
     */
    public int[] getImageTopLeft(int displayWidth, int displayHeight, int rotation) {
        int half = sensorImageSize / 2;
        int x;
        int y;

        switch (rotation) {
            case ROTATION_90:
                x = sensorY - half;
                y = displayHeight - sensorX - half;
                break;
            case ROTATION_180:
                x = displayWidth - sensorX - half;
                y = displayHeight - sensorY - half;
                break;
            case ROTATION_270:
                x = displayWidth - sensorY - half;
                y = sensorX - half;
                break;
            case ROTATION_0:
            default:
                x = sensorX - half;
                y = sensorY - half;
                break;
        }
        return new int[] {x, y};
    }

    /** Parses a 6- or 8-digit hex color string (with optional {@code #} or {@code 0x}) to ARGB. */
    public static int parseLightColorArgb(String colorStr) {
        if (colorStr != null && !colorStr.trim().isEmpty()) {
            try {
                String hex = colorStr.trim();
                if (hex.startsWith("#")) {
                    hex = hex.substring(1);
                } else if (hex.startsWith("0x") || hex.startsWith("0X")) {
                    hex = hex.substring(2);
                }
                if (hex.length() == 6) {
                    hex = "FF" + hex;
                }
                if (hex.length() == 8) {
                    return (int) Long.parseLong(hex, 16);
                }
            } catch (NumberFormatException ignored) {
            }
        }
        return COLOR_WHITE;
    }
}
