#include "Positions.h"
#include "PositionReader.hpp"
#include "PositionCapture.h"
#include "../Game/Offsets.h"
#include "../Memory/AtkChain.h"
#include "../Memory/AtkThreadXState.h"
#include "../Memory/Backend.h"
#include "../Update/Update.h"
#include "../Function/Logger.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace GamePositions {
namespace {
bool PositionDiagEnabled() {
    static const bool enabled = []() {
        const char* v = std::getenv("AFG_POSITION_DIAG");
        return v && v[0] && std::strcmp(v, "0") != 0;
    }();
    return enabled;
}
bool PositionCaptureVerifyEnabled() {
    static const bool enabled = []() {
        const char* v = std::getenv("AFG_POSITION_CAPTURE_VERIFY");
        return v && v[0] && std::strcmp(v, "0") != 0;
    }();
    return enabled;
}
constexpr std::uint64_t kPointerMask40 = 0xFFFFFFFFFFULL;
constexpr std::uint64_t kReadBlockSize = 0x400ULL;
struct FiberSlot;
thread_local FiberSlot* g_current_fiber_slot = nullptr;

// Mutex that lets fibers yielded inside one cooperative scheduler wait without
// blocking the single OS thread that runs the whole batch.
class CooperativeMutex {
public:
    void lock();
    void unlock();
    bool LockedByOtherFiber(FiberSlot* self) const;

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool locked_ = false;
    FiberSlot* owner_fiber_ = nullptr;
    DWORD owner_thread_ = 0;
    std::size_t recursion_ = 0;
};

CooperativeMutex protected_key_mutex;
std::atomic<std::uint64_t> protected_ptr_key{position_current::ProtectedPointerXorKey};
std::atomic<std::uint64_t> protected_ptr_key_world{0};
std::atomic<ULONGLONG> protected_key_last_discovery{0};
std::atomic<std::uint64_t> active_world{0};
std::atomic<float> world_origin_x{0.f}, world_origin_y{0.f}, world_origin_z{0.f};
std::atomic<bool> world_origin_valid{false};
std::atomic<int> position_enc_state{0};   // 0 unknown 1 plaintext 2 encrypted
std::atomic<bool> key_acquisition_allowed{false};
std::atomic<std::uint64_t> key_acquisition_epoch{0};
struct DecoderState {
    int pid=0;
    std::uint64_t base=0,world=0;
    std::uint64_t identity=0;
    std::uint64_t shadow_epoch=0;
    bool isCr3=false;
    std::unique_ptr<game_positions::PositionReader> decoder;
    position_shadow::ShadowContext shadow;
    bool shadow_logged=false;
    bool shadow_init_attempted=false;
    ULONGLONG last_shadow_init=0;
    ULONGLONG last_shadow_check=0;
    bool key_probe_attempted=false;
    ULONGLONG last_key_probe=0;
};

// The per-ReadComponent shadow-generation check costs 3 single-read IOCTLs.
// Revalidate at most every N ms (default 100); a decode failure still forces
// an immediate IsCurrent check in ReadComponent, and N=0 restores old behavior.
ULONGLONG ShadowCheckIntervalMs() {
    static const ULONGLONG interval = []() -> ULONGLONG {
        const char* v = std::getenv("AFG_SHADOW_CHECK_MS");
        if (!v || !v[0]) return 100ULL;
        return static_cast<ULONGLONG>(std::strtoull(v, nullptr, 0));
    }();
    return interval;
}

// All decode contexts (cooperative fibers and direct callers) use their own
// DecoderState and ReadBlockCache, but the ACE shadow generation and YMM15
// key are process-wide.  Without this shared cache every context independently
// installs an EPT probe after each generation change and logs its own
// key=none / key acquired pair.  Serialize refresh/probing here and let the
// other contexts adopt the already-verified generation.
CooperativeMutex shared_shadow_mutex;
struct SharedShadowState {
    bool valid = false;
    int pid = 0;
    std::uint64_t base = 0;
    std::uint64_t identity = 0;
    std::uint64_t world = 0;
    std::uint64_t shadow_epoch = 0;
    bool isCr3 = false;
    position_shadow::ShadowContext shadow;
    position_shadow::ShadowContext last_generation;
    ULONGLONG last_init = 0;
    ULONGLONG last_probe_attempt = 0;
    ULONGLONG last_init_fail_log = 0;
};
SharedShadowState shared_shadow;

bool SharedMatches(const SharedShadowState& shared, const DecoderState& st,
                   std::uint64_t epoch) {
    return shared.shadow_epoch == epoch &&
           shared.valid && shared.pid == st.pid && shared.base == st.base &&
           shared.identity == st.identity && shared.world == st.world &&
           shared.isCr3 == st.isCr3;
}

bool SameShadowGeneration(const position_shadow::ShadowContext& left,
                          const position_shadow::ShadowContext& right) {
    return left.valid && right.valid && left.anon_base == right.anon_base &&
           left.callback_entry == right.callback_entry &&
           left.manager_r13 == right.manager_r13 &&
           left.mac_tag == right.mac_tag;
}

void StoreSharedLocked(const DecoderState& st, ULONGLONG init_tick,
                       std::uint64_t epoch) {
    shared_shadow.valid = st.shadow.valid;
    shared_shadow.pid = st.pid;
    shared_shadow.base = st.base;
    shared_shadow.identity = st.identity;
    shared_shadow.world = st.world;
    shared_shadow.shadow_epoch = epoch;
    shared_shadow.isCr3 = st.isCr3;
    shared_shadow.shadow = st.shadow;
    shared_shadow.last_init = init_tick;
}

// Re-run ShadowContext::Init but keep the already MAC-verified YMM15 key when
// only the anchor thread handle changed (ACE updates the MAC and anchor handle
// in two steps during a rotation).  Without this, the same key is probed twice
// and a transient anchor=0 generation can be captured mid-rotation.
// Defined after ReadBlockCache so every Init attempt observes live shadow
// fields instead of a stale 1 KiB read-cache block containing anchor=0.

bool SessionMatches(int pid, std::uint64_t base, std::uint64_t identity,
                    bool isCr3, std::uint64_t world) {
    return pid==DmaData::PID && base==mem::Baseaddr && identity==mem::ReaderIdentity() &&
           isCr3==mem::isCr3 && world==active_world.load(std::memory_order_relaxed);
}

// Position decoding reads many small fields from the same structures
// (root+0x220/+0x228/+0x240, the 0x2C0-byte bank/frame, shadow maps, ...).
// Over vt_hook every single-address read is one IOCTL, so fetch aligned 1 KiB
// blocks instead: one READ_BATCH IOCTL covers all fields of a structure. The
// cache is cleared at the start of every Decode/Resolve and by Watch::stable()
// before its ABA re-reads, so it never hides a live change.
//
// Session-static module blocks (backend binding + snapshot getter code) are
// pinned across volatile invalidations; Watch::stable() still clears and
// re-reads them live on every attempt, so pinning cannot mask a change.
struct ReadBlock {
    std::uint64_t base = 0;
    bool pinned = false;
    std::array<std::uint8_t, kReadBlockSize> data{};
};
struct ExactSpan {
    std::uint64_t address = 0;
    std::vector<std::uint8_t> bytes;
};

struct CooperativeBackend {
    FiberSlot* slot = nullptr;
    bool Read(std::uint64_t address, void* out, std::size_t size);
    bool ReadSpans(mem::ReadSpec* specs, std::size_t count, bool* ok);
    bool ReadChains(const atk_chain::Item* items, std::size_t count,
                    atk_chain::Result* results);
    void Delay(std::chrono::milliseconds duration);
};

struct ReadBlockCache {
    CooperativeBackend* io = nullptr;
    std::vector<ReadBlock> blocks;
    std::vector<ExactSpan> exact;
    std::vector<std::uint64_t> pinned_bases;
    int pinned_pid = 0;
    std::uint64_t pinned_base = 0;
    std::uint64_t pinned_identity = 0;
    bool pinned_cr3 = false;
    ReadBlockCache() {
        blocks.reserve(64);
        exact.reserve(32);
        pinned_bases.reserve(16);
    }
    bool IsPinned(std::uint64_t base) const {
        return std::find(pinned_bases.begin(), pinned_bases.end(), base) != pinned_bases.end();
    }
    void PinBlock(std::uint64_t address) {
        const std::uint64_t base = address & ~(kReadBlockSize - 1ULL);
        if (base < 0x10000ULL || IsPinned(base)) return;
        if (pinned_bases.size() >= 32) pinned_bases.erase(pinned_bases.begin());
        pinned_bases.push_back(base);
        for (auto& b : blocks) {
            if (b.base == base) b.pinned = true;
        }
    }
    void PinModule(int pid, std::uint64_t base, std::uint64_t identity, bool isCr3) {
        if (!base) return;
        if (pinned_pid == pid && pinned_base == base && pinned_identity == identity && pinned_cr3 == isCr3)
            return;
        pinned_pid = pid; pinned_base = base; pinned_identity = identity; pinned_cr3 = isCr3;
        pinned_bases.clear();
        blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
            [](const ReadBlock& b) { return b.pinned; }), blocks.end());
        PinBlock(base + position_current::BackendGlobalRva);
        PinBlock(base + position_current::ExpectedBackendRva);
        PinBlock(base + position_current::SnapshotAccessorSlotRva);
        PinBlock(base + position_current::SnapshotAccessorRva);
        PinBlock(base + position_current::DispatcherRva);
    }
    void ClearAll() { blocks.clear(); exact.clear(); }
    void ClearVolatile() {
        blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
            [](const ReadBlock& b) { return !b.pinned; }), blocks.end());
        exact.clear();
    }
    bool FindExact(std::uint64_t address, std::size_t size, const std::uint8_t** out) const {
        if (!size) return false;
        for (auto it = exact.rbegin(); it != exact.rend(); ++it) {
            const auto& span = *it;
            if (address < span.address) continue;
            const std::uint64_t offset = address - span.address;
            if (offset > span.bytes.size() || size > span.bytes.size() - offset) continue;
            if (out) *out = span.bytes.data() + offset;
            return true;
        }
        return false;
    }
    void StoreExact(std::uint64_t address, const std::uint8_t* data, std::size_t size) {
        if (!data || !size || address < 0x10000ULL ||
            address > UINT64_MAX - (size - 1ULL)) return;
        const std::uint64_t end = address + size;
        exact.erase(std::remove_if(exact.begin(), exact.end(),
            [&](const ExactSpan& span) {
                const std::uint64_t spanEnd = span.address + span.bytes.size();
                return span.address < end && address < spanEnd;
            }), exact.end());
        ExactSpan span;
        span.address = address;
        span.bytes.assign(data, data + size);
        exact.push_back(std::move(span));
    }
    bool IsCovered(std::uint64_t address, std::size_t size) const {
        if (!size || address > UINT64_MAX - (size - 1ULL)) return false;
        if (FindExact(address, size, nullptr)) return true;
        if (size > kReadBlockSize) return false;
        const std::uint64_t first = address & ~(kReadBlockSize - 1ULL);
        const std::uint64_t last = (address + size - 1ULL) & ~(kReadBlockSize - 1ULL);
        if (last < first || (last - first) / kReadBlockSize >= 4ULL) return false;
        for (std::uint64_t b = first; b <= last; b += kReadBlockSize) {
            if (!Find(b)) return false;
        }
        return true;
    }
    // Resolve dependent pointer chains through the ATK chain API in one
    // request and store each successful result as an exact span. Chains can
    // reference an earlier chain as parent (parent/child fan-out): the child
    // continues from the parent's resolved address, so shared prefixes are
    // traversed once. For one-hop items with FinalOffset 0 the pointer read at
    // the hop address equals ResolvedAddress, so cache that raw pointer too.
    // Normal Read()/Prefetch() callers then hit the spans; Watch::stable()
    // clears them via invalidateAll() before its ABA re-reads.
    void ChainPrefetch(const dfposition::ReadChain* chains, std::size_t count) {
        if (!chains || !count || !atk_chain::Available()) return;
        struct Pending {
            std::size_t offset = 0;
            std::size_t length = 0;
        };
        std::vector<Pending> pending;
        pending.reserve(count);
        std::vector<atk_chain::Item> items;
        items.reserve(count);
        std::vector<int> oldToNew(count, -1);
        std::size_t totalBytes = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& chain = chains[i];
            if (chain.finalLength > atk_chain::kMaxFinalBytes ||
                chain.hopCount > dfposition::kMaxReadChainHops ||
                items.size() >= atk_chain::kMaxItems) continue;
            const bool hasParent = chain.parentIndex >= 0;
            int parentNew = 0;
            if (hasParent) {
                if (static_cast<std::size_t>(chain.parentIndex) >= i) continue;
                parentNew = oldToNew[static_cast<std::size_t>(chain.parentIndex)];
                if (parentNew < 0) continue;
            } else if (chain.parentIndex != -1 || chain.base < 0x10000ULL) {
                continue;
            }
            if (totalBytes > atk_chain::kMaxTotalBytes - chain.finalLength) break;
            atk_chain::Item item{};
            item.baseAddress = hasParent ? 0u : chain.base;
            item.finalOffset = chain.finalOffset;
            item.flags = atk_chain::kFlagVirtual |
                         (hasParent ? atk_chain::kFlagHasParent : 0u);
            item.hopCount = chain.hopCount;
            item.parentIndex = hasParent ? parentNew : 0;
            item.finalLength = static_cast<std::uint32_t>(chain.finalLength);
            for (std::uint32_t h = 0; h < chain.hopCount; ++h) {
                item.offsets[h] = chain.offsets[h];
            }
            oldToNew[i] = static_cast<int>(items.size());
            items.push_back(item);
            pending.push_back(Pending{totalBytes, chain.finalLength});
            totalBytes += chain.finalLength;
        }
        if (items.empty()) return;
        std::vector<std::uint8_t> staging(totalBytes);
        for (std::size_t i = 0; i < items.size(); ++i) {
            items[i].outputBuffer = pending[i].length
                ? staging.data() + pending[i].offset : nullptr;
        }
        std::vector<atk_chain::Result> results(items.size());
        const bool transportOk = io
            ? io->ReadChains(items.data(), items.size(), results.data())
            : atk_chain::ReadBatchCoalesced(
                  items.data(), items.size(), results.data());
        if (!transportOk) {
            return;
        }
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (results[i].status != atk_chain::kStatusOk ||
                results[i].bytesRead != items[i].finalLength) continue;
            if (items[i].finalLength != 0u) {
                StoreExact(results[i].resolvedAddress,
                           staging.data() + pending[i].offset,
                           items[i].finalLength);
            }
            if (items[i].hopCount != 1u || items[i].finalOffset != 0) continue;
            const bool hasParent =
                (items[i].flags & atk_chain::kFlagHasParent) != 0u;
            std::uint64_t startAddress = items[i].baseAddress;
            if (hasParent) {
                const auto parent = static_cast<std::size_t>(items[i].parentIndex);
                if (parent >= i || results[parent].status != atk_chain::kStatusOk)
                    continue;
                startAddress = results[parent].resolvedAddress;
            }
            const std::uint64_t readAddress =
                startAddress + static_cast<std::uint64_t>(items[i].offsets[0]);
            if (readAddress < 0x10000ULL) continue;
            if (FindExact(readAddress, 8u, nullptr)) continue;
            const std::uint64_t value = results[i].resolvedAddress;
            std::uint8_t raw[sizeof(value)]{};
            std::memcpy(raw, &value, sizeof(value));
            StoreExact(readAddress, raw, sizeof(raw));
        }
    }
    void StoreBlock(std::uint64_t base, const std::uint8_t* data) {
        const bool pin = IsPinned(base);
        for (auto& b : blocks) {
            if (b.base == base) {
                std::memcpy(b.data.data(), data, kReadBlockSize);
                b.pinned = b.pinned || pin;
                return;
            }
        }
        if (blocks.size() >= 64) {
            auto it = std::find_if(blocks.begin(), blocks.end(),
                [](const ReadBlock& b) { return !b.pinned; });
            if (it == blocks.end()) return;
            blocks.erase(it);
        }
        ReadBlock blk;
        blk.base = base;
        blk.pinned = pin;
        std::memcpy(blk.data.data(), data, kReadBlockSize);
        blocks.push_back(std::move(blk));
    }
    const ReadBlock* Find(std::uint64_t base) const {
        for (const auto& b : blocks) {
            if (b.base == base) return &b;
        }
        return nullptr;
    }
    // Fetch every missing 1 KiB block touched by `spans` in one scattered-chain
    // batch when ATK is active, falling back to scatter when ATK is unavailable
    // (chunked to 64 items = driver max). Failed blocks are left uncached so
    // Read() retries through the normal backend path.
    void Prefetch(const dfposition::ReadSpan* spans, std::size_t count) {
        if (!spans || !count) return;
        std::vector<std::uint64_t> bases;
        bases.reserve(count * 2);
        for (std::size_t i = 0; i < count; ++i) {
            const auto& s = spans[i];
            if (!s.size || s.size > kReadBlockSize || s.address < 0x10000ULL ||
                s.address > UINT64_MAX - (s.size - 1ULL)) continue;
            if (IsCovered(s.address, s.size)) continue;
            const std::uint64_t end = s.address + s.size - 1ULL;
            const std::uint64_t first = s.address & ~(kReadBlockSize - 1ULL);
            const std::uint64_t last = end & ~(kReadBlockSize - 1ULL);
            const std::uint64_t span = last - first + kReadBlockSize;
            if (first < 0x10000ULL || span > 4ULL * kReadBlockSize) continue;
            for (std::uint64_t b = first; ; b += kReadBlockSize) {
                if (!Find(b) && std::find(bases.begin(), bases.end(), b) == bases.end())
                    bases.push_back(b);
                if (b >= last) break;
            }
        }
        if (bases.empty()) return;
        std::sort(bases.begin(), bases.end());
        struct Run { std::uint64_t first; std::uint32_t blocks; };
        std::vector<Run> runs;
        runs.reserve(bases.size());
        for (std::size_t i = 0; i < bases.size();) {
            std::size_t j = i + 1;
            // Coalesce contiguous 1 KiB blocks into one read (up to 64 KiB,
            // the driver's max scatter item) so the forwarder/driver sees one
            // contiguous run instead of many single-page window maps.
            while (j < bases.size() && j - i < 64 &&
                   bases[j] == bases[j - 1] + kReadBlockSize) {
                ++j;
            }
            runs.push_back(Run{bases[i], static_cast<std::uint32_t>(j - i)});
            i = j;
        }
        std::size_t runPos = 0;
        while (runPos < runs.size()) {
            std::size_t runEnd = runPos;
            std::size_t totalBytes = 0;
            while (runEnd < runs.size() && runEnd - runPos < 64) {
                const std::size_t bytes =
                    static_cast<std::size_t>(runs[runEnd].blocks) * kReadBlockSize;
                if (runEnd > runPos && totalBytes + bytes > 1024ULL * 1024ULL) break;
                totalBytes += bytes;
                ++runEnd;
            }
            const std::size_t n = runEnd - runPos;
            std::vector<std::uint8_t> buffer(totalBytes);
            std::vector<mem::ReadSpec> specs(n);
            std::size_t offset = 0;
            for (std::size_t i = 0; i < n; ++i) {
                const Run& r = runs[runPos + i];
                const std::size_t bytes = static_cast<std::size_t>(r.blocks) * kReadBlockSize;
                specs[i] = { r.first, buffer.data() + offset,
                             static_cast<std::uint32_t>(bytes) };
                offset += bytes;
            }
            std::array<bool, 64> ok{};
            if (io) {
                io->ReadSpans(specs.data(), n, ok.data());
            } else if (atk_chain::Available()) {
                std::vector<atk_chain::Item> items(n);
                std::vector<atk_chain::Result> results(n);
                offset = 0;
                for (std::size_t i = 0; i < n; ++i) {
                    const Run& r = runs[runPos + i];
                    const std::size_t bytes =
                        static_cast<std::size_t>(r.blocks) * kReadBlockSize;
                    items[i].baseAddress = r.first;
                    items[i].hopCount = 0;
                    items[i].finalOffset = 0;
                    items[i].finalLength = static_cast<std::uint32_t>(bytes);
                    items[i].outputBuffer = buffer.data() + offset;
                    items[i].flags = atk_chain::kFlagVirtual;
                    offset += bytes;
                }
                if (atk_chain::ReadBatchCoalesced(
                        items.data(), items.size(), results.data())) {
                    for (std::size_t i = 0; i < n; ++i) {
                        ok[i] = results[i].status == atk_chain::kStatusOk &&
                                results[i].bytesRead == items[i].finalLength;
                    }
                }
            } else {
                mem::ReadBatchChecked(specs.data(), n, ok.data());
            }
            offset = 0;
            for (std::size_t i = 0; i < n; ++i) {
                const Run& r = runs[runPos + i];
                const std::size_t bytes = static_cast<std::size_t>(r.blocks) * kReadBlockSize;
                if (ok[i]) {
                    for (std::uint32_t b = 0; b < r.blocks; ++b) {
                        StoreBlock(r.first + static_cast<std::uint64_t>(b) * kReadBlockSize,
                                   buffer.data() + offset + static_cast<std::size_t>(b) * kReadBlockSize);
                    }
                }
                offset += bytes;
            }
            runPos = runEnd;
        }
    }
    bool Read(std::uint64_t address, void* out, std::size_t size) {
        if (!out || size == 0) return false;
        if (address > UINT64_MAX - (size - 1ULL)) return false;
        if (size <= kReadBlockSize) {
            const std::uint8_t* exactBytes = nullptr;
            if (FindExact(address, size, &exactBytes)) {
                std::memcpy(out, exactBytes, size);
                return true;
            }
        }
        if (size > kReadBlockSize) {
            return io ? io->Read(address, out, size)
                      : mem::Read(address, out, size);
        }
        const std::uint64_t first = address & ~(kReadBlockSize - 1ULL);
        const std::uint64_t last = (address + size - 1ULL) & ~(kReadBlockSize - 1ULL);
        const std::uint64_t span = last - first + kReadBlockSize;
        if (first < 0x10000ULL || span > 4ULL * kReadBlockSize) {
            return io ? io->Read(address, out, size)
                      : mem::Read(address, out, size);
        }
        bool allCached = true;
        for (std::uint64_t b = first; b <= last; b += kReadBlockSize) {
            if (!Find(b)) { allCached = false; break; }
        }
        if (!allCached) {
            std::array<std::uint8_t, 4ULL * kReadBlockSize> tmp{};
            const std::size_t n = static_cast<std::size_t>(span);
            const bool blockOk = io ? io->Read(first, tmp.data(), n)
                                    : mem::Read(first, tmp.data(), n);
            if (!blockOk) {
                return io ? io->Read(address, out, size)
                          : mem::Read(address, out, size);
            }
            blocks.erase(std::remove_if(blocks.begin(), blocks.end(),
                [&](const ReadBlock& b) { return b.base >= first && b.base <= last; }),
                blocks.end());
            for (std::uint64_t b = first; b <= last; b += kReadBlockSize) {
                StoreBlock(b, tmp.data() + (b - first));
            }
        }
        std::size_t off = 0;
        while (off < size) {
            const std::uint64_t cur = address + off;
            const std::uint64_t b = cur & ~(kReadBlockSize - 1ULL);
            const auto* blk = Find(b);
            if (!blk) {
                return io ? io->Read(address, out, size)
                          : mem::Read(address, out, size);
            }
            const std::size_t in = static_cast<std::size_t>(cur - b);
            const std::size_t take = (std::min)(size - off,
                static_cast<std::size_t>(kReadBlockSize - in));
            std::memcpy(static_cast<std::uint8_t*>(out) + off, blk->data.data() + in, take);
            off += take;
        }
        return true;
    }
};

struct DecodeContext {
    DecoderState state;
    ReadBlockCache cache;
};

DWORD DecodeContextFlsIndex() {
    static const DWORD index = FlsAlloc(nullptr);
    return index;
}

DecodeContext& CurrentDecodeContext() {
    const DWORD index = DecodeContextFlsIndex();
    if (index != FLS_OUT_OF_INDEXES) {
        if (void* value = FlsGetValue(index))
            return *static_cast<DecodeContext*>(value);
    }
    thread_local DecodeContext fallback;
    return fallback;
}

bool ReadDecodeMemory(std::uint64_t address, void* out, std::size_t size) {
    if (!out || size == 0u || address < 0x10000ULL ||
        address > UINT64_MAX - (size - 1ULL)) {
        return false;
    }
    return CurrentDecodeContext().cache.Read(address, out, size);
}

bool ReadDecodeMemoryLive(std::uint64_t address, void* out,
                          std::size_t size) {
    if (!out || size == 0u || address < 0x10000ULL ||
        address > UINT64_MAX - (size - 1ULL)) {
        return false;
    }
    ReadBlockCache& cache = CurrentDecodeContext().cache;
    return cache.io ? cache.io->Read(address, out, size)
                    : mem::Read(address, out, size);
}

struct FiberIoRequest {
    enum class Kind { None, Single, Spans, Chains, Delay };
    Kind kind = Kind::None;
    std::uint64_t address = 0;
    void* output = nullptr;
    std::size_t size = 0;
    std::chrono::steady_clock::time_point readyAt{};
    bool ok = false;
    bool transportOk = false;
    std::vector<mem::ReadSpec> spans;
    std::vector<bool> spanOk;
    std::vector<atk_chain::Item> chains;
    std::vector<atk_chain::Result> chainResults;

    void Reset() {
        kind = Kind::None;
        address = 0;
        output = nullptr;
        size = 0;
        readyAt = {};
        ok = false;
        transportOk = false;
        spans.clear();
        spanOk.clear();
        chains.clear();
        chainResults.clear();
    }
};

struct CooperativeRun {
    const std::function<void(std::size_t)>* runTask = nullptr;
    std::size_t taskCount = 0;
    std::atomic<std::size_t> nextTask{0u};
};

constexpr std::size_t kMaxCooperativeFibers = 16u;

// Decode contexts are kept per scheduler thread and rebound to the fiber slots
// of each round. Reusing them preserves the ACE shadow generation state, the
// PositionReader and the pinned module blocks across frames instead of
// reallocating and re-reading everything on every ScatterData pass. Volatile
// blocks are cleared at each task boundary so live positions never leak across
// frames.
std::array<DecodeContext, kMaxCooperativeFibers>& CooperativeDecodeContexts() {
    thread_local std::array<DecodeContext, kMaxCooperativeFibers> contexts;
    return contexts;
}

struct FiberSlot {
    DecodeContext* context = nullptr;
    CooperativeBackend backend;
    FiberIoRequest request;
    CooperativeRun* run = nullptr;
    LPVOID fiber = nullptr;
    LPVOID schedulerFiber = nullptr;
    CooperativeMutex* waitingMutex = nullptr;
    bool done = false;
    bool failed = false;

    void YieldToScheduler() {
        SwitchToFiber(schedulerFiber);
    }
};

bool CooperativeBackend::Read(std::uint64_t address, void* out,
                              std::size_t size) {
    FiberSlot* self = slot;
    self->request.Reset();
    self->request.kind = FiberIoRequest::Kind::Single;
    self->request.address = address;
    self->request.output = out;
    self->request.size = size;
    self->YieldToScheduler();
    return self->request.ok;
}

bool CooperativeBackend::ReadSpans(mem::ReadSpec* specs, std::size_t count,
                                   bool* ok) {
    if (ok) {
        for (std::size_t i = 0; i < count; ++i) ok[i] = false;
    }
    if (!specs || count == 0u) return false;
    FiberSlot* self = slot;
    self->request.Reset();
    self->request.kind = FiberIoRequest::Kind::Spans;
    self->request.spans.assign(specs, specs + count);
    self->request.spanOk.assign(count, false);
    self->YieldToScheduler();
    bool allOk = true;
    for (std::size_t i = 0; i < count; ++i) {
        const bool itemOk = self->request.spanOk[i];
        if (ok) ok[i] = itemOk;
        allOk = allOk && itemOk;
    }
    return allOk;
}

bool CooperativeBackend::ReadChains(const atk_chain::Item* items,
                                    std::size_t count,
                                    atk_chain::Result* results) {
    if (!items || !results || count == 0u) return false;
    FiberSlot* self = slot;
    self->request.Reset();
    self->request.kind = FiberIoRequest::Kind::Chains;
    self->request.chains.assign(items, items + count);
    self->request.chainResults.assign(count, atk_chain::Result{});
    self->YieldToScheduler();
    for (std::size_t i = 0; i < count; ++i) {
        results[i] = self->request.chainResults[i];
    }
    return self->request.transportOk;
}

void CooperativeBackend::Delay(std::chrono::milliseconds duration) {
    FiberSlot* self = slot;
    self->request.Reset();
    self->request.kind = FiberIoRequest::Kind::Delay;
    self->request.readyAt = std::chrono::steady_clock::now() + duration;
    self->YieldToScheduler();
}

void CooperativeDelay(std::chrono::milliseconds duration) {
    if (duration.count() <= 0) return;
    if (FiberSlot* self = g_current_fiber_slot;
        self && self->backend.slot == self) {
        self->backend.Delay(duration);
        return;
    }
    std::this_thread::sleep_for(duration);
}

void CooperativeMutex::lock() {
    for (;;) {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!locked_) {
            locked_ = true;
            owner_fiber_ = g_current_fiber_slot;
            owner_thread_ = GetCurrentThreadId();
            recursion_ = 1u;
            return;
        }
        if (owner_thread_ == GetCurrentThreadId() &&
            owner_fiber_ == g_current_fiber_slot) {
            ++recursion_;
            return;
        }
        FiberSlot* self = g_current_fiber_slot;
        if (self) {
            self->waitingMutex = this;
            lock.unlock();
            self->YieldToScheduler();
            self->waitingMutex = nullptr;
            continue;
        }
        cv_.wait(lock, [this]() { return !locked_; });
    }
}

void CooperativeMutex::unlock() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (recursion_ > 1u) {
            --recursion_;
            return;
        }
        locked_ = false;
        owner_fiber_ = nullptr;
        owner_thread_ = 0;
        recursion_ = 0;
    }
    cv_.notify_all();
}

bool CooperativeMutex::LockedByOtherFiber(FiberSlot* self) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return locked_ && owner_fiber_ != self;
}

void ExecuteStandaloneRequest(FiberSlot& slot) {
    FiberIoRequest& request = slot.request;
    if (request.kind == FiberIoRequest::Kind::Single) {
        request.ok = request.address >= 0x10000ULL &&
                     request.output != nullptr &&
                     request.size != 0u &&
                     mem::Read(request.address, request.output,
                               request.size);
    } else if (request.kind == FiberIoRequest::Kind::Spans) {
        request.spanOk.assign(request.spans.size(), false);
        std::unique_ptr<bool[]> spanOk(
            new bool[request.spans.size()]());
        request.transportOk = mem::ReadBatchChecked(
            request.spans.data(), request.spans.size(), spanOk.get());
        for (std::size_t i = 0; i < request.spans.size(); ++i) {
            request.spanOk[i] = spanOk[i];
        }
    } else if (request.kind == FiberIoRequest::Kind::Chains) {
        request.chainResults.assign(request.chains.size(),
                                    atk_chain::Result{});
        request.transportOk = atk_chain::ReadBatch(
            request.chains.data(), request.chains.size(),
            request.chainResults.data());
    }
    request.kind = FiberIoRequest::Kind::None;
}

void FailFiberRequest(FiberSlot& slot) {
    FiberIoRequest& request = slot.request;
    if (request.kind == FiberIoRequest::Kind::None) return;
    request.ok = false;
    request.transportOk = false;
    if (request.kind == FiberIoRequest::Kind::Spans) {
        request.spanOk.assign(request.spans.size(), false);
    } else if (request.kind == FiberIoRequest::Kind::Chains) {
        request.chainResults.assign(request.chains.size(),
                                    atk_chain::Result{});
    }
    request.kind = FiberIoRequest::Kind::None;
}

bool ExecuteAtkWave(const std::vector<FiberSlot*>& pending) {
    struct Plan {
        FiberSlot* slot = nullptr;
        std::size_t itemOffset = 0;
        std::size_t itemCount = 0;
        bool singleCopy = false;
        std::vector<std::size_t> spanMap;
    };
    struct SingleKey {
        std::uint64_t address = 0;
        std::size_t size = 0;
        std::size_t itemIndex = 0;
    };

    constexpr std::size_t kNoItem = static_cast<std::size_t>(-1);
    std::vector<atk_chain::Item> combined;
    std::vector<Plan> plans;
    std::vector<SingleKey> singles;
    std::uint64_t combinedBytes = 0;
    bool consumedRequest = false;

    for (FiberSlot* slot : pending) {
        FiberIoRequest& request = slot->request;
        if (request.kind == FiberIoRequest::Kind::Single &&
            request.size > atk_chain::kMaxFinalBytes) {
            ExecuteStandaloneRequest(*slot);
            consumedRequest = true;
            continue;
        }
        if (request.kind == FiberIoRequest::Kind::Single &&
            request.address >= 0x10000ULL && request.output &&
            request.size != 0u &&
            request.size <= atk_chain::kMaxFinalBytes) {
            const auto duplicate = std::find_if(
                singles.begin(), singles.end(),
                [&](const SingleKey& key) {
                    return key.address == request.address &&
                           key.size == request.size;
                });
            if (duplicate != singles.end()) {
                Plan plan;
                plan.slot = slot;
                plan.itemOffset = duplicate->itemIndex;
                plan.singleCopy = true;
                plans.push_back(std::move(plan));
                continue;
            }
        }
        std::vector<atk_chain::Item> items;
        std::vector<std::size_t> spanMap;
        std::uint64_t bytes = 0;

        if (request.kind == FiberIoRequest::Kind::Single) {
            if (request.address >= 0x10000ULL && request.output &&
                request.size != 0u &&
                request.size <= atk_chain::kMaxFinalBytes) {
                atk_chain::Item item{};
                item.baseAddress = request.address;
                item.flags = atk_chain::kFlagVirtual;
                item.finalLength = static_cast<std::uint32_t>(request.size);
                item.outputBuffer = request.output;
                items.push_back(item);
                bytes = request.size;
            }
        } else if (request.kind == FiberIoRequest::Kind::Spans) {
            spanMap.assign(request.spans.size(), kNoItem);
            for (std::size_t i = 0; i < request.spans.size(); ++i) {
                const mem::ReadSpec& spec = request.spans[i];
                if (spec.addr < 0x10000ULL || !spec.buf || spec.size == 0u ||
                    spec.size > atk_chain::kMaxFinalBytes) {
                    continue;
                }
                atk_chain::Item item{};
                item.baseAddress = spec.addr;
                item.flags = atk_chain::kFlagVirtual;
                item.finalLength = spec.size;
                item.outputBuffer = spec.buf;
                spanMap[i] = items.size();
                items.push_back(item);
                bytes += spec.size;
            }
        } else if (request.kind == FiberIoRequest::Kind::Chains) {
            items = request.chains;
            for (const auto& item : items) bytes += item.finalLength;
        }

        if (items.empty()) {
            request.ok = false;
            if (request.kind == FiberIoRequest::Kind::Spans)
                request.spanOk.assign(request.spans.size(), false);
            if (request.kind == FiberIoRequest::Kind::Chains)
                request.chainResults.assign(request.chains.size(),
                                            atk_chain::Result{});
            request.kind = FiberIoRequest::Kind::None;
            consumedRequest = true;
            continue;
        }

        if (items.size() > atk_chain::kMaxItems ||
            bytes > atk_chain::kMaxTotalBytes) {
            if (!combined.empty()) break;
            ExecuteStandaloneRequest(*slot);
            return true;
        }

        if (!combined.empty() &&
            (combined.size() + items.size() > atk_chain::kMaxItems ||
             combinedBytes + bytes > atk_chain::kMaxTotalBytes)) {
            break;
        }

        Plan plan;
        plan.slot = slot;
        plan.itemOffset = combined.size();
        plan.itemCount = items.size();
        plan.spanMap = std::move(spanMap);
        if (!atk_chain::AppendCoalescedBatch(
                items.data(), items.size(), &combined)) {
            request.ok = false;
            if (request.kind == FiberIoRequest::Kind::Spans)
                request.spanOk.assign(request.spans.size(), false);
            if (request.kind == FiberIoRequest::Kind::Chains)
                request.chainResults.assign(request.chains.size(),
                                            atk_chain::Result{});
            request.kind = FiberIoRequest::Kind::None;
            consumedRequest = true;
            continue;
        }
        combinedBytes += bytes;
        if (request.kind == FiberIoRequest::Kind::Single) {
            singles.push_back(
                SingleKey{request.address, request.size, plan.itemOffset});
        }
        plans.push_back(std::move(plan));
    }

    if (combined.empty()) return consumedRequest || !plans.empty();

    std::vector<atk_chain::Result> results(combined.size());
    const bool transportOk = atk_chain::ReadBatch(
        combined.data(), combined.size(), results.data());
    if (!transportOk) {
        for (const Plan& plan : plans) {
            if (plan.slot->request.kind == FiberIoRequest::Kind::Single ||
                plan.slot->request.kind == FiberIoRequest::Kind::Spans) {
                ExecuteStandaloneRequest(*plan.slot);
            } else {
                FailFiberRequest(*plan.slot);
            }
        }
        return true;
    }

    for (const Plan& plan : plans) {
        FiberIoRequest& request = plan.slot->request;
        request.transportOk = transportOk;
        if (request.kind == FiberIoRequest::Kind::Single) {
            const atk_chain::Result& result =
                results[plan.itemOffset];
            request.ok = transportOk &&
                         result.status == atk_chain::kStatusOk &&
                         result.bytesRead == request.size;
            if (request.ok && plan.singleCopy) {
                std::memmove(request.output,
                             combined[plan.itemOffset].outputBuffer,
                             request.size);
            }
        } else if (request.kind == FiberIoRequest::Kind::Spans) {
            request.spanOk.assign(request.spans.size(), false);
            for (std::size_t i = 0; i < request.spans.size(); ++i) {
                if (plan.spanMap[i] == kNoItem) continue;
                const atk_chain::Result& result =
                    results[plan.itemOffset + plan.spanMap[i]];
                request.spanOk[i] =
                    transportOk && result.status == atk_chain::kStatusOk &&
                    result.bytesRead == request.spans[i].size;
            }
        } else if (request.kind == FiberIoRequest::Kind::Chains) {
            request.chainResults.assign(
                results.begin() +
                    static_cast<std::ptrdiff_t>(plan.itemOffset),
                results.begin() +
                    static_cast<std::ptrdiff_t>(
                        plan.itemOffset + plan.itemCount));
        }
        request.kind = FiberIoRequest::Kind::None;
    }
    return true;
}

thread_local bool g_in_cooperative_decode = false;

struct CooperativeThreadGuard {
    bool converted = false;
    bool previousInCooperative = false;

    explicit CooperativeThreadGuard(bool convertedThread)
        : converted(convertedThread),
          previousInCooperative(g_in_cooperative_decode) {
        g_in_cooperative_decode = true;
    }

    ~CooperativeThreadGuard() {
        g_current_fiber_slot = nullptr;
        g_in_cooperative_decode = previousInCooperative;
        if (converted && IsThreadAFiber()) ConvertFiberToThread();
    }

    CooperativeThreadGuard(const CooperativeThreadGuard&) = delete;
    CooperativeThreadGuard& operator=(const CooperativeThreadGuard&) =
        delete;
};

struct CooperativeFiberGuard {
    std::vector<FiberSlot>& slots;

    explicit CooperativeFiberGuard(std::vector<FiberSlot>& target)
        : slots(target) {}

    ~CooperativeFiberGuard() {
        for (FiberSlot& slot : slots) {
            if (slot.fiber) {
                DeleteFiber(slot.fiber);
                slot.fiber = nullptr;
            }
            if (slot.context) {
                slot.context->cache.io = nullptr;
                slot.context = nullptr;
            }
        }
    }

    CooperativeFiberGuard(const CooperativeFiberGuard&) = delete;
    CooperativeFiberGuard& operator=(const CooperativeFiberGuard&) = delete;
};

void CALLBACK CooperativeFiberProc(LPVOID parameter) {
    FiberSlot* slot = static_cast<FiberSlot*>(parameter);
    const DWORD fls = DecodeContextFlsIndex();
    if (fls == FLS_OUT_OF_INDEXES ||
        !FlsSetValue(fls, slot->context)) {
        slot->failed = true;
        slot->done = true;
        slot->YieldToScheduler();
    }
    for (;;) {
        const std::size_t task =
            slot->run->nextTask.fetch_add(1u, std::memory_order_relaxed);
        if (task >= slot->run->taskCount) {
            slot->done = true;
            slot->YieldToScheduler();
            continue;
        }
        try {
            slot->context->cache.ClearVolatile();
            (*slot->run->runTask)(task);
        } catch (...) {
            slot->failed = true;
        }
    }
}

void RunCooperativePositionDecodeImpl(
    std::size_t taskCount,
    const std::function<void(std::size_t)>& runTask) {
    if (!taskCount || !runTask) return;
    const DWORD fls = DecodeContextFlsIndex();
    if (taskCount == 1u || g_in_cooperative_decode ||
        fls == FLS_OUT_OF_INDEXES) {
        const bool nested = g_in_cooperative_decode;
        for (std::size_t i = 0; i < taskCount; ++i) {
            if (!nested) CurrentDecodeContext().cache.ClearVolatile();
            runTask(i);
        }
        return;
    }

    const bool converted = !IsThreadAFiber();
    LPVOID schedulerFiber = converted
        ? ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH)
        : GetCurrentFiber();
    if (!schedulerFiber) {
        for (std::size_t i = 0; i < taskCount; ++i) {
            CurrentDecodeContext().cache.ClearVolatile();
            runTask(i);
        }
        return;
    }

    CooperativeThreadGuard threadCleanup(converted);
    constexpr SIZE_T kFiberCommit = 128u * 1024u;
    constexpr SIZE_T kFiberReserve = 512u * 1024u;
    CooperativeRun run;
    run.runTask = &runTask;
    run.taskCount = taskCount;
    std::vector<FiberSlot> slots(
        (std::min)(taskCount, kMaxCooperativeFibers));
    CooperativeFiberGuard fiberCleanup(slots);
    auto& contexts = CooperativeDecodeContexts();
    std::size_t created = 0u;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        FiberSlot& slot = slots[i];
        slot.context = &contexts[i];
        slot.backend.slot = &slot;
        slot.context->cache.io = &slot.backend;
        slot.run = &run;
        slot.schedulerFiber = schedulerFiber;
        slot.fiber = CreateFiberEx(
            kFiberCommit, kFiberReserve, FIBER_FLAG_FLOAT_SWITCH,
            CooperativeFiberProc, &slot);
        if (!slot.fiber) {
            slot.context->cache.io = nullptr;
            slot.context = nullptr;
            break;
        }
        ++created;
    }
    if (created == 0u) {
        for (std::size_t i = 0; i < taskCount; ++i) {
            CurrentDecodeContext().cache.ClearVolatile();
            runTask(i);
        }
        return;
    }
    slots.resize(created);

    for (;;) {
        bool allDone = true;
        bool ranAny = false;
        const auto now = std::chrono::steady_clock::now();
        for (FiberSlot& slot : slots) {
            if (slot.done) continue;
            allDone = false;
            if (slot.request.kind == FiberIoRequest::Kind::Delay) {
                if (slot.request.readyAt > now) continue;
                slot.request.Reset();
            }
            if (slot.request.kind != FiberIoRequest::Kind::None) continue;
            if (slot.waitingMutex &&
                slot.waitingMutex->LockedByOtherFiber(&slot)) {
                continue;
            }
            g_current_fiber_slot = &slot;
            SwitchToFiber(slot.fiber);
            g_current_fiber_slot = nullptr;
            ranAny = true;
        }
        if (allDone) break;

        std::vector<FiberSlot*> pending;
        for (FiberSlot& slot : slots) {
            if (!slot.done &&
                slot.request.kind != FiberIoRequest::Kind::None &&
                slot.request.kind != FiberIoRequest::Kind::Delay) {
                pending.push_back(&slot);
            }
        }
        bool executed = false;
        if (!pending.empty()) {
            try {
                if (atk_chain::Available()) {
                    executed = ExecuteAtkWave(pending);
                } else {
                    for (FiberSlot* slot : pending)
                        ExecuteStandaloneRequest(*slot);
                    executed = true;
                }
            } catch (...) {
                for (FiberSlot* slot : pending) FailFiberRequest(*slot);
                executed = true;
            }
        }
        if (!ranAny && !executed) {
            auto earliestDelay =
                (std::chrono::steady_clock::time_point::max)();
            for (const FiberSlot& slot : slots) {
                if (!slot.done &&
                    slot.request.kind == FiberIoRequest::Kind::Delay) {
                    earliestDelay = (std::min)(earliestDelay,
                                               slot.request.readyAt);
                }
            }
            if (earliestDelay !=
                (std::chrono::steady_clock::time_point::max)()) {
                std::this_thread::sleep_until(earliestDelay);
            } else {
                Sleep(1u);
            }
        }
    }
}

bool ReadRootHandler(std::uint64_t c, std::uint8_t handler[4]) {
    if (!position_new::Ptr(c) || (c & 7)) return false;
    return ReadDecodeMemory(c + 0x240, handler, 4);
}

dfposition::Reader MakeSessionReader(int pid, std::uint64_t base,
                                  std::uint64_t identity, bool isCr3,
                                  std::uint64_t world) {
    ReadBlockCache* cache = &CurrentDecodeContext().cache;
    if (position_new::Ptr(base)) cache->PinModule(pid, base, identity, isCr3);
    dfposition::Reader reader;
    reader.fn = [=](dfposition::Address a, void* out, std::size_t n) -> bool {
        if (!SessionMatches(pid,base,identity,isCr3,world)) return false;
        if (!cache->Read(a, out, n)) return false;
        return SessionMatches(pid,base,identity,isCr3,world);
    };
    reader.invalidate = [cache]() { cache->ClearVolatile(); };
    reader.invalidateAll = [cache]() { cache->ClearAll(); };
    reader.prefetch = [=](const dfposition::ReadSpan* spans, std::size_t count) {
        if (!spans || !count) return;
        if (!SessionMatches(pid,base,identity,isCr3,world)) return;
        cache->Prefetch(spans, count);
    };
    reader.chainPrefetch = [=](const dfposition::ReadChain* chains, std::size_t count) {
        if (!chains || !count) return;
        if (!SessionMatches(pid,base,identity,isCr3,world)) return;
        cache->ChainPrefetch(chains, count);
        if (!SessionMatches(pid,base,identity,isCr3,world)) cache->ClearAll();
    };
    reader.pin = [cache](dfposition::Address address) {
        cache->PinBlock(address);
    };
    return reader;
}

bool ValidGameStateStructure(std::uint64_t c, std::uint64_t& arr, std::uint32_t& cnt) {
    arr = 0; cnt = 0;
    if (!position_new::Ptr(c) || (c & 7)) return false;
    std::uint8_t raw[12]{};
    if (!ReadDecodeMemory(c + 0x388, raw, sizeof(raw))) return false;
    std::memcpy(&arr, raw, sizeof(arr));
    std::memcpy(&cnt, raw + 8, sizeof(cnt));
    if (cnt > 4096u) return false;
    if (cnt > 0) {
        if (!position_new::Ptr(arr) || (arr & 7)) return false;
        std::uint64_t first = 0;
        if (!ReadDecodeMemory(arr, &first, sizeof(first))) return false;
        const auto ps = first & kPointerMask40;
        if (!position_new::Ptr(ps) || (ps & 7)) return false;
        std::uint32_t name_id = 0;
        if (!ReadDecodeMemory(ps + 0x1C, &name_id, sizeof(name_id))) return false;
    }
    return true;
}

bool ValidateProtectedKeyWithPlayers(std::uint64_t arr, std::uint32_t cnt, std::uint64_t key) {
    if (cnt == 0) return true;
    const auto ptr_ok = [](std::uint64_t c) {
        return c >= 0x10000ULL && c <= 0x7FFFFFFFFFFFULL && (c & 7) == 0;
    };
    const std::uint32_t scan = cnt < 64u ? cnt : 64u;
    for (std::uint32_t i = 0; i < scan; ++i) {
        std::uint64_t ps_raw = 0;
        if (!ReadDecodeMemory(arr + static_cast<std::uint64_t>(i) * 8ULL, &ps_raw, sizeof(ps_raw))) continue;
        const auto ps = ps_raw & kPointerMask40;
        if (!ptr_ok(ps)) continue;
        std::uint64_t pawn_raw = 0;
        if (!ReadDecodeMemory(ps + 0x3F8, &pawn_raw, sizeof(pawn_raw))) continue;
        const auto pawn_low = pawn_raw & kPointerMask40;
        const std::uint64_t pawn_cands[2] = {pawn_low, (pawn_low ^ key) & kPointerMask40};
        for (auto pawn : pawn_cands) {
            if (!ptr_ok(pawn)) continue;
            std::uint64_t root_raw = 0;
            if (!ReadDecodeMemory(pawn + 0x180, &root_raw, sizeof(root_raw))) continue;
            const auto root_low = root_raw & kPointerMask40;
            const std::uint64_t root_cands[2] = {root_low, (root_low ^ key) & kPointerMask40};
            for (auto root : root_cands) {
                if (!ptr_ok(root)) continue;
                std::uint64_t outer = 0;
                if (!ReadDecodeMemory(root + 0x10, &outer, sizeof(outer))) continue;
                if ((outer & kPointerMask40) != pawn) continue;
                std::uint8_t handler[4]{};
                if (ReadDecodeMemory(root + 0x240, handler, sizeof(handler))) return true;
            }
        }
    }
    return false;
}

// Fallback key derivation for matches where world+0x140 (GameState) stays
// plaintext: the local player's pawn+0x120 Controller is plaintext, while
// Controller+0x3F0 (APawn) is protected with the same XOR key as the actor
// components. XORing the two gives the 40-bit key directly.
std::uint64_t DiscoverKeyFromLocalController(std::uint64_t arr, std::uint32_t cnt) {
    if (!position_new::Ptr(arr) || cnt == 0) return 0;
    const std::uint32_t scan = cnt < 64u ? cnt : 64u;
    for (std::uint32_t i = 0; i < scan; ++i) {
        std::uint64_t ps_raw = 0;
        if (!ReadDecodeMemory(arr + static_cast<std::uint64_t>(i) * 8ULL, &ps_raw, sizeof(ps_raw))) continue;
        const auto ps = ps_raw & kPointerMask40;
        if (!position_new::Ptr(ps) || (ps & 7)) continue;
        std::uint64_t pawn_raw = 0;
        if (!ReadDecodeMemory(ps + 0x3F8, &pawn_raw, sizeof(pawn_raw))) continue;
        const auto pawn = pawn_raw & kPointerMask40;
        if (!position_new::Ptr(pawn) || (pawn & 7)) continue;
        std::uint64_t ctl_raw = 0;
        if (!ReadDecodeMemory(pawn + 0x120, &ctl_raw, sizeof(ctl_raw))) continue;
        const auto ctl = ctl_raw & kPointerMask40;
        if (!position_new::Ptr(ctl) || (ctl & 7)) continue;
        std::uint64_t apawn_raw = 0;
        if (!ReadDecodeMemory(ctl + 0x3F0, &apawn_raw, sizeof(apawn_raw))) continue;
        const auto apawn_low = apawn_raw & kPointerMask40;
        const auto key = (apawn_low ^ pawn) & kPointerMask40;
        if (!key) continue;
        if (((apawn_low ^ key) & kPointerMask40) != pawn) continue;
        if (ValidateProtectedKeyWithPlayers(arr, cnt, key)) return key;
    }
    return 0;
}

std::uint64_t DiscoverProtectedPointerKey(std::uint64_t world) {
    constexpr std::uint64_t kDefaultKey = position_current::ProtectedPointerXorKey;
    if (!position_new::Ptr(world)) return kDefaultKey;
    std::uint64_t plain_gs = 0, plain_arr = 0;
    std::uint32_t plain_cnt = 0;
    std::uint64_t seen[16]{};
    int seen_n = 0;
    for (int i = 0; i < 1024; ++i) {
        std::uint64_t raw = 0;
        if (!ReadDecodeMemoryLive(world + 0x140, &raw, sizeof(raw))) break;
        const auto low = raw & kPointerMask40;
        if (!plain_gs) {
            std::uint64_t arr = 0; std::uint32_t cnt = 0;
            if (ValidGameStateStructure(low, arr, cnt)) {
                plain_gs = low; plain_arr = arr; plain_cnt = cnt;
                if (const auto k = DiscoverKeyFromLocalController(plain_arr, plain_cnt)) return k;
            } else {
                const auto defcand = (low ^ kDefaultKey) & kPointerMask40;
                if (defcand != low && ValidGameStateStructure(defcand, arr, cnt) &&
                    (cnt == 0 || ValidateProtectedKeyWithPlayers(arr, cnt, kDefaultKey))) {
                    return kDefaultKey;
                }
            }
        }
        if (plain_gs && low != plain_gs) {
            bool known = false;
            for (int j = 0; j < seen_n; ++j) if (seen[j] == low) { known = true; break; }
            if (!known && seen_n < 16) seen[seen_n++] = low;
        }
        if (plain_gs && seen_n > 0) {
            for (int j = 0; j < seen_n; ++j) {
                const auto key = (plain_gs ^ seen[j]) & kPointerMask40;
                if (!key) continue;
                if (plain_cnt == 0 || ValidateProtectedKeyWithPlayers(plain_arr, plain_cnt, key)) {
                    return key;
                }
            }
        }
    }
    if (plain_gs) {
        if (const auto k = DiscoverKeyFromLocalController(plain_arr, plain_cnt)) return k;
    }
    return kDefaultKey;
}

// Initialize/refresh the ACE shadow context and obtain the YMM15_hi key via
// remote XState probing / driver thread snapshots, matching the 解密1203 collector flow.
void ReinitShadowPreservingKey(position_shadow::ShadowContext& shadow,
                               const dfposition::Reader& reader,
                               std::uint64_t base) {
    std::array<std::uint8_t, 16> old_key{};
    const bool had_key =
        shadow.valid && shadow.has_key && shadow.key_mac_ok;
    const std::uint64_t old_mac = shadow.mac_tag;
    const char* old_source = shadow.key_source;
    if (had_key) old_key = shadow.ymm15_key;
    const auto init_once = [&]() {
        CurrentDecodeContext().cache.ClearVolatile();
        shadow.Init(reader, base, nullptr);
    };
    init_once();
    // ACE writes MAC and anchor handle in separate steps; wait briefly for a
    // live non-zero anchor handle before accepting the generation.  Re-read
    // fresh every time so the settle loop does not keep seeing a cached block
    // that still contains anchor=0.
    for (int settle = 0;
         settle < 20 && shadow.valid && shadow.anchor_handle == 0; ++settle) {
        CooperativeDelay(std::chrono::milliseconds(2));
        init_once();
    }
    if (had_key && shadow.valid && shadow.mac_tag == old_mac) {
        shadow.SetKey(old_key, old_source);
    }
}

bool EnsureShadowKey(DecoderState& st, bool force = false) {
    if (!CurrentBuild()) return false;
    const auto clearLocalShadow = [&st]() {
        st.shadow = position_shadow::ShadowContext{};
        st.shadow_logged=false;
        st.shadow_init_attempted=false;
        st.last_shadow_init=0;
        st.last_shadow_check=0;
        st.key_probe_attempted=false;
        st.last_key_probe=0;
    };
    const std::uint64_t acquisitionEpoch =
        key_acquisition_epoch.load(std::memory_order_acquire);
    const auto acquisitionCurrent = [&]() -> bool {
        return key_acquisition_allowed.load(std::memory_order_acquire) &&
               key_acquisition_epoch.load(std::memory_order_acquire) ==
                   acquisitionEpoch;
    };
    const auto finishIfAllowed = [&]() -> bool {
        if (acquisitionCurrent()) return true;
        clearLocalShadow();
        return false;
    };
    if (!acquisitionCurrent()) {
        if (st.shadow.valid || st.shadow.has_key || st.shadow_logged)
            clearLocalShadow();
        st.shadow_epoch = acquisitionEpoch;
        return false;
    }
    if (st.shadow_epoch != acquisitionEpoch) {
        clearLocalShadow();
        st.shadow_epoch = acquisitionEpoch;
    }
    CurrentDecodeContext().cache.ClearVolatile();
    const int pid=st.pid;
    const auto base=st.base;
    const auto identity=st.identity;
    const bool isCr3=st.isCr3;
    const auto world=st.world;
    const auto reader=MakeSessionReader(pid,base,identity,isCr3,world);
    const ULONGLONG tick=GetTickCount64();
    bool check_current = !st.shadow.valid || force;
    if (!check_current) {
        const ULONGLONG interval = ShadowCheckIntervalMs();
        if (interval == 0 || tick - st.last_shadow_check >= interval) check_current = true;
    }
    bool local_stale = false;
    if (check_current) {
        st.last_shadow_check = tick;
        if (st.shadow.valid && st.shadow.IsCurrent(reader, base)) {
            if (st.shadow.has_key && st.shadow.key_mac_ok) {
                return finishIfAllowed();
            }
        } else {
            // Adopt the process-wide generation refreshed by another decode
            // context before re-initializing or probing on our own.
            position_shadow::ShadowContext candidate;
            bool have_candidate = false;
            {
                std::lock_guard<CooperativeMutex> lock(shared_shadow_mutex);
                if (acquisitionCurrent() &&
                    SharedMatches(shared_shadow, st, acquisitionEpoch) &&
                    shared_shadow.shadow.valid) {
                    candidate = shared_shadow.shadow;
                    have_candidate = true;
                }
            }
            bool adopted_current = false;
            if (have_candidate && acquisitionCurrent() &&
                candidate.IsCurrent(reader, base) && acquisitionCurrent()) {
                st.shadow = candidate;
                st.shadow_logged = true;
                st.shadow_init_attempted = true;
                st.key_probe_attempted = false;
                st.last_key_probe = 0;
                adopted_current = true;
                if (st.shadow.has_key && st.shadow.key_mac_ok) {
                    return finishIfAllowed();
                }
            }
            // Never return the old local key after a failed generation check:
            // it belongs to a superseded ACE generation.
            if (!adopted_current) local_stale = true;
        }
    }
    if (!local_stale && st.shadow.valid && st.shadow.has_key &&
        st.shadow.key_mac_ok) {
        return finishIfAllowed();
    }

    std::lock_guard<CooperativeMutex> lock(shared_shadow_mutex);
    if (!acquisitionCurrent()) {
        clearLocalShadow();
        return false;
    }
    if (shared_shadow.shadow_epoch != acquisitionEpoch) {
        shared_shadow = SharedShadowState{};
        shared_shadow.shadow_epoch = acquisitionEpoch;
    }
    st.last_shadow_check = tick;
    // Re-check under the lock: another thread may have refreshed the
    // generation or acquired the key while we waited.
    bool shared_current = false;
    if (SharedMatches(shared_shadow, st, acquisitionEpoch) &&
        shared_shadow.shadow.valid) {
        position_shadow::ShadowContext candidate = shared_shadow.shadow;
        if (candidate.IsCurrent(reader, base)) {
            shared_current = true;
            st.shadow = candidate;
            st.shadow_logged = true;
            st.shadow_init_attempted = true;
            st.last_shadow_init = shared_shadow.last_init;
            st.key_probe_attempted = false;
            st.last_key_probe = 0;
            if (st.shadow.has_key && st.shadow.key_mac_ok) {
                return finishIfAllowed();
            }
        }
    }
    const bool local_current =
        st.shadow.valid && st.shadow.IsCurrent(reader, base);
    if (!local_current) {
        const bool was = st.shadow.valid || shared_current;
        std::array<std::uint8_t, 16> shared_key{};
        const bool shared_had_key =
            shared_shadow.valid && shared_shadow.shadow.valid &&
            shared_shadow.shadow.has_key &&
            shared_shadow.shadow.key_mac_ok;
        const std::uint64_t shared_mac = shared_shadow.shadow.mac_tag;
        const char* shared_source = shared_shadow.shadow.key_source;
        if (shared_had_key) shared_key = shared_shadow.shadow.ymm15_key;
        ReinitShadowPreservingKey(st.shadow, reader, base);
        if (!acquisitionCurrent()) {
            clearLocalShadow();
            return false;
        }
        if (st.shadow.valid && !(st.shadow.has_key && st.shadow.key_mac_ok) &&
            shared_had_key && st.shadow.mac_tag == shared_mac) {
            st.shadow.SetKey(shared_key, shared_source);
        }
        st.shadow_init_attempted=true;
        st.last_shadow_init=tick;
        st.key_probe_attempted=false;
        st.last_key_probe=0;
        if (st.shadow.valid) {
            const bool same_gen = SameShadowGeneration(
                shared_shadow.last_generation, st.shadow);
            if ((was && !same_gen) || !st.shadow_logged) {
                LOG_INFO("位置",
                         "ACE 阴影上下文已建立：匿名基址=0x%llX R13=0x%llX "
                         "线程句柄=0x%llX MAC=0x%016llX 布局=%s 密钥=%s(%s)。",
                         (unsigned long long)st.shadow.anon_base,
                         (unsigned long long)st.shadow.manager_r13,
                         (unsigned long long)st.shadow.anchor_handle,
                         (unsigned long long)st.shadow.mac_tag,
                         st.shadow.layout.from_signature ? "签名识别" : "固定偏移",
                         st.shadow.has_key
                             ? (st.shadow.key_mac_ok ? "MAC 校验通过" : "MAC 校验失败")
                             : "无",
                         st.shadow.key_source);
                st.shadow_logged=true;
            }
            StoreSharedLocked(st, tick, acquisitionEpoch);
            if (!same_gen) {
                shared_shadow.last_generation = st.shadow;
                shared_shadow.last_probe_attempt = 0;
            }
        } else {
            if (was) {
                LOG_WARN("位置", "ACE 阴影代际已变化或当前不可用。");
            }
            if (!shared_shadow.last_init_fail_log ||
                tick - shared_shadow.last_init_fail_log >= 2000) {
                shared_shadow.last_init_fail_log = tick;
                std::uint64_t cb=0;
                reader(base+position_current::CallbackSlotRva,&cb,sizeof(cb));
                LOG_WARN("位置",
                         "ACE 阴影初始化失败：原因=%s 回调地址=0x%llX 槽位RVA=0x%llX。",
                         st.shadow.init_error ? st.shadow.init_error : "未知",
                         (unsigned long long)cb,
                         (unsigned long long)position_current::CallbackSlotRva);
            }
            StoreSharedLocked(st, tick, acquisitionEpoch);
            return false;
        }
    } else if (!shared_current) {
        // Local generation is still current (valid but missing the key):
        // publish it so other decode contexts do not duplicate the probe.
        if (!acquisitionCurrent()) {
            clearLocalShadow();
            return false;
        }
        const bool same_gen = SameShadowGeneration(
            shared_shadow.last_generation, st.shadow);
        StoreSharedLocked(
            st, st.last_shadow_init ? st.last_shadow_init : tick,
            acquisitionEpoch);
        if (!same_gen) {
            shared_shadow.last_generation = st.shadow;
            shared_shadow.last_probe_attempt = 0;
        }
    }
    if (!acquisitionCurrent()) {
        clearLocalShadow();
        return false;
    }
    if (!st.shadow.valid) return false;
    if (st.shadow.has_key && st.shadow.key_mac_ok) return finishIfAllowed();
    const ULONGLONG now=GetTickCount64();
    if (shared_shadow.last_probe_attempt &&
        now - shared_shadow.last_probe_attempt < 1000) return false;
    shared_shadow.last_probe_attempt = now;
    st.key_probe_attempted=true;
    st.last_key_probe=now;
    for (int generation_attempt = 0; generation_attempt < 2; ++generation_attempt) {
        if (!acquisitionCurrent()) break;
        if (!(st.shadow.has_key && st.shadow.key_mac_ok) && mem::UseAtk()) {
            auto tryCandidates = [&](const std::vector<atk_xstate::Candidate>& candidates,
                                     const atk_xstate::ProbeSummary& sum,
                                     const char* phase) -> bool {
                if (!acquisitionCurrent()) {
                    return false;
                }
                const char* phaseLabel =
                    std::strcmp(phase, "ept-probe") == 0 ? "EPT 探针" : "完整扫描";
                for (const auto& candidate : candidates) {
                    if (!acquisitionCurrent()) {
                        return false;
                    }
                    if (st.shadow.VerifyYmm15Mac(candidate.ymm15_hi)) {
                        const char* keySource =
                            std::strcmp(phase, "ept-probe") == 0
                                ? "远程 EPT 探针"
                                : "远程线程上下文";
                        st.shadow.SetKey(candidate.ymm15_hi, keySource);
                        LOG_DEBUG("位置",
                                  "线程上下文探测（%s）命中：请求成功=%d 页数=%u "
                                  "返回线程=%u 已扫描=%u 候选=%u 匹配线程=%u 来源=%u "
                                  "有效掩码=0x%X 传输错误=%u 协议状态=%u 内核状态=0x%08lX "
                                  "Win32 错误=%ld。",
                                  phaseLabel, sum.request_ok ? 1 : 0, sum.pages,
                                  sum.threads_returned, sum.threads_scanned,
                                  sum.candidate_count, candidate.thread_id,
                                  candidate.source, candidate.valid_mask,
                                  sum.transport_error, sum.wire_status,
                                  static_cast<unsigned long>(
                                      static_cast<std::uint32_t>(sum.kernel_ntstatus)),
                                  static_cast<long>(sum.win32_error));
                        return true;
                    }
                }
                if (!acquisitionCurrent()) {
                    return false;
                }
                LOG_DEBUG("位置",
                          "线程上下文探测（%s）完成：请求成功=%d 页数=%u 返回线程=%u "
                          "已扫描=%u 候选=%u 结果截断=%d 传输错误=%u 协议状态=%u "
                          "内核状态=0x%08lX Win32 错误=%ld 密钥=%s(%s)。",
                          phaseLabel, sum.request_ok ? 1 : 0, sum.pages,
                          sum.threads_returned, sum.threads_scanned,
                          sum.candidate_count, sum.truncated ? 1 : 0,
                          sum.transport_error, sum.wire_status,
                          static_cast<unsigned long>(
                              static_cast<std::uint32_t>(sum.kernel_ntstatus)),
                          static_cast<long>(sum.win32_error),
                          st.shadow.has_key
                              ? (st.shadow.key_mac_ok ? "MAC 校验通过" : "MAC 校验失败")
                              : "无",
                          st.shadow.key_source);
                return false;
            };
            std::vector<atk_xstate::Candidate> candidates;
            atk_xstate::ProbeSummary rsum{};
            bool matched = false;
            const std::uint32_t atkPid = static_cast<std::uint32_t>(pid);
            if (st.shadow.callback_entry != 0u) {
                std::vector<atk_xstate::Candidate> eptCandidates;
                atk_xstate::ProbeSummary eptSum{};
                const bool eptOk = atk_xstate::ProbeEpt(
                    atkPid, st.shadow.callback_entry, 50u,
                    atk_xstate::kMaxThreadsPerPage, &eptCandidates, &eptSum);
                if (eptOk) {
                    matched = tryCandidates(eptCandidates, eptSum, "ept-probe");
                } else if (eptSum.ept_probe) {
                    tryCandidates(eptCandidates, eptSum, "ept-probe");
                }
            }
            if (!matched) {
                if (!acquisitionCurrent()) break;
                if (atk_xstate::ProbeRunningOnly(atkPid,
                                                 atk_xstate::kMaxThreadsPerPage,
                                                 &candidates, &rsum)) {
                    matched = tryCandidates(candidates, rsum, "running-only");
                } else {
                    tryCandidates(candidates, rsum, "running-only");
                }
            }
            if (!matched) {
                if (!acquisitionCurrent()) break;
                std::vector<atk_xstate::Candidate> fullCandidates;
                atk_xstate::ProbeSummary fullSum{};
                if (atk_xstate::ProbeFullScan(atkPid,
                                              atk_xstate::kMaxThreadsPerPage,
                                              &fullCandidates, &fullSum)) {
                    matched = tryCandidates(fullCandidates, fullSum, "full-scan");
                } else {
                    tryCandidates(fullCandidates, fullSum, "full-scan");
                }
            }
            (void)matched;
        }
        if (!acquisitionCurrent()) break;
        CurrentDecodeContext().cache.ClearVolatile();
        if (!st.shadow.IsCurrent(reader, base)) {
            ReinitShadowPreservingKey(st.shadow, reader, base);
            if (st.shadow.valid) continue;
        }
        break;
    }
    if (!acquisitionCurrent()) {
        clearLocalShadow();
        return false;
    }
    st.last_key_probe = GetTickCount64();
    if (st.shadow.valid) {
        StoreSharedLocked(st, st.last_shadow_init, acquisitionEpoch);
        if (!SameShadowGeneration(shared_shadow.last_generation, st.shadow)) {
            shared_shadow.last_generation = st.shadow;
        }
    }
    if (st.shadow.has_key && st.shadow.key_mac_ok) {
        LOG_INFO("位置",
                 "已获取 ACE 阴影密钥：来源=%s 线程句柄=0x%llX MAC=0x%016llX。",
                 st.shadow.key_source,
                 (unsigned long long)st.shadow.anchor_handle,
                 (unsigned long long)st.shadow.mac_tag);
        return true;
    }
    return false;
}
}

void RunCooperativePositionDecode(
    std::size_t taskCount,
    const std::function<void(std::size_t)>& runTask) {
    RunCooperativePositionDecodeImpl(taskCount, runTask);
}

bool CurrentBuild() { return !开关.国际服 && !开关.台服; }
void SetKeyAcquisitionAllowed(bool allowed) {
    if (!allowed) {
        key_acquisition_allowed.store(false, std::memory_order_release);
        // 无阻塞失活：旧探针通过 epoch 自行中止，下一次允许获取时再在
        // shared_shadow_mutex 内丢弃旧代状态，避免场景更新线程等待长探针。
        key_acquisition_epoch.fetch_add(1, std::memory_order_acq_rel);
        position_capture::SetAcquisitionAllowed(false);
        return;
    }
    key_acquisition_allowed.store(true, std::memory_order_release);
    position_capture::SetAcquisitionAllowed(true);
}
bool KeyAcquisitionAllowed() {
    return key_acquisition_allowed.load(std::memory_order_acquire);
}
void SetWorld(std::uint64_t world) {
    const auto prev=active_world.exchange(world,std::memory_order_relaxed);
    if (prev!=world) {
        SetKeyAcquisitionAllowed(false);
        protected_ptr_key_world.store(0,std::memory_order_release);
        position_capture::OnWorldChanged(world);
    }
}
void SetWorldOrigin(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f && std::fabs(z) < 1.f) return;
    world_origin_x.store(x,std::memory_order_relaxed);
    world_origin_y.store(y,std::memory_order_relaxed);
    world_origin_z.store(z,std::memory_order_relaxed);
    world_origin_valid.store(true,std::memory_order_relaxed);
}
void ResetWorldOrigin() {
    world_origin_x.store(0.f, std::memory_order_relaxed);
    world_origin_y.store(0.f, std::memory_order_relaxed);
    world_origin_z.store(0.f, std::memory_order_relaxed);
    world_origin_valid.store(false, std::memory_order_relaxed);
}
bool WorldOrigin(float& x, float& y, float& z) {
    if (!world_origin_valid.load(std::memory_order_relaxed)) return false;
    x=world_origin_x.load(std::memory_order_relaxed);
    y=world_origin_y.load(std::memory_order_relaxed);
    z=world_origin_z.load(std::memory_order_relaxed);
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
}
bool WorldOrigin(float& x, float& y) {
    float z=0.f;
    return WorldOrigin(x,y,z);
}
int PositionEncryptionState() { return position_enc_state.load(std::memory_order_relaxed); }

std::uint64_t ProtectedPointerKey() {
    const auto world=active_world.load(std::memory_order_relaxed);
    const auto fallback=position_current::ProtectedPointerXorKey;
    if (!world) return fallback;
    const bool cached =
        protected_ptr_key_world.load(std::memory_order_acquire)==world;
    if (cached)
        return protected_ptr_key.load(std::memory_order_relaxed);
    const auto lookup=DecideProtectedPointerKeyLookup(
        world!=0,false,
        key_acquisition_allowed.load(std::memory_order_acquire));
    if (lookup==ProtectedPointerKeyLookup::Fallback) return fallback;
    std::lock_guard<CooperativeMutex> lock(protected_key_mutex);
    if (protected_ptr_key_world.load(std::memory_order_relaxed)==world)
        return protected_ptr_key.load(std::memory_order_relaxed);
    if (!key_acquisition_allowed.load(std::memory_order_acquire) ||
        active_world.load(std::memory_order_relaxed)!=world)
        return fallback;
    const auto key=DiscoverProtectedPointerKey(world);
    protected_ptr_key.store(key,std::memory_order_relaxed);
    protected_ptr_key_world.store(world,std::memory_order_release);
    protected_key_last_discovery.store(GetTickCount64(),std::memory_order_relaxed);
    if (PositionDiagEnabled()) {
        LOG_DEBUG("位置", "受保护指针密钥=0x%llX 世界地址=0x%llX。",
                  (unsigned long long)key,(unsigned long long)world);
    }
    return key;
}

void InvalidateProtectedPointerKey() {
    const auto now=GetTickCount64();
    const auto last=protected_key_last_discovery.load(std::memory_order_relaxed);
    if (now-last<1000) return;
    protected_ptr_key_world.store(0,std::memory_order_release);
}

std::uint64_t ResolveRootComponent(std::uint64_t actor, std::uint64_t raw) {
    if (!CurrentBuild()) return raw;
    CurrentDecodeContext().cache.ClearVolatile();
    const auto mask=game_positions::RootPointerMask;
    const auto low=raw & mask;
    if (!low) return 0;
    const auto pointer_ok=[](std::uint64_t c) {
        return position_new::Ptr(c) && (c & 7ULL) == 0ULL;
    };
    const auto handler_ok=[&](std::uint64_t c) -> PointerCheck {
        if (!pointer_ok(c)) return PointerCheck::Invalid;
        std::uint8_t handler[4]{};
        return ReadRootHandler(c,handler)
                   ? PointerCheck::Valid
                   : PointerCheck::ReadFailed;
    };
    const auto owner_ok=[&](std::uint64_t c) -> PointerCheck {
        if (!pointer_ok(c)) return PointerCheck::Invalid;
        std::uint64_t outer=0;
        if (!CurrentDecodeContext().cache.Read(
                c+0x10,&outer,sizeof(outer))) {
            return PointerCheck::ReadFailed;
        }
        return (outer & mask)==(actor & mask)
                   ? PointerCheck::Valid
                   : PointerCheck::Invalid;
    };
    std::uint64_t resolved=0, key=0;
    const PointerCheck low_owner=owner_ok(low);
    if (low_owner == PointerCheck::Valid) {
        resolved=low;
    } else if (low_owner == PointerCheck::Invalid) {
        key=ProtectedPointerKey();
        auto decoded=(low ^ key) & mask;
        const PointerCheck xor_owner =
            decoded != low ? owner_ok(decoded) : PointerCheck::Invalid;
        if (xor_owner == PointerCheck::Valid) {
            resolved=decoded;
        } else if (xor_owner == PointerCheck::Invalid) {
            const PointerCheck low_handler=handler_ok(low);
            PointerCheck xor_handler=PointerCheck::Invalid;
            if (low_handler == PointerCheck::Invalid && decoded != low) {
                xor_handler=handler_ok(decoded);
            }
            if (low_handler == PointerCheck::ReadFailed ||
                xor_handler == PointerCheck::ReadFailed) {
                // 瞬时读取失败不能当作“明文/密文不匹配”，否则会反复丢弃
                // 并重新探测密钥。
                return 0;
            }
            if (xor_handler == PointerCheck::Valid) resolved=decoded;
            else if (low_handler == PointerCheck::Valid) resolved=low;
            else {
            InvalidateProtectedPointerKey();
            const auto key2=ProtectedPointerKey();
            if (key2!=key) {
                key=key2;
                decoded=(low ^ key2) & mask;
                if (decoded!=low &&
                    (owner_ok(decoded) == PointerCheck::Valid ||
                     handler_ok(decoded) == PointerCheck::Valid)) resolved=decoded;
            }
            }
        }
    }
    if (PositionDiagEnabled() && (actor==GData::APawn || resolved==0)) {
        static thread_local auto last_diag=std::chrono::steady_clock::now()-std::chrono::seconds(9);
        const auto nowd=std::chrono::steady_clock::now();
        if (nowd-last_diag>=std::chrono::seconds(1)) {
            last_diag=nowd;
            std::uint8_t h[4]{};
            if (resolved) ReadDecodeMemory(resolved+0x240,h,sizeof(h));
            LOG_DEBUG("位置",
                      "根组件诊断：Actor=0x%llX 原始值=0x%llX 低40位=0x%llX "
                      "异或结果=0x%llX 密钥=0x%llX 低值所属有效=%d 解析结果=0x%llX "
                      "处理器=%02X%02X%02X%02X。",
                      (unsigned long long)actor,(unsigned long long)raw,(unsigned long long)low,
                      (unsigned long long)((low ^ key) & mask),(unsigned long long)key,
                      (int)low_owner,(unsigned long long)resolved,
                      h[0],h[1],h[2],h[3]);
        }
    }
    return resolved;
}

std::uint64_t RootComponent(std::uint64_t actor) {
    std::uint64_t root=0;
    if (!position_new::Ptr(actor) ||
        !ReadDecodeMemory(actor+Off.RootComponent,&root,sizeof(root))) return 0;
    return ResolveRootComponent(actor, root);
}

namespace {
// 2026-12-06: AActor::ReplicatedMovement at actor+0x9C,
// RepMovement.Location(EncVector) at +0x18 => actor+0xB4,
// EncHandler at +0xC0; index==0xFFFF / bEncrypted==0 means plaintext.
// GPCharacterMovementComponent at GPCharacter+0x1BE0,
// +0x1108 LastClientAckedLocation is the server-acked plaintext fallback.
constexpr std::uintptr_t kGPMovementFromActor = 0x1BE0ULL;
constexpr std::uintptr_t kLastClientAckedLocation = 0x1108ULL;
constexpr std::uintptr_t kRemoteLocationOffset = 0x1CD4ULL;

bool DecodePositionBlock(const std::uint8_t raw[16], float& x, float& y,
                         float& z) {
    const std::uint16_t index =
        static_cast<std::uint16_t>(raw[12] | (raw[13] << 8));
    const std::int8_t encrypted = static_cast<std::int8_t>(raw[14]);
    const bool plain = (index == 0xFFFF) || encrypted == 0;
    std::uint8_t decoded[16]{};
    if (plain) {
        std::memcpy(decoded, raw, sizeof(decoded));
    } else {
        position_20261105::Block in{};
        std::memcpy(in.data(), raw, sizeof(raw));
        const auto out =
            position_20261105::DecodeBackend3187660(in, index, index);
        std::memcpy(decoded, out.data(), sizeof(decoded));
    }
    std::memcpy(&x, decoded + 0, sizeof(x));
    std::memcpy(&y, decoded + 4, sizeof(y));
    std::memcpy(&z, decoded + 8, sizeof(z));
    return true;
}

bool ReadClientAckedLocationImpl(std::uint64_t actor, FVector& position) {
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - kGPMovementFromActor) return false;
    std::uint64_t movement=0;
    if (!ReadDecodeMemory(actor+kGPMovementFromActor,&movement,sizeof(movement))) return false;
    movement &= game_positions::RootPointerMask;
    if (movement < 0x10000 ||
        movement > 0x7FFFFFFFFFFFULL -
                       (kLastClientAckedLocation + sizeof(float) * 3u)) {
        return false;
    }
    float xyz[3]{};
    if (!ReadDecodeMemory(movement+kLastClientAckedLocation, xyz,
                          sizeof(xyz))) return false;
    const float x=xyz[0], y=xyz[1], z=xyz[2];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    if (std::fabs(x) > 2000000.f || std::fabs(y) > 2000000.f || std::fabs(z) > 200000.f) return false;
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f) return false;
    position=FVector(x,y,z);
    return true;
}

bool ReadCharacterMovementLocationImpl(std::uint64_t actor,
                                       FVector& position) {
    if (actor < 0x10000 ||
        actor > 0x7FFFFFFFFFFFULL - Off.CharacterMovement) {
        return false;
    }
    std::uint64_t movement = 0;
    if (!ReadDecodeMemory(actor + Off.CharacterMovement, &movement,
                          sizeof(movement))) {
        return false;
    }
    movement &= kPointerMask40;
    if (movement < 0x10000) return false;

    if (movement <= UINT64_MAX - Off.CharacterMovementLastUpdate - 16u) {
        std::uint8_t raw[16]{};
        if (ReadDecodeMemory(movement + Off.CharacterMovementLastUpdate,
                             raw, sizeof(raw))) {
            float x = 0.f, y = 0.f, z = 0.f;
            DecodePositionBlock(raw, x, y, z);
            if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
                std::fabs(x) < 1.0e6f && std::fabs(y) < 1.0e6f &&
                std::fabs(z) < 5.0e5f &&
                (std::fabs(x) >= 1.f || std::fabs(y) >= 1.f)) {
                position = FVector(x, y, z);
                return true;
            }
        }
    }

    if (movement <= UINT64_MAX - Off.CharacterMovementLocation - 12u) {
        float xyz[3]{};
        if (ReadDecodeMemory(movement + Off.CharacterMovementLocation, xyz,
                             sizeof(xyz))) {
            const float x = xyz[0], y = xyz[1], z = xyz[2];
            if (std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
                std::fabs(x) < 1.0e6f && std::fabs(y) < 1.0e6f &&
                std::fabs(z) < 5.0e5f &&
                (std::fabs(x) >= 1.f || std::fabs(y) >= 1.f)) {
                position = FVector(x, y, z);
                return true;
            }
        }
    }
    return false;
}

bool ReadRepMovementLocationImpl(std::uint64_t actor, FVector& position) {
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - 0xC8) return false;
    std::uint8_t raw[16]{};
    if (!ReadDecodeMemory(actor+0xB4, raw, sizeof(raw))) return false;
    float x=0.f,y=0.f,z=0.f;
    DecodePositionBlock(raw, x, y, z);
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f) return false;
    float ox,oy,oz;
    if (!WorldOrigin(ox,oy,oz)) return false;
    x-=ox; y-=oy; z-=oz;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    if (std::fabs(x) > 2000000.f || std::fabs(y) > 2000000.f || std::fabs(z) > 200000.f) return false;
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f) return false;
    position=FVector(x,y,z);
    return true;
}

bool ReadReplicatedLocationImpl(std::uint64_t actor, FVector& position) {
    if (ReadCharacterMovementLocationImpl(actor, position)) return true;
    if (ReadClientAckedLocationImpl(actor,position)) return true;
    if (ReadRepMovementLocationImpl(actor,position)) return true;
    if (actor < 0x10000 ||
        actor > 0x7FFFFFFFFFFFULL -
                    (kRemoteLocationOffset + sizeof(float) * 3u)) return false;
    float xyz[3]{};
    if (!ReadDecodeMemory(actor+kRemoteLocationOffset, xyz,
                          sizeof(xyz))) return false;
    const float x=xyz[0], y=xyz[1], z=xyz[2];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    if (std::fabs(x) > 200000.f || std::fabs(y) > 200000.f || std::fabs(z) > 50000.f) return false;
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f) return false;
    position=FVector(x,y,z);
    return true;
}
}

bool ReadRepMovementLocation(std::uint64_t actor, FVector& position) {
    return ReadRepMovementLocationImpl(actor,position);
}

bool ReadReplicatedLocation(std::uint64_t actor, FVector& position) {
    return ReadReplicatedLocationImpl(actor, position);
}

bool ReadMeshBounds(std::uint64_t component, FVector& position) {
    if (!position_new::Ptr(component)) return false;
    float xyz[3]{};
    if (!ReadDecodeMemory(component + 0x8F8, xyz, sizeof(xyz))) return false;
    const float x = xyz[0], y = xyz[1], z = xyz[2];
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
        std::fabs(x) >= 1.0e6f || std::fabs(y) >= 1.0e6f ||
        std::fabs(z) >= 5.0e5f ||
        (std::fabs(x) < 1.f && std::fabs(y) < 1.f)) {
        return false;
    }
    float ox = 0.f, oy = 0.f, oz = 0.f;
    WorldOrigin(ox, oy, oz);
    position = FVector(x - ox, y - oy, z - oz);
    return true;
}

// allowZeroXY: mesh ComponentToWorld may have X/Y zeroed by TenProtect while
// its Z still holds the component origin height. Accept that Z-only decode so
// the caller can pair it with fallback X/Y without shifting the skeleton.
static bool ReadComponentInternal(std::uint64_t component, FVector& position, bool allowZeroXY) {
    position=FVector(0,0,0);
    if (!CurrentBuild()) {
        const bool ok = mem::IsValidPointer(component) &&
            ReadDecodeMemory(component+Off.RelativeLocation,&position,
                             sizeof(position));
        if (ok) position_enc_state.store(1,std::memory_order_relaxed);
        return ok;
    }
    const auto world=active_world.load(std::memory_order_relaxed);
    DecoderState& state = CurrentDecodeContext().state;
    if (!state.decoder || state.pid!=DmaData::PID || state.base!=mem::Baseaddr ||
        state.world!=world || state.identity!=mem::ReaderIdentity() || state.isCr3!=mem::isCr3) {
        state.pid=DmaData::PID; state.base=mem::Baseaddr; state.world=world; state.identity=mem::ReaderIdentity();
        state.isCr3=mem::isCr3;
        state.shadow=position_shadow::ShadowContext{};
        state.shadow_logged=false;
        state.shadow_init_attempted=false;
        state.last_shadow_init=0;
        state.last_shadow_check=0;
        state.key_probe_attempted=false;
        state.last_key_probe=0;
        const auto pid=state.pid;
        const auto base=state.base;
        const auto identity=state.identity;
        const bool isCr3=state.isCr3;
        state.decoder=std::make_unique<game_positions::PositionReader>(
            MakeSessionReader(pid,base,identity,isCr3,world),
            state.base, &state.shadow);
    }
    // ATK 捕获是默认关闭的可选加速特性；只有 AFG_POSITION_CAPTURE=1 显式开启且
    // 缓存中有新鲜样本时，才使用游戏分发器已经解密的 FVector。未启用、未安装、
    // 未命中或样本过期时，继续走下方的本地 AES/shadow 解密与字段回退。
    if (position_capture::ReadComponentFromCapture(
            component, static_cast<std::uint32_t>(state.pid), state.base,
            state.world, position)) {
        const bool captured_xy_ok =
            std::isfinite(position.X) && std::isfinite(position.Y) &&
            std::isfinite(position.Z) &&
            (std::fabs(position.X) >= 1.f || std::fabs(position.Y) >= 1.f ||
             (allowZeroXY && std::fabs(position.Z) >= 1.f));
        if (captured_xy_ok) {
            position_enc_state.store(2, std::memory_order_relaxed);
            if (PositionCaptureVerifyEnabled()) {
                static thread_local auto last_verify =
                    std::chrono::steady_clock::now() -
                    std::chrono::seconds(9);
                const auto nowv = std::chrono::steady_clock::now();
                if (nowv - last_verify >= std::chrono::seconds(2)) {
                    last_verify = nowv;
                    EnsureShadowKey(state);
                    const auto ref = state.decoder->Decode(component);
                    const auto rxyz = ref.value.xyz();
                    if (ref.ok) {
                        const float dx = position.X - rxyz[0];
                        const float dy = position.Y - rxyz[1];
                        const float dz = position.Z - rxyz[2];
                        LOG_DEBUG("位置",
                                  "捕获结果校验：组件=0x%llX 捕获坐标=(%.2f,%.2f,%.2f) "
                                  "本地坐标=(%.2f,%.2f,%.2f) 差值=(%.3f,%.3f,%.3f) "
                                  "路径=%s。",
                                  (unsigned long long)component, position.X,
                                  position.Y, position.Z, rxyz[0], rxyz[1],
                                  rxyz[2], dx, dy, dz,
                                  ref.reason ? ref.reason : "未知");
                    } else {
                        LOG_DEBUG("位置",
                                  "捕获结果校验：组件=0x%llX 捕获坐标=(%.2f,%.2f,%.2f) "
                                  "本地解码失败=0 原因=%s。",
                                  (unsigned long long)component, position.X,
                                  position.Y, position.Z,
                                  ref.reason ? ref.reason : "未知");
                    }
                }
            }
            return true;
        }
        position = FVector(0, 0, 0);
    }
    EnsureShadowKey(state);
    auto decoded=state.decoder->Decode(component);
    // PositionReader::Decode already verified the shadow generation in the
    // same prefetch as its post-decode handler check; only revalidate/retry
    // here when the decode itself failed.
    if (state.shadow.valid && !decoded.ok) {
        const auto reader=MakeSessionReader(state.pid,state.base,state.identity,state.isCr3,state.world);
        // Generation check must observe live memory, not blocks cached by the
        // decode that just ran.  A single ACE key rotation can update the MAC
        // and anchor handle in two steps, so allow up to three refreshes
        // before rejecting this decode.
        for (int retry = 0; retry < 3; ++retry) {
            if (reader.invalidate) reader.invalidate();
            if (state.shadow.IsCurrent(reader,state.base)) break;
            // Reference DecodeRoot: refresh the shadow generation, retry, and
            // reject the result if the generation still moved mid-decode.
            EnsureShadowKey(state, true);
            decoded=state.decoder->Decode(component);
            if (reader.invalidate) reader.invalidate();
            if (!state.shadow.valid) break;
            if (state.shadow.IsCurrent(reader,state.base)) break;
            if (retry == 2) {
                state.shadow.ClearKey();
                state.shadow.valid=false;
                decoded.ok=false;
                decoded.reason="ACE key generation changed during decode";
            }
        }
    }
    if (decoded.reason && std::strstr(decoded.reason,"bank")) {
        static thread_local auto last_branch=std::chrono::steady_clock::now()-std::chrono::seconds(9);
        const auto nowb=std::chrono::steady_clock::now();
        if (nowb-last_branch>=std::chrono::seconds(2)) {
            last_branch=nowb;
            LOG_DEBUG("位置", "解码分支：组件=0x%llX 原因=%s 成功=%d。",
                      (unsigned long long)component,
                      decoded.reason ? decoded.reason : "未知",
                      (int)decoded.ok);
        }
    }
    const auto xyz=decoded.value.xyz();
    const bool decoded_xy_ok=decoded.ok && std::isfinite(xyz[0]) && std::isfinite(xyz[1]) &&
        std::isfinite(xyz[2]) &&
        (std::fabs(xyz[0]) >= 1.f || std::fabs(xyz[1]) >= 1.f ||
         (allowZeroXY && std::fabs(xyz[2]) >= 1.f));
    if (decoded_xy_ok) {
        if (std::strcmp(decoded.reason,"plaintext")!=0) position_enc_state.store(2,std::memory_order_relaxed);
        else if (position_enc_state.load(std::memory_order_relaxed)==0) position_enc_state.store(1,std::memory_order_relaxed);
        if (PositionDiagEnabled()) {
            static thread_local auto last_diag=std::chrono::steady_clock::now()-std::chrono::seconds(9);
            const auto nowd=std::chrono::steady_clock::now();
            if (nowd-last_diag>=std::chrono::seconds(1)) {
                last_diag=nowd;
                std::uint8_t h[4]{};
                ReadDecodeMemory(component+0x240,h,sizeof(h));
                LOG_DEBUG("位置",
                          "坐标解码诊断：组件=0x%llX 路径=%s 坐标=(%.2f,%.2f,%.2f) "
                          "已转换=%d 阴影类别=0x%X 阴影槽位=0x%llX 密钥步骤=%u "
                          "处理器=%02X%02X%02X%02X 阴影有效=%d MAC校验=%d 密钥来源=%s。",
                          (unsigned long long)component,
                          decoded.reason ? decoded.reason : "未知",
                          xyz[0],xyz[1],xyz[2],
                          (int)decoded.transformed,decoded.shadow_category,
                          (unsigned long long)decoded.shadow_slot,decoded.key_step,
                          h[0],h[1],h[2],h[3],(int)state.shadow.valid,
                          (int)state.shadow.key_mac_ok,
                          state.shadow.key_source ? state.shadow.key_source : "未知");
            }
        }
        position=FVector(xyz[0],xyz[1],xyz[2]);
        position_capture::NoteLocalFallback();
        return true;
    }
    std::uint64_t owner=0;
    if (ReadDecodeMemory(component+0xE8,&owner,sizeof(owner))) {
        owner &= game_positions::RootPointerMask;
        if (ReadRepMovementLocationImpl(owner,position)) {
            position_enc_state.store(2,std::memory_order_relaxed);
            position_capture::NoteLocalFallback();
            return true;
        }
    }
    static thread_local auto last_log=std::chrono::steady_clock::now()-std::chrono::seconds(5);
    const auto now=std::chrono::steady_clock::now();
    if (now-last_log>=std::chrono::seconds(5)) {
        LOG_WARN("位置",
                 "坐标组件解码失败：组件=0x%llX 原因=%s 成功=%d 密钥步骤=%u "
                 "故障地址=0x%llX。",
                 (unsigned long long)component,
                 decoded.reason ? decoded.reason : "未知",
                 (int)decoded.ok,decoded.key_step,decoded.error_address);
        last_log=now;
    }
    return false;
}

bool ReadComponent(std::uint64_t component, FVector& position) {
    return ReadComponentInternal(component, position, false);
}

bool ReadMeshComponent(std::uint64_t component, FVector& position) {
    return ReadComponentInternal(component, position, true);
}

bool ReadActor(std::uint64_t actor, FVector& position, int legacy_delta) {
    if (!position_new::Ptr(actor)) { position=FVector(0,0,0); return false; }
    const auto root=RootComponent(actor);
    if (!CurrentBuild() && legacy_delta) {
        position=FVector(0,0,0);
        return mem::IsValidPointer(root) &&
            ReadDecodeMemory(root+Off.RelativeLocation+legacy_delta,
                             &position,sizeof(position));
    }
    if (ReadComponent(root,position)) {
        if (std::isfinite(position.X) && std::isfinite(position.Y) && std::isfinite(position.Z) &&
            (std::fabs(position.X) >= 1.f || std::fabs(position.Y) >= 1.f)) {
            return true;
        }
    }
    return ReadReplicatedLocation(actor, position);
}
} // namespace GamePositions
