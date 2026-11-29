package vendor.samsung.hardware.radio.satelliteservice;

import vendor.samsung.hardware.radio.satelliteservice.SehAntennaPosition;

@VintfStability
parcelable SehSatelliteCapabilities {
    int[] supportedRadioTechnologies;
    int isPointingRequired;
    int maxBytesPerOutgoingDatagram;
    SehAntennaPosition[] antennaPositionMap;
}
