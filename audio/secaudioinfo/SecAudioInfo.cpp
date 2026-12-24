/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "AudioInfo"

#include "SecAudioInfo.h"

#include <SemFloatingFeature.h>
#include <binder/IServiceManager.h>
#include <binder/Parcel.h>
#include <cutils/properties.h>
#include <dirent.h>
#include <log/log.h>
#include <unistd.h>
#include <utils/String16.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace android {

const char* OMC_PATH[] = {
        "/omr",
        "/omr/res",
        "/system/omc",
        "/system/omc/single",
        "/odm/etc/omc",
        "/odm/etc/omc/single",
        "/product/omc",
        "/product/omc/single",
        "/prism/media/carriers",
        "/prism/media/carriers/single",
};

namespace {

constexpr size_t kOmcPathCount = sizeof(OMC_PATH) / sizeof(OMC_PATH[0]);

constexpr const char* kLoggingKeys[] = {
        "FM_FWBT", "FM_FVBT", "HW_CSPT", "HW_CSPV", "HW_CSPC", "HW_CRET", "HW_CREV", "HW_CREC",
        "HW_CEAT", "HW_CEAV", "HW_CEAC", "HW_CBTT", "HW_CBTC", "HW_CUST", "HW_CUSV", "HW_CUSC",
        "HW_MSPT", "HW_MSPV", "HW_MSPC", "HW_MEAT", "HW_MEAV", "HW_MEAC", "HW_MBTT", "HW_MBTV",
        "HW_MBTC", "HW_MUST", "HW_MUSV", "HW_MUSC", "HW_MEDT", "HW_MEDV", "HW_MEDC", "HW_REVC",
        "HW_EVSC", "HW_3EJC", "HW_4EJC", "FW_DSDC", "HW_DLBY", "MU_MSVL", "MU_MEVL", "FW_VSMC",
        "MU_MUHV", "HW_MUHT", "HW_MUHV", "HW_MUHC",
};

constexpr const char* kDolbyPrefixes[DOLBY_DEVICE_COUNT] = {
        "SPK:",
        "EAR:",
        "BT:",
};

constexpr int kSetModeOverwrite = 1;
constexpr int kSetModeAccumulate = 2;

constexpr uint32_t kBroadcastIntentTransaction = 14;
constexpr int32_t kBundleMagic = 0x4c444e42;  // 'BNDL'
constexpr int32_t kBundleValInteger = 1;

}  // namespace

AudioInfo* AudioInfo::mInstance = nullptr;

AudioInfo* AudioInfo::GetInstance() {
    if (mInstance == nullptr) {
        mInstance = new AudioInfo();
    }
    return mInstance;
}

AudioInfo::AudioInfo() : mReserved(0) {
    std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
    std::memset(mOmcFilePath, 0, sizeof(mOmcFilePath));
    std::memset(mFoundOmcPath, 0, sizeof(mFoundOmcPath));
    std::memset(mTuningFilePath, 0, sizeof(mTuningFilePath));
    std::memset(mMpsSalesCode, 0, sizeof(mMpsSalesCode));
    GetMpsSalesCode();
    setLoggingDefaultValue();
}

AudioInfo::~AudioInfo() {
    if (mInstance == this) {
        mInstance = nullptr;
    }
    std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
    std::memset(mOmcFilePath, 0, sizeof(mOmcFilePath));
    std::memset(mFoundOmcPath, 0, sizeof(mFoundOmcPath));
    std::memset(mTuningFilePath, 0, sizeof(mTuningFilePath));
    std::memset(mMpsSalesCode, 0, sizeof(mMpsSalesCode));
}

char* AudioInfo::GetMpsSalesCode() {
    if (std::strlen(mMpsSalesCode) == 0) {
        FILE* fp = std::fopen("/efs/imei/mps_code.dat", "r");
        if (fp == nullptr) {
            ALOGE("%s ==> cannot open file\n", "/efs/imei/mps_code.dat");
        } else {
            (void)std::fgets(mMpsSalesCode, sizeof(mMpsSalesCode), fp);
            std::fclose(fp);
            ALOGD("MPS_CODE : %s, get MPS_CODE\n", mMpsSalesCode);
        }
    }
    return mMpsSalesCode;
}

void AudioInfo::CheckOMCUpdate() {
    char prop[PROPERTY_VALUE_MAX] = {0};
    property_get("persist.audio.sales_code", prop, "");
    if (prop[0] == '\0') {
        property_set("persist.audio.sales_code", mMpsSalesCode);
        ALOGD("first OMC setting\n");
    } else if (std::strcmp(prop, mMpsSalesCode) != 0) {
        property_set("persist.audio.sales_code", mMpsSalesCode);
        ALOGD("OMC changed.\n");
    }
}

int AudioInfo::removeDirectory(const char* path) {
    if (path == nullptr) {
        return 0;
    }

    DIR* dir = opendir(path);
    if (dir == nullptr) {
        return 0;
    }

    struct dirent* entry = nullptr;
    while ((entry = readdir(dir)) != nullptr) {
        if (std::strcmp(entry->d_name, ".") == 0 || std::strcmp(entry->d_name, "..") == 0 ||
            std::strcmp(entry->d_name, "lost+found") == 0) {
            continue;
        }
        char entryPath[256] = {0};
        std::snprintf(entryPath, sizeof(entryPath), "%s/%s", path, entry->d_name);
        std::remove(entryPath);
    }

    closedir(dir);
    return rmdir(path);
}

char* AudioInfo::FindOmcFile(int index, char* fileName, char* subPath) {
    std::memset(mFoundOmcPath, 0, sizeof(mFoundOmcPath));
    if (index < 0 || static_cast<size_t>(index) >= kOmcPathCount || fileName == nullptr ||
        subPath == nullptr) {
        return mFoundOmcPath;
    }

    if (index < 2) {
        std::snprintf(mFoundOmcPath, sizeof(mFoundOmcPath), "%s%s%s", OMC_PATH[index], subPath,
                      fileName);
    } else {
        std::snprintf(mFoundOmcPath, sizeof(mFoundOmcPath), "%s/%.3s%s%s", OMC_PATH[index],
                      mMpsSalesCode, subPath, fileName);
    }
    return mFoundOmcPath;
}

char* AudioInfo::GetOmcFilePath(char* fileName, char* subPath) {
    std::memset(mOmcFilePath, 0, sizeof(mOmcFilePath));
    if (std::strlen(mMpsSalesCode) != 0) {
        for (size_t i = 0; i < kOmcPathCount; ++i) {
            strlcpy(mOmcFilePath, FindOmcFile(static_cast<int>(i), fileName, subPath),
                    sizeof(mOmcFilePath));
            ALOGD("%zu OMC path check : %s", i + 1, mOmcFilePath);
            if (access(mOmcFilePath, F_OK) == 0) {
                if (i >= 2 || access("/efs/imei/omc.txt", F_OK) != 0) {
                    return mOmcFilePath;
                }
            }
        }
    }

    std::memset(mOmcFilePath, 0, sizeof(mOmcFilePath));
    return mOmcFilePath;
}

char* AudioInfo::GetTuningFilePath(char* fileName) {
    std::memset(mTuningFilePath, 0, sizeof(mTuningFilePath));
    if (fileName != nullptr) {
        std::snprintf(mTuningFilePath, sizeof(mTuningFilePath), "/data/snd%s", fileName);
    }
    return mTuningFilePath;
}

char* AudioInfo::GetAudioDataPath(char* fileName) {
    if (fileName == nullptr) {
        std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
        return mAudioDataPath;
    }

    char* omcPath = GetOmcFilePath(fileName, const_cast<char*>("/res/etc"));
    if (std::strlen(omcPath) != 0 && access(omcPath, F_OK) == 0) {
        ALOGD("use AudioDataPath : %s\n", omcPath);
        return omcPath;
    }

    std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
    std::snprintf(mAudioDataPath, sizeof(mAudioDataPath), "/system/etc%s", fileName);
    if (access(mAudioDataPath, F_OK) == 0) {
        ALOGD("use AudioDataPath : %s\n", mAudioDataPath);
        return mAudioDataPath;
    }

    std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
    std::snprintf(mAudioDataPath, sizeof(mAudioDataPath), "/system/vendor/etc%s", fileName);
    if (access(mAudioDataPath, F_OK) == 0) {
        ALOGD("use AudioDataPath : %s\n", mAudioDataPath);
        return mAudioDataPath;
    }

    ALOGD("can not find AudioDataPath for fileName:%s\n", fileName);
    std::memset(mAudioDataPath, 0, sizeof(mAudioDataPath));
    return mAudioDataPath;
}

void AudioInfo::setLoggingDefaultValue() {
    mLoggingMap.clear();
    for (const char* key : kLoggingKeys) {
        setInteger(String8(key), -1, kSetModeOverwrite);
    }
    for (int& val : mDolbyData) {
        val = -1;
    }
    setDolbyData();
}

KeyedVector<String8, String8>& AudioInfo::getLoggingValue() {
    return mLoggingMap;
}

status_t AudioInfo::setString(const String8& key, const String8& value) {
    ssize_t idx = mLoggingMap.indexOfKey(key);
    if (idx < 0) {
        mLoggingMap.add(key, value);
        return NO_ERROR;
    }
    mLoggingMap.editValueAt(static_cast<size_t>(idx)).setTo(value);
    return ALREADY_EXISTS;
}

status_t AudioInfo::setInteger(const String8& key, int value, int mode) {
    ssize_t idx = mLoggingMap.indexOfKey(key);
    if (idx >= 0) {
        int cur = 0;
        if (std::sscanf(mLoggingMap.valueAt(static_cast<size_t>(idx)).c_str(), "%d", &cur) != 1) {
            ALOGE("%s INVALID_OPERATION", __FUNCTION__);
            return INVALID_OPERATION;
        }
        if (mode == kSetModeAccumulate) {
            if (cur == -1) {
                cur = 0;
            }
            value = cur + value;
        } else if (mode != kSetModeOverwrite) {
            value = cur;
        }
    }

    char buf[12] = {0};
    if (std::snprintf(buf, sizeof(buf), "%d", value) < 1) {
        ALOGE("%s BAD_VALUE", __FUNCTION__);
        return BAD_VALUE;
    }
    return setString(key, String8(buf));
}

status_t AudioInfo::setDouble(const String8& key, double value, int mode) {
    ssize_t idx = mLoggingMap.indexOfKey(key);
    if (idx >= 0) {
        double cur = 0.0;
        if (std::sscanf(mLoggingMap.valueAt(static_cast<size_t>(idx)).c_str(), "%lf", &cur) != 1) {
            ALOGE("%s INVALID_OPERATION", __FUNCTION__);
            return INVALID_OPERATION;
        }
        if (mode == kSetModeAccumulate) {
            if (cur == -1.0) {
                cur = 0.0;
            }
            value = cur + value;
        } else if (mode != kSetModeOverwrite) {
            value = cur;
        }
    }

    char buf[23] = {0};
    if (std::snprintf(buf, sizeof(buf), "%lf", value) < 1) {
        ALOGE("%s BAD_VALUE", __FUNCTION__);
        return BAD_VALUE;
    }
    return setString(key, String8(buf));
}

status_t AudioInfo::getString(const String8& key, String8& value) {
    ssize_t idx = mLoggingMap.indexOfKey(key);
    if (idx < 0) {
        ALOGE("%s Invalid key: %s", __FUNCTION__, key.c_str());
        return BAD_VALUE;
    }
    value.setTo(mLoggingMap.valueAt(static_cast<size_t>(idx)));
    return NO_ERROR;
}

status_t AudioInfo::getInteger(const String8& key, int& value) {
    String8 str;
    value = 0;
    status_t err = getString(key, str);
    if (err != NO_ERROR) {
        return err;
    }
    int parsed = 0;
    if (std::sscanf(str.c_str(), "%d", &parsed) != 1) {
        ALOGE("%s INVALID_OPERATION", __FUNCTION__);
        return INVALID_OPERATION;
    }
    value = parsed;
    return NO_ERROR;
}

status_t AudioInfo::getDouble(const String8& key, double& value) {
    String8 str;
    value = 0.0;
    status_t err = getString(key, str);
    if (err != NO_ERROR) {
        return err;
    }
    double parsed = 0.0;
    if (std::sscanf(str.c_str(), "%lf", &parsed) != 1) {
        ALOGE("%s INVALID_OPERATION", __FUNCTION__);
        return INVALID_OPERATION;
    }
    value = parsed;
    return NO_ERROR;
}

void AudioInfo::setDolbyData() {
    String8 value;
    char numBuf[3] = {0};

    for (int i = 0; i < DOLBY_DEVICE_COUNT; ++i) {
        if (std::snprintf(numBuf, sizeof(numBuf), "%d", mDolbyData[i]) < 1) {
            ALOGE("%s BAD_VALUE", __FUNCTION__);
            return;
        }
        value.append(String8(kDolbyPrefixes[i]));
        value.append(String8(numBuf));
        if (i < DOLBY_DEVICE_COUNT - 1) {
            value.append(",");
        }
    }
    setString(String8("HW_DLBY"), value);
}

void AudioInfo::updateDolbyData(dolby_device_type_t deviceType, bool enabled) {
    if (deviceType < 0 || deviceType >= DOLBY_DEVICE_COUNT) {
        return;
    }
    const int val = enabled ? 1 : 0;
    if (mDolbyData[deviceType] < val) {
        mDolbyData[deviceType] = val;
        setDolbyData();
    }
}

void AudioInfo::printLatencyProfiling(const void* buffer, size_t bytes, int format,
                                      const char* tag) {
    if (buffer == nullptr || tag == nullptr) {
        return;
    }

    size_t sampleSize = 0;
    switch (format) {
        case 1:
        case 0x0d000000:
            sampleSize = 2;
            break;
        case 2:
        case 6:
            return;
        case 3:
        case 4:
        case 5:
            sampleSize = 4;
            break;
        default:
            return;
    }

    const size_t samples = bytes / sampleSize;
    if (samples == 0) {
        return;
    }

    if (format == 5) {
        const auto* data = static_cast<const float*>(buffer);
        float sum = 0.0f;
        for (size_t i = 0; i < samples; ++i) {
            sum += std::fabs(data[i]);
        }
        if (sum > 1.0f) {
            ALOGI("[Latency Profiling][%s] Sent pulse signal, samples %zu(format 0x%x), sum %f",
                  tag, samples, format, sum);
        }
    } else if (format == 4) {
        const auto* data = static_cast<const int32_t*>(buffer);
        uint64_t sum = 0;
        for (size_t i = 0; i < samples; ++i) {
            const int32_t v = data[i];
            sum += static_cast<uint32_t>(v < 0 ? -static_cast<uint32_t>(v) : v);
        }
        const uint64_t avg = sum / samples;
        if (avg > 2000 && ((avg >> 12) > 0x7c || std::strcmp(tag, "HAL") != 0)) {
            ALOGI("[Latency Profiling][%s] Sent pulse signal, samples %zu(format 0x%x), sum %ld",
                  tag, samples, format, static_cast<long>(sum));
        }
    } else if (format == 1) {
        const auto* data = static_cast<const int16_t*>(buffer);
        uint64_t sum = 0;
        for (size_t i = 0; i < samples; ++i) {
            sum += static_cast<uint32_t>(std::abs(static_cast<int>(data[i])));
        }
        if ((sum / samples) > 5) {
            ALOGI("[Latency Profiling][%s] Sent pulse signal, samples %zu(format 0x%x), sum %ld",
                  tag, samples, format, static_cast<long>(sum));
        }
    }
}

int AudioInfo::getBixbyCustomWakeupVersion() {
    return SemFloatingFeature::getInstance()->getInteger(
            "SEC_FLOATING_FEATURE_BIXBY_SUPPORT_CUSTOM_WAKEUP");
}

}  // namespace android

extern "C" char* get_audio_data_path(char* fileName) {
    return android::AudioInfo::GetInstance()->GetAudioDataPath(fileName);
}

extern "C" int sec_send_native_intent(const char* action, const char* extraKey, int extraValue) {
    using namespace android;

    sp<IServiceManager> sm = defaultServiceManager();
    if (sm == nullptr) {
        return -1;
    }

    sp<IBinder> am = sm->checkService(String16("activity"));
    if (am == nullptr) {
        return -1;
    }

    Parcel data;
    Parcel reply;
    data.writeInterfaceToken(String16("android.app.IActivityManager"));
    data.writeStrongBinder(nullptr);
    data.writeString16(String16(action ? action : ""));
    data.writeInt32(0);
    data.writeString16(nullptr, 0);
    data.writeInt32(0);
    data.writeString16(nullptr, 0);
    data.writeString16(nullptr, 0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(0);
    data.writeInt32(1);
    data.writeInt32(kBundleMagic);

    const size_t startPos = data.dataPosition();
    data.writeInt32(1);
    data.writeInt32(0);
    data.writeString16(String16(extraKey ? extraKey : ""));
    data.writeInt32(kBundleValInteger);
    data.writeInt32(extraValue);

    const size_t endPos = data.dataPosition();
    data.setDataPosition(startPos - 8);
    data.writeInt32(static_cast<int32_t>(endPos - startPos));
    data.setDataPosition(endPos);

    data.writeString16(nullptr, 0);
    data.writeStrongBinder(nullptr);
    data.writeInt32(-1);
    data.writeString16(nullptr, 0);
    data.writeInt32(-1);
    data.writeString16(nullptr, 0);
    data.writeInt32(0);
    data.writeInt32(0);

    status_t ret = am->transact(kBroadcastIntentTransaction, data, &reply, 0);
    return ret < 0 ? -1 : 0;
}

extern "C" void printLatencyProfiling(const void* buffer, size_t bytes, int format,
                                      const char* tag) {
    android::AudioInfo::printLatencyProfiling(buffer, bytes, format, tag);
}

extern "C" int getBixbyCustomWakeupVersion(void) {
    return android::AudioInfo::getBixbyCustomWakeupVersion();
}
