package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatSimAuthReqData {
    int randLen;
    String rand;
    int authLen;
    String auth;
}
