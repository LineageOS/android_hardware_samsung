package vendor.samsung.hardware.radio.messaging;

@VintfStability
parcelable SehSendSmsResult {
    int messageRef;
    String ackPDU;
    int errorCode;
    int errorClass;
}
