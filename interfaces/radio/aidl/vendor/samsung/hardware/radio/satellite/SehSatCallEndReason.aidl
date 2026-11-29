package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatCallEndReason {
    int index;
    int endStatus;
    int ccCause;
    int callType;
}
