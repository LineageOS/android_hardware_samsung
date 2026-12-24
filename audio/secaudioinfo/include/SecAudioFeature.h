/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stddef.h>

#ifdef __cplusplus
namespace android {

extern const char* enableFltFeatureNameTable[];
extern const char* integerFltFeatureNameTable[];
extern const char* stringFltFeatureNameTable[];
extern const char* enableCscFeatureNameTable[];
extern const char* integerCscFeatureNameTable[];
extern const char* stringCscFeatureNameTable[];
extern const char* enableSecFeatureNameTable[];
extern const char* integerSecFeatureNameTable[];
extern const char* stringSecFeatureNameTable[];

class AudioFeature {
  public:
    enum FltFeatureName_enable {
        SEC_FLOATING_FEATURE_AUDIO_USE_BACKMIC_FOR_BARGEIN = 0,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VIRTUAL_UHQ_UPSCALER,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_DOLBY_GAME_PROFILE,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_DEFAULT_ON_DOLBY_IN_GAME,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_SPEAKER_AEC,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_ADAPT_SOUND_CALL_PARAM,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_RECORDING_POPUP,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_TRANSITION_EFFECT,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOIP_VIA_SMART_VIEW,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_SITUATION_EXTENSION,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOICE_CHANGER,
        SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE,
    };

    enum FltFeatureName_integer {
        SEC_FLOATING_FEATURE_AUDIO_VALUE_OF_SOUND_INDEX = 0,
        SEC_FLOATING_FEATURE_AUDIO_CONFIG_VOLUMEMONITOR_GAIN,
        SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER,
    };

    enum FltFeatureName_string {
        SEC_FLOATING_FEATURE_AUDIO_NAME_OF_EFFECT_TYPE = 0,
        SEC_FLOATING_FEATURE_AUDIO_CONFIG_MULTIRECORD,
        SEC_FLOATING_FEATURE_AUDIO_CONFIG_FMRADIO_EXTERNAL_DEVICE,
        SEC_FLOATING_FEATURE_AUDIO_CONFIG_REMOTE_MIC,
        SEC_FLOATING_FEATURE_AUDIO_SUPPORT_VOLUME_MONITOR,
        SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING,
    };

    enum CscFeatureName_enable {
        CscFeature_Audio_SupportAutoAnswer = 0,
        CscFeature_Audio_SupportSyncBootSound,
        CscFeature_Audio_COUNT_CSC_ENABLE,
    };

    enum CscFeatureName_integer {
        CscFeature_Audio_ConfigBootSoundDelay = 0,
        CscFeature_Audio_COUNT_CSC_INTEGER,
    };

    enum CscFeatureName_string {
        CscFeature_Audio_ConfigActionVolumeKey = 0,
        CscFeature_Audio_COUNT_CSC_STRING,
    };

    enum SecFeatureName_enable {
        SEC_AUDIO_SUPPORT_DOLBY_AUDIO = 0,
        SEC_AUDIO_SUPPORT_MEDIA_OUTPUT,
        SEC_AUDIO_SUPPORT_SOUNDBOOSTER_ON_DSP,
        SEC_AUDIO_USE_UNIFIED_STAGE_POLICY_CONF,
        SEC_AUDIO_SUPPORT_HEADTRACKING_EFFECT,
        SEC_AUDIO_COUNT_SEC_ENABLE,
    };

    enum SecFeatureName_integer {
        SEC_AUDIO_CONFIG_SOUNDALIVE_LIB_VERSION = 0,
        SEC_AUDIO_COUNT_SEC_INTEGER,
    };

    enum SecFeatureName_string {
        SEC_AUDIO_CONFIG_LISTENBACK_TYPE = 0,
        SEC_AUDIO_CONFIG_SOUNDBOOSTER_TYPE,
        SEC_AUDIO_NUMBER_OF_SPEAKER,
        SEC_AUDIO_COUNT_SEC_STRING,
    };

    static AudioFeature* getInstance();

    AudioFeature();

    void initAudioFeatures();

    int getFltEnableStatus(FltFeatureName_enable feature);
    int getFltInteger(FltFeatureName_integer feature);
    const char* getFltString(FltFeatureName_string feature);

    int getCscEnableStatus(CscFeatureName_enable feature);
    int getCscInteger(CscFeatureName_integer feature);
    const char* getCscString(CscFeatureName_string feature);

    void setSecEnableStatus(SecFeatureName_enable feature, int value);
    void setSecInteger(SecFeatureName_integer feature, int value);
    void setSecString(SecFeatureName_string feature, const char* value);

    int getSecEnableStatus(SecFeatureName_enable feature);
    int getSecInteger(SecFeatureName_integer feature);
    const char* getSecString(SecFeatureName_string feature);

    void dumpSecAudioFeatures(int fd) const;

  private:
    static constexpr size_t kMaxFeatureStringLen = 256;

    int mDefaultEnable;
    int mDefaultInteger;
    char mDefaultString[8];

    int mFltEnable[SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_ENABLE];
    int mFltInteger[SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_INTEGER];
    char mFltString[SEC_FLOATING_FEATURE_AUDIO_COUNT_FLT_STRING][kMaxFeatureStringLen];

    int mCscEnable[CscFeature_Audio_COUNT_CSC_ENABLE];
    int mCscInteger[CscFeature_Audio_COUNT_CSC_INTEGER];
    char mCscString[CscFeature_Audio_COUNT_CSC_STRING][kMaxFeatureStringLen];

    int mSecEnable[SEC_AUDIO_COUNT_SEC_ENABLE];
    int mSecInteger[SEC_AUDIO_COUNT_SEC_INTEGER];
    char mSecString[SEC_AUDIO_COUNT_SEC_STRING][kMaxFeatureStringLen];
};

}  // namespace android

extern "C" {
#endif

int audioFeature_getFltEnable(int feature);
int audioFeature_getFltInteger(int feature);
const char* audioFeature_getFltString(int feature);

int audioFeature_getCscEnable(int feature);
int audioFeature_getCscInteger(int feature);
const char* audioFeature_getCscString(int feature);

#ifdef __cplusplus
}
#endif
