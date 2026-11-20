/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.biometricservice.framework;

import android.app.KeyguardManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.hardware.display.DisplayManager;
import android.os.Handler;
import android.os.Looper;
import android.os.PowerManager;
import android.util.Log;
import android.view.Display;

import java.util.List;
import java.util.concurrent.CopyOnWriteArrayList;

/**
 * Shared system monitor for default display power states, interactivity, screen broadcasts,
 * and keyguard lock state.
 */
public class DisplayStateListener implements DisplayManager.DisplayListener {
    private static final String TAG = "SB_DisplayStateListener";

    public static final int STATE_UNKNOWN = Display.STATE_UNKNOWN;
    public static final int STATE_OFF = Display.STATE_OFF;
    public static final int STATE_ON = Display.STATE_ON;
    public static final int STATE_DOZE = Display.STATE_DOZE;
    public static final int STATE_DOZE_SUSPEND = Display.STATE_DOZE_SUSPEND;

    public interface OnDisplayStateChangedListener {
        void onDisplayStateChanged(int displayState);
        default void onScreenBroadcast(String action) {}
        default void onKeyguardLockedChanged(boolean isKeyguardLocked) {}
    }

    private final Context mContext;
    private final DisplayManager mDisplayManager;
    private final PowerManager mPowerManager;
    private final KeyguardManager mKeyguardManager;
    private final Handler mMain = new Handler(Looper.getMainLooper());
    private final List<OnDisplayStateChangedListener> mListeners = new CopyOnWriteArrayList<>();

    private int mCurrentDisplayState = STATE_UNKNOWN;
    private boolean mCurrentInteractive;
    private boolean mRegistered;

    private final BroadcastReceiver mScreenReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (intent == null || intent.getAction() == null)
                return;
            String action = intent.getAction();
            Log.d(TAG, "Screen broadcast: " + action);
            mMain.post(() -> {
                updateState();
                for (OnDisplayStateChangedListener l : mListeners) {
                    l.onScreenBroadcast(action);
                }
            });
        }
    };

    private final KeyguardManager.KeyguardLockedStateListener mKeyguardListener =
            isKeyguardLocked -> {
        Log.d(TAG, "Keyguard locked: " + isKeyguardLocked);
        for (OnDisplayStateChangedListener l : mListeners) {
            l.onKeyguardLockedChanged(isKeyguardLocked);
        }
    };

    public DisplayStateListener(Context context) {
        this(context, null);
    }

    public DisplayStateListener(Context context, OnDisplayStateChangedListener listener) {
        mContext = context;
        mDisplayManager = context.getSystemService(DisplayManager.class);
        mPowerManager = context.getSystemService(PowerManager.class);
        mKeyguardManager = context.getSystemService(KeyguardManager.class);
        if (listener != null) {
            mListeners.add(listener);
        }
    }

    public void addListener(OnDisplayStateChangedListener listener) {
        if (listener != null && !mListeners.contains(listener)) {
            mListeners.add(listener);
        }
    }

    public void removeListener(OnDisplayStateChangedListener listener) {
        if (listener != null) {
            mListeners.remove(listener);
        }
    }

    // ---- Lifecycle ----

    public synchronized void register() {
        if (mRegistered)
            return;
        mRegistered = true;
        if (mDisplayManager != null) {
            mDisplayManager.registerDisplayListener(this, mMain);
        }

        IntentFilter filter = new IntentFilter();
        filter.addAction(Intent.ACTION_SCREEN_ON);
        filter.addAction(Intent.ACTION_SCREEN_OFF);
        filter.addAction(Intent.ACTION_USER_PRESENT);
        mContext.registerReceiver(mScreenReceiver, filter, Context.RECEIVER_NOT_EXPORTED);

        if (mKeyguardManager != null) {
            mKeyguardManager.addKeyguardLockedStateListener(
                    mContext.getMainExecutor(), mKeyguardListener);
        }

        updateState();
    }

    public synchronized void unregister() {
        if (!mRegistered)
            return;
        mRegistered = false;
        if (mDisplayManager != null) {
            mDisplayManager.unregisterDisplayListener(this);
        }
        try {
            mContext.unregisterReceiver(mScreenReceiver);
        } catch (IllegalArgumentException ignored) {
        }
        if (mKeyguardManager != null) {
            mKeyguardManager.removeKeyguardLockedStateListener(mKeyguardListener);
        }
    }

    // ---- DisplayManager.DisplayListener ----

    @Override
    public void onDisplayAdded(int displayId) {}

    @Override
    public void onDisplayRemoved(int displayId) {}

    @Override
    public void onDisplayChanged(int displayId) {
        if (displayId == Display.DEFAULT_DISPLAY) {
            updateState();
            DisplayBrightnessMonitor.getInstance().refreshBrightnessAsync();
        }
    }

    private void updateState() {
        int newState = queryDisplayState();
        boolean newInteractive = isInteractive();
        if (mCurrentDisplayState != newState || mCurrentInteractive != newInteractive) {
            Log.i(TAG,
                    "Display state changed: " + stateToString(mCurrentDisplayState) + " -> "
                            + stateToString(newState) + " (interactive=" + newInteractive + ")");
            mCurrentDisplayState = newState;
            mCurrentInteractive = newInteractive;
            for (OnDisplayStateChangedListener l : mListeners) {
                l.onDisplayStateChanged(mCurrentDisplayState);
            }
        }
    }

    // ---- State queries ----

    public int getDisplayState() {
        if (mCurrentDisplayState == STATE_UNKNOWN) {
            mCurrentDisplayState = queryDisplayState();
        }
        return mCurrentDisplayState;
    }

    public int getLiveDisplayState() {
        return queryDisplayState();
    }

    public boolean isScreenOn() { return getDisplayState() == STATE_ON; }

    public boolean isDoze() {
        int state = getDisplayState();
        return state == STATE_DOZE || state == STATE_DOZE_SUSPEND;
    }

    public boolean isScreenOff() {
        int state = getDisplayState();
        return state == STATE_OFF || isDoze()
                || (mPowerManager != null && !mPowerManager.isInteractive());
    }

    public boolean isInteractive() {
        return mPowerManager != null && mPowerManager.isInteractive();
    }

    public boolean isKeyguardLocked() {
        return mKeyguardManager != null && mKeyguardManager.isKeyguardLocked();
    }

    private int queryDisplayState() {
        if (mDisplayManager == null) {
            return STATE_UNKNOWN;
        }
        Display display = mDisplayManager.getDisplay(Display.DEFAULT_DISPLAY);
        return display != null ? display.getState() : STATE_UNKNOWN;
    }

    public static String stateToString(int state) {
        switch (state) {
            case STATE_OFF:
                return "OFF";
            case STATE_ON:
                return "ON";
            case STATE_DOZE:
                return "DOZE";
            case STATE_DOZE_SUSPEND:
                return "DOZE_SUSPEND";
            case STATE_UNKNOWN:
                return "UNKNOWN";
            default:
                return "OTHER(" + state + ")";
        }
    }
}
