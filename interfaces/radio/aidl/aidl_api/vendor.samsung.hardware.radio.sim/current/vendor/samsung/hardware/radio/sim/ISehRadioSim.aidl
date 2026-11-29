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
interface ISehRadioSim {
  oneway void getIccCardStatus(int serial);
  oneway void supplyNetworkDepersonalization(int serial, String netpin, vendor.samsung.hardware.radio.sim.SehPersonalizationSubState lockType);
  oneway void getPhonebookStorageInfo(int serial, int fileid);
  oneway void getUsimPhonebookCapability(int serial);
  oneway void setSimOnOff(int serial, int mode);
  oneway void setSimInitEvent(int serial);
  oneway void getSimLockInfo(int serial, int numLockType, vendor.samsung.hardware.radio.sim.SehLockType lockType);
  oneway void supplyIccPersonalization(int serial, String passwd);
  oneway void changeIccPersonalization(int serial, String oldPass, String newPass);
  oneway void getPhonebookEntry(int serial, int command, int fileid);
  oneway void accessPhonebookEntry(int serial, int command, int fileid, int index, in vendor.samsung.hardware.radio.sim.SehAdnRecord adnRecord, String pin2);
  oneway void getAtr(int serial);
  void setResponseFunctions(in vendor.samsung.hardware.radio.sim.ISehRadioSimResponse radioResponse, in vendor.samsung.hardware.radio.sim.ISehRadioSimIndication radioIndication);
}
