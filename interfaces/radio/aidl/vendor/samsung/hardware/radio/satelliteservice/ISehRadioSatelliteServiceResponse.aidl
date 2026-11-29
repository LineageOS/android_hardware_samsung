package vendor.samsung.hardware.radio.satelliteservice;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;
import vendor.samsung.hardware.radio.satelliteservice.SehSatelliteCapabilities;

@VintfStability
interface ISehRadioSatelliteServiceResponse {
    oneway void requestSatelliteEnabledResponse(in SehRadioResponseInfo info);
    oneway void requestIsSatelliteEnabledResponse(in SehRadioResponseInfo info, int enabled);
    oneway void requestIsSatelliteSupportedResponse(in SehRadioResponseInfo info, int supported);
    oneway void requestSatelliteCapabilitiesResponse(in SehRadioResponseInfo info, in SehSatelliteCapabilities capabilities);
    oneway void sendSatelliteDatagramResponse(in SehRadioResponseInfo info);
    oneway void requestSatelliteModemStateResponse(in SehRadioResponseInfo info, int state);
    oneway void requestNtnSignalStrengthResponse(in SehRadioResponseInfo info, int signalStrength);
    oneway void enableTerrestrialNetworkScanWhileSatelliteModeIsOnResponse(in SehRadioResponseInfo info);
    oneway void startSendingSatellitePointingInfoResponse(in SehRadioResponseInfo info);
    oneway void stopSendingSatellitePointingInfoResponse(in SehRadioResponseInfo info);
    oneway void abortSendingSatelliteDatagramsResponse(in SehRadioResponseInfo info);
    oneway void updateSystemSelectionChannelsResponse(in SehRadioResponseInfo info);
}
