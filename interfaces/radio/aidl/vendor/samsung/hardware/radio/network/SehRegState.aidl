package vendor.samsung.hardware.radio.network;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehRegState {
    NOT_REG_MT_NOT_SEARCHING_OP = 0,
    REG_HOME = 1,
    NOT_REG_MT_SEARCHING_OP = 2,
    REG_DENIED = 3,
    UNKNOWN = 4,
    REG_ROAMING = 5,
    NOT_REG_MT_NOT_SEARCHING_OP_EM = 10,
    NOT_REG_MT_SEARCHING_OP_EM = 12,
    REG_DENIED_EM = 13,
    UNKNOWN_EM = 14,
}
