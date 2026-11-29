package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehEncodedUssd {
    byte[] encodedUssd;
    int ussdLength;
    int dcsCode;
}
