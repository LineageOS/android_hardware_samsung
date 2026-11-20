/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.sensor;

import android.graphics.Point;
import android.util.Log;

/**
 * Optical fingerprint sensor geometry in display coordinates, delegating pure coordinate
 * transforms and color parsing to {@link SensorGeometry}.
 */
public class FingerprintSensorInfo {
    private static final String TAG = "SB_SensorInfo";

    private final SensorGeometry mGeometry;

    /** Sensor center coordinates in natural (portrait) display orientation. */
    public final int sensorX;
    public final int sensorY;
    public final int sensorRadius;
    public final int sensorImageSize;
    public final String lightColor;

    public FingerprintSensorInfo(int x, int y, int radius, int imageSize) {
        this(x, y, radius, imageSize, null);
    }

    public FingerprintSensorInfo(int x, int y, int radius, int imageSize, String lightColor) {
        this(new SensorGeometry(x, y, radius, imageSize, lightColor));
    }

    private FingerprintSensorInfo(SensorGeometry geometry) {
        mGeometry = geometry;
        sensorX = geometry.sensorX;
        sensorY = geometry.sensorY;
        sensorRadius = geometry.sensorRadius;
        sensorImageSize = geometry.sensorImageSize;
        lightColor = geometry.lightColor;
        Log.i(TAG,
                "sensor centre=(" + sensorX + "," + sensorY + ") radius=" + sensorRadius
                        + " imageSize=" + sensorImageSize + " lightColor=" + lightColor);
    }

    public static FingerprintSensorInfo createDefault(
            int displayWidth, int displayHeight, float xdpi) {
        return createDefault(displayWidth, displayHeight, xdpi, null);
    }

    public static FingerprintSensorInfo createDefault(
            int displayWidth, int displayHeight, float xdpi, String lightColor) {
        SensorGeometry geometry =
                SensorGeometry.createDefault(displayWidth, displayHeight, xdpi, lightColor);
        Log.w(TAG,
                "Using default sensor geometry: centre=(" + geometry.sensorX + ","
                        + geometry.sensorY + ") radius=" + geometry.sensorRadius);
        return new FingerprintSensorInfo(geometry);
    }

    public Point getSensorImagePoint(Point displaySize, int rotation) {
        int[] topLeft = mGeometry.getImageTopLeft(displaySize.x, displaySize.y, rotation);
        return new Point(topLeft[0], topLeft[1]);
    }

    public int getLightColorArgb() {
        return SensorGeometry.parseLightColorArgb(lightColor);
    }
}
