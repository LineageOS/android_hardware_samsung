/*
 * SPDX-FileCopyrightText: 2020 The Android Open Source Project
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "Gnss.h"

#include <android-base/chrono_utils.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <string>
#include <utility>

#include "GnssConfiguration.h"
#include "GnssProtocol.h"

namespace aidl::android::hardware::gnss {

using ::android::base::boot_clock;
using ndk::ScopedAStatus;
using protocol::Message;
using protocol::readConfigInt;
using protocol::Reader;
using protocol::readGpsdVersion;
using protocol::Writer;

namespace {

constexpr size_t kShortLocationReportSize = 66;

constexpr int64_t kL1FrequencyHz = 1575420000;
constexpr int64_t kL5FrequencyHz = 1176450000;
constexpr int64_t kGlonassG1FrequencyHz = 1602000000;
constexpr int64_t kBeidouB1FrequencyHz = 1561098000;

int64_t toCarrierFrequencyHz(float frequency) {
    if (std::isnan(frequency)) {
        return 0;
    }

    if (frequency >= 0x1p63f) {
        return std::numeric_limits<int64_t>::max();
    }

    if (frequency < -0x1p63f) {
        return std::numeric_limits<int64_t>::min();
    }

    return static_cast<int64_t>(frequency);
}

}  // namespace

Gnss::Gnss() {
    mBackend.setHandler(Message::LOCATION, [this](const auto& payload) { onLocation(payload); });
    mBackend.setHandler(Message::SV_STATUS, [this](const auto& payload) { onSvStatus(payload); });
    mBackend.setHandler(Message::NMEA, [this](const auto& payload) { onNmea(payload); });

    mBackend.setHandler(Message::REQUEST_TIME, [this](const auto&) {
        mBackend.postCallback([this] {
            if (auto callback = getCallback()) {
                callback->gnssRequestTimeCb();
            }
        });
    });
    mBackend.setHandler(Message::REQUEST_LOCATION, [this](const auto& payload) {
        if (payload.empty()) {
            return;
        }

        mBackend.postCallback([this, forDbh = payload[0] != 0] {
            if (auto callback = getCallback()) {
                callback->gnssRequestLocationCb(!forDbh, forDbh);
            }
        });
    });

    mBackend.setHandler(Message::GET_VERSION, [this](const auto&) {
        const auto gpsdVersion = readGpsdVersion();
        std::vector<uint8_t> version(256);
        std::copy(gpsdVersion.begin(), gpsdVersion.end(), version.begin());
        mBackend.send(Message::VERSION, version);
    });

    mBackend.setReadyHandler([this] { onGpsdReady(); });
    mBackend.start();
    mBackend.send(Message::SET_CALLBACK, {1});
}

Gnss::~Gnss() {
    close();
}

void Gnss::onGpsdReady() {
    std::lock_guard lock(mMutex);
    mLastNmeaTime = 0;

    if (!mHasBeenReady) {
        mHasBeenReady = true;
        return;
    }

    mBackend.send(Message::SET_CALLBACK, {static_cast<uint8_t>(mCallback != nullptr)});
    if (mPositionModeSet) {
        sendPositionMode();
    }
    if (mIsActive) {
        mBackend.send(Message::START, protocol::makeStartRequest());
    }
}

std::shared_ptr<IGnssCallback> Gnss::getCallback() const {
    std::lock_guard lock(mMutex);
    return mCallback;
}

ScopedAStatus Gnss::setCallback(const std::shared_ptr<IGnssCallback>& callback) {
    if (!callback) {
        return ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    {
        std::lock_guard lock(mMutex);
        mCallback = callback;
    }

    callback->gnssSetCapabilitiesCb(static_cast<int>(IGnssCallback::CAPABILITY_SCHEDULING) |
                                    IGnssCallback::CAPABILITY_ON_DEMAND_TIME);

    IGnssCallback::GnssSystemInfo info;
    static const int yearOfHw = readConfigInt("GlueLayer_YearOfHW", 0);
    info.yearOfHw = yearOfHw;
    info.name = "S.LSI";
    if (const auto version = readGpsdVersion(); !version.empty()) {
        info.name += "," + version;
    }

    struct Signal {
        int mask;
        GnssConstellationType constellation;
        double frequency;
        const char* code;
    };

    const Signal signals[] = {
            {1, GnssConstellationType::GPS, kL1FrequencyHz, "C"},
            {0x80, GnssConstellationType::GPS, kL5FrequencyHz, "X"},
            {0x10, GnssConstellationType::SBAS, kL1FrequencyHz, "C"},
            {2, GnssConstellationType::GLONASS, kGlonassG1FrequencyHz, "C"},
            {4, GnssConstellationType::GALILEO, kL1FrequencyHz, "C"},
            {0x100, GnssConstellationType::GALILEO, kL5FrequencyHz, "X"},
            {8, GnssConstellationType::BEIDOU, kBeidouB1FrequencyHz, "I"},
            {0x20, GnssConstellationType::QZSS, kL1FrequencyHz, "C"},
            {0x40, GnssConstellationType::IRNSS, kL5FrequencyHz, "X"},
    };

    std::vector<GnssSignalType> types;
    static const uint16_t constraint =
            readConfigInt("Chip_Configuration_GNSSConstConstraintDef", 0x3f);
    for (const auto& signal : signals) {
        if (constraint & signal.mask) {
            GnssSignalType type;
            type.constellation = signal.constellation;
            type.carrierFrequencyHz = signal.frequency;
            type.codeType = signal.code;
            types.push_back(type);
        }
    }

    callback->gnssSetSignalTypeCapabilitiesCb(types);
    callback->gnssSetSystemInfoCb(info);

    mBackend.send(Message::SET_CALLBACK, {1});

    return ScopedAStatus::ok();
}

void Gnss::onLocation(const std::vector<uint8_t>& payload) {
    Reader reader(payload);
    reader.skip(sizeof(uint16_t));

    GnssLocation location;
    location.latitudeDegrees = reader.f64();
    location.longitudeDegrees = reader.f64();
    location.altitudeMeters = reader.f64();
    location.speedMetersPerSec = reader.f32();
    location.bearingDegrees = reader.f32();
    location.horizontalAccuracyMeters = reader.f32();

    const uint64_t low = reader.u32();
    const uint64_t high = reader.u32();
    location.timestampMillis = low | (high << 32);
    reader.skip(2 * sizeof(uint32_t));
    if (payload.size() != kShortLocationReportSize) {
        reader.skip(sizeof(uint16_t) + sizeof(uint32_t));
    }
    location.verticalAccuracyMeters = reader.f32();
    location.speedAccuracyMetersPerSecond = reader.f32();
    location.bearingAccuracyDegrees = reader.f32();

    if (!reader.ok()) {
        return;
    }

    location.gnssLocationFlags =
            static_cast<int>(GnssLocation::HAS_LAT_LONG) | GnssLocation::HAS_ALTITUDE |
            GnssLocation::HAS_SPEED | GnssLocation::HAS_HORIZONTAL_ACCURACY |
            GnssLocation::HAS_VERTICAL_ACCURACY | GnssLocation::HAS_SPEED_ACCURACY;
    if (location.speedMetersPerSec != 0) {
        location.gnssLocationFlags |=
                static_cast<int>(GnssLocation::HAS_BEARING) | GnssLocation::HAS_BEARING_ACCURACY;
    }

    location.elapsedRealtime.flags = static_cast<int>(ElapsedRealtime::HAS_TIMESTAMP_NS) |
                                     ElapsedRealtime::HAS_TIME_UNCERTAINTY_NS;
    location.elapsedRealtime.timestampNs = boot_clock::now().time_since_epoch().count();
    location.elapsedRealtime.timeUncertaintyNs = 1000;

    {
        std::lock_guard lock(mMutex);
        if (!mIsActive) {
            return;
        }
    }

    mBackend.postCallback([this, location] {
        if (auto callback = getCallback()) {
            callback->gnssLocationCb(location);
        }
    });
}

void Gnss::onSvStatus(const std::vector<uint8_t>& payload) {
    Reader reader(payload);
    const uint8_t type = reader.u8();
    if (type != 10 && type != 11) {
        return;
    }

#ifdef GNSS_LEGACY_BETP
    reader.skip(3);
#else
    reader.skip(3 + 8 * sizeof(float));
#endif
    const auto count = reader.u8();
    if (count > 64) {
        return;
    }

    std::vector<IGnssCallback::GnssSvInfo> satellites;
    satellites.reserve(count);
    static const auto pathLossDb = readConfigInt("RfPathLossDb_Ap", 5);
    constexpr auto kHasCarrierFrequency =
            static_cast<int>(IGnssCallback::GnssSvFlags::HAS_CARRIER_FREQUENCY);

    for (int i = 0; i < count; ++i) {
        IGnssCallback::GnssSvInfo satellite;
        satellite.svid = reader.u8();
        const auto constellation = reader.u8();
        satellite.constellation = constellation < 8
                                          ? static_cast<GnssConstellationType>(constellation)
                                          : GnssConstellationType::UNKNOWN;
#ifdef GNSS_LEGACY_BETP
        satellite.svFlag = reader.u8();
#else
        reader.skip(1);
        satellite.svFlag = reader.u8();
        reader.skip(1);
#endif

        const float cn0 = reader.f32();
        satellite.cN0Dbhz = std::min(63.0f, cn0 + pathLossDb);
        satellite.basebandCN0DbHz = std::min(63.0f, cn0);
        satellite.elevationDegrees = reader.f32();
        satellite.azimuthDegrees = reader.f32();

        const float frequency = reader.f32();
#ifndef GNSS_LEGACY_BETP
        reader.skip(sizeof(double));
#endif
        satellite.carrierFrequencyHz = toCarrierFrequencyHz(frequency);
        if (!(satellite.svFlag & kHasCarrierFrequency)) {
            switch (satellite.constellation) {
                case GnssConstellationType::GPS:
                case GnssConstellationType::SBAS:
                case GnssConstellationType::QZSS:
                case GnssConstellationType::GALILEO:
                    satellite.carrierFrequencyHz = kL1FrequencyHz;
                    break;
                case GnssConstellationType::GLONASS:
                    satellite.carrierFrequencyHz = kGlonassG1FrequencyHz;
                    break;
                case GnssConstellationType::BEIDOU:
                    satellite.carrierFrequencyHz = kBeidouB1FrequencyHz;
                    break;
                case GnssConstellationType::IRNSS:
                    satellite.carrierFrequencyHz = kL5FrequencyHz;
                    break;
                default:
                    break;
            }
            if (satellite.constellation != GnssConstellationType::UNKNOWN) {
                satellite.svFlag |= kHasCarrierFrequency;
            }
        }

        if (cn0 > 0) {
            satellites.push_back(satellite);
        }
    }

    if (!reader.ok()) {
        return;
    }

    mBackend.postCallback([this, satellites = std::move(satellites)] {
        std::shared_ptr<IGnssCallback> callback;
        {
            std::lock_guard lock(mMutex);
            if (mIsSvStatusActive) {
                callback = mCallback;
            }
        }
        if (callback) {
            callback->gnssSvStatusCb(satellites);
        }
    });
}

void Gnss::onNmea(const std::vector<uint8_t>& payload) {
    Reader reader(payload);
    const uint32_t time = reader.u32();
    const uint64_t low = reader.u32();
    const uint64_t high = reader.u32();
    const size_t length = reader.u8();
    auto nmea = reader.string(256);

    if (!reader.ok()) {
        return;
    }
    if (nmea.size() > length) {
        nmea.resize(length);
    }

    {
        std::lock_guard lock(mMutex);
        if (!mIsNmeaActive) {
            return;
        }
        if (time + 3 < mLastNmeaTime) {
            return;
        }
        mLastNmeaTime = time;
    }

    mBackend.postCallback([this, timestamp = low | (high << 32), nmea = std::move(nmea)] {
        if (auto callback = getCallback()) {
            callback->gnssNmeaCb(timestamp, nmea);
        }
    });
}

ScopedAStatus Gnss::start() {
    {
        std::lock_guard lock(mMutex);
        mIsActive = true;
        mBackend.send(Message::START, protocol::makeStartRequest());
    }

    if (auto callback = getCallback()) {
        callback->gnssStatusCb(IGnssCallback::GnssStatusValue::ENGINE_ON);
        callback->gnssStatusCb(IGnssCallback::GnssStatusValue::SESSION_BEGIN);
    }

    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::stop() {
    {
        std::lock_guard lock(mMutex);
        if (!mIsActive) {
            return ScopedAStatus::ok();
        }
        mIsActive = false;
        mBackend.send(Message::STOP, {0});
    }

    if (auto callback = getCallback()) {
        callback->gnssStatusCb(IGnssCallback::GnssStatusValue::SESSION_END);
        callback->gnssStatusCb(IGnssCallback::GnssStatusValue::ENGINE_OFF);
    }

    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::close() {
    stop();

    std::lock_guard lock(mMutex);
    mCallback = nullptr;
    mIsSvStatusActive = false;
    mIsNmeaActive = false;
    mBackend.send(Message::CLOSE, {0});
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::startSvStatus() {
    std::lock_guard lock(mMutex);
    mIsSvStatusActive = true;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::stopSvStatus() {
    std::lock_guard lock(mMutex);
    mIsSvStatusActive = false;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::startNmea() {
    std::lock_guard lock(mMutex);
    mIsNmeaActive = true;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::stopNmea() {
    std::lock_guard lock(mMutex);
    mIsNmeaActive = false;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::getExtensionAGnss(std::shared_ptr<IAGnss>* iAGnss) {
    *iAGnss = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::injectTime(int64_t timeMs, int64_t timeReferenceMs, int uncertaintyMs) {
    Writer request;
    request.u32(static_cast<uint64_t>(timeMs) >> 32);
    request.u32(timeMs);
    request.u32(static_cast<uint64_t>(timeReferenceMs) >> 32);
    request.u32(timeReferenceMs);
    request.u32(uncertaintyMs);

    mBackend.send(Message::INJECT_TIME, request.data());

    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::getExtensionAGnssRil(std::shared_ptr<IAGnssRil>* iAGnssRil) {
    *iAGnssRil = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::injectLocation(const GnssLocation& location) {
    if (!(location.gnssLocationFlags & GnssLocation::HAS_LAT_LONG)) {
        return ScopedAStatus::ok();
    }

    std::lock_guard lock(mMutex);
    const int64_t seconds =
            std::chrono::duration_cast<std::chrono::seconds>(boot_clock::now().time_since_epoch())
                    .count();
    static const uint32_t interval = readConfigInt("loc_injection_interval", 1);
    const uint32_t earliest = mLastInjectionSeconds + interval;
    if (seconds < earliest) {
        return ScopedAStatus::ok();
    }

    Writer request;
    request.f64(location.latitudeDegrees);
    request.f64(location.longitudeDegrees);
    request.f32(location.gnssLocationFlags & GnssLocation::HAS_HORIZONTAL_ACCURACY
                        ? location.horizontalAccuracyMeters
                        : 150000);

    mBackend.send(Message::INJECT_LOCATION, request.data());
    mLastInjectionSeconds = seconds;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::injectBestLocation(const GnssLocation& location) {
    return injectLocation(location);
}

ScopedAStatus Gnss::deleteAidingData(GnssAidingData aidingDataFlags) {
    Writer request;
    std::lock_guard lock(mMutex);
    request.u16(static_cast<uint16_t>(aidingDataFlags));
    mBackend.send(Message::DELETE_AIDING_DATA, request.data());
    return ScopedAStatus::ok();
}

void Gnss::sendPositionMode() {
    Writer request;
    request.u32(static_cast<uint32_t>(mPositionMode.mode));
    request.u32(static_cast<uint32_t>(mPositionMode.recurrence));
    request.u32(mPositionMode.minIntervalMs);
    request.u32(mPositionMode.preferredAccuracyMeters);
    request.u32(mPositionMode.preferredTimeMs);
    request.u8(mPositionMode.lowPowerMode);

    mBackend.send(Message::SET_POSITION_MODE, request.data());
}

ScopedAStatus Gnss::setPositionMode(const PositionModeOptions& options) {
    std::lock_guard lock(mMutex);
    mPositionMode = options;
    mPositionModeSet = true;
    sendPositionMode();
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::getExtensionPsds(std::shared_ptr<IGnssPsds>* iGnssPsds) {
    *iGnssPsds = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::getExtensionGnssConfiguration(
        std::shared_ptr<IGnssConfiguration>* iGnssConfiguration) {
    std::lock_guard lock(mMutex);
    if (mGnssConfiguration == nullptr) {
        mGnssConfiguration = SharedRefBase::make<GnssConfiguration>();
    }
    *iGnssConfiguration = mGnssConfiguration;
    return ScopedAStatus::ok();
}

ScopedAStatus Gnss::getExtensionGnssPowerIndication(
        std::shared_ptr<IGnssPowerIndication>* iGnssPowerIndication) {
    *iGnssPowerIndication = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::getExtensionGnssMeasurement(
        std::shared_ptr<IGnssMeasurementInterface>* iGnssMeasurement) {
    *iGnssMeasurement = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::getExtensionGnssBatching(std::shared_ptr<IGnssBatching>* iGnssBatching) {
    *iGnssBatching = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::getExtensionGnssGeofence(std::shared_ptr<IGnssGeofence>* iGnssGeofence) {
    *iGnssGeofence = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ScopedAStatus Gnss::getExtensionGnssNavigationMessage(
        std::shared_ptr<IGnssNavigationMessageInterface>* iGnssNavigationMessage) {
    *iGnssNavigationMessage = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Gnss::getExtensionGnssDebug(std::shared_ptr<IGnssDebug>* iGnssDebug) {
    *iGnssDebug = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Gnss::getExtensionGnssVisibilityControl(
        std::shared_ptr<visibility_control::IGnssVisibilityControl>* iGnssVisibilityControl) {
    *iGnssVisibilityControl = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Gnss::getExtensionGnssAntennaInfo(
        std::shared_ptr<IGnssAntennaInfo>* iGnssAntennaInfo) {
    *iGnssAntennaInfo = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Gnss::getExtensionMeasurementCorrections(
        std::shared_ptr<measurement_corrections::IMeasurementCorrectionsInterface>*
                iMeasurementCorrections) {
    *iMeasurementCorrections = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Gnss::getExtensionGnssAssistanceInterface(
        std::shared_ptr<gnss_assistance::IGnssAssistanceInterface>* iGnssAssistanceInterface) {
    *iGnssAssistanceInterface = nullptr;
    return ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

}  // namespace aidl::android::hardware::gnss
