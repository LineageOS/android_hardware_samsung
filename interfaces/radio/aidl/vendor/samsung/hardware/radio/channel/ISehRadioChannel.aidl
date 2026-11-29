package vendor.samsung.hardware.radio.channel;

import vendor.samsung.hardware.radio.channel.ISehRadioChannelCallback;

@VintfStability
interface ISehRadioChannel {
    oneway void setCallback(in ISehRadioChannelCallback callback);
    oneway void send(in byte[] data);
}
