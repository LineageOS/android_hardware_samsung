package vendor.samsung.hardware.radio.satelliteservice;

import vendor.samsung.hardware.radio.satelliteservice.ISehRadioSatelliteServiceIndication;
import vendor.samsung.hardware.radio.satelliteservice.ISehRadioSatelliteServiceResponse;
import vendor.samsung.hardware.radio.satelliteservice.SehSystemSelectionSpecifier;

@VintfStability
interface ISehRadioSatelliteService {
    void setResponseFunctions(in ISehRadioSatelliteServiceResponse radioResponse, in ISehRadioSatelliteServiceIndication radioIndication);
    oneway void requestSatelliteEnabled(int serial, int enableSatellite, int enableDemoMode, int isEmergency, String iccId, String imsi);
    oneway void requestIsSatelliteEnabled(int serial);
    oneway void requestIsSatelliteSupported(int serial);
    oneway void requestSatelliteCapabilities(int serial);
    oneway void sendSatelliteDatagram(int serial, in byte[] datagram, int isEmergency);
    oneway void requestSatelliteModemState(int serial);
    oneway void requestNtnSignalStrength(int serial);
    oneway void enableTerrestrialNetworkScanWhileSatelliteModeIsOn(int serial, int enable);
    oneway void startSendingSatellitePointingInfo(int serial);
    oneway void stopSendingSatellitePointingInfo(int serial);
    oneway void abortSendingSatelliteDatagrams(int serial);
    oneway void updateSystemSelectionChannels(int serial, in List<SehSystemSelectionSpecifier> specifiers);
}
