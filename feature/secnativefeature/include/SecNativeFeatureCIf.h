/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool SecNativeFeature_getEnableStatus(const char* tag);
bool SecNativeFeature_getEnableStatusWithDefault(const char* tag, bool defaultValue);

int SecNativeFeature_getInteger(const char* tag);
int SecNativeFeature_getIntegerWithDefault(const char* tag, int defaultValue);

const char* SecNativeFeature_getString(const char* tag);
const char* SecNativeFeature_getStringWithDefault(const char* tag, const char* defaultValue);

#ifdef __cplusplus
}
#endif
