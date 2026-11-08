/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace aidl::android::hardware::gnss {

namespace protocol {
enum class Message : uint16_t;
}  // namespace protocol

class GnssBackend {
  public:
    using Payload = std::vector<uint8_t>;
    using Handler = std::function<void(const Payload&)>;

    ~GnssBackend();

    void start();
    void send(protocol::Message message, const Payload& payload);
    void postCallback(std::function<void()> callback);
    void setHandler(protocol::Message message, Handler handler);
    void setReadyHandler(std::function<void()> handler);

  private:
    void runReceiver();
    void runCommands();
    void runCallbacks();
    void receive(Payload& buffer);
    bool sendFrame(int socket, const Payload& frame);

    std::atomic<bool> mRunning{false};
    std::mutex mMutex;
    std::condition_variable mReconnectCondition;
    std::condition_variable mCallbackCondition;
    std::condition_variable mCommandCondition;

    std::thread mReceiveThread;
    std::thread mCallbackThread;
    std::thread mCommandThread;

    int mSocket = -1;
    bool mReady = false;
    std::map<protocol::Message, Handler> mHandlers;
    std::function<void()> mReadyHandler;
    std::deque<Payload> mPendingFrames;
    std::deque<std::function<void()>> mPendingCallbacks;
};

}  // namespace aidl::android::hardware::gnss
