/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SecNativeFeatureCIf.h"
#include "SecNativeFeature.h"

extern "C" bool SecNativeFeature_getEnableStatus(const char* tag) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return false;
    }
    return instance->getEnableStatus(tag);
}

extern "C" bool SecNativeFeature_getEnableStatusWithDefault(const char* tag, bool defaultValue) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getEnableStatus(tag, defaultValue);
}

extern "C" int SecNativeFeature_getInteger(const char* tag) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return -1;
    }
    return instance->getInteger(tag);
}

extern "C" int SecNativeFeature_getIntegerWithDefault(const char* tag, int defaultValue) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getInteger(tag, defaultValue);
}

extern "C" const char* SecNativeFeature_getString(const char* tag) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return "";
    }
    return instance->getString(tag);
}

extern "C" const char* SecNativeFeature_getStringWithDefault(const char* tag,
                                                             const char* defaultValue) {
    SecNativeFeature* instance = SecNativeFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getString(tag, const_cast<char*>(defaultValue));
}
