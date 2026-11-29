package vendor.samsung.hardware.radio.satellite;

import vendor.samsung.hardware.radio.satellite.SehSatRegState;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatRegStateResult {
    int mode;
    SehSatRegState state;
    int lac;
    int ci;
    int arfcn;
    int beam_id;
    int bm_long;
    int bm_lat;
    int reject_cause;
}
