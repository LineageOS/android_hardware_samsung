package vendor.samsung.hardware.radio;

import vendor.samsung.hardware.radio.SehRadioError;
import vendor.samsung.hardware.radio.SehRadioResponseType;

@VintfStability
parcelable SehRadioResponseInfo {
    SehRadioResponseType type;
    int serial;
    SehRadioError error;
}
