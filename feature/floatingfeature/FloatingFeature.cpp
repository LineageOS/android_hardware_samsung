/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SemFloatingFeature.h"

#include <expat.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

namespace {

#ifdef __ANDROID_VENDOR__
constexpr char kFloatingFeaturePath[] = "/vendor/etc/floating_feature.xml";
#else
constexpr char kFloatingFeaturePath[] = "/system/etc/floating_feature.xml";
#endif

constexpr size_t kReadBufferSize = 1024;

std::map<std::string, std::string> gFeatureMap;
bool gLoaded = false;

struct ParseContext {
    std::string currentTag;
    std::map<std::string, std::string>* features = nullptr;
    int depth = 0;
};

void XMLCALL startElement(void* userData, const XML_Char* name, const XML_Char** /*atts*/) {
    auto* ctx = static_cast<ParseContext*>(userData);
    ctx->currentTag.assign(name);
    ctx->depth++;
}

void XMLCALL endElement(void* userData, const XML_Char* /*name*/) {
    auto* ctx = static_cast<ParseContext*>(userData);
    ctx->currentTag.clear();
    ctx->depth--;
}

void XMLCALL charDataHandler(void* userData, const XML_Char* data, int len) {
    auto* ctx = static_cast<ParseContext*>(userData);
    if (ctx->currentTag.empty() || len <= 0) {
        return;
    }
    (*ctx->features)[ctx->currentTag].append(data, static_cast<size_t>(len));
}

}  // namespace

SemFloatingFeature* SemFloatingFeature::_instance = nullptr;

SemFloatingFeature::SemFloatingFeature() {
    gFeatureMap.clear();
    gLoaded = false;
    _loadFeature();
}

SemFloatingFeature::~SemFloatingFeature() = default;

SemFloatingFeature* SemFloatingFeature::getInstance() {
    if (_instance == nullptr) {
        static SemFloatingFeature instance;
        _instance = &instance;
    }
    return _instance;
}

int SemFloatingFeature::_loadFeature() {
    XML_Parser parser = XML_ParserCreate(nullptr);
    if (parser == nullptr) {
        return -1;
    }

    FILE* file = std::fopen(kFloatingFeaturePath, "r");
    if (file == nullptr) {
        XML_ParserFree(parser);
        return -1;
    }

    ParseContext ctx;
    ctx.features = &gFeatureMap;
    XML_SetUserData(parser, &ctx);
    XML_SetElementHandler(parser, startElement, endElement);
    XML_SetCharacterDataHandler(parser, charDataHandler);

    char buf[kReadBufferSize];
    bool ok = true;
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

    std::fclose(file);
    XML_ParserFree(parser);

    if (!ok) {
        gFeatureMap.clear();
        return -1;
    }

    gLoaded = true;
    return 0;
}

bool SemFloatingFeature::getEnableStatus(const char* tag) {
    if (!gLoaded || tag == nullptr) {
        return false;
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
        return false;
    }
    return it->second == "true" || it->second == "TRUE";
}

bool SemFloatingFeature::getEnableStatus(const char* tag, bool defaultValue) {
    if (!gLoaded || tag == nullptr) {
        return defaultValue;
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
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

const char* SemFloatingFeature::getString(const char* tag) {
    if (!gLoaded || tag == nullptr) {
        return "";
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
        return "";
    }
    return it->second.c_str();
}

const char* SemFloatingFeature::getString(const char* tag, char* defaultValue) {
    if (!gLoaded || tag == nullptr) {
        return defaultValue;
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
        return defaultValue;
    }
    return it->second.c_str();
}

int SemFloatingFeature::getInteger(const char* tag) {
    if (!gLoaded || tag == nullptr) {
        return -1;
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
        return -1;
    }
    return std::atoi(it->second.c_str());
}

int SemFloatingFeature::getInteger(const char* tag, int defaultValue) {
    if (!gLoaded || tag == nullptr) {
        return defaultValue;
    }
    const auto it = gFeatureMap.find(tag);
    if (it == gFeatureMap.end()) {
        return defaultValue;
    }
    return std::atoi(it->second.c_str());
}
