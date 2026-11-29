package vendor.samsung.hardware.radio.sim;

import vendor.samsung.hardware.radio.SehRadioIndicationType;
import vendor.samsung.hardware.radio.sim.SehSimSwapState;
import vendor.samsung.hardware.radio.sim.SehSsReleaseComplete;

@VintfStability
interface ISehRadioSimIndication {
    oneway void simPhonebookReadyIndication(SehRadioIndicationType type);
    oneway void phonebookInitCompleteIndication(SehRadioIndicationType type);
    oneway void stkSmsSendResultIndication(SehRadioIndicationType type, int result);
    oneway void stkCallControlResultIndication(SehRadioIndicationType type, String cmd);
    oneway void simSwapStateChangedIndication(SehRadioIndicationType type, SehSimSwapState state);
    oneway void simCountMismatchedIndication(SehRadioIndicationType type, int state);
    oneway void simOnOffStateChangedNotify(SehRadioIndicationType type, int mode);
    oneway void releaseCompleteMessageIndication(SehRadioIndicationType type, in SehSsReleaseComplete result);
    oneway void sapNotify(SehRadioIndicationType type, in byte[] data);
}
