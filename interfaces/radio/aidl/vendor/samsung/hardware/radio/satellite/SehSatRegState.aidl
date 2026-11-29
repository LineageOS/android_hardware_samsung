package vendor.samsung.hardware.radio.satellite;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehSatRegState {
    NOT_REG_MT_NOT_SEARCHING_OP = 0,
    REG_HOME = 1,
    NOT_REG_MT_SEARCHING_OP = 2,
    REG_DENIED = 3,
    UNKNOWN = 4,
    REG_ROAMING = 5,
}
