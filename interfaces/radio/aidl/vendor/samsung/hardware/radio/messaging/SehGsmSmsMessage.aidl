package vendor.samsung.hardware.radio.messaging;

@VintfStability
@JavaDerive(toString=true)
parcelable SehGsmSmsMessage {
    String smscPdu;
    String pdu;
}
