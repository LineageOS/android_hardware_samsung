package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehOperatorInfo {
    const int STATUS_UNKNOWN = 0;
    const int STATUS_AVAILABLE = 1;
    const int STATUS_CURRENT = 2;
    const int STATUS_FORBIDDEN = 3;

    String alphaLong;
    String alphaShort;
    String operatorNumeric;
    int status;
    String rat;
    String lac;
}
