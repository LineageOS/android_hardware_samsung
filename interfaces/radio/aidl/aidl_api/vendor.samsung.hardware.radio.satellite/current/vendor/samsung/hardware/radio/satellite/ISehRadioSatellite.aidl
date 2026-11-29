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

package vendor.samsung.hardware.radio.satellite;
@VintfStability
interface ISehRadioSatellite {
  oneway void answer(int serial);
  oneway void dial(int serial, String address);
  oneway void hangup(int serial);
  oneway void getCallEndReason(int serial);
  oneway void getCallState(int serial);
  oneway void startDtmf(int serial, String s);
  oneway void stopDtmf(int serial);
  oneway void getRegistrationState(int serial);
  oneway void getSignalStrength(int serial);
  oneway void setNetworkQueryMode(int serial, int mode);
  oneway void setSignalStrengthReport(int serial, boolean enable);
  oneway void setSignalThresholdReport(int serial, int mode, in int[] thresholds);
  oneway void setPower(int serial, vendor.samsung.hardware.radio.satellite.SehSatPowerType powerType);
  oneway void setGpsInfo(int serial, int latitude, int longitude);
  oneway void setImsi(int serial, String imsi);
  oneway void sendIccSimAuthentication(int serial, in vendor.samsung.hardware.radio.satellite.SehSatSimAuthRespData authData);
  oneway void setImei(int serial, String imei);
  oneway void getSerialNumber(int serial);
  oneway void getAbsoluteRfChannelNumber(int serial);
  oneway void getTxPower(int serial);
  oneway void sendSMSExpectMore(int serial, in vendor.samsung.hardware.radio.satellite.SehSatSmsMessage message);
  oneway void sendSms(int serial, in vendor.samsung.hardware.radio.satellite.SehSatSmsMessage message);
  oneway void setSmscAddress(int serial, String smsc);
  oneway void sendLocationUserPermit(int serial, String permit);
  oneway void sendLocationData(int serial, String locationData);
  oneway void getSatelliteId(int serial);
  oneway void setDsiConfig(int serial, int mode, int value);
  oneway void sendRawAtCommand(int serial, String command);
  oneway void startNetworkSearch(int serial);
  oneway void cleanupNetworkInfo(int serial);
  oneway void enableIotMode(int serial);
  oneway void disableIotMode(int serial);
  oneway void getIotMode(int serial);
  oneway void getIotRegistrationState(int serial);
  oneway void setCombinedConfigMode(int serial, int mode);
  void setResponseFunctions(in vendor.samsung.hardware.radio.satellite.ISehRadioSatelliteResponse radioResponse, in vendor.samsung.hardware.radio.satellite.ISehRadioSatelliteIndication radioIndication);
}
