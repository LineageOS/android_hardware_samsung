/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>

#ifdef __cplusplus
#include <utils/Errors.h>
#include <utils/KeyedVector.h>
#include <utils/String8.h>
#include <cstdint>

namespace android {

extern const char* OMC_PATH[];

enum dolby_device_type_t {
    DOLBY_DEVICE_SPK = 0,
    DOLBY_DEVICE_EAR = 1,
    DOLBY_DEVICE_BT = 2,
    DOLBY_DEVICE_COUNT = 3,
};

class AudioInfo {
  public:
    static AudioInfo* GetInstance();

    AudioInfo();
    ~AudioInfo();

    char* GetMpsSalesCode();
    void CheckOMCUpdate();
    int removeDirectory(const char* path);
    char* FindOmcFile(int index, char* fileName, char* subPath);
    char* GetOmcFilePath(char* fileName, char* subPath);
    char* GetTuningFilePath(char* fileName);
    char* GetAudioDataPath(char* fileName);

    void setLoggingDefaultValue();
    KeyedVector<String8, String8>& getLoggingValue();

    status_t setString(const String8& key, const String8& value);
    status_t setInteger(const String8& key, int value, int mode);
    status_t setDouble(const String8& key, double value, int mode);

    status_t getString(const String8& key, String8& value);
    status_t getInteger(const String8& key, int& value);
    status_t getDouble(const String8& key, double& value);

    void setDolbyData();
    void updateDolbyData(dolby_device_type_t deviceType, bool enabled);

    static void printLatencyProfiling(const void* buffer, size_t bytes, int format,
                                      const char* tag);
    static int getBixbyCustomWakeupVersion();

  private:
    static constexpr size_t kPathBufSize = 92;

    static AudioInfo* mInstance;

    char mAudioDataPath[kPathBufSize];
    char mOmcFilePath[kPathBufSize];
    char mFoundOmcPath[kPathBufSize];
    char mTuningFilePath[kPathBufSize];
    char mMpsSalesCode[4];
    KeyedVector<String8, String8> mLoggingMap;
    int mDolbyData[4];
    [[maybe_unused]] uint16_t mReserved;
};

}  // namespace android

extern "C" {
#endif

char* get_audio_data_path(char* fileName);
int sec_send_native_intent(const char* action, const char* extraKey, int extraValue);
void printLatencyProfiling(const void* buffer, size_t bytes, int format, const char* tag);
int getBixbyCustomWakeupVersion(void);

#ifdef __cplusplus
}
#endif
