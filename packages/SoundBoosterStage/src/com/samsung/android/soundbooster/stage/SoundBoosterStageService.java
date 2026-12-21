/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package com.samsung.android.soundbooster.stage;

import android.app.Service;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioDeviceCallback;
import android.media.AudioDeviceInfo;
import android.media.AudioManager;
import android.media.AudioPlaybackConfiguration;
import android.media.audiofx.AudioEffect;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.SystemClock;
import android.telephony.PhoneStateListener;
import android.telephony.TelephonyManager;
import android.util.Log;

import java.util.List;
import java.util.UUID;
import java.util.concurrent.Executor;

public class SoundBoosterStageService extends Service {
    private static final String TAG = "SoundBoosterStage";

    private static final UUID EFFECT_TYPE_SOUNDBOOSTER =
            UUID.fromString("ee8aeac0-5d4b-11e5-a837-0800200c9a66");
    private static final UUID EFFECT_IMPL_SOUNDBOOSTER =
            UUID.fromString("50de45f0-5d4c-11e5-a837-0800200c9a66");

    private static final int SB_PRIORITY = 100;
    private static final int SB_SESSION = 0;

    private static final int SB_PARAM_STREAM_VOLUME = 3;
    private static final int SB_VOLUME_MIN_MB = -10000;

    private AudioManager mAudioManager;
    private TelephonyManager mTelephonyManager;
    private AudioEffect mSbEffect;
    private Handler mHandler;
    private PhoneStateListener mPhoneStateListener;
    private AudioManager.AudioPlaybackCallback mPlaybackCallback;
    private AudioDeviceCallback mAudioDeviceCallback;
    private BroadcastReceiver mVolumeReceiver;
    private int mLastVolumeMb = Integer.MAX_VALUE;

    private boolean mLastShouldEnable = false;
    private long mLastUpdateMs = 0;
    private String mBypassReason = "";
    private final Runnable mUpdateRunnable = this::updateStageDebounced;

    @Override
    public void onCreate() {
        super.onCreate();
        Log.i(TAG, "onCreate");

        mHandler = new Handler(Looper.getMainLooper());
        mAudioManager = getSystemService(AudioManager.class);
        mTelephonyManager = getSystemService(TelephonyManager.class);

        registerListeners();
        mHandler.postDelayed(mUpdateRunnable, 2000);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        mHandler.post(mUpdateRunnable);
        return START_STICKY;
    }

    @Override
    public void onDestroy() {
        unregisterListeners();
        setSbEnabled(false);
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    private void registerListeners() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            try {
                Executor exec = getMainExecutor();
                mAudioManager.addOnModeChangedListener(
                        exec, mode -> mHandler.post(mUpdateRunnable));
            } catch (Exception e) {
                Log.w(TAG, "addOnModeChangedListener failed", e);
            }
        }

        try {
            mPhoneStateListener =
                    new PhoneStateListener() {
                        @Override
                        public void onCallStateChanged(int state, String phoneNumber) {
                            mHandler.post(mUpdateRunnable);
                        }
                    };
            mTelephonyManager.listen(mPhoneStateListener, PhoneStateListener.LISTEN_CALL_STATE);
        } catch (Exception e) {
            Log.w(TAG, "listen failed", e);
        }

        mPlaybackCallback =
                new AudioManager.AudioPlaybackCallback() {
                    @Override
                    public void onPlaybackConfigChanged(List<AudioPlaybackConfiguration> configs) {
                        mHandler.post(mUpdateRunnable);
                    }
                };
        try {
            mAudioManager.registerAudioPlaybackCallback(mPlaybackCallback, mHandler);
        } catch (Exception e) {
            Log.w(TAG, "registerAudioPlaybackCallback failed", e);
        }

        mAudioDeviceCallback =
                new AudioDeviceCallback() {
                    @Override
                    public void onAudioDevicesAdded(AudioDeviceInfo[] addedDevices) {
                        mHandler.post(mUpdateRunnable);
                    }

                    @Override
                    public void onAudioDevicesRemoved(AudioDeviceInfo[] removedDevices) {
                        mHandler.post(mUpdateRunnable);
                    }
                };
        try {
            mAudioManager.registerAudioDeviceCallback(mAudioDeviceCallback, mHandler);
        } catch (Exception e) {
            Log.w(TAG, "registerAudioDeviceCallback failed", e);
        }

        mVolumeReceiver =
                new BroadcastReceiver() {
                    @Override
                    public void onReceive(Context context, Intent intent) {
                        if (intent.getIntExtra(AudioManager.EXTRA_VOLUME_STREAM_TYPE, -1)
                                == AudioManager.STREAM_MUSIC) {
                            updateVolume();
                        }
                    }
                };
        try {
            registerReceiver(
                    mVolumeReceiver,
                    new IntentFilter(AudioManager.VOLUME_CHANGED_ACTION),
                    null,
                    mHandler,
                    Context.RECEIVER_NOT_EXPORTED);
        } catch (Exception e) {
            Log.w(TAG, "registerReceiver failed", e);
        }
    }

    private void unregisterListeners() {
        try {
            if (mPhoneStateListener != null) {
                mTelephonyManager.listen(mPhoneStateListener, PhoneStateListener.LISTEN_NONE);
            }
        } catch (Exception ignored) {
        }
        try {
            if (mPlaybackCallback != null) {
                mAudioManager.unregisterAudioPlaybackCallback(mPlaybackCallback);
            }
        } catch (Exception ignored) {
        }
        try {
            if (mAudioDeviceCallback != null) {
                mAudioManager.unregisterAudioDeviceCallback(mAudioDeviceCallback);
            }
        } catch (Exception ignored) {
        }
        try {
            if (mVolumeReceiver != null) {
                unregisterReceiver(mVolumeReceiver);
            }
        } catch (Exception ignored) {
        }
    }

    private void updateStageDebounced() {
        long now = SystemClock.elapsedRealtime();
        if (now - mLastUpdateMs < 300) {
            mHandler.removeCallbacks(mUpdateRunnable);
            mHandler.postDelayed(this::updateStageDebounced, 300 - (now - mLastUpdateMs));
            return;
        }
        mLastUpdateMs = now;
        updateStage();
    }

    private void updateStage() {
        boolean shouldEnable = shouldEnableSb();
        if (shouldEnable != mLastShouldEnable) {
            String reason = shouldEnable ? "Speaker" : mBypassReason;
            Log.i(TAG, "shouldEnable=" + shouldEnable + " (" + reason + ")");
            mLastShouldEnable = shouldEnable;
        }

        setSbEnabled(shouldEnable);
    }

    private boolean shouldEnableSb() {
        int mode = mAudioManager.getMode();
        if (mode == AudioManager.MODE_IN_COMMUNICATION || mode == AudioManager.MODE_IN_CALL) {
            mBypassReason = "VoIP";
            return false;
        }

        try {
            if (mTelephonyManager.getCallState() == TelephonyManager.CALL_STATE_OFFHOOK) {
                mBypassReason = "call in progress";
                return false;
            }
        } catch (SecurityException ignored) {
        }

        try {
            AudioDeviceInfo[] devices = mAudioManager.getDevices(AudioManager.GET_DEVICES_OUTPUTS);
            if (devices != null) {
                for (AudioDeviceInfo dev : devices) {
                    if (isExternalDevice(dev.getType())) {
                        mBypassReason = "connected device " + deviceTypeName(dev.getType());
                        return false;
                    }
                }
            }
        } catch (Exception e) {
            Log.w(TAG, "getDevices failed", e);
        }

        try {
            List<AudioPlaybackConfiguration> configs =
                    mAudioManager.getActivePlaybackConfigurations();
            if (configs != null && !configs.isEmpty()) {
                for (AudioPlaybackConfiguration cfg : configs) {
                    AudioDeviceInfo outDevice = cfg.getAudioDeviceInfo();
                    if (outDevice != null && isExternalDevice(outDevice.getType())) {
                        mBypassReason = "active device " + deviceTypeName(outDevice.getType());
                        return false;
                    }

                    if (!cfg.isActive()) {
                        continue;
                    }

                    AudioAttributes attr = cfg.getAudioAttributes();
                    if (attr != null
                            && attr.getUsage() != AudioAttributes.USAGE_MEDIA
                            && attr.getUsage() != AudioAttributes.USAGE_GAME) {
                        continue;
                    }

                    if (outDevice != null
                            && outDevice.getType() != AudioDeviceInfo.TYPE_BUILTIN_SPEAKER
                            && outDevice.getType() != AudioDeviceInfo.TYPE_BUILTIN_SPEAKER_SAFE) {
                        mBypassReason = "active device " + deviceTypeName(outDevice.getType());
                        return false;
                    }
                }
            } else {
                try {
                    if (mAudioManager.isWiredHeadsetOn()) {
                        mBypassReason = "Wired Headset";
                        return false;
                    }
                    if (mAudioManager.isBluetoothScoOn() || mAudioManager.isBluetoothA2dpOn()) {
                        mBypassReason = "Bluetooth";
                        return false;
                    }
                } catch (Exception ignored) {
                }
            }
        } catch (Exception e) {
            Log.w(TAG, "getActivePlaybackConfigurations failed", e);
        }

        return true;
    }

    private static boolean isExternalDevice(int type) {
        switch (type) {
            case AudioDeviceInfo.TYPE_BUILTIN_SPEAKER:
            case AudioDeviceInfo.TYPE_BUILTIN_SPEAKER_SAFE:
            case AudioDeviceInfo.TYPE_BUILTIN_EARPIECE:
            case AudioDeviceInfo.TYPE_TELEPHONY:
                return false;
            default:
                return true;
        }
    }

    private static String deviceTypeName(int type) {
        switch (type) {
            case AudioDeviceInfo.TYPE_BUILTIN_EARPIECE:
                return "Earpiece";
            case AudioDeviceInfo.TYPE_BUILTIN_SPEAKER:
                return "Speaker";
            case AudioDeviceInfo.TYPE_BUILTIN_SPEAKER_SAFE:
                return "Speaker Safe";
            case AudioDeviceInfo.TYPE_WIRED_HEADSET:
                return "Wired Headset";
            case AudioDeviceInfo.TYPE_WIRED_HEADPHONES:
                return "Wired Headphones";
            case AudioDeviceInfo.TYPE_BLUETOOTH_SCO:
                return "Bluetooth SCO";
            case AudioDeviceInfo.TYPE_BLUETOOTH_A2DP:
                return "A2DP";
            case AudioDeviceInfo.TYPE_USB_DEVICE:
                return "USB Device";
            case AudioDeviceInfo.TYPE_USB_HEADSET:
                return "USB Headset";
            case AudioDeviceInfo.TYPE_HDMI:
                return "HDMI";
            case AudioDeviceInfo.TYPE_HDMI_ARC:
                return "HDMI ARC";
            case AudioDeviceInfo.TYPE_HDMI_EARC:
                return "HDMI eARC";
            case AudioDeviceInfo.TYPE_BLE_HEADSET:
                return "BLE Headset";
            case AudioDeviceInfo.TYPE_BLE_SPEAKER:
                return "BLE Speaker";
            case AudioDeviceInfo.TYPE_BLE_BROADCAST:
                return "BLE Broadcast";
            case AudioDeviceInfo.TYPE_HEARING_AID:
                return "Hearing Aid";
            case AudioDeviceInfo.TYPE_LINE_ANALOG:
                return "Line Analog";
            case AudioDeviceInfo.TYPE_LINE_DIGITAL:
                return "Line Digital";
            case AudioDeviceInfo.TYPE_DOCK:
                return "Dock";
            case AudioDeviceInfo.TYPE_DOCK_ANALOG:
                return "Dock Analog";
            case AudioDeviceInfo.TYPE_TELEPHONY:
                return "Telephony";
            default:
                return "Unknown (" + type + ")";
        }
    }

    private synchronized void setSbEnabled(boolean enable) {
        if (enable) {
            if (mSbEffect != null) {
                try {
                    if (!mSbEffect.getEnabled()) {
                        mSbEffect.setEnabled(true);
                    }
                } catch (Exception e) {
                    releaseSb();
                    createSb();
                }
                return;
            }
            createSb();
        } else {
            releaseSb();
        }
    }

    private void createSb() {
        if (mSbEffect != null) return;
        try {
            if (!isEffectTypeAvailable(EFFECT_TYPE_SOUNDBOOSTER)) {
                Log.w(TAG, "effect type not available");
                return;
            }
            mSbEffect =
                    new AudioEffect(
                            EFFECT_TYPE_SOUNDBOOSTER,
                            EFFECT_IMPL_SOUNDBOOSTER,
                            SB_PRIORITY,
                            SB_SESSION);
            mSbEffect.setEnabled(true);
            updateVolume();
            Log.i(TAG, "effect created");
        } catch (Exception e) {
            Log.e(TAG, "create failed", e);
            releaseSb();
        }
    }

    private synchronized void updateVolume() {
        if (mSbEffect == null) return;
        int mb;
        try {
            int index = mAudioManager.getStreamVolume(AudioManager.STREAM_MUSIC);
            float db =
                    mAudioManager.getStreamVolumeDb(
                            AudioManager.STREAM_MUSIC,
                            index,
                            AudioDeviceInfo.TYPE_BUILTIN_SPEAKER);
            if (Float.isNaN(db)) return;
            mb = Math.max(SB_VOLUME_MIN_MB, Math.round(db * 100));
        } catch (Exception e) {
            Log.w(TAG, "getStreamVolumeDb failed", e);
            return;
        }
        if (mb == mLastVolumeMb) return;
        try {
            mSbEffect.setParameter(SB_PARAM_STREAM_VOLUME, mb);
            mLastVolumeMb = mb;
        } catch (Exception e) {
            Log.w(TAG, "set volume failed", e);
        }
    }

    private static boolean isEffectTypeAvailable(UUID type) {
        try {
            return AudioEffect.isEffectTypeAvailable(type);
        } catch (Exception ignored) {
            try {
                for (AudioEffect.Descriptor d : AudioEffect.queryEffects()) {
                    if (d.type.equals(type)) return true;
                }
            } catch (Exception ignored2) {
            }
        }
        return false;
    }

    private void releaseSb() {
        if (mSbEffect == null) return;
        Log.i(TAG, "effect released");
        try {
            mSbEffect.setEnabled(false);
        } catch (Exception ignored) {
        }
        try {
            mSbEffect.release();
        } catch (Exception ignored) {
        }
        mSbEffect = null;
        mLastVolumeMb = Integer.MAX_VALUE;
    }
}
