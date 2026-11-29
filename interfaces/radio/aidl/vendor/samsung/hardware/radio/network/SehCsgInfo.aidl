package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCsgInfo {
    int csgId;
    String name;
    String plmn;
    int rat;
    int category;
    int signalStrength;
}
