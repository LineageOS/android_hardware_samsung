/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include "SensorsSubHal.h"

#include <android-base/logging.h>
#include <android-base/stringprintf.h>
#include <dlfcn.h>
#include <unistd.h>

#include <cstdio>
#include <utility>

namespace android {
namespace hardware {
namespace sensors {
namespace V2_0 {
namespace subhal {
namespace implementation {
namespace protos {

namespace {

#ifdef BACKEND_SUBHAL_LIB_NAME
constexpr const char* kBackendLibName = BACKEND_SUBHAL_LIB_NAME;
#else
constexpr const char* kBackendLibName = "sensors.grip.so";
#endif

constexpr const char* kSamsungHoverProximityType = "com.samsung.sensor.hover_proximity";
constexpr int32_t kFallbackProTosHandle = 0x1000e;

using SensorsHalGetSubHalFunc = ISensorsSubHal* (*)(uint32_t*);

}  // namespace

SensorsSubHal::SensorsSubHal()
    : mLibHandle(dlopen(kBackendLibName, RTLD_NOW),
                 [](void* handle) {
                     if (handle != nullptr) {
                         dlclose(handle);
                     }
                 }),
      mBackendCallback(new BackendCallback(this)),
      mProTosHandle(kFallbackProTosHandle),
      mProTosSensor(kFallbackProTosHandle,
                    [this](const Event& event, bool wakeup) { postProTosEvent(event, wakeup); }) {
    if (!mLibHandle) {
        LOG(FATAL) << "dlopen " << kBackendLibName << " failed: " << dlerror();
    }

    auto getSubHal = reinterpret_cast<SensorsHalGetSubHalFunc>(
            dlsym(mLibHandle.get(), "sensorsHalGetSubHal"));
    if (getSubHal == nullptr) {
        LOG(FATAL) << "sensorsHalGetSubHal is missing from " << kBackendLibName;
    }

    uint32_t version = 0;
    mBackend = getSubHal(&version);
    if (mBackend == nullptr || version != SUB_HAL_2_0_VERSION) {
        LOG(FATAL) << "sensorsHalGetSubHal failed for " << kBackendLibName
                   << ::android::base::StringPrintf(" (version=0x%x)", version);
    }

    LOG(INFO) << "Loaded backend sub-HAL " << kBackendLibName << " (" << mBackend->getName() << ")";
}

Return<void> SensorsSubHal::getSensorsList(ISensors::getSensorsList_cb callback) {
    return mBackend->getSensorsList([&](const hidl_vec<SensorInfo>& source) {
        std::vector<SensorInfo> filtered;
        filtered.reserve(source.size() + 1);

        int32_t replacedHandle = -1;
        for (const auto& sensor : source) {
            if (sensor.typeAsString == kSamsungHoverProximityType) {
                replacedHandle = sensor.sensorHandle;
                LOG(INFO) << "Replacing backend " << kSamsungHoverProximityType
                          << " (handle=" << replacedHandle << ") with ProToS proximity";
                continue;
            }
            filtered.push_back(sensor);
        }

        const int32_t proTosHandle = (replacedHandle >= 0) ? replacedHandle : kFallbackProTosHandle;
        {
            std::lock_guard<std::mutex> lock(mHandleMutex);
            mReplacedGripHandle = replacedHandle;
            mProTosHandle = proTosHandle;
        }
        mProTosSensor.setHandle(proTosHandle);
        filtered.push_back(mProTosSensor.getSensorInfo());

        callback(filtered);
    });
}

Return<Result> SensorsSubHal::setOperationMode(OperationMode mode) {
    return mBackend->setOperationMode(mode);
}

Return<Result> SensorsSubHal::activate(int32_t sensorHandle, bool enabled) {
    int32_t proTosHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        proTosHandle = mProTosHandle;
    }
    if (sensorHandle == proTosHandle) {
        return mProTosSensor.activate(enabled);
    }
    return mBackend->activate(sensorHandle, enabled);
}

Return<Result> SensorsSubHal::batch(int32_t sensorHandle, int64_t samplingPeriodNs,
                                    int64_t maxReportLatencyNs) {
    int32_t proTosHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        proTosHandle = mProTosHandle;
    }
    if (sensorHandle == proTosHandle) {
        return mProTosSensor.batch(samplingPeriodNs, maxReportLatencyNs);
    }
    return mBackend->batch(sensorHandle, samplingPeriodNs, maxReportLatencyNs);
}

Return<Result> SensorsSubHal::flush(int32_t sensorHandle) {
    int32_t proTosHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        proTosHandle = mProTosHandle;
    }
    if (sensorHandle == proTosHandle) {
        return mProTosSensor.flush();
    }
    return mBackend->flush(sensorHandle);
}

Return<Result> SensorsSubHal::injectSensorData(const Event& event) {
    int32_t proTosHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        proTosHandle = mProTosHandle;
    }
    if (event.sensorHandle == proTosHandle) {
        return Result::INVALID_OPERATION;
    }
    return mBackend->injectSensorData(event);
}

Return<void> SensorsSubHal::registerDirectChannel(const SharedMemInfo& mem,
                                                  ISensors::registerDirectChannel_cb callback) {
    return mBackend->registerDirectChannel(mem, callback);
}

Return<Result> SensorsSubHal::unregisterDirectChannel(int32_t channelHandle) {
    return mBackend->unregisterDirectChannel(channelHandle);
}

Return<void> SensorsSubHal::configDirectReport(int32_t sensorHandle, int32_t channelHandle,
                                               RateLevel rate,
                                               ISensors::configDirectReport_cb callback) {
    int32_t proTosHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        proTosHandle = mProTosHandle;
    }
    if (sensorHandle == proTosHandle) {
        callback(Result::BAD_VALUE, 0);
        return Void();
    }
    return mBackend->configDirectReport(sensorHandle, channelHandle, rate, callback);
}

Return<void> SensorsSubHal::debug(const hidl_handle& fd, const hidl_vec<hidl_string>& args) {
    if (fd.getNativeHandle() != nullptr && fd->numFds >= 1) {
        int dupFd = dup(fd->data[0]);
        if (dupFd >= 0) {
            if (FILE* out = fdopen(dupFd, "w"); out != nullptr) {
                std::string dump = mProTosSensor.dumpState();
                std::fwrite(dump.data(), 1, dump.size(), out);
                std::fclose(out);
            } else {
                close(dupFd);
            }
        }
    }
    return mBackend->debug(fd, args);
}

const std::string SensorsSubHal::getName() {
    return "Samsung-ProToS-SubHAL";
}

Return<Result> SensorsSubHal::initialize(const sp<IHalProxyCallback>& halProxyCallback) {
    mProTosSensor.reset();
    {
        std::lock_guard<std::mutex> lock(mCallbackMutex);
        mHalProxyCallback = halProxyCallback;
    }
    return mBackend->initialize(mBackendCallback);
}

void SensorsSubHal::postProTosEvent(const Event& event, bool wakeup) {
    sp<IHalProxyCallback> callback;
    {
        std::lock_guard<std::mutex> lock(mCallbackMutex);
        callback = mHalProxyCallback;
    }
    if (callback == nullptr) {
        return;
    }
    std::vector<Event> events = {event};
    callback->postEvents(events, callback->createScopedWakelock(wakeup));
}

void SensorsSubHal::forwardBackendEvents(const std::vector<Event>& events,
                                         ScopedWakelock wakelock) {
    sp<IHalProxyCallback> callback;
    {
        std::lock_guard<std::mutex> lock(mCallbackMutex);
        callback = mHalProxyCallback;
    }
    if (callback == nullptr) {
        return;
    }

    int32_t replacedHandle = -1;
    {
        std::lock_guard<std::mutex> lock(mHandleMutex);
        replacedHandle = mReplacedGripHandle;
    }

    if (replacedHandle < 0) {
        callback->postEvents(events, std::move(wakelock));
        return;
    }

    std::vector<Event> filtered;
    filtered.reserve(events.size());
    for (const auto& ev : events) {
        if (ev.sensorHandle == replacedHandle) {
            continue;
        }
        filtered.push_back(ev);
    }

    if (!filtered.empty()) {
        callback->postEvents(filtered, std::move(wakelock));
    }
}

ScopedWakelock SensorsSubHal::createBackendWakelock(bool lock) {
    sp<IHalProxyCallback> callback;
    {
        std::lock_guard<std::mutex> lockGuard(mCallbackMutex);
        callback = mHalProxyCallback;
    }
    CHECK(callback != nullptr);
    return callback->createScopedWakelock(lock);
}

Return<void> SensorsSubHal::forwardDynamicSensorsConnected(
        const hidl_vec<SensorInfo>& sensorInfos) {
    sp<IHalProxyCallback> callback;
    {
        std::lock_guard<std::mutex> lock(mCallbackMutex);
        callback = mHalProxyCallback;
    }
    if (callback != nullptr) {
        return callback->onDynamicSensorsConnected(sensorInfos);
    }
    return Void();
}

Return<void> SensorsSubHal::forwardDynamicSensorsDisconnected(
        const hidl_vec<int32_t>& sensorHandles) {
    sp<IHalProxyCallback> callback;
    {
        std::lock_guard<std::mutex> lock(mCallbackMutex);
        callback = mHalProxyCallback;
    }
    if (callback != nullptr) {
        return callback->onDynamicSensorsDisconnected(sensorHandles);
    }
    return Void();
}

Return<void> SensorsSubHal::BackendCallback::onDynamicSensorsConnected(
        const hidl_vec<SensorInfo>& sensorInfos) {
    return mParent->forwardDynamicSensorsConnected(sensorInfos);
}

Return<void> SensorsSubHal::BackendCallback::onDynamicSensorsDisconnected(
        const hidl_vec<int32_t>& sensorHandles) {
    return mParent->forwardDynamicSensorsDisconnected(sensorHandles);
}

void SensorsSubHal::BackendCallback::postEvents(const std::vector<Event>& events,
                                                ScopedWakelock wakelock) {
    mParent->forwardBackendEvents(events, std::move(wakelock));
}

ScopedWakelock SensorsSubHal::BackendCallback::createScopedWakelock(bool lock) {
    return mParent->createBackendWakelock(lock);
}

}  // namespace protos
}  // namespace implementation
}  // namespace subhal
}  // namespace V2_0
}  // namespace sensors
}  // namespace hardware
}  // namespace android

ISensorsSubHal* sensorsHalGetSubHal(uint32_t* version) {
    static ::android::hardware::sensors::V2_0::subhal::implementation::protos::SensorsSubHal subHal;
    *version = SUB_HAL_2_0_VERSION;
    return &subHal;
}
