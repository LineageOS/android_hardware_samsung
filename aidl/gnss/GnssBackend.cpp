/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "GnssBackend"

#include "GnssBackend.h"

#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <android-base/logging.h>
#include <android-base/unique_fd.h>
#include <zlib.h>

#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <utility>

#include "GnssProtocol.h"

namespace aidl::android::hardware::gnss {

namespace {

using ::android::base::unique_fd;
using protocol::Message;

constexpr uint8_t kSync[] = {0xa0, 0xa3};
constexpr uint8_t kFooter[] = {0xb0, 0xb3};
constexpr size_t kHeaderSize = 8;
constexpr size_t kFooterSize = sizeof(kFooter);
constexpr uint16_t kCrcFlag = 0x8000;
constexpr uint16_t kProtocolMask = 0xf;
constexpr uint16_t kStatusProtocol = 0;
constexpr uint16_t kGnssProtocol = 3;

uint16_t read16(const uint8_t* data) {
    return data[0] | (static_cast<uint16_t>(data[1]) << 8);
}

uint32_t read32(const uint8_t* data) {
    return read16(data) | (static_cast<uint32_t>(read16(data + 2)) << 16);
}

void append16(std::vector<uint8_t>& data, uint16_t value) {
    data.push_back(value);
    data.push_back(value >> 8);
}

size_t footerOffset(size_t payloadSize, uint16_t flags) {
    return kHeaderSize + payloadSize + ((flags & kCrcFlag) ? sizeof(uint32_t) : 0);
}

bool hasValidChecksum(const uint8_t* frame, size_t payloadSize, uint16_t flags) {
    if (!(flags & kCrcFlag)) {
        return true;
    }

    return read32(frame + kHeaderSize + payloadSize) ==
           crc32(0, frame + sizeof(kSync), kHeaderSize - sizeof(kSync) + payloadSize);
}

unique_fd connectGpsd() {
    unique_fd fd(socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0));
    if (!fd.ok()) {
        return {};
    }

    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    constexpr char name[] = "\0GNSSND";
    memcpy(address.sun_path, name, sizeof(name) - 1);
    int result = connect(fd.get(), reinterpret_cast<sockaddr*>(&address),
                         offsetof(sockaddr_un, sun_path) + sizeof(name) - 1);

    if (result < 0 && errno == EINPROGRESS) {
        pollfd pending{fd.get(), POLLOUT, 0};
        if (poll(&pending, 1, 1000) > 0) {
            int error = 0;
            socklen_t size = sizeof(error);
            if (getsockopt(fd.get(), SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0) {
                result = 0;
            }
        }
    }

    if (result < 0) {
        return {};
    }
    if (fcntl(fd.get(), F_SETFL, fcntl(fd.get(), F_GETFL) & ~O_NONBLOCK) < 0) {
        return {};
    }

    return fd;
}

}  // namespace

GnssBackend::~GnssBackend() {
    mRunning = false;
    {
        std::lock_guard lock(mMutex);
        if (mSocket >= 0) {
            shutdown(mSocket, SHUT_RDWR);
        }
        mPendingFrames.clear();
        mPendingCallbacks.clear();
    }

    mReconnectCondition.notify_all();
    mCallbackCondition.notify_all();
    mCommandCondition.notify_all();

    if (mReceiveThread.joinable()) {
        mReceiveThread.join();
    }
    if (mCallbackThread.joinable()) {
        mCallbackThread.join();
    }
    if (mCommandThread.joinable()) {
        mCommandThread.join();
    }
}

void GnssBackend::start() {
    mRunning = true;
    mCallbackThread = std::thread(&GnssBackend::runCallbacks, this);
    mCommandThread = std::thread(&GnssBackend::runCommands, this);
    mReceiveThread = std::thread(&GnssBackend::runReceiver, this);
}

void GnssBackend::setHandler(Message message, Handler handler) {
    std::lock_guard lock(mMutex);
    if (handler) {
        mHandlers[message] = std::move(handler);
    } else {
        mHandlers.erase(message);
    }
}

void GnssBackend::setReadyHandler(std::function<void()> handler) {
    std::lock_guard lock(mMutex);
    mReadyHandler = std::move(handler);
}

void GnssBackend::send(Message message, const Payload& payload) {
    if (payload.size() > UINT16_MAX) {
        return;
    }

    Payload frame{std::begin(kSync), std::end(kSync)};
    frame.reserve(footerOffset(payload.size(), kCrcFlag) + kFooterSize);
    append16(frame, payload.size());
    append16(frame, kCrcFlag | kGnssProtocol);
    append16(frame, static_cast<uint16_t>(message));
    frame.insert(frame.end(), payload.begin(), payload.end());

    const uint32_t crc = crc32(0, frame.data() + sizeof(kSync), frame.size() - sizeof(kSync));
    append16(frame, crc);
    append16(frame, crc >> 16);
    frame.insert(frame.end(), std::begin(kFooter), std::end(kFooter));

    std::lock_guard lock(mMutex);
    if (!mRunning) {
        return;
    }
    mPendingFrames.push_back(std::move(frame));
    mCommandCondition.notify_one();
}

bool GnssBackend::sendFrame(int socket, const Payload& frame) {
    const auto sent = ::send(socket, frame.data(), frame.size(), MSG_NOSIGNAL);
    if (sent == static_cast<ssize_t>(frame.size())) {
        return true;
    }

    shutdown(socket, SHUT_RDWR);
    return false;
}

void GnssBackend::runCommands() {
    std::unique_lock lock(mMutex);
    while (mRunning) {
        mCommandCondition.wait(lock,
                               [this] { return !mRunning || (!mPendingFrames.empty() && mReady); });
        if (!mRunning) {
            return;
        }

        auto frame = std::move(mPendingFrames.front());
        mPendingFrames.pop_front();
        unique_fd socket(mSocket >= 0 ? fcntl(mSocket, F_DUPFD_CLOEXEC, 0) : -1);
        lock.unlock();

        const bool sent = socket.ok() && sendFrame(socket.get(), frame);
        socket.reset();

        lock.lock();
        if (!sent) {
            mReady = false;
        }
    }
}

void GnssBackend::postCallback(std::function<void()> callback) {
    std::lock_guard lock(mMutex);
    if (!mRunning) {
        return;
    }
    mPendingCallbacks.push_back(std::move(callback));
    mCallbackCondition.notify_one();
}

void GnssBackend::receive(Payload& buffer) {
    while (buffer.size() >= sizeof(kSync)) {
        size_t offset = 0;
        while (offset + sizeof(kSync) <= buffer.size() &&
               memcmp(buffer.data() + offset, kSync, sizeof(kSync)) != 0) {
            ++offset;
        }
        buffer.erase(buffer.begin(), buffer.begin() + offset);
        if (buffer.size() < kHeaderSize) {
            return;
        }

        const size_t payloadSize = read16(buffer.data() + 2);
        const uint16_t flags = read16(buffer.data() + 4);
        const size_t footer = footerOffset(payloadSize, flags);
        if (buffer.size() < footer + kFooterSize) {
            size_t next = sizeof(kSync);
            for (; next + kHeaderSize + kFooterSize <= buffer.size(); ++next) {
                const uint8_t* frame = buffer.data() + next;
                if (memcmp(frame, kSync, sizeof(kSync)) != 0) {
                    continue;
                }

                const size_t nextPayloadSize = read16(frame + 2);
                const uint16_t nextFlags = read16(frame + 4);
                const size_t nextFooter = footerOffset(nextPayloadSize, nextFlags);
                if (next + nextFooter + kFooterSize > buffer.size()) {
                    continue;
                }
                if (memcmp(frame + nextFooter, kFooter, kFooterSize) != 0 ||
                    !hasValidChecksum(frame, nextPayloadSize, nextFlags)) {
                    return;
                }
                break;
            }
            if (next + kHeaderSize + kFooterSize > buffer.size()) {
                return;
            }
            buffer.erase(buffer.begin(), buffer.begin() + next);
            continue;
        }

        if (memcmp(buffer.data() + footer, kFooter, kFooterSize) != 0) {
            LOG(WARNING) << "Discarding invalid BETP frame";
            buffer.erase(buffer.begin(), buffer.begin() + sizeof(kSync));
            continue;
        }
        if (!hasValidChecksum(buffer.data(), payloadSize, flags)) {
            LOG(WARNING) << "Discarding BETP frame with invalid checksum";
            buffer.erase(buffer.begin(), buffer.begin() + footer + kFooterSize);
            continue;
        }

        const auto message = static_cast<Message>(read16(buffer.data() + 6));
        const uint16_t protocol = flags & kProtocolMask;
        Payload payload(buffer.begin() + kHeaderSize, buffer.begin() + kHeaderSize + payloadSize);
        buffer.erase(buffer.begin(), buffer.begin() + footer + kFooterSize);

        Handler handler;
        std::function<void()> readyHandler;
        {
            std::lock_guard lock(mMutex);
            if (protocol == kStatusProtocol && message == Message::GPSD_STATUS &&
                payload.size() >= 12) {
                const bool ready = payload[8] != 0;
                const bool fresh = ready && !mReady;
                mReady = ready;
                if (fresh) {
                    readyHandler = mReadyHandler;
                    mCommandCondition.notify_one();
                }
            } else if (protocol == kGnssProtocol) {
                auto entry = mHandlers.find(message);
                if (entry != mHandlers.end()) {
                    handler = entry->second;
                }
            }
        }

        if (readyHandler) {
            readyHandler();
        }
        if (handler) {
            handler(payload);
        }
    }
}

void GnssBackend::runCallbacks() {
    while (true) {
        std::function<void()> callback;
        {
            std::unique_lock lock(mMutex);
            mCallbackCondition.wait(lock,
                                    [this] { return !mRunning || !mPendingCallbacks.empty(); });
            if (!mRunning) {
                return;
            }
            callback = std::move(mPendingCallbacks.front());
            mPendingCallbacks.pop_front();
        }

        if (callback) {
            callback();
        }
    }
}

void GnssBackend::runReceiver() {
    while (mRunning) {
        auto fd = connectGpsd();
        if (!fd.ok()) {
            std::unique_lock lock(mMutex);
            mReconnectCondition.wait_for(lock, std::chrono::seconds(1),
                                         [this] { return !mRunning; });
            continue;
        }

        {
            std::lock_guard lock(mMutex);
            mSocket = fd.get();
            mReady = false;
        }
        LOG(INFO) << "Connected to gpsd";

        Payload buffer;
        uint8_t data[4096];
        while (mRunning) {
            pollfd pending{fd.get(), POLLIN, 0};
            int result = poll(&pending, 1, 500);
            if (result < 0 && errno == EINTR) {
                continue;
            }
            if (result < 0 || (!(pending.revents & POLLIN) &&
                               (pending.revents & (POLLERR | POLLHUP | POLLNVAL)))) {
                break;
            }
            if (!(pending.revents & POLLIN)) {
                continue;
            }

            ssize_t size = recv(fd.get(), data, sizeof(data), 0);
            if (size < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
                continue;
            }
            if (size <= 0) {
                break;
            }
            buffer.insert(buffer.end(), data, data + size);
            receive(buffer);
        }

        {
            std::lock_guard lock(mMutex);
            shutdown(fd.get(), SHUT_RDWR);
            mSocket = -1;
            mReady = false;
            fd.reset();
        }
        LOG(INFO) << "Disconnected from gpsd";
    }
}

}  // namespace aidl::android::hardware::gnss
