package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehImsCall {
    int state;
    int type;
    int isMt;
    int isMpty;
    String number;
}
