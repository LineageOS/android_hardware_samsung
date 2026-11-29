package vendor.samsung.hardware.radio.satelliteservice;

import vendor.samsung.hardware.radio.SehRadioIndicationType;
import vendor.samsung.hardware.radio.satelliteservice.SehSatelliteCapabilities;

@VintfStability
interface ISehRadioSatelliteServiceIndication {
    oneway void onSatelliteDatagramReceived(SehRadioIndicationType type, in byte[] datagram);
    oneway void onSatelliteModemStateChanged(SehRadioIndicationType type, int state);
    oneway void onNtnSignalStrengthChanged(SehRadioIndicationType type, int signalStrength);
    oneway void onSatelliteEcefPositionReceived(SehRadioIndicationType type, in int[] position);
    oneway void onSatelliteCapabilitiesChanged(SehRadioIndicationType type, in SehSatelliteCapabilities capabilities);
    oneway void onSatelliteSupportedStateChanged(SehRadioIndicationType type, int supported);
    oneway void onSatelliteRegistrationFailure(SehRadioIndicationType type, int causeCode);
    oneway void onTerrestrialNetworkAvailableChanged(SehRadioIndicationType type, int available);
}
