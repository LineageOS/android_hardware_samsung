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
interface ISehRadioSatelliteResponse {
  oneway void answerResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void dialResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getCallEndReasonResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatCallEndReason endReason);
  oneway void getCallStateResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatCall[] calls);
  oneway void hangupResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void startDtmfResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void stopDtmfResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getRegistrationStateResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatRegStateResult regState);
  oneway void getSignalStrengthResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatSignalStrength signalStrength);
  oneway void setNetworkQueryModeResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setSignalStrengthReportResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setSignalThresholdReportResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setPowerResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setGpsInfoResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setImsiResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void sendIccSimAuthenticationResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setImeiResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getSerialNumberResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, String serialNumber);
  oneway void getAbsoluteRfChannelNumberResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int arfcn);
  oneway void getTxPowerResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int txPower);
  oneway void sendSmsResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatSendSmsResult sms);
  oneway void sendSMSExpectMoreResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatSendSmsResult sms);
  oneway void setSmscAddressResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void sendLocationUserPermitResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void sendLocationDataResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getSatelliteIdResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int satId);
  oneway void setDsiConfigResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void sendRawAtCommandResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, String response);
  oneway void startNetworkSearchResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void cleanupNetworkInfoResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void enableIotModeResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void disableIotModeResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getIotModeResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int mode);
  oneway void getIotRegistrationStateResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.satellite.SehSatIotRegState regState);
  oneway void setCombinedConfigModeResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
}
