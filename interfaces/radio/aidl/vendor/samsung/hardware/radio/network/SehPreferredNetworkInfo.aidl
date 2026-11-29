package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehPreferredNetworkInfo {
    int index;
    String oper;
    String plmn;
    int gsmAct;
    int gsmCompactAct;
    int utranAct;
    int mode;
}
