/*
 * SPDX-FileCopyrightText: 2021-2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

package org.lineageos.spenactions;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.RemoteException;
import android.os.ServiceManager;
import android.util.Log;

import vendor.samsung.hardware.spen.ISPen;

public class SPenConnectionManager extends BroadcastReceiver {

    private static final String LOG_TAG = "SPenActions/SPenConnectionManager";

    private final Context mContext;
    private ISPen mSPenHAL;
    private BluetoothDevice mSpen;
    private BluetoothGatt mGatt;
    private String mCurrentBleSpenAddr;

    public SPenConnectionManager(Context context) {
        mContext = context;
        mSPenHAL = ISPen.Stub.asInterface(ServiceManager.waitForDeclaredService(
                ISPen.DESCRIPTOR + "/default"));

        context.registerReceiver(this, new IntentFilter(BluetoothDevice.ACTION_PAIRING_REQUEST));
    }

    public void connect() throws RemoteException {
        mCurrentBleSpenAddr = mSPenHAL.getMACAddress();
        Log.i(LOG_TAG, "Connecting! S Pen BLE address: " + mCurrentBleSpenAddr);

        BluetoothManager btManager = mContext.getSystemService(BluetoothManager.class);
        BluetoothAdapter btAdapter = btManager.getAdapter();
        if (!btAdapter.isEnabled()) {
            btAdapter.enable();
        }

        // Try to reset the pen if HAL fails to retrieve its MAC address
        if (mCurrentBleSpenAddr.startsWith("00:00:00:00:00:00")) {
            Log.i(LOG_TAG, "Trying to reset S Pen!");
            BluetoothUtils.resetSPenMAC(mContext);
            return;
        }

        mSpen = btAdapter.getRemoteDevice(mCurrentBleSpenAddr);

        if (!mSPenHAL.isCharging()) {
            mSPenHAL.setCharging(true);
        }

        // The link may be up without our client, e.g. reconnected by the stack after Bluetooth
        // gets enabled, so only check for our own client
        if (mGatt == null) {
            mGatt = mSpen.connectGatt(mContext, false,
                    new SPenGattCallback(this, mContext), BluetoothDevice.TRANSPORT_LE);
        }
    }

    public void onConnected() {
        try {
            mSPenHAL.setMACAddress(mCurrentBleSpenAddr);
        } catch (RemoteException ex) {
            ex.printStackTrace();
        }
    }

    public void onDisconnected(BluetoothGatt gatt) throws RemoteException {
        if (mGatt == gatt) {
            mGatt = null;
        }
        setBatteryLevel(-1);
        connect();
    }

    public void setBatteryLevel(int level) {
        try {
            mSPenHAL.setBatteryLevel(level);
        } catch (RemoteException ex) {
            ex.printStackTrace();
        }
    }

    public void setFirmwareVersion(String version) {
        try {
            mSPenHAL.setFirmwareVersion(version);
        } catch (RemoteException ex) {
            ex.printStackTrace();
        }
    }

    public void disconnect() throws RemoteException {
        if (mGatt != null) {
            mGatt.disconnect();
            mGatt.close();
            mGatt = null;
        }
        if (mSpen != null) {
            mSpen.disconnect();
        }

        mSPenHAL.setCharging(false);
        setBatteryLevel(-1);
    }

    @Override
    public void onReceive(Context context, Intent intent) {
        BluetoothDevice device = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);

        if (mSpen != null && mSpen.getAddress().equals(device.getAddress())) {
            device.setPairingConfirmation(true);
            abortBroadcast(); // Prevent Settings from receiving the broadcast message
        }
    }

}
