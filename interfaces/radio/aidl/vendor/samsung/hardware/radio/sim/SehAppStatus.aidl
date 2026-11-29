package vendor.samsung.hardware.radio.sim;

import vendor.samsung.hardware.radio.sim.SehPersoSubstate;
import vendor.samsung.hardware.radio.sim.SehPinState;

@VintfStability
parcelable SehAppStatus {
    int appType;
    int appState;
    SehPersoSubstate persoSubstate;
    String aidPtr;
    String appLabelPtr;
    int pin1Replaced;
    SehPinState pin1;
    SehPinState pin2;
    int pin1NumRetries;
    int puk1NumRetries;
    int pin2NumRetries;
    int puk2NumRetries;
    int persoUnblockRetries;
}
