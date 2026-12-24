/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "FloatingFeature.h"
#include "SemFloatingFeature.h"

extern "C" bool FloatingFeature_getEnableStatus(const char* tag) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return false;
    }
    return instance->getEnableStatus(tag);
}

extern "C" bool FloatingFeature_getEnableStatusWithDefault(const char* tag, bool defaultValue) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getEnableStatus(tag, defaultValue);
}

extern "C" int FloatingFeature_getInteger(const char* tag) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return -1;
    }
    return instance->getInteger(tag);
}

extern "C" int FloatingFeature_getIntegerWithDefault(const char* tag, int defaultValue) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getInteger(tag, defaultValue);
}

extern "C" const char* FloatingFeature_getString(const char* tag) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return "";
    }
    return instance->getString(tag);
}

extern "C" const char* FloatingFeature_getStringWithDefault(const char* tag,
                                                            const char* defaultValue) {
    SemFloatingFeature* instance = SemFloatingFeature::getInstance();
    if (instance == nullptr) {
        return defaultValue;
    }
    return instance->getString(tag, const_cast<char*>(defaultValue));
}
