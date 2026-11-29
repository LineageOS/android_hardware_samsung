package vendor.samsung.hardware.radio.satellite;

import vendor.samsung.hardware.radio.SehRadioIndicationType;
import vendor.samsung.hardware.radio.satellite.SehSatCallDisplayInfo;
import vendor.samsung.hardware.radio.satellite.SehSatCallEndReason;
import vendor.samsung.hardware.radio.satellite.SehSatIotRegState;
import vendor.samsung.hardware.radio.satellite.SehSatRadioState;
import vendor.samsung.hardware.radio.satellite.SehSatRegStateResult;
import vendor.samsung.hardware.radio.satellite.SehSatSignalStrength;
import vendor.samsung.hardware.radio.satellite.SehSatSimAuthReqData;
import vendor.samsung.hardware.radio.satellite.SehSatStatusReport;

@VintfStability
interface ISehRadioSatelliteIndication {
    oneway void callStateChanged(SehRadioIndicationType type);
    oneway void callEndReasonUpdated(SehRadioIndicationType type, in SehSatCallEndReason endReason);
    oneway void callNumberDisplayInfoUpdated(SehRadioIndicationType type, in SehSatCallDisplayInfo displayInfo);
    oneway void registrationStateChanged(SehRadioIndicationType type, in SehSatRegStateResult regState);
    oneway void signalStrenghChanged(SehRadioIndicationType type, in SehSatSignalStrength signalStrength);
    oneway void requestGpsData(SehRadioIndicationType type);
    oneway void radioStateChanged(SehRadioIndicationType type, SehSatRadioState radioState);
    oneway void requestIccSimAuthentication(SehRadioIndicationType type, in SehSatSimAuthReqData authData);
    oneway void simAuthenticationFailed(SehRadioIndicationType type);
    oneway void newSms(SehRadioIndicationType type, in byte[] pdu);
    oneway void newSmsStatusReport(SehRadioIndicationType type, in SehSatStatusReport statusReport);
    oneway void iotRegistrationStateChanged(SehRadioIndicationType type, in SehSatIotRegState regState);
}
