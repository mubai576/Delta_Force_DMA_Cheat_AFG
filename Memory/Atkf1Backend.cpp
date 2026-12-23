#include "Atkf1Backend.h"

#include <Windows.h>

#include <cstring>

namespace {

std::string g_deviceSpec = atkf1_backend::kDefaultDeviceSpec;

bool ContainsQuicParam(const std::string& spec) {
    static constexpr const char kKey[] = "quic=";
    constexpr std::size_t kKeyLen = sizeof(kKey) - 1;
    if (spec.size() < kKeyLen) {
        return false;
    }
    for (std::size_t i = 0; i + kKeyLen <= spec.size(); ++i) {
        if (_strnicmp(spec.c_str() + i, kKey, kKeyLen) == 0) {
            return true;
        }
    }
    return false;
}

std::string ModuleLoadError(const char* module, DWORD error) {
    return std::string("failed to load ") + module +
           " (Win32 error=" + std::to_string(static_cast<unsigned long>(error)) + ")";
}

}  // namespace

namespace atkf1_backend {

bool IsAtkf1DeviceSpec(const char* spec) {
    if (!spec) {
        return false;
    }
    const std::size_t length = std::strlen(spec);
    // LeechCore stores the device string in CHAR szDevice[260].
    if (length == 0u || length >= 260u) {
        return false;
    }
    if (_strnicmp(spec, "atkf1", 5) != 0) {
        return false;
    }
    const char separator = spec[5];
    if (separator != '\0' && separator != ':' && separator != '/') {
        return false;
    }
    for (std::size_t i = 0u; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(spec[i]);
        if (c < 0x20u || c == 0x7fu) {
            return false;
        }
    }
    return true;
}

bool SetDeviceSpec(const char* spec, std::string* error) {
    if (!IsAtkf1DeviceSpec(spec)) {
        if (error) {
            *error =
                "invalid --atkf1-device value; expected 'atkf1' (local pipe) or "
                "'atkf1://quic=HOST:PORT[,...]' and shorter than 260 bytes";
        }
        return false;
    }
    g_deviceSpec = spec;
    if (error) {
        error->clear();
    }
    return true;
}

const std::string& DeviceSpec() {
    return g_deviceSpec;
}

std::vector<std::string> BuildVmmArgs() {
    return {"-norefresh", "-device", g_deviceSpec};
}

bool LoadRuntime(std::string* error) {
    // atkf1.dll first so a missing dependency is reported with its own name
    // instead of the generic error 126 from the device provider.
    if (!LoadLibraryW(L"atkf1.dll")) {
        if (error) {
            *error = ModuleLoadError("atkf1.dll", GetLastError()) +
                     "; place atkf1.dll next to the executable";
        }
        return false;
    }
    if (!LoadLibraryW(L"leechcore_device_atkf1.dll")) {
        if (error) {
            *error = ModuleLoadError("leechcore_device_atkf1.dll", GetLastError()) +
                     "; place leechcore_device_atkf1.dll next to leechcore.dll";
        }
        return false;
    }
    if (ContainsQuicParam(g_deviceSpec)) {
        if (!LoadLibraryW(L"msquic.dll")) {
            if (error) {
                *error = ModuleLoadError("msquic.dll", GetLastError()) +
                         "; place msquic.dll next to atkf1.dll for QUIC mode";
            }
            return false;
        }
    }
    if (error) {
        error->clear();
    }
    return true;
}

}  // namespace atkf1_backend
