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
//    - Read/ReadBatch: split requests larger than VT_HOOK_MAX_SINGLE_READ
//      (64 KiB) into contiguous chunks; the driver copies cross-page ranges
//      through its MDL path and packs small chunks into READ_BATCH IOCTLs.
// ============================================================================

namespace intel_local {
std::atomic<long long> g_localReadIoctls{0};
std::atomic<long long> g_localReadBytes{0};
std::atomic<int> g_batchState{0};   // 0未知 1离散读可用 2不支持

namespace {
struct IoThreadSlot {
    unsigned long tid = 0;
    std::atomic<long long> io{0};
    std::atomic<long long> bytes{0};
};
constexpr int kIoThreadSlots = 32;
IoThreadSlot g_ioThreadSlots[kIoThreadSlots];
std::atomic<int> g_ioSlotCount{0};
thread_local int tl_ioSlot = -1;
} // namespace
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
bool IssueVtHook(Transport& transport, HANDLE device, std::uint32_t op, std::uint64_t pid, std::uint64_t address,
    std::uint32_t length, VT_HOOK_DEVICE_REQUEST& req, DWORD& error) {
    if (op == VT_HOOK_OP_READ || op == VT_HOOK_OP_READ_BATCH) {
        g_localReadIoctls.fetch_add(1, std::memory_order_relaxed);
        if (tl_ioSlot < 0) {
            int idx = g_ioSlotCount.fetch_add(1, std::memory_order_relaxed);
            if (idx >= kIoThreadSlots) idx = kIoThreadSlots - 1;
            g_ioThreadSlots[idx].tid = ::GetCurrentThreadId();
            tl_ioSlot = idx;
        }
        g_ioThreadSlots[tl_ioSlot].io.fetch_add(1, std::memory_order_relaxed);
    }
    if (op == VT_HOOK_OP_READ_BATCH) {
        // Caller already filled data[] with the batch descriptor; only touch the
        // header fields so the payload survives.
        req.version = VT_HOOK_PROTOCOL_VERSION;
        req.operation = op;
        req.processId = pid;
        req.address = address;
        // Self-describing: header length mirrors the descriptor bytes contained in
        // data[]. The driver bounds the batch by count/data[] and does not need this,
        // but sending the true size keeps the wire format consistent.
        {
            const std::uint32_t n = *reinterpret_cast<const std::uint32_t*>(req.data);
            req.length = VT_HOOK_BATCH_HDR + n * static_cast<std::uint32_t>(sizeof(VT_HOOK_BATCH_ENTRY));
        }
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
    const BOOL ok = transport.Ioctl(device, VT_HOOK_IOCTL_REQUEST,
        &req, static_cast<DWORD>(sizeof(req)),
        &req, static_cast<DWORD>(sizeof(req)),
        returned, error) ? TRUE : FALSE;
    if (!ok) { return false; }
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
    std::atomic<std::uint32_t> boundPid{0};
    std::uint64_t creationTime = 0;
    std::atomic<std::uint64_t> generation{1};
    ULONGLONG lastValidated = 0;
    std::uint32_t maxRequests = 0;
    std::uint32_t maxTransfer = 0;
    std::uint32_t platform = 0;
    int batchState = 0;   // 0 unknown, 1 supported, 2 unsupported (fall back to single READ)
    DWORD error = ERROR_SUCCESS;

    void AdvanceGeneration() {
        if (generation.fetch_add(1, std::memory_order_acq_rel) == UINT64_MAX) {
            generation.fetch_add(1, std::memory_order_acq_rel);
        }
    }

    void ClearProcess(DWORD reason) {
        if (ValidHandle(process)) {
            transport->Close(process);
        }
        process = nullptr;
        pid = 0;
        boundPid.store(0, std::memory_order_release);
        creationTime = 0;
        lastValidated = 0;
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

    // QueryProcess costs two user-mode syscalls (GetExitCodeProcess +
    // GetProcessTimes). Reads arrive thousands of times per second, so reuse
    // the last successful check for 500 ms; force=true after an IOCTL failure
    // or on explicit lifecycle queries.
    bool ValidateBound(bool force = false) {
        if (!ValidHandle(device) || !ValidHandle(process)) {
            error = ERROR_NOT_READY;
            return false;
        }
        const ULONGLONG now = ::GetTickCount64();
        if (!force && lastValidated != 0 && now - lastValidated < 500ULL) {
            return true;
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
        lastValidated = now;
        return true;
    }

    void InvalidateRequests(ReadRequest* requests, std::size_t count) {
        for (std::size_t index = 0; index < count; ++index) {
            ClearOutput(requests[index]);
        }
    }

    // ---- batch read: pack the scatter set into as few READ_BATCH IOCTLs as the
    //      request budget allows (each attaches the target once). Returns true
    //      when the batch path fully handled the request set (items filled
    //      accordingly). Returns false only when the driver lacks the opcode or a
    //      device/session failure occurs, so the caller falls back to single
    //      reads and the normal reconnect logic surfaces the real error. ----
    bool TryReadBatch(ReadRequest* requests, std::size_t count, DWORD& operationError) {
        // Plan every chunk: (dest request idx, dest offset, address, bytes).
        struct Chunk {
            std::size_t ri;
            std::size_t off;
            std::uint64_t addr;
            std::uint32_t bytes;
            std::size_t outOff = 0;
            bool ok = false;
        };
        std::vector<Chunk> chunks;
        for (std::size_t index = 0; index < count; ++index) {
            auto& request = requests[index];
            if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
            std::size_t offset = 0;
            while (offset < request.size) {
                const std::uint64_t curAddr = request.address + offset;
                std::size_t bytes = (std::min)(request.size - offset,
                    static_cast<std::size_t>(VT_HOOK_MAX_SINGLE_READ));
                chunks.push_back(Chunk{ index, offset, curAddr, static_cast<std::uint32_t>(bytes) });
                offset += bytes;
            }
        }
        if (chunks.empty()) { return false; }

        // Only "this driver build does not know the opcode" should disable the
        // batch path for the rest of the session. Access-denied / transient
        // failures fall back for this call but leave the probe state untouched.
        const auto batchUnsupported = [](DWORD ioctlError, const VT_HOOK_DEVICE_REQUEST& r) {
            return ioctlError == ERROR_INVALID_FUNCTION || ioctlError == ERROR_NOT_SUPPORTED ||
                r.operationStatus == 0xC0000010u /* STATUS_INVALID_DEVICE_REQUEST */ ||
                r.operationStatus == VT_HOOK_STATUS_NOT_SUPPORTED;
        };

        // Pack chunks into consecutive batch IOCTLs. A single request carries at
        // most VT_HOOK_BATCH_MAX_ENTRIES descriptors and its descriptor array plus
        // payload must stay inside data[] (VT_HOOK_MAX_DATA). Large scatter sets
        // (an overlay frame is hundreds to thousands of small reads) therefore travel
        // as ceil(N / capacity) IOCTLs instead of one IOCTL per read.
        std::size_t cursor = 0;
        while (cursor < chunks.size()) {
            // A chunk that cannot fit even alone (header + descriptor + payload >
            // data[]) is served by one single-address READ and the rest of the
            // set stays batched. Without this a lone 4 KiB read would force the
            // whole scatter set back to per-read IOCTLs.
            if (VT_HOOK_BATCH_HDR + sizeof(VT_HOOK_BATCH_ENTRY) + chunks[cursor].bytes > VT_HOOK_MAX_DATA) {
                auto& chunk = chunks[cursor];
                VT_HOOK_DEVICE_REQUEST singleReq{};
                DWORD singleError = ERROR_SUCCESS;
                g_localReadBytes.fetch_add(chunk.bytes, std::memory_order_relaxed); if (tl_ioSlot >= 0) g_ioThreadSlots[tl_ioSlot].bytes.fetch_add(chunk.bytes, std::memory_order_relaxed);
                if (!IssueVtHook(*transport, device, VT_HOOK_OP_READ, pid, chunk.addr, chunk.bytes, singleReq, singleError) ||
                    singleReq.bytesTransferred != chunk.bytes) {
                    if (batchUnsupported(singleError, singleReq)) { batchState = 2; g_batchState.store(2, std::memory_order_relaxed); }
                    return false;
                }
                std::memcpy(static_cast<unsigned char*>(requests[chunk.ri].buffer) + chunk.off,
                    singleReq.data, chunk.bytes);
                chunk.ok = true;
                ++cursor;
                continue;
            }
            const std::size_t begin = cursor;
            std::size_t entryBytes = 0, payloadBytes = 0;
            while (cursor < chunks.size()) {
                const std::size_t nextEntry = entryBytes + sizeof(VT_HOOK_BATCH_ENTRY);
                const std::size_t nextPayload = payloadBytes + chunks[cursor].bytes;
                if (VT_HOOK_BATCH_HDR + nextEntry + nextPayload > VT_HOOK_MAX_DATA) { break; }
                if (cursor - begin >= VT_HOOK_BATCH_MAX_ENTRIES) { break; }
                entryBytes = nextEntry;
                payloadBytes = nextPayload;
                ++cursor;
            }
            if (cursor == begin) { return false; } // a single chunk exceeds the request budget
            const std::size_t n = cursor - begin;

            VT_HOOK_DEVICE_REQUEST req{};
            auto* entries = reinterpret_cast<VT_HOOK_BATCH_ENTRY*>(req.data + VT_HOOK_BATCH_HDR);
            std::size_t outCursor = VT_HOOK_BATCH_HDR + entryBytes;
            long long batchBytes = 0;
            for (std::size_t k = 0; k < n; ++k) {
                auto& chunk = chunks[begin + k];
                chunk.outOff = outCursor;
                entries[k].address = chunk.addr;
                entries[k].length = chunk.bytes;
                entries[k].outOffset = static_cast<std::uint32_t>(outCursor);
                entries[k].ok = 0;
                entries[k].reserved = 0;
                outCursor += chunk.bytes;
                batchBytes += chunk.bytes;
            }
            *reinterpret_cast<std::uint32_t*>(req.data + 0) = static_cast<std::uint32_t>(n);
            *reinterpret_cast<std::uint32_t*>(req.data + 4) = 0;

            DWORD ioctlError = ERROR_SUCCESS;
            g_localReadBytes.fetch_add(batchBytes, std::memory_order_relaxed); if (tl_ioSlot >= 0) g_ioThreadSlots[tl_ioSlot].bytes.fetch_add(batchBytes, std::memory_order_relaxed);
            if (!IssueVtHook(*transport, device, VT_HOOK_OP_READ_BATCH, pid, 0, 0, req, ioctlError)) {
                // Not supported by this driver build -> remember and fall back.
                if (batchUnsupported(ioctlError, req)) { batchState = 2; g_batchState.store(2, std::memory_order_relaxed); }
                else {
                    // One retry: a transient failure must not demote a whole
                    // scatter set to per-address READ IOCTLs.
                    DWORD retryError = ERROR_SUCCESS;
                    if (IssueVtHook(*transport, device, VT_HOOK_OP_READ_BATCH, pid, 0, 0, req, retryError)) {
                        ioctlError = ERROR_SUCCESS;
                    } else {
                        ValidateBound(true);
                        return false;
                    }
                }
                if (ioctlError != ERROR_SUCCESS) {
                    ValidateBound(true);
                    return false;
                }
            }
            batchState = 1; g_batchState.store(1, std::memory_order_relaxed);
            // Scatter this batch straight into the destination buffers: req is
            // reused by the next iteration.
            for (std::size_t k = 0; k < n; ++k) {
                auto& chunk = chunks[begin + k];
                chunk.ok = (entries[k].ok != 0 && entries[k].length == chunk.bytes);
                if (chunk.ok) {
                    std::memcpy(static_cast<unsigned char*>(requests[chunk.ri].buffer) + chunk.off,
                        req.data + chunk.outOff, chunk.bytes);
                }
            }
        }

        // Summarize in one pass over chunks. The former per-request scan made
        // large scatter sets O(requests * chunks), despite being batched at the
        // transport layer.
        std::vector<std::size_t> coveredBytes(count, 0);
        std::vector<unsigned char> allChunksOk(count, 1);
        for (const auto& chunk : chunks) {
            if (chunk.ok) {
                coveredBytes[chunk.ri] += chunk.bytes;
            } else {
                allChunksOk[chunk.ri] = 0;
            }
        }

        // Summarize each request.
        for (std::size_t r = 0; r < count; ++r) {
            auto& request = requests[r];
            if (!ValidOutput(request) || !ValidRange(request.address, request.size)) continue;
            if (allChunksOk[r] != 0 && coveredBytes[r] == request.size) {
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

        // Single-request fast path: one native READ IOCTL, no batch descriptor
        // packing and no heap allocation. Scatter/batch callers (count > 1)
        // still go through READ_BATCH below.
        if (count == 1 && ValidOutput(requests[0]) &&
            ValidRange(requests[0].address, requests[0].size) &&
            requests[0].size <= VT_HOOK_MAX_SINGLE_READ) {
            auto& request = requests[0];
            VT_HOOK_DEVICE_REQUEST wire{};
            DWORD ioctlError = ERROR_SUCCESS;
            g_localReadBytes.fetch_add(static_cast<long long>(request.size), std::memory_order_relaxed);
            if (tl_ioSlot >= 0) g_ioThreadSlots[tl_ioSlot].bytes.fetch_add(static_cast<long long>(request.size), std::memory_order_relaxed);
            const bool ok = IssueVtHook(*transport, device, VT_HOOK_OP_READ, pid, request.address,
                static_cast<std::uint32_t>(request.size), wire, ioctlError);
            if (ok && wire.bytesTransferred == request.size) {
                std::memcpy(request.buffer, wire.data, request.size);
                request.bytesRead = request.size;
                request.ok = true;
                error = ERROR_SUCCESS;
                return;
            }
            ClearOutput(request);
            error = ok ? ERROR_PARTIAL_COPY : FailureCode(ioctlError);
            if (!ok) ValidateBound(true);
            return;
        }

        // ---- Fast path: pack the scatter set into READ_BATCH IOCTLs ----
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
                // contiguous up to the driver's single-READ limit
                std::size_t bytes = (std::min)(request.size - offset,
                    static_cast<std::size_t>(VT_HOOK_MAX_SINGLE_READ));

                VT_HOOK_DEVICE_REQUEST req{};
                DWORD ioctlError = ERROR_SUCCESS;
                g_localReadBytes.fetch_add((long long)bytes, std::memory_order_relaxed); if (tl_ioSlot >= 0) g_ioThreadSlots[tl_ioSlot].bytes.fetch_add((long long)bytes, std::memory_order_relaxed);
                if (!IssueVtHook(*transport, device, VT_HOOK_OP_READ, pid, curAddr,
                        static_cast<std::uint32_t>(bytes), req, ioctlError)) {
                    // A single target read failing (invalid/unmapped/guarded
                    // address, ACE-protected page) is NOT a device session
                    // failure. Do NOT reset the device here; only this request
                    // fails. A genuinely dead device keeps failing on the next
                    // IOCTL and is handled by the caller's reconnect path.
                    ValidateBound(true);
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
    if (!IssueVtHook(*state_->transport, state_->device, VT_HOOK_OP_TEST_STATUS, 0, 0, 0, req, error)) {
        state_->Reset(FailureCode(error));
        return false;
    }
    if (req.result != VT_HOOK_STATUS_MARKER) {
        state_->Reset(ERROR_NOT_READY);
        return false;
    }
    // Platform (recorded; Intel/AMD both accepted)
    VT_HOOK_DEVICE_REQUEST preq{};
    if (IssueVtHook(*state_->transport, state_->device, VT_HOOK_OP_QUERY_PLATFORM, 0, 0, 0, preq, error)) {
        state_->platform = static_cast<std::uint32_t>(preq.result);
    }
    // vt_hook READ_BATCH batches many small reads; maxTransfer is the
    // per-request data budget and the client caps each contiguous read at
    // VT_HOOK_MAX_SINGLE_READ.
    state_->maxRequests = VT_HOOK_BATCH_MAX_ENTRIES;
    state_->maxTransfer = VT_HOOK_MAX_SINGLE_READ;
    // Re-probe the batch opcode on every fresh device session: a driver rebuilt
    // with READ_BATCH must be picked up without restarting the client.
    state_->batchState = 0;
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
    if (pid != 0 && pid == state_->pid && state_->ValidateBound(true)) {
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
    state_->boundPid.store(pid, std::memory_order_release);
    state_->creationTime = observed.creationTime;
    state_->lastValidated = ::GetTickCount64();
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
    // Lock-free: Coordinates.cpp compares this on every session-guarded read.
    // ClearProcess/BindProcess/Open bump the generation atomically.
    return state_->generation.load(std::memory_order_acquire);
}

std::uint32_t Client::ProcessId() const {
    return state_->boundPid.load(std::memory_order_acquire);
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

bool Client::ReadForPid(std::uint32_t pid, std::uint64_t address, void* buffer, std::size_t size) {
    ReadRequest request{ address, buffer, size, 0, false };
    std::lock_guard<std::mutex> lock(state_->mutex);
    if (pid == 0 || state_->pid != pid) {
        ClearOutput(request);
        state_->error = ERROR_INVALID_PARAMETER;
        return false;
    }
    state_->ReadRequests(&request, 1);
    return request.ok;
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
    DWORD ioctlError = ERROR_SUCCESS;
    const bool ok = state_->transport->Ioctl(state_->device, VT_HOOK_IOCTL_REQUEST,
        &req, static_cast<DWORD>(sizeof(req)),
        &req, static_cast<DWORD>(sizeof(req)), returned, ioctlError);
    if (!ok || returned != sizeof(req) ||
        req.operationStatus != VT_HOOK_STATUS_SUCCESS) {
        state_->error = ok ? ERROR_NOT_FOUND : ioctlError;
        return 0;
    }
    state_->error = ERROR_SUCCESS;
    return req.result;
}


long long ThreadIoCount() {
    if (tl_ioSlot < 0) return 0;
    return g_ioThreadSlots[tl_ioSlot].io.load(std::memory_order_relaxed);
}

int SnapshotIoThreads(IoThreadSnapshot* out, int maxCount) {
    int n = 0;
    const int total = (std::min)(g_ioSlotCount.load(std::memory_order_relaxed), kIoThreadSlots);
    for (int i = 0; i < total && n < maxCount; ++i) {
        if (g_ioThreadSlots[i].tid == 0) continue;
        out[n].tid = g_ioThreadSlots[i].tid;
        out[n].io = g_ioThreadSlots[i].io.load(std::memory_order_relaxed);
        out[n].bytes = g_ioThreadSlots[i].bytes.load(std::memory_order_relaxed);
        ++n;
    }
    return n;
}

} // namespace intel_local
