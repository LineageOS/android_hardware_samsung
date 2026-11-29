package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCurrentNetworkInfo {
    byte[] plmn;
    byte rat;
    int band;
    int cellularSignalStrength;
    int bleSignalStrength;
}
