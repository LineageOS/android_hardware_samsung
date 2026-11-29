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
interface ISehRadioNetwork {
  oneway void emergencyControl(int serial, int enable);
  oneway void emergencySearch(int serial);
  oneway void getAvailableNetworks(int serial);
  oneway void getCnap(int serial);
  oneway void getCsgList(int serial);
  oneway void getDisable2g(int serial);
  oneway void getNrIconType(int serial);
  oneway void getNrMode(int serial);
  oneway void getPreferredNetworkList(int serial);
  oneway void getRoamingNetworkInfoViaBLE(int serial, byte mode, String plmn);
  oneway void getVendorSpecificConfiguration(int serial);
  oneway void selectCsgManual(int serial, in vendor.samsung.hardware.radio.network.SehCsgInfo csgInfo);
  oneway void sendEncodedUssd(int serial, in vendor.samsung.hardware.radio.network.SehEncodedUssd encodedUssd);
  oneway void sendRequestRaw(int serial, in byte[] data);
  oneway void sendRequestStrings(int serial, in String[] data);
  oneway void setCurrentNetworkInfoViaBLE(int serial, in vendor.samsung.hardware.radio.network.SehCurrentNetworkInfo[] networkInfo);
  oneway void setDisable2g(int serial, int isDisable);
  oneway void setImsCallList(int serial, in vendor.samsung.hardware.radio.network.SehImsCall[] callList);
  oneway void setNrMode(int serial, vendor.samsung.hardware.radio.network.SehNrMode mode, boolean force);
  oneway void setPreferredNetworkList(int serial, in vendor.samsung.hardware.radio.network.SehPreferredNetworkInfo info);
  void setResponseFunctions(in vendor.samsung.hardware.radio.network.ISehRadioNetworkResponse radioResponse, in vendor.samsung.hardware.radio.network.ISehRadioNetworkIndication radioIndication);
  oneway void setRoamingNetworkInfoViaBLE(int serial, in vendor.samsung.hardware.radio.network.SehRoamingNetworkInfo[] networkInfo);
  oneway void setScanResultViaBLE(int serial, byte mode, byte result);
  oneway void setVendorSpecificConfiguration(int serial, in vendor.samsung.hardware.radio.network.SehVendorConfiguration[] configurations);
  oneway void getCpaiModelVersion(int serial);
  oneway void execCpaiModelUpdate(int serial, int mode);
  oneway void getCpaiFeatureInfo(int serial, int featureId);
  oneway void cfrmCpaiFeatureInfo(int serial, int featureId, int result, in byte[] data);
  oneway void setCpaiDataGathering(int serial, int featureId, int mode, int interval, int duration);
  oneway void evtCpaiDataGathering(int serial, int featureId, in byte[] data);
  oneway void setCpaiDevAppMessage(int serial, int msgId, int subId, in byte[] data);
}
