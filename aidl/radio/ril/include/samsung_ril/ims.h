/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>
#include <cstdint>

constexpr int kSecRequestOemSetImsCallList = 10004;

// Bitmask for SecOemImsCall::callType.
constexpr int32_t kSecImsCallTypeVoice = 1 << 0;
constexpr int32_t kSecImsCallTypeVideo = 1 << 1;
constexpr int32_t kSecImsCallTypeEmergency = 1 << 3;
constexpr int32_t kSecImsCallTypeWifi = 1 << 4;
constexpr int32_t kSecImsCallTypeRemoteRingback = 1 << 5;

struct SecOemImsCall {
    int32_t callState;
    int32_t callType;
    int32_t isMt;
    int32_t isMpty;
    const char* number;
};

struct SecOemImsCallList {
    int32_t numCalls;
    SecOemImsCall calls[];
};

static_assert(sizeof(SecOemImsCall) == 0x18);
static_assert(offsetof(SecOemImsCall, number) == 0x10);
static_assert(offsetof(SecOemImsCallList, calls) == 0x08);

// OemNetworkManager (RIL_REQUEST_OEM_HOOK_RAW) commands.
constexpr uint8_t kSecOemMainNetwork = 0x02;
constexpr uint8_t kSecOemSubSetImsCallState = 0x7c;
constexpr uint8_t kSecOemSubStartImsReg = 0x88;
constexpr uint8_t kSecOemSubStopImsReg = 0x89;
constexpr uint8_t kSecOemSubSetCallPrefChange = 0x8c;

// QMI NAS radio_if values accepted by ImsCallState / StartImsReg / StopImsReg.
constexpr uint8_t kSecQmiSysModeWlan = 6;
constexpr uint8_t kSecQmiSysModeLte = 8;
constexpr uint8_t kSecQmiSysModeNr5g = 12;

// DoOemSetImsCallState type / status / direction fields.
constexpr uint8_t kSecImsCallNotiVoice = 1;
constexpr uint8_t kSecImsCallNotiVideo = 2;
constexpr uint8_t kSecImsCallNotiEmergency = 4;

constexpr uint8_t kSecImsCallStatusStart = 1;
constexpr uint8_t kSecImsCallStatusEnd = 2;
constexpr uint8_t kSecImsCallStatusActive = 3;
constexpr uint8_t kSecImsCallStatusHold = 4;

constexpr uint8_t kSecImsCallDirMo = 0;
constexpr uint8_t kSecImsCallDirMt = 1;

// CallPreferredRat bitmask for DoOemSetCallPrefChange.
constexpr uint8_t kSecCallPrefRatLte = 0x20;

// Samsung IPC 4.1 IIL channel (ISehRadioChannel/imsd{,2}) framing.
constexpr uint8_t kSecIpcMainIil = 0x70;
constexpr uint8_t kSecIpcSubIilRegistration = 0x01;
constexpr uint8_t kSecIpcSubIilDeregistration = 0x0b;
constexpr uint8_t kSecIpcSubIilConnected = 0x12;
constexpr uint8_t kSecIpcTypeNoti = 0x03;

constexpr size_t kSecIpcIilHeaderSize = 7;
constexpr size_t kSecIpcIilDeregistrationSize = 8;
constexpr size_t kSecIpcIilRegistrationSize = 0x113;

// Wire regStatus values in IpcRxIilRegistration (libsec-ril subtracts 1).
constexpr uint8_t kSecIilRegStatusNotRegistered = 1;
constexpr uint8_t kSecIilRegStatusRegistered = 2;

// Wire RAT values in IpcRxIilRegistration[0x112].
constexpr uint8_t kSecIilWireRatUnknown = 0;
constexpr uint8_t kSecIilWireRatGsm = 1;
constexpr uint8_t kSecIilWireRatUmts = 3;
constexpr uint8_t kSecIilWireRatLte = 13;
constexpr uint8_t kSecIilWireRatIwlan = 18;
constexpr uint8_t kSecIilWireRatNr = 20;
