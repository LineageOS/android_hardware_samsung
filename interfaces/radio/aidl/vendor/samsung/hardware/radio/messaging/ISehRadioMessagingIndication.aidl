package vendor.samsung.hardware.radio.messaging;

import vendor.samsung.hardware.radio.SehRadioIndicationType;

@VintfStability
interface ISehRadioMessagingIndication {
    oneway void deviceReadyNoti(SehRadioIndicationType type);
    oneway void stkSmsSendResultIndication(SehRadioIndicationType type, int result);
}
