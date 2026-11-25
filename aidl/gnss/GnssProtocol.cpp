/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "GnssProtocol.h"

#include <android-base/parseint.h>
#include <android-base/strings.h>

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string_view>

namespace aidl::android::hardware::gnss::protocol {

void Writer::write(uint64_t bits, size_t size) {
    for (size_t i = 0; i < size; ++i) {
        mData.push_back(bits >> (8 * i));
    }
}

void Writer::f32(float value) {
    u32(std::bit_cast<uint32_t>(value));
}

void Writer::f64(double value) {
    write(std::bit_cast<uint64_t>(value), sizeof(value));
}

uint64_t Reader::read(size_t size) {
    if (size > remaining()) {
        fail();
        return 0;
    }

    uint64_t bits = 0;
    for (size_t i = 0; i < size; ++i) {
        bits |= static_cast<uint64_t>(mData[mPosition++]) << (8 * i);
    }

    return bits;
}

float Reader::f32() {
    return std::bit_cast<float>(u32());
}

double Reader::f64() {
    return std::bit_cast<double>(read(sizeof(uint64_t)));
}

std::string Reader::string(size_t maximum) {
    const auto size = std::min(maximum, remaining());
    const auto begin = mData.begin() + mPosition;
    const auto end = std::find(begin, begin + size, 0);
    if (end == begin + size) {
        fail();
        return {};
    }

    std::string value(begin, end);
    mPosition += value.size() + 1;
    return value;
}

void Reader::skip(size_t size) {
    if (size > remaining()) {
        fail();
    } else {
        mPosition += size;
    }
}

std::vector<uint8_t> makeStartRequest() {
#ifdef GNSS_LEGACY_BETP
    return {0};
#else
    return std::vector<uint8_t>(12);
#endif
}

namespace {

std::string readConfigValue(std::string_view key) {
    std::unique_ptr<FILE, decltype(&std::fclose)> file(std::fopen("/vendor/etc/gnss/gps.cfg", "r"),
                                                       std::fclose);
    if (!file) {
        return {};
    }

    std::optional<std::string> value;
    char buffer[1024];
    while (std::fgets(buffer, sizeof(buffer), file.get())) {
        const auto line = ::android::base::Trim(buffer);
        const auto separator = line.find('=');
        if (line.starts_with('#') || separator == std::string::npos ||
            ::android::base::Trim(std::string_view(line).substr(0, separator)) != key) {
            continue;
        }

        if (value) {
            return {};
        }

        value = ::android::base::Trim(std::string_view(line).substr(separator + 1));
    }

    if (value == "TRUE") {
        return "1";
    }
    if (value == "FALSE") {
        return "0";
    }
    return value.value_or("");
}

}  // namespace

int readConfigInt(const char* key, int fallback) {
    const auto text = readConfigValue(key);
    int value;
    return ::android::base::ParseInt(text, &value) ? value : fallback;
}

std::string readGpsdVersion() {
    static const auto dataDir = readConfigValue("gnss_data_dir");
    const auto path = dataDir.empty() ? "/data/vendor/gps/chip.info" : dataDir + "/chip.info";
    FILE* file = std::fopen(path.c_str(), "r");
    if (file == nullptr) {
        return {};
    }

    char chip[256];
    char versionAndHash[256];
    const bool hasVersion = std::fgets(chip, sizeof(chip), file) != nullptr &&
                            std::strchr(chip, '\n') != nullptr &&
                            std::fgets(versionAndHash, sizeof(versionAndHash), file) != nullptr;
    std::fclose(file);
    if (!hasVersion) {
        return {};
    }

    const std::string_view record(versionAndHash);
    const auto comma = record.find(',');
    if (!record.starts_with("SPOTNAV_") || comma == std::string_view::npos ||
        comma <= sizeof("SPOTNAV_") - 1) {
        return {};
    }

    return std::string(record.substr(0, comma));
}

}  // namespace aidl::android::hardware::gnss::protocol
