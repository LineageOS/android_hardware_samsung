package vendor.samsung.hardware.radio.sim;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehPinState {
    UNKNOWN = 0,
    ENABLED_NOT_VERIFIED = 1,
    ENABLED_VERIFIED = 2,
    DISABLED = 3,
    ENABLED_BLOCKED = 4,
    ENABLED_PERM_BLOCKED = 5,
}
