package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.network.SehCallType;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCallDetails {
    SehCallType callType;
    String[] extras;
}
