package vendor.samsung.hardware.radio.network;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehFallBackState {
    FALLBACK_TO_CS = 1,
    FALLBACK_TO_VOLTE = 2,
    FALLBACK_TO_VOWIFI = 3,
}
