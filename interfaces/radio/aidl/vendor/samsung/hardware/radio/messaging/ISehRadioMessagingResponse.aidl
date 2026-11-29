package vendor.samsung.hardware.radio.messaging;

import vendor.samsung.hardware.radio.SehRadioResponseInfo;
import vendor.samsung.hardware.radio.messaging.SehCbConfigArgs;
import vendor.samsung.hardware.radio.messaging.SehSendSmsResult;
import vendor.samsung.hardware.radio.messaging.SehSimMsgArgs;
import vendor.samsung.hardware.radio.messaging.SehStoredMsgCount;

@VintfStability
interface ISehRadioMessagingResponse {
    oneway void sendSmsResponse(in SehRadioResponseInfo info, in SehSendSmsResult sms);
    oneway void sendSMSExpectMoreResponse(in SehRadioResponseInfo info, in SehSendSmsResult sms);
    oneway void sendCdmaSmsResponse(in SehRadioResponseInfo info, in SehSendSmsResult sms);
    oneway void sendCdmaSmsExpectMoreResponse(in SehRadioResponseInfo info, in SehSendSmsResult sms);
    oneway void getStoredMsgCountFromSimResponse(in SehRadioResponseInfo info, in SehStoredMsgCount count);
    oneway void readSmsFromSimResponse(in SehRadioResponseInfo info, in SehSimMsgArgs msg);
    oneway void writeSmsToSimResponse(in SehRadioResponseInfo info, int index);
    oneway void getCellBroadcastConfigResponse(in SehRadioResponseInfo info, in SehCbConfigArgs configs);
    oneway void getImsRegistrationStateResponse(in SehRadioResponseInfo info, in int[] regState);
}
