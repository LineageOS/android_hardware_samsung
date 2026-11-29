package vendor.samsung.hardware.radio.satellite;

@VintfStability
@JavaDerive(toString=true)
parcelable SehSatCall {
    int index;
    int dir;
    int status;
    int mode;
    boolean mpty;
    String number;
    int type;
    String alpha;
    int priority;
    int cli;
}
