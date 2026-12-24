/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "AudioFeature"

#include "SecAudioFeature.h"

#include <FloatingFeature.h>
#include <SecNativeFeatureCIf.h>
#include <log/log.h>
#include <unistd.h>
#include <utils/String8.h>

#include <climits>
#include <cstdio>
#include <cstring>

namespace android {

const char* enableFltFeatureNameTable[] = {
        "SEC_FLOATING_FEATURE_AUDIO_USE_BACKMIC_FOR_BARGEIN",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VIRTUAL_UHQ_UPSCALER",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_DOLBY_GAME_PROFILE",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_DEFAULT_ON_DOLBY_IN_GAME",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_SPEAKER_AEC",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_ADAPT_SOUND_CALL_PARAM",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_RECORDING_POPUP",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_TRANSITION_EFFECT",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOIP_VIA_SMART_VIEW",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_SITUATION_EXTENSION",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOICE_CHANGER",
        "SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE",
};

const char* integerFltFeatureNameTable[] = {
        "SEC_FLOATING_FEATURE_AUDIO_VALUE_OF_SOUND_INDEX",
        "SEC_FLOATING_FEATURE_AUDIO_CONFIG_VOLUMEMONITOR_GAIN",
        "SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER",
};

const char* stringFltFeatureNameTable[] = {
        "SEC_FLOATING_FEATURE_AUDIO_NAME_OF_EFFECT_TYPE",
        "SEC_FLOATING_FEATURE_AUDIO_CONFIG_MULTIRECORD",
        "SEC_FLOATING_FEATURE_AUDIO_CONFIG_FMRADIO_EXTERNAL_DEVICE",
        "SEC_FLOATING_FEATURE_AUDIO_CONFIG_REMOTE_MIC",
        "SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOLUME_MONITOR",
        "SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING",
};

const char* enableCscFeatureNameTable[] = {
        "CscFeature_Audio_SupportAutoAnswer",
        "CscFeature_Audio_SupportSyncBootSound",
        "CscFeature_Audio_COUNT_CSC_ENABLE",
};

const char* integerCscFeatureNameTable[] = {
        "CscFeature_Audio_ConfigBootSoundDelay",
        "CscFeature_Audio_COUNT_CSC_INTEGER",
};

const char* stringCscFeatureNameTable[] = {
        "CscFeature_Audio_ConfigActionVolumeKey",
        "CscFeature_Audio_COUNT_CSC_STRING",
};

const char* enableSecFeatureNameTable[] = {
        "SEC_AUDIO_SUPPORT_DOLBY_AUDIO",         "SEC_AUDIO_SUPPORT_MEDIA_OUTPUT",
        "SEC_AUDIO_SUPPORT_SOUNDBOOSTER_ON_DSP", "SEC_AUDIO_USE_UNIFIED_STAGE_POLICY_CONF",
        "SEC_AUDIO_SUPPORT_HEADTRACKING_EFFECT", "SEC_AUDIO_COUNT_SEC_ENABLE",
};

const char* integerSecFeatureNameTable[] = {
        "SEC_AUDIO_CONFIG_SOUNDALIVE_LIB_VERSION",
        "SEC_AUDIO_COUNT_SEC_INTEGER",
};

const char* stringSecFeatureNameTable[] = {
        "SEC_AUDIO_CONFIG_LISTENBACK_TYPE",
        "SEC_AUDIO_CONFIG_SOUNDBOOSTER_TYPE",
        "SEC_AUDIO_NUMBER_OF_SPEAKER",
        "SEC_AUDIO_COUNT_SEC_STRING",
};

AudioFeature* AudioFeature::getInstance() {
    static AudioFeature* instance = new AudioFeature();
    return instance;
}

AudioFeature::AudioFeature() : mDefaultEnable(-1), mDefaultInteger(INT_MIN) {
    std::memset(mDefaultString, 0, sizeof(mDefaultString));
    std::strcpy(mDefaultString, "NONE");

    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE; ++i) {
        mFltEnable[i] = mDefaultEnable;
    }
    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER; ++i) {
        mFltInteger[i] = mDefaultInteger;
    }
    std::memset(mFltString, 0, sizeof(mFltString));
    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING; ++i) {
        std::strcpy(mFltString[i], mDefaultString);
    }

    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_ENABLE; ++i) {
        mCscEnable[i] = mDefaultEnable;
    }
    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_INTEGER; ++i) {
        mCscInteger[i] = mDefaultInteger;
    }
    std::memset(mCscString, 0, sizeof(mCscString));
    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_STRING; ++i) {
        std::strcpy(mCscString[i], mDefaultString);
    }

    std::memset(mSecEnable, 0, sizeof(mSecEnable));
    std::memset(mSecInteger, 0, sizeof(mSecInteger));
    std::memset(mSecString, 0, sizeof(mSecString));
}

void AudioFeature::initAudioFeatures() {
    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE; ++i) {
        getFltEnableStatus(static_cast<FltFeatureName_enable>(i));
    }
    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER; ++i) {
        getFltInteger(static_cast<FltFeatureName_integer>(i));
    }
    for (int i = 0; i < SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING; ++i) {
        getFltString(static_cast<FltFeatureName_string>(i));
    }
    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_ENABLE; ++i) {
        getCscEnableStatus(static_cast<CscFeatureName_enable>(i));
    }
    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_INTEGER; ++i) {
        getCscInteger(static_cast<CscFeatureName_integer>(i));
    }
    for (int i = 0; i < CscFeature_Audio_COUNT_CSC_STRING; ++i) {
        getCscString(static_cast<CscFeatureName_string>(i));
    }
}

int AudioFeature::getFltEnableStatus(FltFeatureName_enable feature) {
    if (feature < 0 || feature >= SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE) {
        return 0;
    }
    if (mFltEnable[feature] == mDefaultEnable) {
        mFltEnable[feature] = FloatingFeature_getEnableStatus(enableFltFeatureNameTable[feature]);
    }
    return mFltEnable[feature];
}

int AudioFeature::getFltInteger(FltFeatureName_integer feature) {
    if (feature < 0 || feature >= SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER) {
        return mDefaultInteger;
    }
    if (mFltInteger[feature] == mDefaultInteger) {
        mFltInteger[feature] = FloatingFeature_getInteger(integerFltFeatureNameTable[feature]);
    }
    return mFltInteger[feature];
}

const char* AudioFeature::getFltString(FltFeatureName_string feature) {
    if (feature < 0 || feature >= SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING) {
        return "";
    }
    if (std::strcmp(mFltString[feature], mDefaultString) == 0) {
        const char* val = FloatingFeature_getString(stringFltFeatureNameTable[feature]);
        strlcpy(mFltString[feature], val ? val : "", kMaxFeatureStringLen);
    }
    return mFltString[feature];
}

int AudioFeature::getCscEnableStatus(CscFeatureName_enable feature) {
    if (feature < 0 || feature >= CscFeature_Audio_COUNT_CSC_ENABLE) {
        return 0;
    }
    if (mCscEnable[feature] == mDefaultEnable) {
        mCscEnable[feature] = SecNativeFeature_getEnableStatus(enableCscFeatureNameTable[feature]);
    }
    return mCscEnable[feature];
}

int AudioFeature::getCscInteger(CscFeatureName_integer feature) {
    if (feature < 0 || feature >= CscFeature_Audio_COUNT_CSC_INTEGER) {
        return mDefaultInteger;
    }
    if (mCscInteger[feature] == mDefaultInteger) {
        mCscInteger[feature] = SecNativeFeature_getInteger(integerCscFeatureNameTable[feature]);
    }
    return mCscInteger[feature];
}

const char* AudioFeature::getCscString(CscFeatureName_string feature) {
    if (feature < 0 || feature >= CscFeature_Audio_COUNT_CSC_STRING) {
        return "";
    }
    if (std::strcmp(mCscString[feature], mDefaultString) == 0) {
        const char* val = SecNativeFeature_getString(stringCscFeatureNameTable[feature]);
        strlcpy(mCscString[feature], val ? val : "", kMaxFeatureStringLen);
    }
    return mCscString[feature];
}

void AudioFeature::setSecEnableStatus(SecFeatureName_enable feature, int value) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_ENABLE) {
        return;
    }
    if (mSecEnable[feature] != value) {
        mSecEnable[feature] = value;
    }
}

void AudioFeature::setSecInteger(SecFeatureName_integer feature, int value) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_INTEGER) {
        return;
    }
    if (mSecInteger[feature] != value) {
        mSecInteger[feature] = value;
    }
}

void AudioFeature::setSecString(SecFeatureName_string feature, const char* value) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_STRING || value == nullptr) {
        return;
    }
    if (std::strcmp(mSecString[feature], value) != 0) {
        strlcpy(mSecString[feature], value, kMaxFeatureStringLen);
    }
}

int AudioFeature::getSecEnableStatus(SecFeatureName_enable feature) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_ENABLE) {
        return 0;
    }
    return mSecEnable[feature];
}

int AudioFeature::getSecInteger(SecFeatureName_integer feature) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_INTEGER) {
        return 0;
    }
    return mSecInteger[feature];
}

const char* AudioFeature::getSecString(SecFeatureName_string feature) {
    if (feature < 0 || feature >= SEC_AUDIO_COUNT_SEC_STRING) {
        return "";
    }
    return mSecString[feature];
}

void AudioFeature::dumpSecAudioFeatures(int fd) const {
    char buf[kMaxFeatureStringLen] = {0};
    String8 result;
    result.append("Sec Audio Features:\n");

    for (int i = 0; i < SEC_AUDIO_COUNT_SEC_ENABLE; ++i) {
        std::snprintf(buf, sizeof(buf), "%s = %s\n", enableSecFeatureNameTable[i],
                      mSecEnable[i] ? "TRUE" : "FALSE");
        result.append(buf);
    }
    for (int i = 0; i < SEC_AUDIO_COUNT_SEC_INTEGER; ++i) {
        std::snprintf(buf, sizeof(buf), "%s = %d\n", integerSecFeatureNameTable[i], mSecInteger[i]);
        result.append(buf);
    }
    for (int i = 0; i < SEC_AUDIO_COUNT_SEC_STRING; ++i) {
        std::snprintf(buf, sizeof(buf), "%s = %s\n", stringSecFeatureNameTable[i], mSecString[i]);
        result.append(buf);
    }

    if (fd == 0) {
        ALOGI("%s", result.c_str());
    } else {
        result.append("\n");
        (void)write(fd, result.c_str(), result.length());
    }
}

}  // namespace android

extern "C" int audioFeature_getFltEnable(int feature) {
    return android::AudioFeature::getInstance()->getFltEnableStatus(
            static_cast<android::AudioFeature::FltFeatureName_enable>(feature));
}

extern "C" int audioFeature_getFltInteger(int feature) {
    return android::AudioFeature::getInstance()->getFltInteger(
            static_cast<android::AudioFeature::FltFeatureName_integer>(feature));
}

extern "C" const char* audioFeature_getFltString(int feature) {
    return android::AudioFeature::getInstance()->getFltString(
            static_cast<android::AudioFeature::FltFeatureName_string>(feature));
}

extern "C" int audioFeature_getCscEnable(int feature) {
    return android::AudioFeature::getInstance()->getCscEnableStatus(
            static_cast<android::AudioFeature::CscFeatureName_enable>(feature));
}

extern "C" int audioFeature_getCscInteger(int feature) {
    return android::AudioFeature::getInstance()->getCscInteger(
            static_cast<android::AudioFeature::CscFeatureName_integer>(feature));
}

extern "C" const char* audioFeature_getCscString(int feature) {
    return android::AudioFeature::getInstance()->getCscString(
            static_cast<android::AudioFeature::CscFeatureName_string>(feature));
}
