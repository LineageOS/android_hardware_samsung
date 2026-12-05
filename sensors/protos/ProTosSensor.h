/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <android/hardware/sensors/1.0/types.h>

#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace android {
namespace hardware {
namespace sensors {
namespace V2_0 {
namespace subhal {
namespace implementation {
namespace protos {

using ::android::hardware::sensors::V1_0::Event;
using ::android::hardware::sensors::V1_0::Result;
using ::android::hardware::sensors::V1_0::SensorInfo;

class ProTosSensor {
  public:
    using EventCallback = std::function<void(const Event&, bool wakeup)>;

    ProTosSensor(int32_t sensorHandle, EventCallback callback);
    ~ProTosSensor();

    ProTosSensor(const ProTosSensor&) = delete;
    ProTosSensor& operator=(const ProTosSensor&) = delete;

    void setHandle(int32_t sensorHandle);
    int32_t getHandle() const;
    SensorInfo getSensorInfo() const;

    Result activate(bool enabled);
    Result batch(int64_t samplingPeriodNs, int64_t maxReportLatencyNs);
    Result flush();
    void reset();
    std::string dumpState() const;

  private:
    static constexpr int kEarDetectDisable = 0;
    static constexpr int kEarDetectLowSense = 1;
    static constexpr int kEarDetectHighSense = 3;

    void run();
    void wakeWorker();
    void drainWakePipe();
    void ensureInputDevicesLocked();
    void drainInputFd(int fd);
    bool queryInitialTouchState() const;
    bool isTouchscreenEnabled() const;
    bool writeEarDetectModeLocked(int mode);
    void updateEarDetectForDisplayStateLocked();
    void handleTouchEvents();
    void handleProxEvents();

    static int openInputByName(const char* targetName, std::string* resolvedPath);

    EventCallback mEventCallback;

    mutable std::mutex mMutex;
    std::condition_variable mWaitCV;
    int32_t mSensorHandle;
    bool mEnabled = false;
    bool mStopThread = false;
    int mCurrentEarDetectMode = -1;
    bool mInLpm = false;
    bool mScreenTouched = false;
    int mPendingRaw = -1;

    int mProxFd = -1;
    int mTouchFd = -1;
    int mWakePipeFd[2] = {-1, -1};
    std::string mProxPath;
    std::string mTouchPath;

    std::thread mWorkerThread;
};

}  // namespace protos
}  // namespace implementation
}  // namespace subhal
}  // namespace V2_0
}  // namespace sensors
}  // namespace hardware
}  // namespace android
