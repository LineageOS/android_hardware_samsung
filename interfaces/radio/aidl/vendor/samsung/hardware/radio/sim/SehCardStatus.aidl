package vendor.samsung.hardware.radio.sim;

import vendor.samsung.hardware.radio.sim.SehAppStatus;
import vendor.samsung.hardware.radio.sim.SehMultipleEnabledProfilesMode;
import vendor.samsung.hardware.radio.sim.SehPinState;
import vendor.samsung.hardware.radio.sim.SehSlotPortMapping;

@VintfStability
parcelable SehCardStatus {
    int cardState;
    SehPinState universalPinState;
    int gsmUmtsSubscriptionAppIndex;
    int cdmaSubscriptionAppIndex;
    int imsSubscriptionAppIndex;
    SehAppStatus[] applications;
    String atr;
    String iccid;
    String eid;
    SehSlotPortMapping slotMap;
    SehMultipleEnabledProfilesMode supportedMepMode = SehMultipleEnabledProfilesMode.NONE;
}
