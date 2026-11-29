package vendor.samsung.hardware.radio.sim;

@VintfStability
parcelable SehSimPhonebookResponse {
    int[] lengthAlphas;
    int[] dataTypeAlphas;
    String[] alphaTags;
    int[] lengthNumbers;
    int[] dataTypeNumbers;
    String[] numbers;
    int recordIndex;
    int nextIndex;
}
