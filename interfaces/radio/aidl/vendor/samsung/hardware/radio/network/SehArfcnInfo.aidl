package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehArfcnInfo {
    byte rat;
    int band;
    int arfcn;
}
