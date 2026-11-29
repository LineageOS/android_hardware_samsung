package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.network.SehSignalLevel;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSignalBar {
    SehSignalLevel cdmaLevel;
    SehSignalLevel evdoLevel;
    SehSignalLevel gsmLevel;
    SehSignalLevel wcdmaLevel;
    SehSignalLevel tdscdmaLevel;
    SehSignalLevel lteLevel;
    SehSignalLevel nrLevel;
}
