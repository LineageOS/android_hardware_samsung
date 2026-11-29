package vendor.samsung.hardware.radio.satelliteservice;

@VintfStability
parcelable SehSystemSelectionSpecifier {
    String mccMnc;
    int[] bands;
    int[] earfcs;
}
