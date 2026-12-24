/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SecNativeFeature.h"

#include <cutils/properties.h>
#include <expat.h>
#include <limits.h>
#include <unistd.h>
#include <zlib.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>

char sCountryISO[PROPERTY_VALUE_MAX] = {0};
std::string featureSetAttr;

namespace {

#ifdef __ANDROID_VENDOR__
constexpr char kMdcPathProp[] = "mdc.vendor.path";
#else
constexpr char kMdcPathProp[] = "mdc.system.path";
#endif

constexpr char kCscFeatureSuffix[] = "/cscfeature.xml";
constexpr char kFallbackFeaturePath[] = "/system/csc/feature.xml";
constexpr char kFallbackOthersPath[] = "/system/csc/others.xml";
constexpr size_t kReadBufferSize = 1024;
constexpr size_t kMaxUnzipSize = 0x32000;

constexpr uint8_t kRotateTable[256] = {
        1, 1, 0, 2, 2, 4, 5, 0, 4, 7, 1, 6, 5, 3, 3, 1, 2, 5, 0, 6, 2, 2, 4, 2, 2, 3, 0, 2, 1,
        2, 4, 3, 4, 0, 0, 0, 3, 5, 3, 1, 6, 5, 6, 1, 1, 1, 0, 0, 3, 2, 7, 7, 5, 6, 7, 3, 5, 1,
        0, 7, 6, 3, 6, 5, 4, 5, 3, 5, 1, 3, 3, 1, 5, 4, 1, 0, 0, 2, 6, 6, 6, 6, 4, 0, 1, 1, 0,
        5, 5, 4, 2, 4, 6, 1, 7, 1, 2, 1, 1, 6, 5, 4, 7, 6, 5, 1, 6, 7, 0, 2, 6, 3, 1, 7, 1, 1,
        7, 4, 0, 4, 2, 5, 3, 1, 1, 5, 6, 0, 3, 5, 3, 6, 5, 7, 2, 5, 6, 6, 2, 2, 3, 6, 0, 4, 3,
        2, 0, 2, 2, 3, 5, 3, 3, 2, 5, 5, 5, 1, 3, 1, 1, 1, 4, 5, 1, 6, 2, 4, 7, 1, 4, 6, 0, 6,
        4, 3, 2, 6, 1, 6, 3, 2, 1, 6, 7, 3, 2, 1, 1, 5, 6, 7, 2, 2, 2, 7, 4, 6, 7, 5, 3, 1, 4,
        2, 7, 1, 6, 2, 4, 1, 5, 6, 5, 4, 5, 0, 1, 1, 6, 3, 7, 2, 0, 2, 5, 0, 1, 3, 3, 2, 6, 7,
        7, 2, 5, 6, 0, 4, 1, 2, 5, 3, 7, 6, 5, 2, 5, 2, 0, 1, 3, 1, 4, 3, 4, 2,
};

constexpr uint8_t kXorTable[256] = {
        0x41, 0xc5, 0x21, 0xde, 0x6b, 0x1c, 0x95, 0x37, 0x4e, 0x11, 0xaf, 0x06, 0xb0, 0x87, 0xdd,
        0xe9, 0x48, 0x7a, 0xc1, 0xd5, 0x44, 0x77, 0xb2, 0x91, 0xc4, 0x1f, 0x3c, 0x39, 0x5c, 0xa8,
        0x9c, 0xbb, 0x96, 0x5b, 0x45, 0x5d, 0x6e, 0x17, 0x5d, 0x35, 0xd4, 0xcd, 0x40, 0xb0, 0x2e,
        0x02, 0xfc, 0x0c, 0xd3, 0x50, 0xd4, 0xdd, 0x91, 0xe4, 0xbe, 0x8c, 0x27, 0x02, 0xe5, 0xd3,
        0xcc, 0x7d, 0x27, 0x42, 0xa6, 0x3f, 0x97, 0xbd, 0x54, 0xc7, 0xfc, 0xfc, 0x65, 0xa6, 0x51,
        0x0a, 0xdf, 0x01, 0x43, 0xc7, 0xb9, 0x12, 0xb6, 0x66, 0x60, 0xa7, 0x40, 0xef, 0x36, 0xa2,
        0xac, 0xbe, 0x0e, 0x77, 0x79, 0x02, 0xb2, 0xb1, 0x59, 0x3f, 0x5d, 0x6d, 0xb2, 0xcd, 0x42,
        0xdc, 0x20, 0x56, 0x03, 0xc6, 0xf1, 0x5c, 0x3a, 0x02, 0xa7, 0xb0, 0xf3, 0xff, 0x7a, 0xfc,
        0x30, 0x3f, 0xd4, 0x3b, 0x64, 0xd6, 0xd3, 0x3b, 0xf9, 0xef, 0xca, 0x22, 0xca, 0x47, 0xc0,
        0xe6, 0xa9, 0xb0, 0xef, 0xd4, 0xda, 0x90, 0x46, 0x0a, 0x96, 0x5f, 0xe8, 0xfc, 0x8a, 0x2d,
        0xab, 0xf3, 0x55, 0x19, 0x9a, 0x89, 0x0d, 0xdb, 0x74, 0x2e, 0xbb, 0x3b, 0x2a, 0xa6, 0xda,
        0x97, 0x65, 0x89, 0xdc, 0x61, 0xfd, 0xc2, 0xa5, 0x9f, 0x83, 0x11, 0x0e, 0x6a, 0xb8, 0x89,
        0x63, 0x6f, 0x14, 0x12, 0xe5, 0x71, 0x40, 0xe8, 0x4a, 0xc4, 0x9c, 0x1a, 0x38, 0xd4, 0xba,
        0x0c, 0xcd, 0x9c, 0xe0, 0xf5, 0x1a, 0x30, 0x8b, 0x62, 0xa3, 0x33, 0xe7, 0xb1, 0xe1, 0x61,
        0x57, 0x97, 0xc0, 0x07, 0xf3, 0x9b, 0x21, 0x86, 0x05, 0x98, 0x59, 0xd4, 0x8b, 0x3f, 0xb0,
        0xfa, 0xb9, 0x92, 0xe3, 0x97, 0x74, 0x6b, 0xa3, 0x5b, 0xd7, 0xf3, 0x14, 0x8d, 0xb2, 0x2b,
        0x4f, 0x86, 0x06, 0x66, 0xe0, 0x34, 0x8a, 0xcd, 0x48, 0x98, 0x29, 0xda, 0x7c, 0x48, 0x82,
        0xdd,
};

std::mutex gInstanceMutex;

struct ParseContext {
    std::string currentTag;
    std::string currentAttr;
    std::map<std::string, std::string>* features = nullptr;
    int depth = 0;
};

void XMLCALL startElement(void* userData, const XML_Char* name, const XML_Char** atts) {
    auto* ctx = static_cast<ParseContext*>(userData);
    ctx->currentTag.assign(name);
    for (size_t i = 0; atts[i] != nullptr; i += 2) {
        ctx->currentAttr.assign(atts[i + 1]);
    }
    if (ctx->currentAttr.empty() && !featureSetAttr.empty()) {
        ctx->currentAttr = featureSetAttr;
    }
    if (ctx->currentTag == "FeatureSet") {
        featureSetAttr = ctx->currentAttr;
    }
    ctx->depth += 2;
}

void XMLCALL endElement(void* userData, const XML_Char* name) {
    auto* ctx = static_cast<ParseContext*>(userData);
    ctx->currentTag.assign(name);
    if (ctx->currentTag == "FeatureSet") {
        featureSetAttr.clear();
    }
    ctx->currentTag.clear();
    ctx->currentAttr.clear();
    ctx->depth -= 2;
}

void XMLCALL charDataHandler(void* userData, const XML_Char* data, int len) {
    auto* ctx = static_cast<ParseContext*>(userData);
    if (ctx->currentTag.empty() || len <= 0) {
        return;
    }

    std::string key = ctx->currentTag;
    if (!ctx->currentAttr.empty()) {
        key += ",";
        key += ctx->currentAttr;
    }
    (*ctx->features)[key].append(data, static_cast<size_t>(len));
}

std::map<std::string, std::string>::const_iterator findFeature(
        const std::map<std::string, std::string>& features, const char* tag) {
    std::string countryKey = std::string(tag) + "," + sCountryISO;
    auto it = features.find(countryKey);
    if (it != features.end()) {
        return it;
    }
    return features.find(tag);
}

}  // namespace

void decode(char* data, int len) {
    for (int i = 0; i < len; ++i) {
        const uint8_t shift = kRotateTable[i & 0xff] & 7;
        const uint8_t byte = static_cast<uint8_t>(data[i]);
        const uint8_t rotated = static_cast<uint8_t>((byte << shift) | (byte >> ((8 - shift) & 7)));
        data[i] = static_cast<char>(rotated ^ kXorTable[i & 0xff]);
    }
}

int uncompressGz(const unsigned char* src, int srcLen, unsigned char* dst, int* dstLen) {
    if (src == nullptr || dst == nullptr || dstLen == nullptr || srcLen <= 0 || *dstLen <= 0) {
        return -1;
    }

    z_stream zs = {};
    zs.next_in = const_cast<Bytef*>(src);
    zs.avail_in = static_cast<uInt>(srcLen);
    zs.next_out = dst;
    zs.avail_out = static_cast<uInt>(*dstLen);

    int ret = -1;
    if (inflateInit2(&zs, 15 + 16) == Z_OK && inflate(&zs, Z_FINISH) == Z_STREAM_END) {
        *dstLen = static_cast<int>(zs.total_out);
        ret = *dstLen;
    }
    inflateEnd(&zs);
    return ret;
}

bool getUnzipData(FILE* file, char* outBuf) {
    if (file == nullptr || outBuf == nullptr) {
        return false;
    }

    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::rewind(file);
        return false;
    }

    const long fileSize = std::ftell(file);
    std::rewind(file);
    if (fileSize <= 0) {
        return false;
    }

    auto* rawBuf = static_cast<char*>(std::malloc(static_cast<size_t>(fileSize)));
    if (rawBuf == nullptr) {
        return false;
    }

    bool ok = false;
    if (std::fread(rawBuf, 1, static_cast<size_t>(fileSize), file) ==
        static_cast<size_t>(fileSize)) {
        decode(rawBuf, static_cast<int>(fileSize));
        int outLen = static_cast<int>(kMaxUnzipSize - 1);
        const int unzipped = uncompressGz(reinterpret_cast<const unsigned char*>(rawBuf),
                                          static_cast<int>(fileSize),
                                          reinterpret_cast<unsigned char*>(outBuf), &outLen);
        if (unzipped > 0) {
            outBuf[unzipped] = '\0';
            ok = true;
        }
    }

    std::free(rawBuf);
    return ok;
}

bool isXmlEncoded(FILE* file) {
    if (file == nullptr) {
        return false;
    }

    char header[16] = {0};
    (void)std::fgets(header, sizeof(header), file);
    std::rewind(file);
    return std::strstr(header, "<?xml") == nullptr;
}

void getProperties() {
    property_get("ro.csc.countryiso_code", sCountryISO, "");
}

SecNativeFeature* SecNativeFeature::_instance = nullptr;

SecNativeFeature::SecNativeFeature() {
    _loadFeatureFile();
}

SecNativeFeature::~SecNativeFeature() {
    if (_instance == this) {
        _instance = nullptr;
    }
}

SecNativeFeature* SecNativeFeature::getInstance() {
    getProperties();
    std::lock_guard<std::mutex> lock(gInstanceMutex);
    if (_instance == nullptr) {
        _instance = new SecNativeFeature();
    }
    return _instance;
}

void SecNativeFeature::_loadFeatureFile() {
    mFeatureList.clear();

    char mdcPath[PROPERTY_VALUE_MAX] = {0};
    property_get(kMdcPathProp, mdcPath, "UKN");

    char featurePath[PATH_MAX] = {0};
    std::snprintf(featurePath, sizeof(featurePath), "%s%s", mdcPath, kCscFeatureSuffix);

    if (access(featurePath, F_OK) == 0 && _loadFeature(nullptr, featurePath, &mFeatureList) == 0) {
        return;
    }

    mFeatureList.clear();
    _loadFeature(const_cast<char*>(kFallbackFeaturePath), const_cast<char*>(kFallbackOthersPath),
                 &mFeatureList);
}

int SecNativeFeature::_loadFeature(char* primaryPath, char* secondaryPath,
                                   std::map<std::string, std::string>* features) {
    if (features == nullptr) {
        return -1;
    }

    XML_Parser parser = XML_ParserCreate(nullptr);
    if (parser == nullptr) {
        return -1;
    }

    FILE* file = nullptr;
    if (primaryPath != nullptr) {
        file = std::fopen(primaryPath, "r");
    }
    if (file == nullptr && secondaryPath != nullptr) {
        file = std::fopen(secondaryPath, "r");
    }
    if (file == nullptr) {
        XML_ParserFree(parser);
        return -1;
    }

    ParseContext ctx;
    ctx.features = features;
    XML_SetUserData(parser, &ctx);
    XML_SetElementHandler(parser, startElement, endElement);
    XML_SetCharacterDataHandler(parser, charDataHandler);

    bool ok = false;
    if (!isXmlEncoded(file)) {
        char buf[kReadBufferSize];
        ok = true;
        while (true) {
            const size_t n = std::fread(buf, 1, sizeof(buf), file);
            const bool done = n < sizeof(buf);
            if (done && std::ferror(file)) {
                ok = false;
                break;
            }
            if (XML_Parse(parser, buf, static_cast<int>(n), done ? 1 : 0) == XML_STATUS_ERROR) {
                ok = false;
                break;
            }
            if (done) {
                break;
            }
        }
    } else {
        auto* unzipped = static_cast<char*>(std::malloc(kMaxUnzipSize));
        if (unzipped != nullptr) {
            if (getUnzipData(file, unzipped)) {
                ok = XML_Parse(parser, unzipped, static_cast<int>(std::strlen(unzipped)), 1) !=
                     XML_STATUS_ERROR;
            }
            std::free(unzipped);
        }
    }

    std::fclose(file);
    XML_ParserFree(parser);
    featureSetAttr.clear();
    return ok ? 0 : -1;
}

bool SecNativeFeature::getEnableStatus(const char* tag) {
    if (tag == nullptr) {
        return false;
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return false;
    }
    return it->second == "true" || it->second == "TRUE";
}

bool SecNativeFeature::getEnableStatus(const char* tag, bool defaultValue) {
    if (tag == nullptr) {
        return defaultValue;
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return defaultValue;
    }
    if (it->second == "true" || it->second == "TRUE") {
        return true;
    }
    if (it->second == "false" || it->second == "FALSE") {
        return false;
    }
    return defaultValue;
}

bool SecNativeFeature::getEnableStatus(int /*phoneId*/, const char* tag) {
    return getEnableStatus(tag);
}

bool SecNativeFeature::getEnableStatus(int /*phoneId*/, const char* tag, bool defaultValue) {
    return getEnableStatus(tag, defaultValue);
}

const char* SecNativeFeature::getString(const char* tag) {
    if (tag == nullptr) {
        return "";
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return "";
    }
    return it->second.c_str();
}

const char* SecNativeFeature::getString(const char* tag, char* defaultValue) {
    if (tag == nullptr) {
        return defaultValue;
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return defaultValue;
    }
    return it->second.c_str();
}

const char* SecNativeFeature::getString(int /*phoneId*/, const char* tag) {
    return getString(tag);
}

const char* SecNativeFeature::getString(int /*phoneId*/, const char* tag, char* defaultValue) {
    return getString(tag, defaultValue);
}

int SecNativeFeature::getInteger(const char* tag) {
    if (tag == nullptr) {
        return -1;
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return -1;
    }
    return std::atoi(it->second.c_str());
}

int SecNativeFeature::getInteger(const char* tag, int defaultValue) {
    if (tag == nullptr) {
        return defaultValue;
    }
    const auto it = findFeature(mFeatureList, tag);
    if (it == mFeatureList.end()) {
        return defaultValue;
    }
    return std::atoi(it->second.c_str());
}

int SecNativeFeature::getInteger(int /*phoneId*/, const char* tag) {
    return getInteger(tag);
}

int SecNativeFeature::getInteger(int /*phoneId*/, const char* tag, int defaultValue) {
    return getInteger(tag, defaultValue);
}
