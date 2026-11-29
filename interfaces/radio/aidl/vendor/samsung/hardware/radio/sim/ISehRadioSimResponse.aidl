package vendor.samsung.hardware.radio.sim;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;
import vendor.samsung.hardware.radio.sim.SehCardStatus;
import vendor.samsung.hardware.radio.sim.SehPhonebookInfo;
import vendor.samsung.hardware.radio.sim.SehSimLockInfo;
import vendor.samsung.hardware.radio.sim.SehSimPhonebookResponse;

@VintfStability
interface ISehRadioSimResponse {
    oneway void getIccCardStatusResponse(in SehRadioResponseInfo info, in SehCardStatus cardStatus);
    oneway void supplyNetworkDepersonalizationResponse(in SehRadioResponseInfo info, int remainingRetries);
    oneway void getPhonebookStorageInfoResponse(in SehRadioResponseInfo info, in SehPhonebookInfo phonebookInfo);
    oneway void getUsimPhonebookCapabilityResponse(in SehRadioResponseInfo info, in int[] phonebookCapability);
    oneway void setSimOnOffResponse(in SehRadioResponseInfo info);
    oneway void setSimInitEventResponse(in SehRadioResponseInfo info);
    oneway void getSimLockInfoResponse(in SehRadioResponseInfo info, in SehSimLockInfo simLockInfo);
    oneway void supplyIccPersonalizationResponse(in SehRadioResponseInfo info);
    oneway void changeIccPersonalizationResponse(in SehRadioResponseInfo info);
    oneway void getPhonebookEntryResponse(in SehRadioResponseInfo info, in SehSimPhonebookResponse phonebookResp);
    oneway void accessPhonebookEntryResponse(in SehRadioResponseInfo info, int simPhonebookAccessResp);
    oneway void getAtrResponse(in SehRadioResponseInfo info, String atr);
}
