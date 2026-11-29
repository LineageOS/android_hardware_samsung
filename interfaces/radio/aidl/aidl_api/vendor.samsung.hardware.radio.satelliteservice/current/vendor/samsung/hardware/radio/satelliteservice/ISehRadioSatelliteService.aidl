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

package vendor.samsung.hardware.radio.satelliteservice;
@VintfStability
interface ISehRadioSatelliteService {
  void setResponseFunctions(in vendor.samsung.hardware.radio.satelliteservice.ISehRadioSatelliteServiceResponse radioResponse, in vendor.samsung.hardware.radio.satelliteservice.ISehRadioSatelliteServiceIndication radioIndication);
  oneway void requestSatelliteEnabled(int serial, int enableSatellite, int enableDemoMode, int isEmergency, String iccId, String imsi);
  oneway void requestIsSatelliteEnabled(int serial);
  oneway void requestIsSatelliteSupported(int serial);
  oneway void requestSatelliteCapabilities(int serial);
  oneway void sendSatelliteDatagram(int serial, in byte[] datagram, int isEmergency);
  oneway void requestSatelliteModemState(int serial);
  oneway void requestNtnSignalStrength(int serial);
  oneway void enableTerrestrialNetworkScanWhileSatelliteModeIsOn(int serial, int enable);
  oneway void startSendingSatellitePointingInfo(int serial);
  oneway void stopSendingSatellitePointingInfo(int serial);
  oneway void abortSendingSatelliteDatagrams(int serial);
  oneway void updateSystemSelectionChannels(int serial, in List<vendor.samsung.hardware.radio.satelliteservice.SehSystemSelectionSpecifier> specifiers);
}
