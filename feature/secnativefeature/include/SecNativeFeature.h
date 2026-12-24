/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <map>
#include <string>

class SecNativeFeature {
  public:
    SecNativeFeature();
    ~SecNativeFeature();

    static SecNativeFeature* getInstance();

    bool getEnableStatus(const char* tag);
    bool getEnableStatus(const char* tag, bool defaultValue);
    bool getEnableStatus(int phoneId, const char* tag);
    bool getEnableStatus(int phoneId, const char* tag, bool defaultValue);

    const char* getString(const char* tag);
    const char* getString(const char* tag, char* defaultValue);
    const char* getString(int phoneId, const char* tag);
    const char* getString(int phoneId, const char* tag, char* defaultValue);

    int getInteger(const char* tag);
    int getInteger(const char* tag, int defaultValue);
    int getInteger(int phoneId, const char* tag);
    int getInteger(int phoneId, const char* tag, int defaultValue);

  private:
    std::map<std::string, std::string> mFeatureList;

    static SecNativeFeature* _instance;

    void _loadFeatureFile();
    int _loadFeature(char* primaryPath, char* secondaryPath,
                     std::map<std::string, std::string>* features);
};
