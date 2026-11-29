package vendor.samsung.hardware.radio.channel;

@VintfStability
interface ISehRadioChannelCallback {
    oneway void receive(in byte[] data);
}
