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

import org.lineageos.spenactions.settings.SettingsUtils;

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

        // Pairing is done by the Lineage accessories service, connect once the S Pen is bonded
        context.registerReceiver(this, new IntentFilter(BluetoothDevice.ACTION_BOND_STATE_CHANGED));
    }

    public void connect() throws RemoteException {
        mCurrentBleSpenAddr = mSPenHAL.getMACAddress();
        Log.i(LOG_TAG, "Connecting! S Pen BLE address: " + mCurrentBleSpenAddr);

        BluetoothManager btManager = mContext.getSystemService(BluetoothManager.class);
        BluetoothAdapter btAdapter = btManager.getAdapter();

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

        if (mSpen.getBondState() != BluetoothDevice.BOND_BONDED) {
            Log.i(LOG_TAG, "Waiting for S Pen to be bonded");
            return;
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
        int state = intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE, BluetoothDevice.ERROR);

        if (mSpen == null || device == null || !mSpen.getAddress().equals(device.getAddress())) {
            return;
        }

        if (state == BluetoothDevice.BOND_NONE) {
            // Unpairing drops the connection before the bond is gone, so the reconnect still went
            // ahead. Cancel it, or the S Pen starts pairing on its own.
            if (mGatt != null) {
                Log.i(LOG_TAG, "S Pen unbonded, closing GATT");
                mGatt.disconnect();
                mGatt.close();
                mGatt = null;
            }
        } else if (state == BluetoothDevice.BOND_BONDED
                && SettingsUtils.isEnabled(context, SettingsUtils.SPEN_BLUETOOTH_ENABLE, false)) {
            try {
                connect();
            } catch (RemoteException ex) {
                ex.printStackTrace();
            }
        }
    }

}
