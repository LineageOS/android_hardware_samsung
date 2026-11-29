package vendor.samsung.hardware.radio.messaging;

@VintfStability
parcelable SehSimMsgArgs {
    const int STATUS_REC_UNREAD = 0;
    const int STATUS_REC_READ = 1;
    const int STATUS_STO_UNSENT = 2;
    const int STATUS_STO_SENT = 3;

    int index;
    int status;
    String pdu;
    String smsc;
}
