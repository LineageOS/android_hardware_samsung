package vendor.samsung.hardware.radio.network;

@VintfStability
@Backing(type="int")
@JavaDerive(toString=true)
enum SehBearerStatus {
    NR_BEARER_STATUS_NOT_ALLOCATED = 0,
    NR_BEARER_STATUS_ALLOCATED = 1,
    NR_BEARER_STATUS_MMW_ALLOCATED = 2,
}
