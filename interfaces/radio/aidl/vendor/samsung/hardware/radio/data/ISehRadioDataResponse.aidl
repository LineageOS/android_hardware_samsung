package vendor.samsung.hardware.radio.data;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;

@VintfStability
interface ISehRadioDataResponse {
    oneway void setDataAllowedResponse(in SehRadioResponseInfo info);
    oneway void setMobileDataSettingResponse(in SehRadioResponseInfo info);
}
