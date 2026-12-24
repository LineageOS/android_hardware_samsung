/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

class SemFloatingFeature {
  public:
    SemFloatingFeature();
    ~SemFloatingFeature();

    static SemFloatingFeature* getInstance();

    bool getEnableStatus(const char* tag);
    bool getEnableStatus(const char* tag, bool defaultValue);

    const char* getString(const char* tag);
    const char* getString(const char* tag, char* defaultValue);

    int getInteger(const char* tag);
    int getInteger(const char* tag, int defaultValue);

  private:
    static SemFloatingFeature* _instance;

    int _loadFeature();
};
