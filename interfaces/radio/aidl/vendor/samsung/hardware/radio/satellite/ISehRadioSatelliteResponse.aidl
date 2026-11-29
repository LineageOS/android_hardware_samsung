package vendor.samsung.hardware.radio.satellite;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;
import vendor.samsung.hardware.radio.satellite.SehSatCall;
import vendor.samsung.hardware.radio.satellite.SehSatCallEndReason;
import vendor.samsung.hardware.radio.satellite.SehSatIotRegState;
import vendor.samsung.hardware.radio.satellite.SehSatRegStateResult;
import vendor.samsung.hardware.radio.satellite.SehSatSendSmsResult;
import vendor.samsung.hardware.radio.satellite.SehSatSignalStrength;

@VintfStability
interface ISehRadioSatelliteResponse {
    oneway void answerResponse(in SehRadioResponseInfo info);
    oneway void dialResponse(in SehRadioResponseInfo info);
    oneway void getCallEndReasonResponse(in SehRadioResponseInfo info, in SehSatCallEndReason endReason);
    oneway void getCallStateResponse(in SehRadioResponseInfo info, in SehSatCall[] calls);
    oneway void hangupResponse(in SehRadioResponseInfo info);
    oneway void startDtmfResponse(in SehRadioResponseInfo info);
    oneway void stopDtmfResponse(in SehRadioResponseInfo info);
    oneway void getRegistrationStateResponse(in SehRadioResponseInfo info, in SehSatRegStateResult regState);
    oneway void getSignalStrengthResponse(in SehRadioResponseInfo info, in SehSatSignalStrength signalStrength);
    oneway void setNetworkQueryModeResponse(in SehRadioResponseInfo info);
    oneway void setSignalStrengthReportResponse(in SehRadioResponseInfo info);
    oneway void setSignalThresholdReportResponse(in SehRadioResponseInfo info);
    oneway void setPowerResponse(in SehRadioResponseInfo info);
    oneway void setGpsInfoResponse(in SehRadioResponseInfo info);
    oneway void setImsiResponse(in SehRadioResponseInfo info);
    oneway void sendIccSimAuthenticationResponse(in SehRadioResponseInfo info);
    oneway void setImeiResponse(in SehRadioResponseInfo info);
    oneway void getSerialNumberResponse(in SehRadioResponseInfo info, String serialNumber);
    oneway void getAbsoluteRfChannelNumberResponse(in SehRadioResponseInfo info, int arfcn);
    oneway void getTxPowerResponse(in SehRadioResponseInfo info, int txPower);
    oneway void sendSmsResponse(in SehRadioResponseInfo info, in SehSatSendSmsResult sms);
    oneway void sendSMSExpectMoreResponse(in SehRadioResponseInfo info, in SehSatSendSmsResult sms);
    oneway void setSmscAddressResponse(in SehRadioResponseInfo info);
    oneway void sendLocationUserPermitResponse(in SehRadioResponseInfo info);
    oneway void sendLocationDataResponse(in SehRadioResponseInfo info);
    oneway void getSatelliteIdResponse(in SehRadioResponseInfo info, int satId);
    oneway void setDsiConfigResponse(in SehRadioResponseInfo info);
    oneway void sendRawAtCommandResponse(in SehRadioResponseInfo info, String response);
    oneway void startNetworkSearchResponse(in SehRadioResponseInfo info);
    oneway void cleanupNetworkInfoResponse(in SehRadioResponseInfo info);
    oneway void enableIotModeResponse(in SehRadioResponseInfo info);
    oneway void disableIotModeResponse(in SehRadioResponseInfo info);
    oneway void getIotModeResponse(in SehRadioResponseInfo info, int mode);
    oneway void getIotRegistrationStateResponse(in SehRadioResponseInfo info, in SehSatIotRegState regState);
    oneway void setCombinedConfigModeResponse(in SehRadioResponseInfo info);
}
