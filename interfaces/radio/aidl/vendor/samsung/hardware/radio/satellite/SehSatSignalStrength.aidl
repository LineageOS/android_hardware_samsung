package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatSignalStrength {
    int rssi;
    int snr;
    int tx_target;
    int tx_pdet;
    int vdet;
    int satId;
    int ssRsrq;
    int ssRsrp;
    int ssSinr;
}
