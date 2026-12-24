/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

bool FloatingFeature_getEnableStatus(const char* tag);
bool FloatingFeature_getEnableStatusWithDefault(const char* tag, bool defaultValue);

int FloatingFeature_getInteger(const char* tag);
int FloatingFeature_getIntegerWithDefault(const char* tag, int defaultValue);

const char* FloatingFeature_getString(const char* tag);
const char* FloatingFeature_getStringWithDefault(const char* tag, const char* defaultValue);

#ifdef __cplusplus
}
#endif
