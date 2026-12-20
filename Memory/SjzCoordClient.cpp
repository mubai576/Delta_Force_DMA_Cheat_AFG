#include "SjzCoordClient.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <utility>

// Direct client for 1203's local driver protocols:
//   SJZCoordLab   : 0x8338 / CL_* IOCTLs (preferred)
//   SJZCoordMemory: 0x8337 / COORD_* IOCTLs (legacy fallback)
#include "driver_protocol.h"

namespace sjz_coord {
std::atomic<long long> g_coordReadIoctls{0};
std::atomic<long long> g_scatterIoctls{0};
std::atomic<long long> g_coordReadBytes{0};
std::atomic<int> g_scatterState{0};
namespace {

constexpr std::uint64_t MinUserAddress = 0x10000ULL;
constexpr std::uint64_t MaxUserAddress = 0x7FFFFFFFFFFFULL;

bool ValidHandle(HANDLE handle) {
    return handle != nullptr && handle != INVALID_HANDLE_VALUE;
}

DWORD FailureCode(DWORD error) {
    return error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error;
}

bool ValidRange(std::uint64_t address, std::size_t size) {
    return size != 0 && size <= Client::MaxReadBytes &&
        address >= MinUserAddress && address <= MaxUserAddress &&
        size - 1 <= MaxUserAddress - address;
}

bool ValidOutput(const ReadRequest& request) {
    return request.buffer != nullptr && ValidRange(
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(request.buffer)),
        request.size);
}

void ClearOutput(ReadRequest& request) {
    if (ValidOutput(request)) {
        std::memset(request.buffer, 0, request.size);
    }
    request.bytesRead = 0;
    request.ok = false;
}

bool QueryCreationTime(std::uint32_t pid, std::uint32_t& creationTime) {
    creationTime = 0;
    HANDLE process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!ValidHandle(process)) return false;
    FILETIME creation{}, exitTime{}, kernel{}, user{};
    const bool ok = ::GetProcessTimes(process, &creation, &exitTime, &kernel, &user) != FALSE;
    ::CloseHandle(process);
    if (!ok) return false;
    creationTime = creation.dwLowDateTime;
    return true;
}

bool EnableDebugPrivilege() {
    HANDLE token = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(),
                            TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
        return false;
    }
    LUID luid{};
    bool enabled = false;
    if (::LookupPrivilegeValueW(nullptr, SE_DEBUG_NAME, &luid)) {
        TOKEN_PRIVILEGES privileges{};
        privileges.PrivilegeCount = 1;
        privileges.Privileges[0].Luid = luid;
        privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        ::SetLastError(ERROR_SUCCESS);
        const BOOL adjusted = ::AdjustTokenPrivileges(
            token, FALSE, &privileges, sizeof(privileges), nullptr, nullptr);
        enabled = adjusted && ::GetLastError() == ERROR_SUCCESS;
    }
    ::CloseHandle(token);
    return enabled;
}

} // namespace

Client::~Client() {
    Close();
}

bool Client::ParseCaps() {
    COORD_CAPABILITIES caps{};
    DWORD returned = 0;
    if (!::DeviceIoControl(device_, COORD_IOCTL_QUERY_CAPS, nullptr, 0,
                           &caps, sizeof(caps), &returned, nullptr)) {
        error_ = ::GetLastError();
        return false;
    }
    if (returned != sizeof(caps) || caps.Version != COORD_PROTOCOL_VERSION ||
        (caps.Features & COORD_FEATURE_TARGET_READ) == 0) {
        error_ = ERROR_REVISION_MISMATCH;
        return false;
    }
    return true;
}

bool Client::Open() {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    if (ValidHandle(device_)) {
        error_ = ERROR_SUCCESS;
        return true;
    }

    // Preferred: SJZCoordLab (new 1203 protocol, supports 0x10000 reads).
    HANDLE lab = ::CreateFileW(L"\\\\.\\SJZCoordLab", GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (ValidHandle(lab)) {
        CL_CAPABILITIES caps{};
        DWORD returned = 0;
        const BOOL capsOk = ::DeviceIoControl(
            lab, CL_IOCTL_QUERY_CAPS, nullptr, 0, &caps, sizeof(caps),
            &returned, nullptr);
        if (capsOk && returned == sizeof(caps) &&
            caps.Version == CL_PROTOCOL_VERSION && caps.Size == sizeof(caps) &&
            (caps.Features & (CL_FEATURE_USER_READ | CL_FEATURE_PROCESS_BIND)) ==
                (CL_FEATURE_USER_READ | CL_FEATURE_PROCESS_BIND)) {
            device_ = lab;
            backend_ = Backend::CoordLab;
            lab_caps_ = caps;
            scatterState_ = 0;
            g_scatterState.store(0, std::memory_order_relaxed);
            error_ = ERROR_SUCCESS;
            if (const char* diag = std::getenv("AFG_COORD_DIAG");
                diag && diag[0] && std::strcmp(diag, "0") != 0) {
                std::fprintf(stderr,
                    "[SjzCoord] backend=SJZCoordLab features=0x%X scatter=%d profile=0x%X profile_status=%u\n",
                    caps.Features, (caps.Features & CL_FEATURE_SCATTER_READ) != 0,
                    caps.ProfileId, caps.ProfileStatus);
            }
            return true;
        }
        error_ = capsOk ? ERROR_REVISION_MISMATCH : ::GetLastError();
        ::CloseHandle(lab);
    } else {
        error_ = ::GetLastError();
    }

    // Fallback: legacy SJZCoordMemory.
    HANDLE legacy = ::CreateFileW(L"\\\\.\\SJZCoordMemory", GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (ValidHandle(legacy)) {
        device_ = legacy;
        backend_ = Backend::LegacyMemory;
        if (ParseCaps()) {
            error_ = ERROR_SUCCESS;
            if (const char* diag = std::getenv("AFG_COORD_DIAG");
                diag && diag[0] && std::strcmp(diag, "0") != 0) {
                std::fprintf(stderr, "[SjzCoord] backend=SJZCoordMemory (legacy)\n");
            }
            return true;
        }
        ::CloseHandle(device_);
        device_ = INVALID_HANDLE_VALUE;
        backend_ = Backend::None;
        return false;
    }
    if (error_ == ERROR_SUCCESS) error_ = ::GetLastError();
    backend_ = Backend::None;
    return false;
}

void Client::Close() {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    if (ValidHandle(device_)) {
        ::CloseHandle(device_);
    }
    device_ = INVALID_HANDLE_VALUE;
    backend_ = Backend::None;
    lab_caps_ = {};
    pid_ = 0;
    boundPid_.store(0, std::memory_order_release);
    creationTime_ = 0;
    lastValidated_ = 0;
    scatterState_ = 0;
    const auto old = generation_.fetch_add(1, std::memory_order_acq_rel);
    if (old == UINT64_MAX) generation_.fetch_add(1, std::memory_order_acq_rel);
}

bool Client::BindProcess(std::uint32_t pid) {
    std::unique_lock<std::shared_mutex> lock(mutex_);
    // Force the liveness check on re-bind: a game restart can reuse the same
    // PID within the 500 ms Bound() cache window, which would otherwise keep
    // the old (dead) process handle bound.
    if (pid != 0 && pid == pid_ && BoundLocked(true)) {
        error_ = ERROR_SUCCESS;
        return true;
    }
    if (!ValidHandle(device_) || pid == 0) {
        error_ = pid == 0 ? ERROR_INVALID_PARAMETER : ERROR_NOT_READY;
        return false;
    }
    if (backend_ == Backend::CoordLab) {
        (void)EnableDebugPrivilege();
        HANDLE proc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!ValidHandle(proc)) {
            error_ = ::GetLastError();
            return false;
        }
        CL_BIND_REQUEST bind{CL_PROTOCOL_VERSION, pid,
                             static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(proc))};
        DWORD returned = 0;
        const BOOL bound = ::DeviceIoControl(device_, CL_IOCTL_BIND_PROCESS,
                                             &bind, sizeof(bind), nullptr, 0,
                                             &returned, nullptr);
        const DWORD bindErr = bound ? ERROR_SUCCESS : ::GetLastError();
        ::CloseHandle(proc);
        if (!bound) {
            error_ = bindErr;
            return false;
        }
        std::uint32_t creationTime = 0;
        if (!QueryCreationTime(pid, creationTime)) {
            error_ = ::GetLastError();
            return false;
        }
        pid_ = pid;
        boundPid_.store(pid, std::memory_order_release);
        creationTime_ = creationTime;
        lastValidated_ = ::GetTickCount64();
        const auto old = generation_.fetch_add(1, std::memory_order_acq_rel);
        if (old == UINT64_MAX) generation_.fetch_add(1, std::memory_order_acq_rel);
        error_ = ERROR_SUCCESS;
        return true;
    }

    std::uint32_t creationTime = 0;
    if (!QueryCreationTime(pid, creationTime)) {
        error_ = ::GetLastError();
        return false;
    }
    COORD_BIND_REQUEST bind{COORD_PROTOCOL_VERSION, pid};
    DWORD returned = 0;
    if (!::DeviceIoControl(device_, COORD_IOCTL_BIND_PROCESS, &bind, sizeof(bind),
                           nullptr, 0, &returned, nullptr)) {
        error_ = ::GetLastError();
        return false;
    }
    pid_ = pid;
    boundPid_.store(pid, std::memory_order_release);
    creationTime_ = creationTime;
    lastValidated_ = ::GetTickCount64();
    const auto old = generation_.fetch_add(1, std::memory_order_acq_rel);
    if (old == UINT64_MAX) generation_.fetch_add(1, std::memory_order_acq_rel);
    error_ = ERROR_SUCCESS;
    return true;
}

bool Client::Ready() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return ValidHandle(device_);
}

bool Client::Bound() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return BoundLocked();
}

bool Client::BoundLocked(bool force) const {
    if (!ValidHandle(device_) || pid_ == 0) return false;
    // QueryCreationTime opens the process and reads its creation time (three
    // syscalls). Hot reads call this constantly, so reuse the last successful
    // check for 500 ms; force=true after an IOCTL failure or bind.
    const ULONGLONG now = ::GetTickCount64();
    if (!force && lastValidated_ != 0 && now - lastValidated_ < 500ULL) return true;
    std::uint32_t creationTime = 0;
    if (!QueryCreationTime(pid_, creationTime) || creationTime != creationTime_) {
        lastValidated_ = 0;
        return false;
    }
    lastValidated_ = now;
    return true;
}

bool Client::CanScatterLocked() const {
    return backend_ == Backend::CoordLab && scatterState_ != 2 &&
           (lab_caps_.Features & CL_FEATURE_SCATTER_READ) != 0;
}

bool Client::SupportsScatterRead() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return CanScatterLocked();
}

bool Client::SupportsThreadSnapshot() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return backend_ == Backend::CoordLab &&
           (lab_caps_.Features & CL_FEATURE_THREAD_SNAPSHOT) != 0;
}

bool Client::QueryThreadSnapshotHandle(std::uint32_t tid, HANDLE thread,
                                       CL_THREAD_SNAPSHOT& out,
                                       DWORD* win32_err) const {
    out = {};
    if (win32_err) *win32_err = ERROR_SUCCESS;
    std::shared_lock<std::shared_mutex> lock(mutex_);
    if (backend_ != Backend::CoordLab || !ValidHandle(device_) || pid_ == 0 ||
        (lab_caps_.Features & CL_FEATURE_THREAD_SNAPSHOT) == 0 || tid == 0 ||
        !ValidHandle(thread)) {
        if (win32_err) *win32_err = ERROR_NOT_SUPPORTED;
        return false;
    }
    CL_THREAD_REQUEST request{
        CL_PROTOCOL_VERSION, pid_, tid, 0,
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(thread))};
    DWORD returned = 0;
    const BOOL ok = ::DeviceIoControl(device_, CL_IOCTL_THREAD_SNAPSHOT,
                                      &request, sizeof(request), &out,
                                      sizeof(out), &returned, nullptr);
    const DWORD err = ok ? ERROR_SUCCESS : ::GetLastError();
    if (!ok || returned != sizeof(out) || out.Version != CL_PROTOCOL_VERSION ||
        out.Size != sizeof(out) || out.Count > CL_MAX_XSTATE_RECORDS ||
        out.ProcessId != pid_ || out.ThreadId != tid) {
        if (win32_err) *win32_err = ok ? ERROR_INVALID_DATA : err;
        return false;
    }
    return true;
}

bool Client::QueryThreadSnapshot(std::uint32_t tid, CL_THREAD_SNAPSHOT& out,
                                 DWORD* win32_err) const {
    HANDLE thread = ::OpenThread(
        THREAD_GET_CONTEXT | THREAD_QUERY_LIMITED_INFORMATION, FALSE, tid);
    if (!thread) {
        out = {};
        if (win32_err) *win32_err = ::GetLastError();
        return false;
    }
    const bool ok = QueryThreadSnapshotHandle(tid, thread, out, win32_err);
    ::CloseHandle(thread);
    return ok;
}

std::uint64_t Client::Identity() const {
    // Lock-free: SessionMatches compares this on every read. Bind/Close advance
    // the generation atomically.
    return generation_.load(std::memory_order_acquire);
}

std::uint32_t Client::ProcessId() const {
    return boundPid_.load(std::memory_order_acquire);
}

DWORD Client::LastError() const {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    return error_;
}

bool Client::ReadChunk(std::uint64_t address, void* buffer, std::size_t size) {
    if (size == 0 || size > MaxSingleRead) return false;
    DWORD returned = 0;
    g_coordReadIoctls.fetch_add(1, std::memory_order_relaxed);
    ::SetLastError(ERROR_SUCCESS);
    bool ok = false;
    if (backend_ == Backend::CoordLab) {
        CL_READ_REQUEST request{CL_PROTOCOL_VERSION, pid_, address,
                                static_cast<std::uint32_t>(size), 0};
        ok = ::DeviceIoControl(device_, CL_IOCTL_READ_MEMORY, &request,
                               sizeof(request), buffer, static_cast<DWORD>(size),
                               &returned, nullptr) != FALSE &&
             returned == size;
    } else {
        COORD_READ_REQUEST request{COORD_PROTOCOL_VERSION, pid_, address,
                                   static_cast<std::uint32_t>(size), 0};
        ok = ::DeviceIoControl(device_, COORD_IOCTL_READ_MEMORY, &request, sizeof(request),
                               buffer, static_cast<DWORD>(size), &returned, nullptr) != FALSE &&
             returned == size;
    }
    if (ok) {
        g_coordReadBytes.fetch_add(static_cast<long long>(size), std::memory_order_relaxed);
    }
    return ok;
}

bool Client::ReadLocked(std::uint64_t address, void* buffer, std::size_t size) {
    if (!BoundLocked()) {
        if (buffer && size && size <= MaxReadBytes) std::memset(buffer, 0, size);
        error_ = ERROR_NOT_READY;
        return false;
    }
    std::size_t done = 0;
    auto* out = static_cast<unsigned char*>(buffer);
    while (done < size) {
        const std::size_t remain = size - done;
        const std::size_t step = remain < MaxSingleRead ? remain : MaxSingleRead;
        if (!ReadChunk(address + done, out + done, step)) {
            const DWORD ioError = ::GetLastError();
            std::memset(buffer, 0, size);
            BoundLocked(true);
            error_ = ioError == ERROR_SUCCESS ? ERROR_PARTIAL_COPY : ioError;
            return false;
        }
        done += step;
    }
    error_ = ERROR_SUCCESS;
    return true;
}

bool Client::Read(std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{address, buffer, size, 0, false};
    std::shared_lock<std::shared_mutex> lock(mutex_);
    if (!ValidOutput(request) || !ValidRange(address, size)) {
        ClearOutput(request);
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }
    return ReadLocked(address, buffer, size);
}

bool Client::ReadForPid(std::uint32_t pid, std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{address, buffer, size, 0, false};
    std::shared_lock<std::shared_mutex> lock(mutex_);
    if (pid == 0 || pid != pid_) {
        ClearOutput(request);
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }
    if (!ValidOutput(request) || !ValidRange(address, size)) {
        ClearOutput(request);
        error_ = ERROR_INVALID_PARAMETER;
        return false;
    }
    return ReadLocked(address, buffer, size);
}

// Builds scatter groups of at most CL_MAX_SCATTER_ENTRIES entries and
// CL_MAX_SCATTER_BYTES total payload (driver limits) and issues one
// CL_IOCTL_READ_SCATTER per group instead of one READ_MEMORY per address.
// Partial entry failures are isolated by the driver's per-entry results.
bool Client::ReadBatchScatterLocked(std::vector<ReadRequest>& requests) {
    struct Chunk {
        std::uint64_t address;
        std::uint32_t length;
        std::size_t request;
        std::size_t offset;
    };
    std::vector<Chunk> chunks;
    chunks.reserve(requests.size());
    for (std::size_t i = 0; i < requests.size(); ++i) {
        auto& request = requests[i];
        if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
        std::size_t off = 0;
        while (off < request.size) {
            const std::size_t step =
                (std::min)(request.size - off, static_cast<std::size_t>(CL_MAX_READ_BYTES));
            chunks.push_back({request.address + off, static_cast<std::uint32_t>(step), i, off});
            off += step;
        }
    }
    if (chunks.empty()) {
        error_ = ERROR_SUCCESS;
        return true;
    }
    std::vector<unsigned char> reqOk(requests.size(), 1);
    std::vector<std::size_t> reqDone(requests.size(), 0);
    std::size_t cursor = 0;
    while (cursor < chunks.size()) {
        const std::size_t begin = cursor;
        std::size_t count = 0;
        std::size_t total = 0;
        while (cursor < chunks.size() && count < CL_MAX_SCATTER_ENTRIES) {
            const std::size_t len = chunks[cursor].length;
            if (count > 0 && total + len > CL_MAX_SCATTER_BYTES) break;
            total += len;
            ++count;
            ++cursor;
        }
        if (count == 0) return false;
        const std::size_t inputSize =
            sizeof(CL_SCATTER_REQUEST_HEADER) + count * sizeof(CL_SCATTER_ENTRY);
        const std::size_t metadata =
            sizeof(CL_SCATTER_RESPONSE_HEADER) + count * sizeof(CL_SCATTER_RESULT);
        const std::size_t outputSize = metadata + total;
        thread_local std::vector<std::uint8_t> scatterInput;
        thread_local std::vector<std::uint8_t> scatterOutput;
        scatterInput.assign(inputSize, 0);
        scatterOutput.assign(outputSize, 0);
        CL_SCATTER_REQUEST_HEADER header{CL_PROTOCOL_VERSION, pid_,
                                         static_cast<std::uint32_t>(count), 0};
        std::memcpy(scatterInput.data(), &header, sizeof(header));
        auto* entries = reinterpret_cast<CL_SCATTER_ENTRY*>(
            scatterInput.data() + sizeof(CL_SCATTER_REQUEST_HEADER));
        for (std::size_t k = 0; k < count; ++k) {
            entries[k].Address = chunks[begin + k].address;
            entries[k].Length = chunks[begin + k].length;
            entries[k].Reserved = 0;
        }

        DWORD returned = 0;
        BOOL ioctlOk = FALSE;
        DWORD lastIoctlError = ERROR_SUCCESS;
        for (int attempt = 0; attempt < 2; ++attempt) {
            g_coordReadIoctls.fetch_add(1, std::memory_order_relaxed);
            g_scatterIoctls.fetch_add(1, std::memory_order_relaxed);
            ::SetLastError(ERROR_SUCCESS);
            ioctlOk = ::DeviceIoControl(device_, CL_IOCTL_READ_SCATTER,
                                        scatterInput.data(),
                                        static_cast<DWORD>(inputSize),
                                        scatterOutput.data(),
                                        static_cast<DWORD>(outputSize),
                                        &returned, nullptr);
            if (ioctlOk) break;
            const DWORD ioctlError = ::GetLastError();
            lastIoctlError = ioctlError;
            if (ioctlError == ERROR_INVALID_FUNCTION || ioctlError == ERROR_NOT_SUPPORTED) {
                scatterState_ = 2;
                g_scatterState.store(2, std::memory_order_relaxed);
                BoundLocked(true);
                error_ = ioctlError;
                return false;
            }
            if (ioctlError == ERROR_INVALID_PARAMETER || ioctlError == ERROR_INSUFFICIENT_BUFFER) {
                // Parameter/size rejection is deterministic; do not retry.
                BoundLocked(true);
                error_ = ioctlError;
                return false;
            }
        }
        if (!ioctlOk) {
            BoundLocked(true);
            error_ = lastIoctlError == ERROR_SUCCESS ? ERROR_GEN_FAILURE : lastIoctlError;
            return false;
        }
        if (returned < metadata) {
            error_ = ERROR_INVALID_DATA;
            return false;
        }
        CL_SCATTER_RESPONSE_HEADER response{};
        std::memcpy(&response, scatterOutput.data(), sizeof(response));
        if (response.Version != CL_PROTOCOL_VERSION || response.Count != count ||
            response.Reserved != 0 || response.TotalCopied > total ||
            returned != metadata + response.TotalCopied) {
            error_ = ERROR_INVALID_DATA;
            return false;
        }
        const auto* results = reinterpret_cast<const CL_SCATTER_RESULT*>(
            scatterOutput.data() + sizeof(CL_SCATTER_RESPONSE_HEADER));
        std::size_t dataCursor = metadata;
        for (std::size_t k = 0; k < count; ++k) {
            const auto& chunk = chunks[begin + k];
            const auto& result = results[k];
            auto& request = requests[chunk.request];
            if (result.Status == CL_STATUS_SUCCESS) {
                if (result.Copied != chunk.length || dataCursor + result.Copied > returned) {
                    error_ = ERROR_INVALID_DATA;
                    return false;
                }
                std::memcpy(static_cast<unsigned char*>(request.buffer) + chunk.offset,
                            scatterOutput.data() + dataCursor, result.Copied);
                dataCursor += result.Copied;
                reqDone[chunk.request] += result.Copied;
            } else {
                if (result.Copied != 0) {
                    error_ = ERROR_INVALID_DATA;
                    return false;
                }
                reqOk[chunk.request] = 0;
            }
        }
        if (dataCursor != returned) {
            error_ = ERROR_INVALID_DATA;
            return false;
        }
    }
    for (std::size_t i = 0; i < requests.size(); ++i) {
        auto& request = requests[i];
        if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
        if (reqOk[i] && reqDone[i] == request.size) {
            request.ok = true;
            request.bytesRead = request.size;
        } else {
            ClearOutput(request);
        }
    }
    g_coordReadBytes.fetch_add(static_cast<long long>(
        (std::accumulate(reqDone.begin(), reqDone.end(), std::size_t{0}))),
        std::memory_order_relaxed);
    scatterState_ = 1;
    g_scatterState.store(1, std::memory_order_relaxed);
    error_ = ERROR_SUCCESS;
    return true;
}

void Client::ReadBatchSingleLocked(std::vector<ReadRequest>& requests) {
    for (auto& request : requests) {
        if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
        std::size_t done = 0;
        auto* out = static_cast<unsigned char*>(request.buffer);
        bool complete = true;
        while (done < request.size) {
            const std::size_t remain = request.size - done;
            const std::size_t step = remain < MaxSingleRead ? remain : MaxSingleRead;
            if (!ReadChunk(request.address + done, out + done, step)) {
                complete = false;
                break;
            }
            done += step;
        }
        if (complete && done == request.size) {
            request.ok = true;
            request.bytesRead = request.size;
        } else {
            ClearOutput(request);
        }
    }
}

void Client::ReadBatch(std::vector<ReadRequest>& requests) {
    std::shared_lock<std::shared_mutex> lock(mutex_);
    for (auto& request : requests) ClearOutput(request);
    if (!BoundLocked()) {
        error_ = ERROR_NOT_READY;
        return;
    }
    if (CanScatterLocked() && ReadBatchScatterLocked(requests)) {
        return;
    }
    // Scatter unsupported (legacy driver or 0x8338 before READ_SCATTER) or the
    // scatter IOCTL failed: re-clear partial outputs and fall back.
    for (auto& request : requests) ClearOutput(request);
    ReadBatchSingleLocked(requests);
    error_ = ERROR_SUCCESS;
}

} // namespace sjz_coord
