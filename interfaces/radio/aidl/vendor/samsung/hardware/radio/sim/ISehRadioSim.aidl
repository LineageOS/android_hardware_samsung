package vendor.samsung.hardware.radio.sim;

import vendor.samsung.hardware.radio.sim.ISehRadioSimIndication;
import vendor.samsung.hardware.radio.sim.ISehRadioSimResponse;
import vendor.samsung.hardware.radio.sim.SehAdnRecord;
import vendor.samsung.hardware.radio.sim.SehLockType;
import vendor.samsung.hardware.radio.sim.SehPersonalizationSubState;

@VintfStability
interface ISehRadioSim {
    oneway void getIccCardStatus(int serial);
    oneway void supplyNetworkDepersonalization(int serial, String netpin, SehPersonalizationSubState lockType);
    oneway void getPhonebookStorageInfo(int serial, int fileid);
    oneway void getUsimPhonebookCapability(int serial);
    oneway void setSimOnOff(int serial, int mode);
    oneway void setSimInitEvent(int serial);
    oneway void getSimLockInfo(int serial, int numLockType, SehLockType lockType);
    oneway void supplyIccPersonalization(int serial, String passwd);
    oneway void changeIccPersonalization(int serial, String oldPass, String newPass);
    oneway void getPhonebookEntry(int serial, int command, int fileid);
    oneway void accessPhonebookEntry(int serial, int command, int fileid, int index, in SehAdnRecord adnRecord, String pin2);
    oneway void getAtr(int serial);
    void setResponseFunctions(in ISehRadioSimResponse radioResponse, in ISehRadioSimIndication radioIndication);
}
