#include "Coordinates.h"
#include "CoordinateReader.hpp"
#include "CoordShadowProbe.hpp"
#include "../Memory/Atkf1Chain.h"
#include "../Memory/Atkf1ThreadXState.h"
#include "../Memory/Backend.h"
#include "../Update/Update.h"
#include <Windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <vector>

namespace GameCoordinates {
namespace {
bool CoordDiagEnabled() {
    static const bool enabled = []() {
        const char* v = std::getenv("AFG_COORD_DIAG");
        return v && v[0] && std::strcmp(v, "0") != 0;
    }();
    return enabled;
}
constexpr std::uint64_t kPointerMask40 = 0xFFFFFFFFFFULL;
std::mutex protected_key_mutex;
std::atomic<std::uint64_t> protected_ptr_key{coord_current::ProtectedPointerXorKey};
std::atomic<std::uint64_t> protected_ptr_key_world{0};
std::atomic<ULONGLONG> protected_key_last_discovery{0};
std::atomic<std::uint64_t> active_world{0};
std::atomic<float> world_origin_x{0.f}, world_origin_y{0.f}, world_origin_z{0.f};
std::atomic<bool> world_origin_valid{false};
std::atomic<int> coord_enc_state{0};   // 0 unknown 1 plaintext 2 encrypted
struct DecoderState {
    int pid=0;
    std::uint64_t base=0,world=0;
    std::uint64_t identity=0;
    bool isCr3=false;
    std::unique_ptr<game_coordinates::PositionReader> decoder;
    coord_shadow::ShadowContext shadow;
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

thread_local DecoderState state;

bool SessionMatches(int pid, std::uint64_t base, std::uint64_t identity,
                    bool isCr3, std::uint64_t world) {
    return pid==DmaData::PID && base==mem::Baseaddr && identity==mem::ReaderIdentity() &&
           isCr3==mem::isCr3 && world==active_world.load(std::memory_order_relaxed);
}

// Coordinate decoding reads many small fields from the same structures
// (root+0x220/+0x228/+0x240, the 0x2C0-byte bank/frame, shadow maps, ...).
// Over vt_hook every single-address read is one IOCTL, so fetch aligned 1 KiB
// blocks instead: one READ_BATCH IOCTL covers all fields of a structure. The
// cache is cleared at the start of every Decode/Resolve and by Watch::stable()
// before its ABA re-reads, so it never hides a live change.
//
// Session-static module blocks (backend binding + snapshot getter code) are
// pinned across volatile invalidations; Watch::stable() still clears and
// re-reads them live on every attempt, so pinning cannot mask a change.
constexpr std::uint64_t kReadBlockSize = 0x400ULL;
struct ReadBlock {
    std::uint64_t base = 0;
    bool pinned = false;
    std::array<std::uint8_t, kReadBlockSize> data{};
};
struct ExactSpan {
    std::uint64_t address = 0;
    std::vector<std::uint8_t> bytes;
};
struct ReadBlockCache {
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
        PinBlock(base + coord_current::BackendGlobalRva);
        PinBlock(base + coord_current::ExpectedBackendRva);
        PinBlock(base + coord_current::SnapshotAccessorSlotRva);
        PinBlock(base + coord_current::SnapshotAccessorRva);
        PinBlock(base + coord_current::DispatcherRva);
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
    // Resolve dependent pointer chains through the ATKF1 chain API in one
    // request and store each successful result as an exact span. Normal
    // Read()/Prefetch() callers then hit that span; Watch::stable() clears
    // them via invalidateAll() before its ABA re-reads.
    void ChainPrefetch(const dfcoord::ReadChain* chains, std::size_t count) {
        if (!chains || !count || !atkf1_chain::Available()) return;
        struct Pending {
            std::size_t offset = 0;
            std::size_t length = 0;
        };
        std::vector<Pending> pending;
        pending.reserve(count);
        std::vector<atkf1_chain::Item> items;
        items.reserve(count);
        std::size_t totalBytes = 0;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& chain = chains[i];
            if (!chain.finalLength || chain.finalLength > atkf1_chain::kMaxFinalBytes ||
                chain.hopCount > dfcoord::kMaxReadChainHops ||
                chain.base < 0x10000ULL) continue;
            if (totalBytes > atkf1_chain::kMaxTotalBytes - chain.finalLength) break;
            atkf1_chain::Item item{};
            item.baseAddress = chain.base;
            item.finalOffset = chain.finalOffset;
            item.flags = atkf1_chain::kFlagVirtual;
            item.hopCount = chain.hopCount;
            item.finalLength = static_cast<std::uint32_t>(chain.finalLength);
            for (std::uint32_t h = 0; h < chain.hopCount; ++h) {
                item.offsets[h] = chain.offsets[h];
            }
            items.push_back(item);
            pending.push_back(Pending{totalBytes, chain.finalLength});
            totalBytes += chain.finalLength;
        }
        if (items.empty()) return;
        std::vector<std::uint8_t> staging(totalBytes);
        for (std::size_t i = 0; i < items.size(); ++i) {
            items[i].outputBuffer = staging.data() + pending[i].offset;
        }
        std::vector<atkf1_chain::Result> results(items.size());
        if (!atkf1_chain::ReadBatch(items.data(), items.size(), results.data())) return;
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (results[i].status != atkf1_chain::kStatusOk ||
                results[i].bytesRead != items[i].finalLength) continue;
            StoreExact(results[i].resolvedAddress, staging.data() + pending[i].offset,
                       items[i].finalLength);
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
    // Fetch every missing 1 KiB block touched by `spans` in one scatter batch
    // (chunked to 64 items = driver max). Failed blocks are simply left
    // uncached so the normal Read() path retries them individually.
    void Prefetch(const dfcoord::ReadSpan* spans, std::size_t count) {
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
            mem::ReadBatchChecked(specs.data(), n, ok.data());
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
        if (size <= kReadBlockSize) {
            const std::uint8_t* exactBytes = nullptr;
            if (FindExact(address, size, &exactBytes)) {
                std::memcpy(out, exactBytes, size);
                return true;
            }
        }
        if (size > kReadBlockSize) return mem::Read(address, out, size);
        const std::uint64_t first = address & ~(kReadBlockSize - 1ULL);
        const std::uint64_t last = (address + size - 1ULL) & ~(kReadBlockSize - 1ULL);
        const std::uint64_t span = last - first + kReadBlockSize;
        if (first < 0x10000ULL || span > 4ULL * kReadBlockSize) {
            return mem::Read(address, out, size);
        }
        bool allCached = true;
        for (std::uint64_t b = first; b <= last; b += kReadBlockSize) {
            if (!Find(b)) { allCached = false; break; }
        }
        if (!allCached) {
            std::array<std::uint8_t, 4ULL * kReadBlockSize> tmp{};
            const std::size_t n = static_cast<std::size_t>(span);
            if (!mem::Read(first, tmp.data(), n)) {
                return mem::Read(address, out, size);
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
            if (!blk) return mem::Read(address, out, size);
            const std::size_t in = static_cast<std::size_t>(cur - b);
            const std::size_t take = (std::min)(size - off,
                static_cast<std::size_t>(kReadBlockSize - in));
            std::memcpy(static_cast<std::uint8_t*>(out) + off, blk->data.data() + in, take);
            off += take;
        }
        return true;
    }
};
thread_local ReadBlockCache g_read_cache;

bool ReadRootHandler(std::uint64_t c, std::uint8_t handler[4]) {
    if (!coord_new::Ptr(c) || (c & 7)) return false;
    return mem::Read(c + 0x240, handler, 4);
}

dfcoord::Reader MakeSessionReader(int pid, std::uint64_t base,
                                  std::uint64_t identity, bool isCr3,
                                  std::uint64_t world) {
    if (coord_new::Ptr(base)) g_read_cache.PinModule(pid, base, identity, isCr3);
    dfcoord::Reader reader;
    reader.fn = [=](dfcoord::Address a, void* out, std::size_t n) -> bool {
        if (!SessionMatches(pid,base,identity,isCr3,world)) return false;
        if (!g_read_cache.Read(a, out, n)) return false;
        return SessionMatches(pid,base,identity,isCr3,world);
    };
    reader.invalidate = []() { g_read_cache.ClearVolatile(); };
    reader.invalidateAll = []() { g_read_cache.ClearAll(); };
    reader.prefetch = [=](const dfcoord::ReadSpan* spans, std::size_t count) {
        if (!spans || !count) return;
        if (!SessionMatches(pid,base,identity,isCr3,world)) return;
        g_read_cache.Prefetch(spans, count);
    };
    reader.chainPrefetch = [=](const dfcoord::ReadChain* chains, std::size_t count) {
        if (!chains || !count) return;
        if (!SessionMatches(pid,base,identity,isCr3,world)) return;
        g_read_cache.ChainPrefetch(chains, count);
        if (!SessionMatches(pid,base,identity,isCr3,world)) g_read_cache.ClearAll();
    };
    reader.pin = [](dfcoord::Address address) { g_read_cache.PinBlock(address); };
    return reader;
}

bool ValidGameStateStructure(std::uint64_t c, std::uint64_t& arr, std::uint32_t& cnt) {
    arr = 0; cnt = 0;
    if (!coord_new::Ptr(c) || (c & 7)) return false;
    if (!mem::Read(c + 0x388, &arr, sizeof(arr)) ||
        !mem::Read(c + 0x390, &cnt, sizeof(cnt))) return false;
    if (cnt > 4096u) return false;
    if (cnt > 0) {
        if (!coord_new::Ptr(arr) || (arr & 7)) return false;
        std::uint64_t first = 0;
        if (!mem::Read(arr, &first, sizeof(first))) return false;
        const auto ps = first & kPointerMask40;
        if (!coord_new::Ptr(ps) || (ps & 7)) return false;
        std::uint32_t name_id = 0;
        if (!mem::Read(ps + 0x1C, &name_id, sizeof(name_id))) return false;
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
        if (!mem::Read(arr + static_cast<std::uint64_t>(i) * 8ULL, &ps_raw, sizeof(ps_raw))) continue;
        const auto ps = ps_raw & kPointerMask40;
        if (!ptr_ok(ps)) continue;
        std::uint64_t pawn_raw = 0;
        if (!mem::Read(ps + 0x3F8, &pawn_raw, sizeof(pawn_raw))) continue;
        const auto pawn_low = pawn_raw & kPointerMask40;
        const std::uint64_t pawn_cands[2] = {pawn_low, (pawn_low ^ key) & kPointerMask40};
        for (auto pawn : pawn_cands) {
            if (!ptr_ok(pawn)) continue;
            std::uint64_t root_raw = 0;
            if (!mem::Read(pawn + 0x180, &root_raw, sizeof(root_raw))) continue;
            const auto root_low = root_raw & kPointerMask40;
            const std::uint64_t root_cands[2] = {root_low, (root_low ^ key) & kPointerMask40};
            for (auto root : root_cands) {
                if (!ptr_ok(root)) continue;
                std::uint64_t outer = 0;
                if (!mem::Read(root + 0x10, &outer, sizeof(outer))) continue;
                if ((outer & kPointerMask40) != pawn) continue;
                std::uint8_t handler[4]{};
                if (mem::Read(root + 0x240, handler, sizeof(handler))) return true;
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
    if (!coord_new::Ptr(arr) || cnt == 0) return 0;
    const std::uint32_t scan = cnt < 64u ? cnt : 64u;
    for (std::uint32_t i = 0; i < scan; ++i) {
        std::uint64_t ps_raw = 0;
        if (!mem::Read(arr + static_cast<std::uint64_t>(i) * 8ULL, &ps_raw, sizeof(ps_raw))) continue;
        const auto ps = ps_raw & kPointerMask40;
        if (!coord_new::Ptr(ps) || (ps & 7)) continue;
        std::uint64_t pawn_raw = 0;
        if (!mem::Read(ps + 0x3F8, &pawn_raw, sizeof(pawn_raw))) continue;
        const auto pawn = pawn_raw & kPointerMask40;
        if (!coord_new::Ptr(pawn) || (pawn & 7)) continue;
        std::uint64_t ctl_raw = 0;
        if (!mem::Read(pawn + 0x120, &ctl_raw, sizeof(ctl_raw))) continue;
        const auto ctl = ctl_raw & kPointerMask40;
        if (!coord_new::Ptr(ctl) || (ctl & 7)) continue;
        std::uint64_t apawn_raw = 0;
        if (!mem::Read(ctl + 0x3F0, &apawn_raw, sizeof(apawn_raw))) continue;
        const auto apawn_low = apawn_raw & kPointerMask40;
        const auto key = (apawn_low ^ pawn) & kPointerMask40;
        if (!key) continue;
        if (((apawn_low ^ key) & kPointerMask40) != pawn) continue;
        if (ValidateProtectedKeyWithPlayers(arr, cnt, key)) return key;
    }
    return 0;
}

std::uint64_t DiscoverProtectedPointerKey(std::uint64_t world) {
    constexpr std::uint64_t kDefaultKey = coord_current::ProtectedPointerXorKey;
    if (!coord_new::Ptr(world)) return kDefaultKey;
    std::uint64_t plain_gs = 0, plain_arr = 0;
    std::uint32_t plain_cnt = 0;
    std::uint64_t seen[16]{};
    int seen_n = 0;
    for (int i = 0; i < 1024; ++i) {
        std::uint64_t raw = 0;
        if (!mem::Read(world + 0x140, &raw, sizeof(raw))) break;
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
bool EnsureShadowKey(DecoderState& st, bool force = false) {
    if (!CurrentBuild()) return false;
    g_read_cache.ClearVolatile();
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
    if (check_current) {
        st.last_shadow_check = tick;
        if (!st.shadow.valid || !st.shadow.IsCurrent(reader, base)) {
            const bool was=st.shadow.valid;
            st.shadow.Init(reader, base, nullptr);
            st.shadow_init_attempted=true;
            st.last_shadow_init=tick;
            st.key_probe_attempted=false;
            st.last_key_probe=0;
            if (st.shadow.valid) {
                if (was || !st.shadow_logged) {
                    fprintf(stderr,
                            "[ACE-shadow] valid=1 anon=0x%llX r13=0x%llX hThread=0x%llX mac=0x%016llX layout=%s key=%s(%s)\n",
                            (unsigned long long)st.shadow.anon_base,
                            (unsigned long long)st.shadow.manager_r13,
                            (unsigned long long)st.shadow.anchor_handle,
                            (unsigned long long)st.shadow.mac_tag,
                            st.shadow.layout.from_signature ? "signature" : "hardcoded",
                            st.shadow.has_key ? (st.shadow.key_mac_ok ? "mac-ok" : "mac-bad") : "none",
                            st.shadow.key_source);
                    st.shadow_logged=true;
                }
            } else {
                if (was) {
                    fprintf(stderr, "[ACE-shadow] generation changed/unavailable\n");
                }
                static thread_local ULONGLONG lastInitFailLog=0;
                if (!lastInitFailLog || tick-lastInitFailLog>=2000) {
                    lastInitFailLog=tick;
                    std::uint64_t cb=0;
                    reader(base+coord_current::CallbackSlotRva,&cb,sizeof(cb));
                    fprintf(stderr,
                            "[ACE-shadow] init failed reason=%s callback=0x%llX slotRva=0x%llX\n",
                            st.shadow.init_error ? st.shadow.init_error : "?",
                            (unsigned long long)cb,
                            (unsigned long long)coord_current::CallbackSlotRva);
                }
            }
        }
    }
    if (!st.shadow.valid) return false;
    if (st.shadow.has_key && st.shadow.key_mac_ok) return true;
    const ULONGLONG now=GetTickCount64();
    if (st.key_probe_attempted && now-st.last_key_probe < 1000) return false;
    st.key_probe_attempted=true;
    st.last_key_probe=now;
    for (int generation_attempt = 0; generation_attempt < 2; ++generation_attempt) {
        if (!(st.shadow.has_key && st.shadow.key_mac_ok) && mem::UseAtkf1()) {
            std::vector<atkf1_xstate::Candidate> candidates;
            atkf1_xstate::ProbeSummary rsum{};
            const bool remote_ok = atkf1_xstate::Probe(
                static_cast<std::uint32_t>(pid), st.shadow.anchor_handle,
                atkf1_xstate::kMaxCandidates, &candidates, &rsum);
            DWORD matched_tid = 0;
            std::uint32_t matched_flags = 0;
            if (remote_ok) {
                for (const auto& candidate : candidates) {
                    if (st.shadow.VerifyYmm15Mac(candidate.ymm15_hi)) {
                        st.shadow.SetKey(candidate.ymm15_hi, "remote-xstate");
                        matched_tid = candidate.thread_id;
                        matched_flags = candidate.flags;
                        break;
                    }
                }
            }
            fprintf(stderr,
                    "[ACE-shadow] remote XState probe: ok=%d candidates=%u matched_tid=%lu flags=0x%X win32=%ld key=%s(%s)\n",
                    remote_ok?1:0, rsum.candidate_count, matched_tid, matched_flags,
                    static_cast<long>(rsum.win32_error),
                    st.shadow.has_key ? (st.shadow.key_mac_ok ? "mac-ok" : "mac-bad") : "none",
                    st.shadow.key_source);
        }
        if (!st.shadow.IsCurrent(reader, base)) {
            st.shadow.Init(reader, base, nullptr);
            if (st.shadow.valid) continue;
        }
        if (!(st.shadow.has_key && st.shadow.key_mac_ok) && mem::SupportsThreadSnapshot()) {
            const auto dprobe=game_coordinates::ProbeDriverThreadSnapshots(
                static_cast<DWORD>(pid), reader, base, st.shadow,
                [](DWORD tid, HANDLE th, CL_THREAD_SNAPSHOT& snap, DWORD* err) {
                    return mem::QueryThreadSnapshot(tid, th, &snap, sizeof(snap), err);
                });
            fprintf(stderr,
                    "[ACE-shadow] driver XState probe: threads=%u ioctl_ok=%u records=%u matched_tid=%lu source=%s status=0x%08X win32=%lu gen_changed=%d\n",
                    dprobe.threads_total, dprobe.ioctl_ok, dprobe.records_seen,
                    dprobe.matched_tid, dprobe.matched_source ? dprobe.matched_source : "",
                    (unsigned)dprobe.last_status, dprobe.last_win32_err,
                    dprobe.generation_changed ? 1 : 0);
            if (dprobe.generation_changed) {
                st.shadow.Init(reader, base, nullptr);
                if (st.shadow.valid) continue;
            }
        }
        if (!st.shadow.IsCurrent(reader, base)) {
            st.shadow.Init(reader, base, nullptr);
            if (st.shadow.valid) continue;
        }
        break;
    }
    st.last_key_probe = GetTickCount64();
    if (st.shadow.has_key && st.shadow.key_mac_ok) {
        fprintf(stderr, "[ACE-shadow] key acquired source=%s hThread=0x%llX mac=0x%016llX\n",
                st.shadow.key_source,
                (unsigned long long)st.shadow.anchor_handle,
                (unsigned long long)st.shadow.mac_tag);
        return true;
    }
    return false;
}
}
bool CurrentBuild() { return !开关.国际服 && !开关.台服; }
void SetWorld(std::uint64_t world) {
    const auto prev=active_world.exchange(world,std::memory_order_relaxed);
    if (prev!=world) protected_ptr_key_world.store(0,std::memory_order_release);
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
int CoordEncryptionState() { return coord_enc_state.load(std::memory_order_relaxed); }

std::uint64_t ProtectedPointerKey() {
    const auto world=active_world.load(std::memory_order_relaxed);
    if (!world) return coord_current::ProtectedPointerXorKey;
    if (protected_ptr_key_world.load(std::memory_order_acquire)==world)
        return protected_ptr_key.load(std::memory_order_relaxed);
    std::lock_guard<std::mutex> lock(protected_key_mutex);
    if (protected_ptr_key_world.load(std::memory_order_relaxed)==world)
        return protected_ptr_key.load(std::memory_order_relaxed);
    const auto key=DiscoverProtectedPointerKey(world);
    protected_ptr_key.store(key,std::memory_order_relaxed);
    protected_ptr_key_world.store(world,std::memory_order_release);
    protected_key_last_discovery.store(GetTickCount64(),std::memory_order_relaxed);
    if (CoordDiagEnabled()) {
        fprintf(stderr,"[Coord1203] protected pointer key=0x%llX world=0x%llX\n",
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
    g_read_cache.ClearVolatile();
    const auto mask=game_coordinates::RootPointerMask;
    const auto low=raw & mask;
    const auto handler_ok=[&](std::uint64_t c) {
        std::uint8_t handler[4]{};
        return ReadRootHandler(c,handler);
    };
    const auto owner_ok=[&](std::uint64_t c) {
        std::uint8_t handler[4]{};
        if (!ReadRootHandler(c,handler)) return false;
        std::uint64_t outer=0;
        if (!g_read_cache.Read(c+0x10,&outer,sizeof(outer))) return false;
        return (outer & mask)==(actor & mask);
    };
    std::uint64_t resolved=0, key=0;
    bool low_owner=owner_ok(low);
    if (low_owner) {
        resolved=low;
    } else {
        key=ProtectedPointerKey();
        auto decoded=(low ^ key) & mask;
        bool xor_owner=(decoded!=low) && owner_ok(decoded);
        bool low_handler=false, xor_handler=false;
        if (!xor_owner) {
            low_handler=handler_ok(low);
            xor_handler=(!low_handler && decoded!=low) && handler_ok(decoded);
        }
        if (xor_owner || xor_handler) resolved=decoded;
        else if (low_handler) resolved=low;
        else {
            InvalidateProtectedPointerKey();
            const auto key2=ProtectedPointerKey();
            if (key2!=key) {
                key=key2;
                decoded=(low ^ key2) & mask;
                if (decoded!=low && (owner_ok(decoded) || handler_ok(decoded))) resolved=decoded;
            }
        }
    }
    if (CoordDiagEnabled() && (actor==GData::APawn || resolved==0)) {
        static thread_local auto last_diag=std::chrono::steady_clock::now()-std::chrono::seconds(9);
        const auto nowd=std::chrono::steady_clock::now();
        if (nowd-last_diag>=std::chrono::seconds(1)) {
            last_diag=nowd;
            if (!key) key=ProtectedPointerKey();
            std::uint8_t h[4]{};
            if (resolved) mem::Read(resolved+0x240,h,sizeof(h));
            printf("[COORD-DIAG] root actor=0x%llX raw=0x%llX low=0x%llX xor=0x%llX key=0x%llX ownerLow=%d resolved=0x%llX h=%02X%02X%02X%02X\n",
                (unsigned long long)actor,(unsigned long long)raw,(unsigned long long)low,
                (unsigned long long)((low ^ key) & mask),(unsigned long long)key,
                (int)low_owner,(unsigned long long)resolved,h[0],h[1],h[2],h[3]);
        }
    }
    return resolved;
}

std::uint64_t RootComponent(std::uint64_t actor) {
    std::uint64_t root=0;
    if (!coord_new::Ptr(actor) || !mem::Read(actor+Off.RootComponent,&root,sizeof(root))) return 0;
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

bool ReadClientAckedLocationImpl(std::uint64_t actor, FVector& position) {
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - kGPMovementFromActor) return false;
    std::uint64_t movement=0;
    if (!mem::Read(actor+kGPMovementFromActor,&movement,sizeof(movement))) return false;
    movement &= game_coordinates::RootPointerMask;
    if (movement < 0x10000 || movement > 0x7FFFFFFFFFFFULL - kLastClientAckedLocation) return false;
    float x=0.f,y=0.f,z=0.f;
    if (!mem::Read(movement+kLastClientAckedLocation,&x,sizeof(x)) ||
        !mem::Read(movement+kLastClientAckedLocation+4,&y,sizeof(y)) ||
        !mem::Read(movement+kLastClientAckedLocation+8,&z,sizeof(z))) return false;
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
    if (std::fabs(x) > 2000000.f || std::fabs(y) > 2000000.f || std::fabs(z) > 200000.f) return false;
    if (std::fabs(x) < 1.f && std::fabs(y) < 1.f) return false;
    position=FVector(x,y,z);
    return true;
}

bool ReadRepMovementLocationImpl(std::uint64_t actor, FVector& position) {
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - 0xC8) return false;
    std::uint8_t raw[16]{};
    if (!mem::Read(actor+0xB4, raw, sizeof(raw))) return false;
    const std::uint16_t index=std::uint16_t(raw[12] | (raw[13] << 8));
    const std::int8_t encrypted=std::int8_t(raw[14]);
    const bool plain=(index==0xFFFF) || encrypted==0;
    std::uint8_t decoded[16]{};
    if (plain) {
        std::memcpy(decoded,raw,sizeof(decoded));
    } else {
        coord_20261105::Block in{};
        std::memcpy(in.data(),raw,sizeof(raw));
        const auto out=coord_20261105::DecodeBackend3187660(in,index,index);
        std::memcpy(decoded,out.data(),sizeof(decoded));
    }
    float x,y,z;
    std::memcpy(&x,decoded+0,4);
    std::memcpy(&y,decoded+4,4);
    std::memcpy(&z,decoded+8,4);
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

bool ReadReplicatedLocation(std::uint64_t actor, FVector& position) {
    const auto root=RootComponent(actor);
    if (root && ReadComponent(root,position)) {
        const bool ok=std::isfinite(position.X)&&std::isfinite(position.Y)&&std::isfinite(position.Z)&&
            std::fabs(position.X)<1.0e6f&&std::fabs(position.Y)<1.0e6f&&
            (std::fabs(position.X)>=1.f||std::fabs(position.Y)>=1.f);
        if (ok) return true;
    }
    if (ReadClientAckedLocationImpl(actor,position)) return true;
    if (ReadRepMovementLocationImpl(actor,position)) return true;
    if (actor < 0x10000 || actor > 0x7FFFFFFFFFFFULL - 0x1CE0) return false;
    constexpr std::uintptr_t kRemoteLoc = 0x1CD4ULL;
    const float x=mem::ReadEx<float>(actor+kRemoteLoc);
    const float y=mem::ReadEx<float>(actor+kRemoteLoc+4);
    const float z=mem::ReadEx<float>(actor+kRemoteLoc+8);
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

// allowZeroXY: mesh ComponentToWorld may have X/Y zeroed by TenProtect while
// its Z still holds the component origin height. Accept that Z-only decode so
// the caller can pair it with fallback X/Y without shifting the skeleton.
static bool ReadComponentInternal(std::uint64_t component, FVector& position, bool allowZeroXY) {
    position=FVector(0,0,0);
    if (!CurrentBuild()) {
        const bool ok = mem::IsValidPointer(component) &&
            mem::Read(component+Off.RelativeLocation,&position,sizeof(position));
        if (ok) coord_enc_state.store(1,std::memory_order_relaxed);
        return ok;
    }
    const auto world=active_world.load(std::memory_order_relaxed);
    if (!state.decoder || state.pid!=DmaData::PID || state.base!=mem::Baseaddr ||
        state.world!=world || state.identity!=mem::ReaderIdentity() || state.isCr3!=mem::isCr3) {
        state.pid=DmaData::PID; state.base=mem::Baseaddr; state.world=world; state.identity=mem::ReaderIdentity();
        state.isCr3=mem::isCr3;
        state.shadow=coord_shadow::ShadowContext{};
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
        state.decoder=std::make_unique<game_coordinates::PositionReader>(
            MakeSessionReader(pid,base,identity,isCr3,world),
            state.base, &state.shadow);
    }
    EnsureShadowKey(state);
    auto decoded=state.decoder->Decode(component);
    // PositionReader::Decode already verified the shadow generation in the
    // same prefetch as its post-decode handler check; only revalidate/retry
    // here when the decode itself failed.
    if (state.shadow.valid && !decoded.ok) {
        const auto reader=MakeSessionReader(state.pid,state.base,state.identity,state.isCr3,state.world);
        // Generation check must observe live memory, not blocks cached by the
        // decode that just ran.
        if (reader.invalidate) reader.invalidate();
        if (!state.shadow.IsCurrent(reader,state.base)) {
            // Reference DecodeRoot: refresh the shadow generation, retry once,
            // and reject the result if the generation still moved mid-decode.
            EnsureShadowKey(state, true);
            decoded=state.decoder->Decode(component);
            if (reader.invalidate) reader.invalidate();
            if (state.shadow.valid && !state.shadow.IsCurrent(reader,state.base)) {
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
            printf("[COORD-BRANCH] component=0x%llX reason=%s ok=%d\n",
                (unsigned long long)component,decoded.reason,(int)decoded.ok);
        }
    }
    const auto xyz=decoded.value.xyz();
    const bool decoded_xy_ok=decoded.ok && std::isfinite(xyz[0]) && std::isfinite(xyz[1]) &&
        std::isfinite(xyz[2]) &&
        (std::fabs(xyz[0]) >= 1.f || std::fabs(xyz[1]) >= 1.f ||
         (allowZeroXY && std::fabs(xyz[2]) >= 1.f));
    if (decoded_xy_ok) {
        if (std::strcmp(decoded.reason,"plaintext")!=0) coord_enc_state.store(2,std::memory_order_relaxed);
        else if (coord_enc_state.load(std::memory_order_relaxed)==0) coord_enc_state.store(1,std::memory_order_relaxed);
        if (CoordDiagEnabled()) {
            static thread_local auto last_diag=std::chrono::steady_clock::now()-std::chrono::seconds(9);
            const auto nowd=std::chrono::steady_clock::now();
            if (nowd-last_diag>=std::chrono::seconds(1)) {
                last_diag=nowd;
                std::uint8_t h[4]{};
                mem::Read(component+0x240,h,sizeof(h));
                printf("[COORD-DIAG] decode component=0x%llX route=%s xyz=(%.2f,%.2f,%.2f) transformed=%d shadow_cat=0x%X shadow_slot=0x%llX key_step=%u h=%02X%02X%02X%02X shadow_valid=%d key_mac_ok=%d key_src=%s\n",
                    (unsigned long long)component,decoded.reason,xyz[0],xyz[1],xyz[2],
                    (int)decoded.transformed,decoded.shadow_category,
                    (unsigned long long)decoded.shadow_slot,decoded.key_step,
                    h[0],h[1],h[2],h[3],(int)state.shadow.valid,
                    (int)state.shadow.key_mac_ok,state.shadow.key_source);
            }
        }
        position=FVector(xyz[0],xyz[1],xyz[2]);
        return true;
    }
    std::uint64_t owner=0;
    if (mem::Read(component+0xE8,&owner,sizeof(owner))) {
        owner &= game_coordinates::RootPointerMask;
        if (ReadRepMovementLocationImpl(owner,position)) {
            coord_enc_state.store(2,std::memory_order_relaxed);
            return true;
        }
    }
    static thread_local auto last_log=std::chrono::steady_clock::now()-std::chrono::seconds(5);
    const auto now=std::chrono::steady_clock::now();
    if (now-last_log>=std::chrono::seconds(5)) {
        printf("[Coord1203] component=0x%llX decode=%s ok=%d key_step=%u fault=0x%llX\n",
            component,decoded.reason,(int)decoded.ok,decoded.key_step,decoded.error_address);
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
    if (!coord_new::Ptr(actor)) { position=FVector(0,0,0); return false; }
    const auto root=RootComponent(actor);
    if (!CurrentBuild() && legacy_delta) {
        position=FVector(0,0,0);
        return mem::IsValidPointer(root) &&
            mem::Read(root+Off.RelativeLocation+legacy_delta,&position,sizeof(position));
    }
    if (ReadComponent(root,position)) {
        if (std::isfinite(position.X) && std::isfinite(position.Y) && std::isfinite(position.Z) &&
            (std::fabs(position.X) >= 1.f || std::fabs(position.Y) >= 1.f)) {
            return true;
        }
    }
    return ReadReplicatedLocation(actor, position);
}
} // namespace GameCoordinates
