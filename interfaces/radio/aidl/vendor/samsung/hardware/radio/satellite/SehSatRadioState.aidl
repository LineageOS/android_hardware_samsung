package vendor.samsung.hardware.radio.satellite;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehSatRadioState {
    OFF = 0,
    UNAVAILABLE = 1,
    ON = 10,
}
