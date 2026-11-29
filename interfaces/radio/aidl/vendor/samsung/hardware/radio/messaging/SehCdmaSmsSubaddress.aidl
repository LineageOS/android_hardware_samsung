package vendor.samsung.hardware.radio.messaging;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCdmaSmsSubaddress {
    const int SUBADDRESS_TYPE_NSAP = 0;
    const int SUBADDRESS_TYPE_USER_SPECIFIED = 1;

    int subaddressType;
    boolean odd;
    byte[] digits;
}
