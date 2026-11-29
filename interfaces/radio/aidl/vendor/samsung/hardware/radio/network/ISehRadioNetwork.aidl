package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.network.ISehRadioNetworkIndication;
import vendor.samsung.hardware.radio.network.ISehRadioNetworkResponse;
import vendor.samsung.hardware.radio.network.SehCsgInfo;
import vendor.samsung.hardware.radio.network.SehCurrentNetworkInfo;
import vendor.samsung.hardware.radio.network.SehEncodedUssd;
import vendor.samsung.hardware.radio.network.SehImsCall;
import vendor.samsung.hardware.radio.network.SehNrMode;
import vendor.samsung.hardware.radio.network.SehPreferredNetworkInfo;
import vendor.samsung.hardware.radio.network.SehRoamingNetworkInfo;
import vendor.samsung.hardware.radio.network.SehVendorConfiguration;

@VintfStability
interface ISehRadioNetwork {
    oneway void emergencyControl(int serial, int enable);
    oneway void emergencySearch(int serial);
    oneway void getAvailableNetworks(int serial);
    oneway void getCnap(int serial);
    oneway void getCsgList(int serial);
    oneway void getDisable2g(int serial);
    oneway void getNrIconType(int serial);
    oneway void getNrMode(int serial);
    oneway void getPreferredNetworkList(int serial);
    oneway void getRoamingNetworkInfoViaBLE(int serial, byte mode, String plmn);
    oneway void getVendorSpecificConfiguration(int serial);
    oneway void selectCsgManual(int serial, in SehCsgInfo csgInfo);
    oneway void sendEncodedUssd(int serial, in SehEncodedUssd encodedUssd);
    oneway void sendRequestRaw(int serial, in byte[] data);
    oneway void sendRequestStrings(int serial, in String[] data);
    oneway void setCurrentNetworkInfoViaBLE(int serial, in SehCurrentNetworkInfo[] networkInfo);
    oneway void setDisable2g(int serial, int isDisable);
    oneway void setImsCallList(int serial, in SehImsCall[] callList);
    oneway void setNrMode(int serial, SehNrMode mode, boolean force);
    oneway void setPreferredNetworkList(int serial, in SehPreferredNetworkInfo info);
    void setResponseFunctions(in ISehRadioNetworkResponse radioResponse, in ISehRadioNetworkIndication radioIndication);
    oneway void setRoamingNetworkInfoViaBLE(int serial, in SehRoamingNetworkInfo[] networkInfo);
    oneway void setScanResultViaBLE(int serial, byte mode, byte result);
    oneway void setVendorSpecificConfiguration(int serial, in SehVendorConfiguration[] configurations);
    oneway void getCpaiModelVersion(int serial);
    oneway void execCpaiModelUpdate(int serial, int mode);
    oneway void getCpaiFeatureInfo(int serial, int featureId);
    oneway void cfrmCpaiFeatureInfo(int serial, int featureId, int result, in byte[] data);
    oneway void setCpaiDataGathering(int serial, int featureId, int mode, int interval, int duration);
    oneway void evtCpaiDataGathering(int serial, int featureId, in byte[] data);
    oneway void setCpaiDevAppMessage(int serial, int msgId, int subId, in byte[] data);
}
