package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatSimAuthRespData {
    int result;
    int resLen;
    String res;
    int ckLen;
    String ck;
    int ikLen;
    String ik;
    int kcLen;
    String kc;
    int autsLen;
    String auts;
}
