/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aidl::android::hardware::gnss::protocol {

enum class Message : uint16_t {
    GPSD_STATUS = 0x0101,
    GET_VERSION = 0x01c9,
    VERSION = 0x02c9,
    SET_CALLBACK = 0x6504,
    START = 0x6604,
    STOP = 0x6704,
    CLOSE = 0x6804,
    DELETE_AIDING_DATA = 0x6904,
    SET_POSITION_MODE = 0x6a04,
    INJECT_TIME = 0x6e04,
    INJECT_LOCATION = 0x7b04,
    LOCATION = 0x650a,
    NMEA = 0x670a,
    REQUEST_TIME = 0x6e0a,
    SV_STATUS = 0x710a,
    REQUEST_LOCATION = 0x760a,
};

class Writer {
  public:
    void u8(uint8_t value) { mData.push_back(value); }
    void u16(uint16_t value) { write(value, sizeof(value)); }
    void u32(uint32_t value) { write(value, sizeof(value)); }
    void f32(float value);
    void f64(double value);

    const std::vector<uint8_t>& data() const { return mData; }

  private:
    void write(uint64_t bits, size_t size);

    std::vector<uint8_t> mData;
};

class Reader {
  public:
    explicit Reader(const std::vector<uint8_t>& data) : mData(data) {}
    uint8_t u8() { return read(sizeof(uint8_t)); }
    uint32_t u32() { return read(sizeof(uint32_t)); }
    float f32();
    double f64();
    std::string string(size_t maximum);
    void skip(size_t size);
    bool ok() const { return mOk; }

  private:
    size_t remaining() const { return mData.size() - mPosition; }
    uint64_t read(size_t size);
    void fail() {
        mOk = false;
        mPosition = mData.size();
    }
    const std::vector<uint8_t>& mData;
    size_t mPosition = 0;
    bool mOk = true;
};

std::vector<uint8_t> makeStartRequest();
int readConfigInt(const char* key, int fallback);
std::string readGpsdVersion();

}  // namespace aidl::android::hardware::gnss::protocol
