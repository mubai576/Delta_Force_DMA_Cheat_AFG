#include "IntelLocalClient.h"
#include "IntelLocalProtocol.h"
#include <cstdio>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <limits>
#include <mutex>
#include <new>
#include <utility>

// ============================================================================
//  AFG local read backend client -- targets the vt_hook driver (\\.\KtCtlBroker)
// ----------------------------------------------------------------------------
//  Keeps intel_local::Client public API unchanged (Open/BindProcess/Read/ReadBatch/...),
//  implements it over vt_hook single-address READ IOCTLs:
//    - Open(): handshake via TEST_STATUS / QUERY_PLATFORM;
//    - BindProcess(pid): store PID and open a PROCESS_VM_READ handle for liveness check
//      (vt_hook takes PID per request, no BIND command needed);
//    - Read/ReadBatch: split each request into <=4095B page-aligned chunks, one READ each.
// ============================================================================

namespace intel_local {
std::atomic<long long> g_localReadIoctls{0};
std::atomic<long long> g_localReadBytes{0};
namespace {

constexpr std::uint64_t MinUserAddress = 0x10000ULL;
constexpr std::uint64_t MaxUserAddress = 0x7FFFFFFFFFFFULL;
constexpr std::uint32_t PageSize = VT_HOOK_PAGE_SIZE;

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
        static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(request.buffer)), request.size);
}

void ClearOutput(ReadRequest& request) {
    if (ValidOutput(request)) {
        std::memset(request.buffer, 0, request.size);
    }
    request.bytesRead = 0;
    request.ok = false;
}

class Win32Transport final : public Transport {
public:
    HANDLE OpenDevice(DWORD& error) override {
        HANDLE handle = ::CreateFileW(VT_HOOK_DEVICE_PATH, GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL, nullptr);
        error = ValidHandle(handle) ? ERROR_SUCCESS : ::GetLastError();
        return handle;
    }

    HANDLE OpenProcessForRead(std::uint32_t pid, DWORD& error) override {
        // PROCESS_VM_READ for liveness/creation-time check; vt_hook enforces access by PID.
        HANDLE handle = ::OpenProcess(
            PROCESS_VM_READ | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        error = ValidHandle(handle) ? ERROR_SUCCESS : ::GetLastError();
        return handle;
    }

    bool QueryProcess(HANDLE process, ProcessState& state, DWORD& error) override {
        DWORD exitCode = 0;
        FILETIME creation{}, exit{}, kernel{}, user{};
        if (!::GetExitCodeProcess(process, &exitCode) ||
            !::GetProcessTimes(process, &creation, &exit, &kernel, &user)) {
            error = ::GetLastError();
            state = {};
            return false;
        }
        state.creationTime = (static_cast<std::uint64_t>(creation.dwHighDateTime) << 32) |
            creation.dwLowDateTime;
        state.alive = exitCode == STILL_ACTIVE &&
            exit.dwHighDateTime == 0 && exit.dwLowDateTime == 0;
        error = ERROR_SUCCESS;
        return true;
    }

    bool Ioctl(HANDLE device, DWORD code, const void* input, DWORD inputBytes,
        void* output, DWORD outputBytes, DWORD& returnedBytes, DWORD& error) override {
        returnedBytes = 0;
        const BOOL success = ::DeviceIoControl(device, code,
            const_cast<void*>(input), inputBytes, output, outputBytes,
            &returnedBytes, nullptr);
        error = success ? ERROR_SUCCESS : ::GetLastError();
        return success != FALSE;
    }

    void Close(HANDLE handle) override {
        if (ValidHandle(handle)) {
            ::CloseHandle(handle);
        }
    }
};

// Issue one vt_hook IOCTL. request is both input and output (METHOD_BUFFERED).
bool IssueVtHook(HANDLE device, std::uint32_t op, std::uint64_t pid, std::uint64_t address,
    std::uint32_t length, VT_HOOK_DEVICE_REQUEST& req, DWORD& error) {
    if (op == VT_HOOK_OP_READ) g_localReadIoctls.fetch_add(1, std::memory_order_relaxed);
    if (op == VT_HOOK_OP_READ_BATCH) g_localReadIoctls.fetch_add(1, std::memory_order_relaxed);
    if (op == VT_HOOK_OP_READ_BATCH) {
        // Caller already filled data[] with the batch descriptor; only touch the
        // header fields so the payload survives.
        req.version = VT_HOOK_PROTOCOL_VERSION;
        req.operation = op;
        req.processId = pid;
        req.address = address;
        req.length = 0;
        req.reserved = 0;
        req.result = 0;
        req.operationStatus = 0;
        req.bytesTransferred = 0;
    } else {
        std::memset(&req, 0, sizeof(req));
        req.version = VT_HOOK_PROTOCOL_VERSION;
        req.operation = op;
        req.processId = pid;
        req.address = address;
        req.length = length;
    }
    DWORD returned = 0;
    error = ERROR_SUCCESS;
    const BOOL ok = ::DeviceIoControl(device, VT_HOOK_IOCTL_REQUEST,
        &req, static_cast<DWORD>(sizeof(req)),
        &req, static_cast<DWORD>(sizeof(req)),
        &returned, nullptr);
    if (!ok) { error = ::GetLastError(); return false; }
    if (returned != sizeof(req)) { error = ERROR_INVALID_DATA; return false; }
    if (req.operationStatus != VT_HOOK_STATUS_SUCCESS) {
        // Non-zero NTSTATUS (real value shown for diagnosis)
        error = ERROR_GEN_FAILURE;
        return false;
    }
    return true;
}

} // namespace

struct Client::State {
    explicit State(std::shared_ptr<Transport> implementation)
        : transport(std::move(implementation)) {}

    mutable std::mutex mutex;
    std::shared_ptr<Transport> transport;
    HANDLE device = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;
    std::uint32_t pid = 0;
    std::uint64_t creationTime = 0;
    std::uint64_t generation = 1;
    std::uint32_t maxRequests = 0;
    std::uint32_t maxTransfer = 0;
    std::uint32_t platform = 0;
    int batchState = 0;   // 0 unknown, 1 supported, 2 unsupported (fall back to single READ)
    DWORD error = ERROR_SUCCESS;

    void AdvanceGeneration() {
        if (++generation == 0) {
            ++generation;
        }
    }

    void ClearProcess(DWORD reason) {
        if (ValidHandle(process)) {
            transport->Close(process);
        }
        process = nullptr;
        pid = 0;
        creationTime = 0;
        error = reason;
        AdvanceGeneration();
    }

    void Reset(DWORD reason) {
        if (ValidHandle(device)) {
            transport->Close(device);
        }
        device = INVALID_HANDLE_VALUE;
        maxRequests = 0;
        maxTransfer = 0;
        platform = 0;
        ClearProcess(reason);
    }

    bool ValidateBound() {
        if (!ValidHandle(device) || !ValidHandle(process)) {
            error = ERROR_NOT_READY;
            return false;
        }
        ProcessState observed{};
        DWORD queryError = ERROR_SUCCESS;
        if (!transport->QueryProcess(process, observed, queryError)) {
            ClearProcess(FailureCode(queryError));
            return false;
        }
        if (!observed.alive || observed.creationTime != creationTime) {
            ClearProcess(ERROR_PROCESS_ABORTED);
            return false;
        }
        return true;
    }

    void InvalidateRequests(ReadRequest* requests, std::size_t count) {
        for (std::size_t index = 0; index < count; ++index) {
            ClearOutput(requests[index]);
        }
    }

    // ---- batch read: one IOCTL for all chunks. Returns true if the batch path
    //      fully handled the request set (items filled accordingly). Returns false
    //      only when the driver lacks the opcode (so caller falls back to single
    //      reads). A device/session failure also returns false to let the single
    //      path surface the real error via the normal reconnect logic. ----
    bool TryReadBatch(ReadRequest* requests, std::size_t count, DWORD& operationError) {
        // Plan every chunk: (dest request idx, dest offset, address, bytes).
        struct Chunk { std::size_t ri; std::size_t off; std::uint64_t addr; std::uint32_t bytes; };
        std::vector<Chunk> chunks;
        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
            std::size_t offset = 0;
            while (offset < request.size) {
                const std::uint64_t curAddr = request.address + offset;
                const std::size_t pageRemain = PageSize - static_cast<std::size_t>(curAddr & (PageSize - 1));
                std::size_t bytes = (std::min)(request.size - offset, pageRemain);
                bytes = (std::min)(bytes, static_cast<std::size_t>(VT_HOOK_MAX_SINGLE_READ));
                chunks.push_back(Chunk{ index, offset, curAddr, static_cast<std::uint32_t>(bytes) });
                offset += bytes;
                if (chunks.size() > VT_HOOK_BATCH_MAX_ENTRIES) { return false; } // too many -> single path
            }
        }
        if (chunks.empty()) { return false; }
        // Layout in data[]: [u32 count][u32 okCount][entries...][output...]
        const std::size_t entriesBytes = chunks.size() * sizeof(VT_HOOK_BATCH_ENTRY);
        std::size_t outCursor = VT_HOOK_BATCH_HDR + entriesBytes;
        VT_HOOK_DEVICE_REQUEST req{};
        auto* entries = reinterpret_cast<VT_HOOK_BATCH_ENTRY*>(req.data + VT_HOOK_BATCH_HDR);
        std::vector<std::size_t> entryOutOff(chunks.size());
        for (std::size_t k = 0; k < chunks.size(); ++k) {
            if (outCursor + chunks[k].bytes > VT_HOOK_MAX_DATA) { return false; } // no room -> single path
            entryOutOff[k] = outCursor;
            entries[k].address = chunks[k].addr;
            entries[k].length = chunks[k].bytes;
            entries[k].outOffset = static_cast<std::uint32_t>(outCursor);
            entries[k].ok = 0;
            entries[k].reserved = 0;
            outCursor += chunks[k].bytes;
        }
        *reinterpret_cast<std::uint32_t*>(req.data + 0) = static_cast<std::uint32_t>(chunks.size());
        *reinterpret_cast<std::uint32_t*>(req.data + 4) = 0;

        DWORD ioctlError = ERROR_SUCCESS;
        { long long _bb=0; for (auto& _c: chunks) _bb += _c.bytes; g_localReadBytes.fetch_add(_bb, std::memory_order_relaxed); }
        if (!IssueVtHook(device, VT_HOOK_OP_READ_BATCH, pid, 0, 0, req, ioctlError)) {
            // Not supported by this driver build -> remember and fall back.
            batchState = 2;
            return false;
        }
        batchState = 1;
        const std::uint32_t okCount = *reinterpret_cast<std::uint32_t*>(req.data + 4);
        (void)okCount;
        // Scatter results into the per-request buffers.
        for (std::size_t r = 0; r < count; ++r) {
            auto& request = requests[r];
            if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
            bool allOk = true; std::size_t covered = 0;
            for (std::size_t k = 0; k < chunks.size(); ++k) {
                if (chunks[k].ri != r) continue;
                if (entries[k].ok && entries[k].length == chunks[k].bytes) {
                    std::memcpy(static_cast<unsigned char*>(request.buffer) + chunks[k].off,
                        req.data + entryOutOff[k], chunks[k].bytes);
                    covered += chunks[k].bytes;
                } else {
                    allOk = false;
                }
            }
            if (allOk && covered == request.size) {
                request.bytesRead = request.size;
                request.ok = true;
            } else {
                ClearOutput(request);
                if (operationError == ERROR_SUCCESS) operationError = ERROR_PARTIAL_COPY;
            }
        }
        return true;
    }

    // Issue single-address READ per request, chunk by chunk.
    void ReadRequests(ReadRequest* requests, std::size_t count) {
        DWORD operationError = ERROR_SUCCESS;
        bool anyValid = false;
        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            ClearOutput(request);
            if (ValidOutput(request) && ValidRange(request.address, request.size)) {
                anyValid = true;
            } else {
                operationError = ERROR_INVALID_PARAMETER;
            }
        }
        if (!anyValid) {
            error = operationError;
            return;
        }
        if (!ValidateBound()) {
            InvalidateRequests(requests, count);
            return;
        }

        // ---- Fast path: pack every page-split chunk into ONE batch IOCTL ----
        // The single-address path pays a full IOCTL round-trip (attach + MDL)
        // per chunk, which is the read-FPS ceiling. The batch opcode attaches
        // once and copies N chunks in one trip. Falls back per below if the
        // loaded driver predates the batch opcode (STATUS_NOT_SUPPORTED).
        if (batchState != 2 && TryReadBatch(requests, count, operationError)) {
            error = operationError;
            return;
        }

        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            if (!ValidOutput(request) || !ValidRange(request.address, request.size)) {
                continue;
            }
            std::size_t offset = 0;
            bool itemOk = true;
            while (offset < request.size) {
                const std::uint64_t curAddr = request.address + offset;
                // one page at most, and <=4095 bytes
                const std::size_t pageRemain =
                    PageSize - static_cast<std::size_t>(curAddr & (PageSize - 1));
                std::size_t bytes = (std::min)(request.size - offset, pageRemain);
                bytes = (std::min)(bytes, static_cast<std::size_t>(VT_HOOK_MAX_SINGLE_READ));

                VT_HOOK_DEVICE_REQUEST req{};
                DWORD ioctlError = ERROR_SUCCESS;
                g_localReadBytes.fetch_add((long long)bytes, std::memory_order_relaxed);
                if (!IssueVtHook(device, VT_HOOK_OP_READ, pid, curAddr,
                        static_cast<std::uint32_t>(bytes), req, ioctlError)) {
                    // A single target read failing (invalid/unmapped/guarded
                    // address, ACE-protected page) is NOT a device session
                    // failure. Do NOT reset the device here; only this request
                    // fails. A genuinely dead device keeps failing on the next
                    // IOCTL and is handled by the caller's reconnect path.
                    itemOk = false;
                    if (operationError == ERROR_SUCCESS) {
                        operationError = FailureCode(ioctlError);
                    }
                    break;
                }
                if (req.bytesTransferred != bytes) {
                    itemOk = false;
                    break;
                }
                std::memcpy(static_cast<unsigned char*>(request.buffer) + offset,
                    req.data, bytes);
                offset += bytes;
            }
            if (!ValidateBound()) {
                InvalidateRequests(requests, count);
                return;
            }
            if (itemOk && offset == request.size) {
                request.bytesRead = request.size;
                request.ok = true;
            } else {
                ClearOutput(request);
                if (operationError == ERROR_SUCCESS) {
                    operationError = ERROR_PARTIAL_COPY;
                }
            }
        }
        error = operationError;
    }
};

Client::Client() : Client(std::make_shared<Win32Transport>()) {}

Client::Client(std::shared_ptr<Transport> transport)
    : state_(std::make_unique<State>(transport ? std::move(transport) :
        std::make_shared<Win32Transport>())) {}

Client::~Client() {
    Close();
}

bool Client::Open() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (ValidHandle(state_->device)) {
        state_->error = ERROR_SUCCESS;
        return true;
    }
    DWORD error = ERROR_SUCCESS;
    state_->device = state_->transport->OpenDevice(error);
    if (!ValidHandle(state_->device)) {
        state_->Reset(FailureCode(error));
        return false;
    }

    // Handshake: TEST_STATUS confirms driver online
    VT_HOOK_DEVICE_REQUEST req{};
    if (!IssueVtHook(state_->device, VT_HOOK_OP_TEST_STATUS, 0, 0, 0, req, error)) {
        state_->Reset(FailureCode(error));
        return false;
    }
    if (req.result != VT_HOOK_STATUS_MARKER) {
        state_->Reset(ERROR_NOT_READY);
        return false;
    }
    // Platform (recorded; Intel/AMD both accepted)
    VT_HOOK_DEVICE_REQUEST preq{};
    if (IssueVtHook(state_->device, VT_HOOK_OP_QUERY_PLATFORM, 0, 0, 0, preq, error)) {
        state_->platform = static_cast<std::uint32_t>(preq.result);
    }
    // vt_hook has no batch protocol: report maxRequests=1 (one request per IOCTL);
    // maxTransfer is page-scale; the client splits large reads itself.
    state_->maxRequests = 1;
    state_->maxTransfer = VT_HOOK_MAX_DATA;
    state_->error = ERROR_SUCCESS;
    state_->AdvanceGeneration();
    return true;
}

void Client::Close() {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->Reset(ERROR_SUCCESS);
}

bool Client::BindProcess(std::uint32_t pid) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (pid != 0 && pid == state_->pid && state_->ValidateBound()) {
        state_->error = ERROR_SUCCESS;
        return true;
    }
    state_->ClearProcess(ERROR_SUCCESS);
    if (!ValidHandle(state_->device) || pid == 0) {
        state_->error = pid == 0 ? ERROR_INVALID_PARAMETER : ERROR_NOT_READY;
        return false;
    }
    DWORD error = ERROR_SUCCESS;
    HANDLE process = state_->transport->OpenProcessForRead(pid, error);
    if (!ValidHandle(process)) {
        state_->error = FailureCode(error);
        return false;
    }
    ProcessState observed{};
    if (!state_->transport->QueryProcess(process, observed, error)) {
        state_->transport->Close(process);
        state_->error = FailureCode(error);
        return false;
    }
    if (!observed.alive) {
        state_->transport->Close(process);
        state_->error = ERROR_PROCESS_ABORTED;
        return false;
    }
    // vt_hook needs no BIND IOCTL: PID accompanies each request. Keep handle for liveness.
    state_->process = process;
    state_->pid = pid;
    state_->creationTime = observed.creationTime;
    state_->AdvanceGeneration();
    if (!state_->ValidateBound()) {
        return false;
    }
    state_->error = ERROR_SUCCESS;
    return true;
}

bool Client::Ready() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return ValidHandle(state_->device);
}

bool Client::Bound() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->ValidateBound();
}

std::uint64_t Client::Identity() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (ValidHandle(state_->process)) {
        state_->ValidateBound();
    }
    return state_->generation;
}

std::uint32_t Client::ProcessId() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->ValidateBound() ? state_->pid : 0;
}

DWORD Client::LastError() const {
    std::lock_guard<std::mutex> lock(state_->mutex);
    return state_->error;
}

bool Client::Read(std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{ address, buffer, size, 0, false };
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->ReadRequests(&request, 1);
    return request.ok;
}

void Client::ReadBatch(std::vector<ReadRequest>& requests) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    state_->ReadRequests(requests.data(), requests.size());
}

std::uint64_t Client::ModuleBase(const wchar_t* name) {
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (!ValidHandle(state_->device) || state_->pid == 0) {
        state_->error = ERROR_NOT_READY;
        return 0;
    }
    VT_HOOK_DEVICE_REQUEST req{};
    std::memset(&req, 0, sizeof(req));
    req.version = VT_HOOK_PROTOCOL_VERSION;
    req.operation = VT_HOOK_OP_GET_MODULE_BASE;
    req.processId = state_->pid;
    if (name) {
        std::size_t i = 0;
        while (name[i] && i + 1 < VT_HOOK_MAX_MODULE_CHARS) {
            req.moduleName[i] = static_cast<std::uint16_t>(name[i]);
            ++i;
        }
        req.moduleName[i] = 0;
    }
    DWORD returned = 0;
    const BOOL ok = ::DeviceIoControl(state_->device, VT_HOOK_IOCTL_REQUEST,
        &req, static_cast<DWORD>(sizeof(req)),
        &req, static_cast<DWORD>(sizeof(req)), &returned, nullptr);
    if (!ok || returned != sizeof(req) ||
        req.operationStatus != VT_HOOK_STATUS_SUCCESS) {
        state_->error = ok ? ERROR_NOT_FOUND : ::GetLastError();
        return 0;
    }
    state_->error = ERROR_SUCCESS;
    return req.result;
}

} // namespace intel_local
