/*
 * SPDX-FileCopyrightText: 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "RadioSamsungExports"

#include <samsung_ril/VendorRil.h>

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/parseint.h>
#include <android-base/properties.h>
#include <android-base/strings.h>
#include <fcntl.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

using android::hardware::radio::samsung::VendorRil;

namespace {

struct SecPacketBytes {
    uint64_t rxBytes;
    uint64_t txBytes;
};

bool readNetStat(const char* interface, const char* stat, uint64_t* out) {
    std::string content;
    const auto path = std::string("/sys/class/net/") + interface + "/statistics/" + stat;
    if (!android::base::ReadFileToString(path, &content)) {
        return false;
    }
    return android::base::ParseUint(android::base::Trim(content), out);
}

bool isAllowedReadOnlyPath(std::string_view path) {
    if (path.empty() || path.find("..") != std::string_view::npos) {
        return false;
    }
    return path.starts_with("/vendor/etc/") || path.starts_with("/data/vendor/");
}

}  // namespace

// Symbols libsec-ril imports from libril_sem. The file, command, settings and APN calls
// are only served by Samsung's framework, so the blob falls back to its defaults.

extern "C" {

int RIL_GetClientHalVersion(int slot) {
    // Offset past the HIDL 1.x version range the blob also checks for.
    return 20 + VendorRil::get().clientHalVersion(static_cast<RIL_SOCKET_ID>(slot));
}

unsigned char IsSecIntfExtention(int slot) {
    return 1;
}

void RIL_RegisterSehBridge(int slot) {
    android::base::SetProperty("ril.halservice.registered.slot" + std::to_string(slot + 1), "true");
}

int RIL_GetFd(int slot, const char* path, int flags, int /*mode*/) {
    if (path == nullptr || (flags & O_ACCMODE) != O_RDONLY || !isAllowedReadOnlyPath(path)) {
        LOG(DEBUG) << __func__ << "(" << slot << ", " << (path != nullptr ? path : "(null)")
                   << ") unsupported";
        return -1;
    }
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        PLOG(DEBUG) << __func__ << "(" << slot << ", " << path << ") open failed";
    }
    return fd;
}

void RIL_Execute(int slot, const char* command) {
    LOG(DEBUG) << __func__ << "(" << slot << ", " << command << ") unsupported";
}

int RIL_GetSettingValue(int slot, const char* name, const char* table) {
    LOG(DEBUG) << __func__ << "(" << slot << ", " << table << "/" << name << ") unsupported";
    return -1;
}

int RIL_LoadApnProfFromDB(int slot, const char* selection, void* profile) {
    LOG(DEBUG) << __func__ << "(" << slot << ") unsupported";
    return -1;
}

int RIL_ReadPacketBytes(int slot, const char* interface, void* bytes) {
    if (interface == nullptr || interface[0] == '\0' || std::strchr(interface, '/') != nullptr ||
        std::strcmp(interface, ".") == 0 || std::strcmp(interface, "..") == 0 || bytes == nullptr) {
        return -1;
    }
    SecPacketBytes stats = {};
    if (!readNetStat(interface, "rx_bytes", &stats.rxBytes) ||
        !readNetStat(interface, "tx_bytes", &stats.txBytes)) {
        return -1;
    }
    std::memcpy(bytes, &stats, sizeof(stats));
    return 0;
}

}  // extern "C"
