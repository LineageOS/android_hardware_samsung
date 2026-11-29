package vendor.samsung.hardware.radio.messaging;

import vendor.samsung.hardware.radio.messaging.ISehRadioMessagingIndication;
import vendor.samsung.hardware.radio.messaging.ISehRadioMessagingResponse;
import vendor.samsung.hardware.radio.messaging.SehCdmaSmsMessage;
import vendor.samsung.hardware.radio.messaging.SehGsmSmsMessage;
import vendor.samsung.hardware.radio.messaging.SehSimMsgArgs;

@VintfStability
interface ISehRadioMessaging {
    oneway void getCellBroadcastConfig(int serial);
    oneway void getImsRegistrationState(int serial);
    oneway void getStoredMsgCountFromSim(int serial);
    oneway void readSmsFromSim(int serial, int index);
    oneway void sendCdmaSms(int serial, in SehCdmaSmsMessage sms);
    oneway void sendCdmaSmsExpectMore(int serial, in SehCdmaSmsMessage sms);
    oneway void sendSMSExpectMore(int serial, in SehGsmSmsMessage message);
    oneway void sendSms(int serial, in SehGsmSmsMessage message);
    void setResponseFunctions(in ISehRadioMessagingResponse radioResponse, in ISehRadioMessagingIndication radioIndication);
    oneway void writeSmsToSim(int serial, in SehSimMsgArgs smsWriteArgs);
}
