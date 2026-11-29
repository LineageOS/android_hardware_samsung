package vendor.samsung.hardware.radio.satelliteservice;

import vendor.samsung.hardware.radio.satelliteservice.SehAntennaDirection;

@VintfStability
parcelable SehAntennaPosition {
    int key;
    SehAntennaDirection antennaDirection;
    int suggestedHoldPosition;
}
