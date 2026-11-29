package vendor.samsung.hardware.radio.satellite;

@VintfStability
parcelable SehSatSendSmsResult {
    int messageRef;
    String ackPDU;
    int errorCode;
    int errorClass;
}
