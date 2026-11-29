///////////////////////////////////////////////////////////////////////////////
// THIS FILE IS IMMUTABLE. DO NOT EDIT IN ANY CASE.                          //
///////////////////////////////////////////////////////////////////////////////

// This file is a snapshot of an AIDL file. Do not edit it manually. There are
// two cases:
// 1). this is a frozen version file - do not edit this in any case.
// 2). this is a 'current' file. If you make a backwards compatible change to
//     the interface (from the latest frozen version), the build system will
//     prompt you to update this file with `m <name>-update-api`.
//
// You must not make a backward incompatible change to any AIDL file built
// with the aidl_interface module type with versions property set. The module
// type is used to build AIDL files in a way that they can be used across
// independently updatable components of the system. If a device is shipped
// with such a backward incompatible change, it has a high risk of breaking
// later when a module using the interface is updated, e.g., Mainline modules.

package vendor.samsung.hardware.radio.messaging;
@VintfStability
interface ISehRadioMessaging {
  oneway void getCellBroadcastConfig(int serial);
  oneway void getImsRegistrationState(int serial);
  oneway void getStoredMsgCountFromSim(int serial);
  oneway void readSmsFromSim(int serial, int index);
  oneway void sendCdmaSms(int serial, in vendor.samsung.hardware.radio.messaging.SehCdmaSmsMessage sms);
  oneway void sendCdmaSmsExpectMore(int serial, in vendor.samsung.hardware.radio.messaging.SehCdmaSmsMessage sms);
  oneway void sendSMSExpectMore(int serial, in vendor.samsung.hardware.radio.messaging.SehGsmSmsMessage message);
  oneway void sendSms(int serial, in vendor.samsung.hardware.radio.messaging.SehGsmSmsMessage message);
  void setResponseFunctions(in vendor.samsung.hardware.radio.messaging.ISehRadioMessagingResponse radioResponse, in vendor.samsung.hardware.radio.messaging.ISehRadioMessagingIndication radioIndication);
  oneway void writeSmsToSim(int serial, in vendor.samsung.hardware.radio.messaging.SehSimMsgArgs smsWriteArgs);
}
