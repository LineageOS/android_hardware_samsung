package vendor.samsung.hardware.radio.network;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehCallType {
    VOICE = 0,
    VS_TX = 1,
    VS_RX = 2,
    VT = 3,
}
