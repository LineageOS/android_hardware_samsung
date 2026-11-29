package vendor.samsung.hardware.radio.messaging;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCdmaSmsAddress {
    const int DIGIT_MODE_FOUR_BIT = 0;
    const int DIGIT_MODE_EIGHT_BIT = 1;
    const int NUMBER_TYPE_UNKNOWN = 0;
    const int NUMBER_TYPE_INTERNATIONAL_OR_DATA_IP = 1;
    const int NUMBER_TYPE_NATIONAL_OR_INTERNET_MAIL = 2;
    const int NUMBER_TYPE_NETWORK = 3;
    const int NUMBER_TYPE_SUBSCRIBER = 4;
    const int NUMBER_TYPE_ALPHANUMERIC = 5;
    const int NUMBER_TYPE_ABBREVIATED = 6;
    const int NUMBER_TYPE_RESERVED_7 = 7;
    const int NUMBER_PLAN_UNKNOWN = 0;
    const int NUMBER_PLAN_TELEPHONY = 1;
    const int NUMBER_PLAN_RESERVED_2 = 2;
    const int NUMBER_PLAN_DATA = 3;
    const int NUMBER_PLAN_TELEX = 4;
    const int NUMBER_PLAN_RESERVED_5 = 5;
    const int NUMBER_PLAN_RESERVED_6 = 6;
    const int NUMBER_PLAN_RESERVED_7 = 7;
    const int NUMBER_PLAN_RESERVED_8 = 8;
    const int NUMBER_PLAN_PRIVATE = 9;
    const int NUMBER_PLAN_RESERVED_10 = 10;
    const int NUMBER_PLAN_RESERVED_11 = 11;
    const int NUMBER_PLAN_RESERVED_12 = 12;
    const int NUMBER_PLAN_RESERVED_13 = 13;
    const int NUMBER_PLAN_RESERVED_14 = 14;
    const int NUMBER_PLAN_RESERVED_15 = 15;

    int digitMode;
    boolean isNumberModeDataNetwork;
    int numberType;
    int numberPlan;
    byte[] digits;
}
