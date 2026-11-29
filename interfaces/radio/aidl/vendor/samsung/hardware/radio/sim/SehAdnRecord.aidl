package vendor.samsung.hardware.radio.sim;

@VintfStability
parcelable SehAdnRecord {
    byte[] name;
    int nameDcs;
    int nameLength;
    String number;
    byte[] gsm8bitEmail;
    int gsm8bitEmailLength;
    String anr;
    String anrA;
    String anrB;
    String anrC;
    byte[] sne;
    int sneLength;
    int sneDcs;
}
