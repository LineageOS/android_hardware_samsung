package vendor.samsung.hardware.radio.network;

import vendor.samsung.hardware.radio.SehRadioIndicationType;
import vendor.samsung.hardware.radio.network.SehBearerStatus;
import vendor.samsung.hardware.radio.network.SehCallDetails;
import vendor.samsung.hardware.radio.network.SehEnableStatus;
import vendor.samsung.hardware.radio.network.SehEriInfo;
import vendor.samsung.hardware.radio.network.SehExtendedRegStateResult;
import vendor.samsung.hardware.radio.network.SehFallBackState;
import vendor.samsung.hardware.radio.network.SehNrIconType;
import vendor.samsung.hardware.radio.network.SehSignalBar;
import vendor.samsung.hardware.radio.network.SehVendorConfiguration;

@VintfStability
interface ISehRadioNetworkIndication {
    oneway void acbInfoChanged(SehRadioIndicationType type, in int[] acbInfo);
    void callDetailsChanged(SehRadioIndicationType type, in SehCallDetails[] callDetails);
    oneway void csFallback(SehRadioIndicationType type, SehFallBackState state);
    oneway void currentNetworkScanIsRequested(SehRadioIndicationType type, byte mode);
    void eriInfoReceived(SehRadioIndicationType type, in SehEriInfo eriInfo);
    oneway void execute(SehRadioIndicationType type, String cmd);
    void extendedRegistrationState(SehRadioIndicationType type, in SehExtendedRegStateResult state);
    oneway void imsPreferenceChanged(SehRadioIndicationType type, in int[] imsPref);
    oneway void needTurnOnRadioIndication(SehRadioIndicationType type);
    oneway void nrBearerAllocationChanged(SehRadioIndicationType type, SehBearerStatus status);
    oneway void nrIconTypeChanged(SehRadioIndicationType type, SehNrIconType nrIconType);
    oneway void nrNetworkTypeAdded(SehRadioIndicationType type, SehEnableStatus status);
    oneway void roamingNetworkScanIsRequested(SehRadioIndicationType type, in byte[] scanData);
    void signalLevelInfoChanged(SehRadioIndicationType type, in SehSignalBar signalBarInfo);
    void vendorConfigurationChanged(SehRadioIndicationType type, in SehVendorConfiguration[] configurations);
    void cpaiModelUpdateNoti(SehRadioIndicationType type, int state);
    void cpaiFeatureInfoNoti(SehRadioIndicationType type, int featureId);
    void cpaiDataGatheringNoti(SehRadioIndicationType type, int featureId, in byte[] data);
    void cpaiDevAppMessageNoti(SehRadioIndicationType type, int msgId, int subId, in byte[] data);
}
