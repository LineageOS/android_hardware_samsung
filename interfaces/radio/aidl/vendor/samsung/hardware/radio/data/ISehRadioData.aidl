package vendor.samsung.hardware.radio.data;

import vendor.samsung.hardware.radio.data.ISehRadioDataIndication;
import vendor.samsung.hardware.radio.data.ISehRadioDataResponse;
import vendor.samsung.hardware.radio.data.SehAllowDataParam;

@VintfStability
interface ISehRadioData {
    oneway void setDataAllowed(int serial, boolean allow, in SehAllowDataParam param);
    oneway void setMobileDataSetting(int serial, boolean dataEnabled, boolean roamingEnabled);
    void setResponseFunctions(in ISehRadioDataResponse radioResponse, in ISehRadioDataIndication radioIndication);
}
