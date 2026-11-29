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

package vendor.samsung.hardware.radio.sim;
@VintfStability
interface ISehRadioSimResponse {
  oneway void getIccCardStatusResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.sim.SehCardStatus cardStatus);
  oneway void supplyNetworkDepersonalizationResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int remainingRetries);
  oneway void getPhonebookStorageInfoResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.sim.SehPhonebookInfo phonebookInfo);
  oneway void getUsimPhonebookCapabilityResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in int[] phonebookCapability);
  oneway void setSimOnOffResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void setSimInitEventResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getSimLockInfoResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.sim.SehSimLockInfo simLockInfo);
  oneway void supplyIccPersonalizationResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void changeIccPersonalizationResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info);
  oneway void getPhonebookEntryResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, in vendor.samsung.hardware.radio.sim.SehSimPhonebookResponse phonebookResp);
  oneway void accessPhonebookEntryResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, int simPhonebookAccessResp);
  oneway void getAtrResponse(in vendor.samsung.hardware.radio.SehRadioResponseInfo info, String atr);
}
