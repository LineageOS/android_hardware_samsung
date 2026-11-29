package vendor.samsung.hardware.radio.satellite;

import vendor.samsung.hardware.radio.satellite.ISehRadioSatelliteIndication;
import vendor.samsung.hardware.radio.satellite.ISehRadioSatelliteResponse;
import vendor.samsung.hardware.radio.satellite.SehSatPowerType;
import vendor.samsung.hardware.radio.satellite.SehSatSimAuthRespData;
import vendor.samsung.hardware.radio.satellite.SehSatSmsMessage;

@VintfStability
interface ISehRadioSatellite {
    oneway void answer(int serial);
    oneway void dial(int serial, String address);
    oneway void hangup(int serial);
    oneway void getCallEndReason(int serial);
    oneway void getCallState(int serial);
    oneway void startDtmf(int serial, String s);
    oneway void stopDtmf(int serial);
    oneway void getRegistrationState(int serial);
    oneway void getSignalStrength(int serial);
    oneway void setNetworkQueryMode(int serial, int mode);
    oneway void setSignalStrengthReport(int serial, boolean enable);
    oneway void setSignalThresholdReport(int serial, int mode, in int[] thresholds);
    oneway void setPower(int serial, SehSatPowerType powerType);
    oneway void setGpsInfo(int serial, int latitude, int longitude);
    oneway void setImsi(int serial, String imsi);
    oneway void sendIccSimAuthentication(int serial, in SehSatSimAuthRespData authData);
    oneway void setImei(int serial, String imei);
    oneway void getSerialNumber(int serial);
    oneway void getAbsoluteRfChannelNumber(int serial);
    oneway void getTxPower(int serial);
    oneway void sendSMSExpectMore(int serial, in SehSatSmsMessage message);
    oneway void sendSms(int serial, in SehSatSmsMessage message);
    oneway void setSmscAddress(int serial, String smsc);
    oneway void sendLocationUserPermit(int serial, String permit);
    oneway void sendLocationData(int serial, String locationData);
    oneway void getSatelliteId(int serial);
    oneway void setDsiConfig(int serial, int mode, int value);
    oneway void sendRawAtCommand(int serial, String command);
    oneway void startNetworkSearch(int serial);
    oneway void cleanupNetworkInfo(int serial);
    oneway void enableIotMode(int serial);
    oneway void disableIotMode(int serial);
    oneway void getIotMode(int serial);
    oneway void getIotRegistrationState(int serial);
    oneway void setCombinedConfigMode(int serial, int mode);
    void setResponseFunctions(in ISehRadioSatelliteResponse radioResponse, in ISehRadioSatelliteIndication radioIndication);
}
