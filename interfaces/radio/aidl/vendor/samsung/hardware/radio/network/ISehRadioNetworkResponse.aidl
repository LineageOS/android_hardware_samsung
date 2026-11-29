package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;
import vendor.samsung.hardware.radio.network.SehCsgInfo;
import vendor.samsung.hardware.radio.network.SehNrIconType;
import vendor.samsung.hardware.radio.network.SehNrMode;
import vendor.samsung.hardware.radio.network.SehOperatorInfo;
import vendor.samsung.hardware.radio.network.SehPreferredNetworkInfo;
import vendor.samsung.hardware.radio.network.SehRoamingNetworkInfo;
import vendor.samsung.hardware.radio.network.SehVendorConfiguration;

@VintfStability
interface ISehRadioNetworkResponse {
    oneway void emergencyControlResponse(in SehRadioResponseInfo info);
    oneway void emergencySearchResponse(in SehRadioResponseInfo info, int respEmergencySearch);
    oneway void getAvailableNetworksResponse(in SehRadioResponseInfo info, in SehOperatorInfo[] networksInfo);
    oneway void getCnapResponse(in SehRadioResponseInfo info, int m);
    oneway void getCsgListResponse(in SehRadioResponseInfo info, in SehCsgInfo[] csgInfos);
    oneway void getDisable2gResponse(in SehRadioResponseInfo info, int isDisable);
    oneway void getNrIconTypeResponse(in SehRadioResponseInfo info, SehNrIconType nrIconType);
    oneway void getNrModeResponse(in SehRadioResponseInfo info, SehNrMode nrMode);
    oneway void getPreferredNetworkListResponse(in SehRadioResponseInfo info, in SehPreferredNetworkInfo[] infos);
    oneway void getRoamingNetworkInfoViaBLEResponse(in SehRadioResponseInfo info, in SehRoamingNetworkInfo[] networkInfo);
    oneway void getVendorSpecificConfigurationResponse(in SehRadioResponseInfo info, in SehVendorConfiguration[] configurations);
    oneway void selectCsgManualResponse(in SehRadioResponseInfo info);
    oneway void sendEncodedUssdResponse(in SehRadioResponseInfo info);
    oneway void sendRequestRawResponse(in SehRadioResponseInfo info, in byte[] data);
    oneway void sendRequestStringsResponse(in SehRadioResponseInfo info, in String[] data);
    oneway void setCurrentNetworkInfoViaBLEResponse(in SehRadioResponseInfo info);
    oneway void setDisable2gResponse(in SehRadioResponseInfo info);
    oneway void setImsCallListResponse(in SehRadioResponseInfo info);
    oneway void setNrModeResponse(in SehRadioResponseInfo info);
    oneway void setPreferredNetworkListResponse(in SehRadioResponseInfo info);
    oneway void setRoamingNetworkInfoViaBLEResponse(in SehRadioResponseInfo info);
    oneway void setScanResultViaBLEResponse(in SehRadioResponseInfo info);
    oneway void setVendorSpecificConfigurationResponse(in SehRadioResponseInfo info);
    oneway void getCpaiModelVersionResponse(in SehRadioResponseInfo info, int version, int status, in byte[] data);
    oneway void execCpaiModelUpdateResponse(in SehRadioResponseInfo info);
    oneway void getCpaiFeatureInfoResponse(in SehRadioResponseInfo info, int featureId, int status, in byte[] data);
    oneway void cfrmCpaiFeatureInfoResponse(in SehRadioResponseInfo info);
    oneway void setCpaiDataGatheringResponse(in SehRadioResponseInfo info);
    oneway void evtCpaiDataGatheringResponse(in SehRadioResponseInfo info);
    oneway void setCpaiDevAppMessageResponse(in SehRadioResponseInfo info);
}
