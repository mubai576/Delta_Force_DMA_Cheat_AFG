#include "AtkBackend.h"

#include <Windows.h>
#include <shellapi.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <softpub.h>

#include <algorithm>
#include <cctype>
#include <cstring>

// ATK 设备串、运行库加载与 Npcap 环境准备的具体实现；初始化参数最终交给 VMMDLL。
namespace {

std::string g_deviceSpec = atk_backend::kDefaultDeviceSpec;

constexpr const wchar_t* kDefaultNpcapInstallerUrl =
    L"https://npcap.com/dist/npcap-1.90.exe";

bool EqualsIgnoreCase(const std::string& left, const char* right) {
    if (!right) return false;
    const std::size_t rightLength = std::strlen(right);
    if (left.size() != rightLength) return false;
    for (std::size_t i = 0u; i < left.size(); ++i) {
        const unsigned char a = static_cast<unsigned char>(left[i]);
        const unsigned char b = static_cast<unsigned char>(right[i]);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return true;
}

bool StartsWithIgnoreCase(const char* text, const char* prefix) {
    if (!text || !prefix) return false;
    const std::size_t prefixLength = std::strlen(prefix);
    return _strnicmp(text, prefix, prefixLength) == 0;
}

// Parses the comma-separated "key=value" tail accepted by the ATK LeechCore
// adapter, e.g. "atk://quic=1.2.3.4:8443,target=atk" or
// "atk://l2=auto,backend=npcap".
bool HasSpecParam(const std::string& spec, const char* wantedKey,
                  const char* wantedValue = nullptr) {
    std::size_t start = 3u;
    if (spec.size() >= 6u && spec.compare(3u, 3u, "://") == 0) {
        start = 6u;
    } else if (spec.size() >= 4u && (spec[3] == ':' || spec[3] == '/')) {
        start = 4u;
    }
    std::size_t pos = start;
    while (pos < spec.size()) {
        const std::size_t comma = spec.find(',', pos);
        const std::size_t end = comma == std::string::npos ? spec.size() : comma;
        const std::string token = spec.substr(pos, end - pos);
        const std::size_t eq = token.find('=');
        if (eq != std::string::npos) {
            const std::string key = token.substr(0u, eq);
            const std::string value = token.substr(eq + 1u);
            if (EqualsIgnoreCase(key, wantedKey) &&
                (!wantedValue || EqualsIgnoreCase(value, wantedValue))) {
                return true;
            }
        }
        if (comma == std::string::npos) break;
        pos = comma + 1u;
    }
    return false;
}

bool SpecUsesQuic(const std::string& spec) {
    // The adapter enables QUIC for the "quic" and alias "host" parameters.
    if (spec.size() < 4u || _strnicmp(spec.c_str(), "atk", 3) != 0) return false;
    return HasSpecParam(spec, "quic") || HasSpecParam(spec, "host");
}

bool SpecUsesL2(const std::string& spec) {
    return spec.size() >= 4u && _strnicmp(spec.c_str(), "atk", 3) == 0 &&
           HasSpecParam(spec, "l2");
}

bool SpecUsesNpcapL2(const std::string& spec) {
    return SpecUsesL2(spec) && HasSpecParam(spec, "backend", "npcap");
}

std::string ModuleLoadError(const char* module, DWORD error) {
    return std::string("failed to load ") + module +
           " (Win32 error=" + std::to_string(static_cast<unsigned long>(error)) + ")";
}

bool FileExistsW(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0u;
}

HMODULE TryLoadNpcapModule() {
    HMODULE module = nullptr;
    wchar_t systemDirectory[MAX_PATH]{};
    if (GetSystemDirectoryW(systemDirectory, MAX_PATH) > 0u) {
        std::wstring npcapPath = std::wstring(systemDirectory) + L"\\Npcap\\wpcap.dll";
        if (GetFileAttributesW(npcapPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
            module = LoadLibraryW(npcapPath.c_str());
        }
    }
    if (!module) {
        module = LoadLibraryW(L"wpcap.dll");
    }
    if (!module) {
        return nullptr;
    }
    static const char* const kRequiredExports[] = {
        "pcap_findalldevs", "pcap_freealldevs", "pcap_open_live",
        "pcap_close",        "pcap_sendpacket",   "pcap_next_ex",
    };
    for (const char* name : kRequiredExports) {
        if (!GetProcAddress(module, name)) {
            FreeLibrary(module);
            SetLastError(ERROR_PROC_NOT_FOUND);
            return nullptr;
        }
    }
    return module;
}

bool LoadNpcapWpcap(std::string* error) {
    if (!TryLoadNpcapModule()) {
        if (error) {
            *error = ModuleLoadError("wpcap.dll", GetLastError()) +
                     "; install Npcap (with WinPcap API compatibility) for L2 npcap mode";
        }
        return false;
    }
    return true;
}

std::wstring EnvironmentValue(const wchar_t* name) {
    wchar_t buffer[32768]{};
    const DWORD length = GetEnvironmentVariableW(name, buffer, 32768u);
    if (length == 0u || length >= 32768u) {
        return {};
    }
    return std::wstring(buffer, length);
}

std::wstring ExecutableDirectory() {
    wchar_t path[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (length == 0u || length >= MAX_PATH) {
        return {};
    }
    std::wstring result(path, length);
    const std::size_t slash = result.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return {};
    }
    return result.substr(0u, slash);
}

std::wstring FindNpcapInstallerInDirectory(const std::wstring& directory) {
    if (directory.empty()) {
        return {};
    }
    const std::wstring pattern = directory + L"\\npcap*.exe";
    WIN32_FIND_DATAW data{};
    HANDLE handle = FindFirstFileW(pattern.c_str(), &data);
    if (handle == INVALID_HANDLE_VALUE) {
        return {};
    }
    std::wstring best;
    do {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u) {
            continue;
        }
        const std::wstring candidate = directory + L"\\" + data.cFileName;
        if (!FileExistsW(candidate)) {
            continue;
        }
        if (best.empty() || _wcsicmp(candidate.c_str(), best.c_str()) > 0) {
            best = candidate;
        }
    } while (FindNextFileW(handle, &data));
    FindClose(handle);
    return best;
}

std::wstring FindLocalNpcapInstaller() {
    const std::wstring overridePath = EnvironmentValue(L"AFG_NPCAP_INSTALLER");
    if (!overridePath.empty() && FileExistsW(overridePath)) {
        return overridePath;
    }
    std::wstring found = FindNpcapInstallerInDirectory(ExecutableDirectory());
    if (!found.empty()) {
        return found;
    }
    wchar_t currentDirectory[MAX_PATH]{};
    if (GetCurrentDirectoryW(MAX_PATH, currentDirectory) > 0u) {
        found = FindNpcapInstallerInDirectory(currentDirectory);
        if (!found.empty()) {
            return found;
        }
    }
    return {};
}

std::wstring TempInstallerPath() {
    wchar_t tempPath[MAX_PATH]{};
    const DWORD length = GetTempPathW(MAX_PATH, tempPath);
    std::wstring directory =
        (length > 0u && length < MAX_PATH) ? std::wstring(tempPath, length) : L".";
    if (!directory.empty() && directory.back() != L'\\' && directory.back() != L'/') {
        directory.push_back(L'\\');
    }
    const std::wstring cacheDirectory = directory + L"AFG_Npcap";
    CreateDirectoryW(cacheDirectory.c_str(), nullptr);
    if (GetFileAttributesW(cacheDirectory.c_str()) != INVALID_FILE_ATTRIBUTES) {
        return cacheDirectory + L"\\npcap-1.90.exe";
    }
    return directory + L"npcap-1.90.exe";
}

bool VerifyInstallerSignature(const std::wstring& path) {
    static const GUID kVerifyAction = WINTRUST_ACTION_GENERIC_VERIFY_V2;
    HMODULE wintrust = LoadLibraryW(L"wintrust.dll");
    if (!wintrust) {
        return false;
    }
    using WinVerifyTrustFn = LONG(WINAPI*)(HWND, GUID*, LPVOID);
    auto verify = reinterpret_cast<WinVerifyTrustFn>(
        reinterpret_cast<void*>(GetProcAddress(wintrust, "WinVerifyTrust")));
    if (!verify) {
        FreeLibrary(wintrust);
        return false;
    }
    WINTRUST_FILE_INFO fileInfo{};
    fileInfo.cbStruct = sizeof(fileInfo);
    fileInfo.pcwszFilePath = path.c_str();
    WINTRUST_DATA data{};
    data.cbStruct = sizeof(data);
    data.dwUIChoice = WTD_UI_NONE;
    data.fdwRevocationChecks = WTD_REVOKE_NONE;
    data.dwUnionChoice = WTD_CHOICE_FILE;
    data.pFile = &fileInfo;
    data.dwStateAction = WTD_STATEACTION_VERIFY;
    const LONG status =
        verify(nullptr, const_cast<GUID*>(&kVerifyAction), &data);
    data.dwStateAction = WTD_STATEACTION_CLOSE;
    verify(nullptr, const_cast<GUID*>(&kVerifyAction), &data);
    FreeLibrary(wintrust);
    return status == ERROR_SUCCESS;
}

bool DownloadFile(const wchar_t* url, const std::wstring& destination,
                  std::string* error) {
    HMODULE urlmon = LoadLibraryW(L"urlmon.dll");
    if (!urlmon) {
        if (error) {
            *error = ModuleLoadError("urlmon.dll", GetLastError());
        }
        return false;
    }
    using UrlDownloadToFileWFn =
        HRESULT(STDAPICALLTYPE*)(void*, LPCWSTR, LPCWSTR, DWORD, void*);
    auto download = reinterpret_cast<UrlDownloadToFileWFn>(
        reinterpret_cast<void*>(GetProcAddress(urlmon, "URLDownloadToFileW")));
    if (!download) {
        FreeLibrary(urlmon);
        if (error) {
            *error = "URLDownloadToFileW is unavailable in urlmon.dll";
        }
        return false;
    }
    const HRESULT result = download(nullptr, url, destination.c_str(), 0u, nullptr);
    FreeLibrary(urlmon);
    if (FAILED(result)) {
        DeleteFileW(destination.c_str());
        if (error) {
            *error = "failed to download Npcap installer (HRESULT=0x" +
                     std::to_string(static_cast<unsigned long>(result)) + ")";
        }
        return false;
    }
    if (!FileExistsW(destination)) {
        if (error) {
            *error = "Npcap installer download did not produce a file";
        }
        return false;
    }
    return true;
}

bool ObtainNpcapInstaller(std::wstring& installerPath, std::string* error) {
    installerPath = FindLocalNpcapInstaller();
    if (!installerPath.empty()) {
        if (!VerifyInstallerSignature(installerPath)) {
            if (error) {
                *error = "local Npcap installer failed Authenticode signature verification";
            }
            return false;
        }
        return true;
    }
    const std::wstring cachedPath = TempInstallerPath();
    if (FileExistsW(cachedPath) && VerifyInstallerSignature(cachedPath)) {
        installerPath = cachedPath;
        return true;
    }
    DeleteFileW(cachedPath.c_str());
    if (!DownloadFile(kDefaultNpcapInstallerUrl, cachedPath, error)) {
        return false;
    }
    if (!VerifyInstallerSignature(cachedPath)) {
        DeleteFileW(cachedPath.c_str());
        if (error) {
            *error = "downloaded Npcap installer failed Authenticode signature verification";
        }
        return false;
    }
    installerPath = cachedPath;
    return true;
}

bool LaunchInstallerAndWait(const std::wstring& installerPath,
                            DWORD* exitCode, DWORD* win32Error) {
    HMODULE shell = LoadLibraryW(L"shell32.dll");
    if (!shell) {
        *win32Error = GetLastError();
        return false;
    }
    using ShellExecuteExWFn = BOOL(WINAPI*)(SHELLEXECUTEINFOW*);
    auto shellExecuteExW = reinterpret_cast<ShellExecuteExWFn>(
        reinterpret_cast<void*>(GetProcAddress(shell, "ShellExecuteExW")));
    if (!shellExecuteExW) {
        *win32Error = ERROR_PROC_NOT_FOUND;
        FreeLibrary(shell);
        return false;
    }
    std::wstring parameters = L"/winpcap_mode=yes /loopback_support=no";
    if (EnvironmentValue(L"AFG_NPCAP_SILENT") == L"1") {
        parameters += L" /S";
    }
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = installerPath.c_str();
    info.lpParameters = parameters.c_str();
    info.nShow = SW_SHOWNORMAL;
    const BOOL launched = shellExecuteExW(&info);
    const DWORD launchError = launched ? 0u : GetLastError();
    FreeLibrary(shell);
    if (!launched) {
        *win32Error = launchError;
        return false;
    }
    if (!info.hProcess) {
        *win32Error = ERROR_GEN_FAILURE;
        return false;
    }
    WaitForSingleObject(info.hProcess, INFINITE);
    DWORD code = 0;
    const BOOL gotExitCode = GetExitCodeProcess(info.hProcess, &code);
    const DWORD exitError = gotExitCode ? 0u : GetLastError();
    CloseHandle(info.hProcess);
    if (!gotExitCode) {
        *win32Error = exitError;
        return false;
    }
    *exitCode = code;
    return true;
}

}  // namespace

namespace atk_backend {

bool IsAtkDeviceSpec(const char* spec) {
    if (!spec) {
        return false;
    }
    const std::size_t length = std::strlen(spec);
    // LeechCore stores the device string in CHAR szDevice[260].
    if (length == 0u || length >= 260u) {
        return false;
    }
    if (!StartsWithIgnoreCase(spec, "atk")) {
        return false;
    }
    const char separator = spec[3];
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
    if (!IsAtkDeviceSpec(spec)) {
        if (error) {
            *error =
                "invalid --atk-device value; expected 'atk' (local pipe), "
                "'atk://quic=HOST:PORT[,...]' or "
                "'atk://l2=<mac|auto>,backend=npcap[,...]' and shorter than 260 bytes";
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

bool ClassifyDeviceSpec(const char* spec, Mode* mode) {
    if (!IsAtkDeviceSpec(spec)) return false;
    const std::string value(spec);
    Mode result = Mode::Local;
    if (SpecUsesL2(value)) {
        result = Mode::L2;
    } else if (SpecUsesQuic(value)) {
        result = Mode::Quic;
    }
    if (mode) *mode = result;
    return true;
}

bool ModeMatchesDeviceSpec(Mode mode, const char* spec) {
    Mode actual = Mode::Local;
    return ClassifyDeviceSpec(spec, &actual) && actual == mode;
}

const char* ModeKey(Mode mode) {
    switch (mode) {
        case Mode::Local: return "local";
        case Mode::Quic: return "quic";
        case Mode::L2: return "l2";
    }
    return "local";
}

const char* ModeLabel(Mode mode) {
    switch (mode) {
        case Mode::Local: return "ATK Local";
        case Mode::Quic: return "ATK QUIC";
        case Mode::L2: return "ATK L2";
    }
    return "ATK";
}

const char* ActiveModeLabel() {
    Mode mode = Mode::Local;
    if (ClassifyDeviceSpec(g_deviceSpec.c_str(), &mode)) {
        return ModeLabel(mode);
    }
    return "ATK";
}

std::vector<std::string> BuildVmmArgs() {
    return {"-norefresh", "-device", g_deviceSpec};
}

bool IsNpcapAvailable() {
    HMODULE module = TryLoadNpcapModule();
    if (!module) {
        return false;
    }
    FreeLibrary(module);
    return true;
}

bool EnsureNpcap(std::string* error) {
    if (IsNpcapAvailable()) {
        if (error) {
            error->clear();
        }
        return true;
    }
    std::wstring installerPath;
    if (!ObtainNpcapInstaller(installerPath, error)) {
        return false;
    }
    DWORD exitCode = 0;
    DWORD launchError = 0;
    if (!LaunchInstallerAndWait(installerPath, &exitCode, &launchError)) {
        if (error) {
            *error = "failed to launch Npcap installer (Win32 error=" +
                     std::to_string(static_cast<unsigned long>(launchError)) + ")";
        }
        return false;
    }
    if (IsNpcapAvailable()) {
        if (error) {
            error->clear();
        }
        return true;
    }
    if (error) {
        if (exitCode == 3010u) {
            *error = "Npcap was installed but Windows requires a reboot before it can be used";
        } else if (exitCode == 0u) {
            *error = "Npcap installer finished but wpcap.dll is still unavailable";
        } else {
            *error = "Npcap installer exited with code " +
                     std::to_string(static_cast<unsigned long>(exitCode)) +
                     " and wpcap.dll is still unavailable";
        }
    }
    return false;
}

bool LoadRuntime(std::string* error) {
    // ATK.dll first so a missing dependency is reported with its own name
    // instead of the generic error 126 from the device provider.
    if (!LoadLibraryW(L"ATK.dll")) {
        if (error) {
            *error = ModuleLoadError("ATK.dll", GetLastError()) +
                     "; place ATK.dll next to the executable";
        }
        return false;
    }
    if (!LoadLibraryW(L"leechcore_device_atk.dll")) {
        if (error) {
            *error = ModuleLoadError("leechcore_device_atk.dll", GetLastError()) +
                     "; place leechcore_device_atk.dll next to leechcore.dll";
        }
        return false;
    }
    if (SpecUsesQuic(g_deviceSpec)) {
        if (!LoadLibraryW(L"msquic.dll")) {
            if (error) {
                *error = ModuleLoadError("msquic.dll", GetLastError()) +
                         "; place msquic.dll next to ATK.dll for QUIC mode";
            }
            return false;
        }
    }
    if (SpecUsesNpcapL2(g_deviceSpec)) {
        if (!LoadNpcapWpcap(error)) {
            return false;
        }
    }
    if (error) {
        error->clear();
    }
    return true;
}

}  // namespace atk_backend
