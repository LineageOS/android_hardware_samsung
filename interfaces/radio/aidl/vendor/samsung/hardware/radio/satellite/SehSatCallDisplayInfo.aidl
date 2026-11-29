package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatCallDisplayInfo {
    String number;
    int type;
    String subAddr;
    int saType;
    String alpha;
    int cli;
}
