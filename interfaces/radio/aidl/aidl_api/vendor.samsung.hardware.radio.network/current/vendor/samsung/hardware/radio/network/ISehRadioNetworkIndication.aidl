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

package vendor.samsung.hardware.radio.network;
@VintfStability
interface ISehRadioNetworkIndication {
  oneway void acbInfoChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in int[] acbInfo);
  void callDetailsChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.network.SehCallDetails[] callDetails);
  oneway void csFallback(vendor.samsung.hardware.radio.SehRadioIndicationType type, vendor.samsung.hardware.radio.network.SehFallBackState state);
  oneway void currentNetworkScanIsRequested(vendor.samsung.hardware.radio.SehRadioIndicationType type, byte mode);
  void eriInfoReceived(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.network.SehEriInfo eriInfo);
  oneway void execute(vendor.samsung.hardware.radio.SehRadioIndicationType type, String cmd);
  void extendedRegistrationState(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.network.SehExtendedRegStateResult state);
  oneway void imsPreferenceChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in int[] imsPref);
  oneway void needTurnOnRadioIndication(vendor.samsung.hardware.radio.SehRadioIndicationType type);
  oneway void nrBearerAllocationChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, vendor.samsung.hardware.radio.network.SehBearerStatus status);
  oneway void nrIconTypeChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, vendor.samsung.hardware.radio.network.SehNrIconType nrIconType);
  oneway void nrNetworkTypeAdded(vendor.samsung.hardware.radio.SehRadioIndicationType type, vendor.samsung.hardware.radio.network.SehEnableStatus status);
  oneway void roamingNetworkScanIsRequested(vendor.samsung.hardware.radio.SehRadioIndicationType type, in byte[] scanData);
  void signalLevelInfoChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.network.SehSignalBar signalBarInfo);
  void vendorConfigurationChanged(vendor.samsung.hardware.radio.SehRadioIndicationType type, in vendor.samsung.hardware.radio.network.SehVendorConfiguration[] configurations);
  void cpaiModelUpdateNoti(vendor.samsung.hardware.radio.SehRadioIndicationType type, int state);
  void cpaiFeatureInfoNoti(vendor.samsung.hardware.radio.SehRadioIndicationType type, int featureId);
  void cpaiDataGatheringNoti(vendor.samsung.hardware.radio.SehRadioIndicationType type, int featureId, in byte[] data);
  void cpaiDevAppMessageNoti(vendor.samsung.hardware.radio.SehRadioIndicationType type, int msgId, int subId, in byte[] data);
}
