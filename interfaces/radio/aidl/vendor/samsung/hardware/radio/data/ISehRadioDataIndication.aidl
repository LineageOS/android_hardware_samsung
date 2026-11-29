package vendor.samsung.hardware.radio.data;

import vendor.samsung.hardware.radio.SehRadioIndicationType;
import vendor.samsung.hardware.radio.data.SehApnProfile;
import vendor.samsung.hardware.radio.data.SehPacketUsage;
import vendor.samsung.hardware.radio.data.SehRrcStateInfo;

@VintfStability
interface ISehRadioDataIndication {
    oneway void rrcStateChanged(SehRadioIndicationType type, in SehRrcStateInfo state);
    oneway void timerStatusChangedInd(SehRadioIndicationType type, in int[] eventNoti);
    SehApnProfile needApnProfileIndication(String select);
    int needSettingValueIndication(String key, String table);
    SehPacketUsage needPacketUsage(String iface);
}
