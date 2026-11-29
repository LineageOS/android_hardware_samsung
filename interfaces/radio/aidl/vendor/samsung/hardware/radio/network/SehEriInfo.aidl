package vendor.samsung.hardware.radio.network;

@VintfStability
@JavaDerive(toString=true)
parcelable SehEriInfo {
    byte roamingIndicator;
    byte iconIndex;
    byte iconMode;
    String eriText;
}
