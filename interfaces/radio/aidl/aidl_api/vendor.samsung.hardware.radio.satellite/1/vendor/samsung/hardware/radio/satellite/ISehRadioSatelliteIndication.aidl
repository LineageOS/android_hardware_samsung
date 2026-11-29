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
interface ISehRadioSatelliteIndication {
  oneway void callStateChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type);
  oneway void callEndReasonUpdated(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatCallEndReason endReason);
  oneway void callNumberDisplayInfoUpdated(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatCallDisplayInfo displayInfo);
  oneway void registrationStateChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatRegStateResult regState);
  oneway void signalStrenghChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatSignalStrength signalStrength);
  oneway void requestGpsData(vendor.samsung.hardware.radio.SehRadioIndicationType type);
  oneway void radioStateChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, vendor.samsung.hardware.radio.satellite.SehSatRadioState radioState);
  oneway void requestIccSimAuthentication(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatSimAuthReqData authData);
  oneway void simAuthenticationFailed(vendor.samsung.hardware.radio.SehRadioIndicationType type);
  oneway void newSms(vendor.samsung.hardware.radio.SehRadioIndicationType type, in byte[] pdu);
  oneway void newSmsStatusReport(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatStatusReport statusReport);
  oneway void iotRegistrationStateChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.satellite.SehSatIotRegState regState);
}
