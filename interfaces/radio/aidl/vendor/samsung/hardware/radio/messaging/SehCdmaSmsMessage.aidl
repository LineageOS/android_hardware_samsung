package vendor.samsung.hardware.radio.messaging;

import vendor.samsung.hardware.radio.messaging.SehCdmaSmsAddress;
import vendor.samsung.hardware.radio.messaging.SehCdmaSmsSubaddress;

@VintfStability
@JavaDerive(toString=true)
parcelable SehCdmaSmsMessage {
    int teleserviceId;
    boolean isServicePresent;
    int serviceCategory;
    SehCdmaSmsAddress address;
    SehCdmaSmsSubaddress subAddress;
    byte[] bearerData;
}
