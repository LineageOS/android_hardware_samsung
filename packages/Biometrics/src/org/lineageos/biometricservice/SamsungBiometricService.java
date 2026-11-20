/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice;

import android.app.Service;
import android.content.Intent;
import android.content.res.Configuration;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.hardware.fingerprint.FingerprintSensorProperties;
import android.hardware.fingerprint.FingerprintSensorPropertiesInternal;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.IBinder;
import android.os.Looper;
import android.util.Log;
import android.view.Display;

import org.lineageos.biometricservice.config.BiometricsConfig;
import org.lineageos.biometricservice.framework.BioStateListener;
import org.lineageos.biometricservice.framework.DisplayBrightnessMonitor;
import org.lineageos.biometricservice.framework.DisplayStateListener;
import org.lineageos.biometricservice.hal.SehFingerprintClient;
import org.lineageos.biometricservice.sensor.OpticalUdfpsController;
import org.lineageos.biometricservice.sensor.UdfpsModeController;
import org.lineageos.biometricservice.sensor.UltrasonicUdfpsController;

/**
 * Single entry point for both optical and ultrasonic under-display sensors.
 *
 * <p>Owns framework listeners and the {@link SehFingerprintClient} lifecycle, and dispatches all
 * events to an explicit {@link UdfpsModeController} selected from the reported sensor type
 * ({@link OpticalUdfpsController} or {@link UltrasonicUdfpsController}).
 */
public class SamsungBiometricService
        extends Service implements BioStateListener.OnBiometricStateChangedListener,
                                   BioStateListener.OnSensorPropertiesListener,
                                   SehFingerprintClient.Listener {
    private static final String TAG = "SB_Service";

    private final Handler mMain = new Handler(Looper.getMainLooper());

    private HandlerThread mBgThread;
    private Handler mBgHandler;
    private BiometricsConfig mConfig;
    private SehFingerprintClient mClient;
    private DisplayStateListener mDisplayStateListener;
    private BioStateListener mBioStateListener;
    private UdfpsModeController mController;

    private int mBioState;
    private boolean mSensorHandled;
    private boolean mDestroyed;
    private Point mLastDisplaySize;
    private float mLastXDpi;

    // ---- Service lifecycle ----

    @Override
    public void onCreate() {
        super.onCreate();
        Log.i(TAG, "SamsungBiometricService is alive");
        mBgThread = new HandlerThread("SB_BgWorker");
        mBgThread.start();
        mBgHandler = new Handler(mBgThread.getLooper());
        mConfig = BiometricsConfig.fromContext(this);
        DisplayBrightnessMonitor.getInstance().init(this, mConfig);
        mDisplayStateListener = new DisplayStateListener(this);
        mDisplayStateListener.register();
        mClient = new SehFingerprintClient(mMain);
        mClient.setListener(this);
        mClient.connect();
        mBioStateListener = new BioStateListener(this, this, this);
        mBioStateListener.register();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        Log.i(TAG, "SamsungBiometricService is killed");
        mDestroyed = true;
        mMain.removeCallbacksAndMessages(null);
        if (mBioStateListener != null) {
            mBioStateListener.unregister();
            mBioStateListener = null;
        }
        if (mController != null) {
            mController.stop();
            mController = null;
        }
        if (mDisplayStateListener != null) {
            mDisplayStateListener.unregister();
            mDisplayStateListener = null;
        }
        if (mClient != null) {
            mClient.setListener(null);
            mClient.disconnect();
        }
        if (mBgThread != null) {
            mBgThread.quitSafely();
            mBgThread = null;
            mBgHandler = null;
        }
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onConfigurationChanged(Configuration newConfig) {
        super.onConfigurationChanged(newConfig);
        if (mDestroyed || mController == null)
            return;
        DisplayManager dm = getSystemService(DisplayManager.class);
        Display display = dm != null ? dm.getDisplay(Display.DEFAULT_DISPLAY) : null;
        Point screen = Utils.getNaturalDisplaySize(display);
        float xdpi = Utils.getNaturalXDpi(display, getResources().getDisplayMetrics());
        if (mLastDisplaySize != null && mLastDisplaySize.equals(screen)
                && Math.abs(mLastXDpi - xdpi) < 0.01f) {
            return;
        }
        mLastDisplaySize = screen;
        mLastXDpi = xdpi;
        Log.i(TAG, "Display geometry changed: " + screen.x + "x" + screen.y + " xdpi=" + xdpi);
        mController.onDisplayGeometryChanged(screen, xdpi);
    }

    // ---- BioStateListener callbacks (binder threads) ----

    @Override
    public void onBiometricStateChanged(int newState) {
        mMain.post(() -> {
            if (mDestroyed)
                return;
            mBioState = newState;
            if (mController != null) {
                mController.onBiometricStateChanged(mBioState);
            }
        });
    }

    @Override
    public void onAuthenticationAcquired(int acquiredInfo) {
        mMain.post(() -> {
            if (mDestroyed || mController == null)
                return;
            mController.onAuthenticationAcquired(acquiredInfo);
        });
    }

    @Override
    public void onAuthenticationFailed() {
        mMain.post(() -> {
            if (mDestroyed || mController == null)
                return;
            mController.onAuthenticationFailed();
        });
    }

    @Override
    public void onAuthenticationError(int errorCode, String errString) {
        mMain.post(() -> {
            if (mDestroyed || mController == null)
                return;
            mController.onAuthenticationError(errorCode, errString);
        });
    }

    @Override
    public void onAuthenticationSucceeded() {
        mMain.post(() -> {
            if (mDestroyed || mController == null)
                return;
            mController.onAuthenticationSucceeded();
        });
    }

    @Override
    public void onSensorPropertiesAvailable(FingerprintSensorPropertiesInternal props) {
        mMain.post(() -> setupForSensor(props));
    }

    // ---- SehFingerprintClient.Listener (main thread) ----

    @Override
    public void onConnected() {
        if (mDestroyed || mController == null)
            return;
        mController.onConnected();
    }

    @Override
    public void onDisconnected() {
        if (mDestroyed || mController == null)
            return;
        mController.onDisconnected();
    }

    @Override
    public void onFingerDown(int x, int y) {
        if (mDestroyed || mController == null)
            return;
        mController.onFingerDown(x, y);
    }

    @Override
    public void onFingerUp() {
        if (mDestroyed || mController == null)
            return;
        mController.onFingerUp();
    }

    @Override
    public void onOpticalCaptureStarted() {
        if (mDestroyed || mController == null)
            return;
        mController.onOpticalCaptureStarted();
    }

    @Override
    public void onOpticalCaptureFinished() {
        if (mDestroyed || mController == null)
            return;
        mController.onOpticalCaptureFinished();
    }

    @Override
    public void onHbmChanged(boolean enabled) {
        if (mDestroyed || mController == null)
            return;
        mController.onHbmChanged(enabled);
    }

    // ---- Sensor initialization (main thread) ----

    private void setupForSensor(FingerprintSensorPropertiesInternal props) {
        if (mDestroyed || mSensorHandled)
            return;
        mSensorHandled = true;

        int type = props.sensorType;
        Log.i(TAG, "Sensor id=" + props.sensorId + " type=" + type);

        DisplayManager dm = getSystemService(DisplayManager.class);
        Display display = dm != null ? dm.getDisplay(Display.DEFAULT_DISPLAY) : null;
        Point screen = Utils.getNaturalDisplaySize(display);
        float xdpi = Utils.getNaturalXDpi(display, getResources().getDisplayMetrics());
        mLastDisplaySize = screen;
        mLastXDpi = xdpi;

        if (type == FingerprintSensorProperties.TYPE_UDFPS_OPTICAL) {
            mController = new OpticalUdfpsController(
                    this, mClient, mMain, mBgHandler, mDisplayStateListener, mConfig, screen, xdpi);
        } else if (type == FingerprintSensorProperties.TYPE_UDFPS_ULTRASONIC) {
            mController = new UltrasonicUdfpsController(
                    this, mClient, mMain, mBgHandler, mDisplayStateListener, mConfig, screen, xdpi);
        } else {
            Log.i(TAG, "Not an under-display sensor, nothing to do");
            mClient.setListener(null);
            mClient.disconnect();
            return;
        }

        mController.start();
        // The state listener is registered right after this callback; replay anything we have.
        mController.onBiometricStateChanged(mBioState);
    }
}
