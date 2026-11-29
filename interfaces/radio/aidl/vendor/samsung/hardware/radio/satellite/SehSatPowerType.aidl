package vendor.samsung.hardware.radio.satellite;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehSatPowerType {
    OFF = 0,
    ON = 1,
    SHUTDOWN = 4,
    RESET = 6,
}
