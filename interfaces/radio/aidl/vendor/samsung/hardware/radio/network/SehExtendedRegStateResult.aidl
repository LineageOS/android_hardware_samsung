package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.network.SehRegState;

@VintfStability
@JavaDerive(toString=true)
parcelable SehExtendedRegStateResult {
    boolean isValid;
    int snapshotStatus;
    SehRegState unprocessedDataRegState;
    int unprocessedDataRat;
    int mobileOptionalRat;
    int imsEmergencyCallBarring;
    SehRegState unprocessedVoiceRegState;
    boolean isPsOnlyReg;
}
