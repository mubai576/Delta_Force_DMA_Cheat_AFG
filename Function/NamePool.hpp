#pragma once

// Reader-only NamePool resolution. No Windows/DMA dependency is needed by tests.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace name_pool {
using Address = std::uint64_t;
using Clock = std::chrono::steady_clock;
// A true result MUST mean that every requested byte was read.
using Reader = std::function<bool(Address, void*, std::size_t)>;
using Decrypt = std::function<void(unsigned int, unsigned char*)>;
using Logger = std::function<void(const std::string&)>;

struct Context {
    Address base = 0;
    std::uint32_t pid = 0;
    Address hintRva = 0;
    Address version = 0; // Caller-selected build/region identity.
    Address readerIdentity = 0; // Invalidate on a DMA/session handle replacement too.

    bool operator==(const Context& rhs) const {
        return base == rhs.base && pid == rhs.pid && hintRva == rhs.hintRva &&
            version == rhs.version && readerIdentity == rhs.readerIdentity;
    }
};

class Resolver {
public:
    // Deliberately separate from the legacy externally cleared std::map.
    void ClearCache() {
        std::lock_guard<std::mutex> lock(mutex_);
        names_.clear();
        failures_.clear();
    }

    std::string Resolve(const Context& context, int index, const Reader& read,
        const Decrypt& decrypt, const Logger& log, Clock::time_point now = Clock::now()) {
        const auto resolveStarted = Clock::now();
        std::lock_guard<std::mutex> lock(mutex_);
        if (!(context_ == context)) Reset(context);
        if (index < 0 || !read || !decrypt || !context.pid || !ValidRange(context.base, 1)) {
            Diagnose(log, now, "invalid context or negative name ID; returning None");
            return "None";
        }

        // Check PE build identity before using any cached name. Failed metadata reads
        // also fail closed and are retried, rather than serving another build's cache.
        if (!haveImage_ || now >= nextImageCheck_) {
            if (now < nextImageCheck_) return "None";
            Image image;
            if (!ReadImage(read, image)) {
                InvalidatePool();
                haveImage_ = false;
                nextImageCheck_ = now + std::chrono::seconds(1);
                Diagnose(log, now, "PE headers/sections unreadable or invalid; retrying in 1s");
                return "None";
            }
            if (!haveImage_ || !(image == image_)) {
                image_ = image;
                haveImage_ = true;
                InvalidatePool();
                RestartScan();
                nextHintCheck_ = Clock::time_point{};
            }
            nextImageCheck_ = now + std::chrono::seconds(5);
        }

        if (pool_ && now >= nextPoolCheck_) {
            if (!ValidatePool(read, decrypt, pool_)) {
                InvalidatePool();
                RestartScan();
                Diagnose(log, now, "validated pool lost its None entry; clearing cache and resolving again");
            }
            nextPoolCheck_ = now + std::chrono::seconds(2);
        }
        if (!pool_) {
            if (now >= nextHintCheck_) {
                nextHintCheck_ = now + std::chrono::seconds(5);
                if (context_.hintRva && context_.hintRva < image_.size &&
                    ValidatePool(read, decrypt, context_.base + context_.hintRva)) {
                    Adopt(context_.base + context_.hintRva, log, now, "validated offset");
                }
            }
            if (!pool_ && now >= nextScan_) {
                ScanSlice(read, decrypt, log, now + (Clock::now() - resolveStarted));
            }
            if (!pool_) {
                Diagnose(log, now, scanFinished_
                    ? "NamePool unresolved: signature/None validation failed (layout requires blocks+8, ID>>18, header>>6, narrow names); scan retry in 10s"
                    : "NamePool unresolved: scanning executable PE sections in bounded slices; unsupported layout returns None");
                return "None";
            }
        }

        const auto found = names_.find(index);
        if (found != names_.end()) return found->second;
        const auto failed = failures_.find(index);
        if (failed != failures_.end()) {
            if (now < failed->second) return "None";
            failures_.erase(failed);
        }
        std::string name;
        const char* reason = nullptr;
        if (!ReadName(read, decrypt, pool_, static_cast<std::uint32_t>(index), name, reason)) {
            if (failures_.size() >= 4096) failures_.clear();
            failures_[index] = now + std::chrono::milliseconds(500);
            char message[256];
            std::snprintf(message, sizeof(message), "entry %d failed: %s; not cached as a name, retry after 500ms",
                index, reason ? reason : "read/decode error");
            Diagnose(log, now, message);
            return "None";
        }
        if (names_.size() >= 65536) names_.clear();
        failures_.erase(index);
        names_.emplace(index, name);
        return name;
    }

private:
    struct Section {
        std::uint32_t rva = 0;
        std::uint32_t size = 0;
        bool operator==(const Section& other) const { return rva == other.rva && size == other.size; }
    };
    struct Image {
        std::uint32_t timestamp = 0;
        std::uint32_t size = 0;
        std::uint32_t checksum = 0;
        std::vector<Section> executable;
        bool operator==(const Image& other) const {
            return timestamp == other.timestamp && size == other.size &&
                checksum == other.checksum && executable == other.executable;
        }
    };

    static constexpr Address kMaxUserAddress = 0x00007FFFFFFFFFFFULL;
    static constexpr std::uint32_t kBlockBytes = 0x80000;
    static constexpr std::size_t kSignatureBytes = 16;
    static constexpr std::size_t kChunkBytes = 64 * 1024;

    static bool ValidRange(Address address, std::size_t size) {
        return size && address >= 0x10000 && address <= kMaxUserAddress &&
            size - 1 <= kMaxUserAddress - address;
    }
    static bool ReadExact(const Reader& read, Address address, void* out, std::size_t size) {
        return ValidRange(address, size) && read(address, out, size);
    }
    template<typename T> static T Value(const unsigned char* data, std::size_t offset) {
        T value{};
        std::memcpy(&value, data + offset, sizeof(value));
        return value;
    }

    bool ReadImage(const Reader& read, Image& image) const {
        std::array<unsigned char, 64> dos{};
        if (!ReadExact(read, context_.base, dos.data(), dos.size()) || Value<std::uint16_t>(dos.data(), 0) != 0x5A4D) return false;
        const auto peOffset = Value<std::uint32_t>(dos.data(), 0x3C);
        if (peOffset < dos.size() || peOffset > 0x100000) return false;
        const Address ntAddress = context_.base + peOffset;
        std::array<unsigned char, 24> nt{};
        if (!ReadExact(read, ntAddress, nt.data(), nt.size()) || Value<std::uint32_t>(nt.data(), 0) != 0x4550 ||
            Value<std::uint16_t>(nt.data(), 4) != 0x8664) return false;
        const auto sectionCount = Value<std::uint16_t>(nt.data(), 6);
        const auto optionalSize = Value<std::uint16_t>(nt.data(), 20);
        if (!sectionCount || sectionCount > 96 || optionalSize < 112 || optionalSize > 4096) return false;
        std::array<unsigned char, 112> optional{};
        if (!ReadExact(read, ntAddress + nt.size(), optional.data(), optional.size()) ||
            Value<std::uint16_t>(optional.data(), 0) != 0x20B) return false;
        image.timestamp = Value<std::uint32_t>(nt.data(), 8);
        image.size = Value<std::uint32_t>(optional.data(), 56);
        image.checksum = Value<std::uint32_t>(optional.data(), 64);
        const auto headerSize = Value<std::uint32_t>(optional.data(), 60);
        const std::uint64_t tableOffset = static_cast<std::uint64_t>(peOffset) + nt.size() + optionalSize;
        const std::size_t tableSize = static_cast<std::size_t>(sectionCount) * 40;
        if (image.size < 4096 || image.size > 0x80000000U || headerSize > image.size ||
            tableOffset + tableSize > headerSize || !ValidRange(context_.base, image.size)) return false;
        std::vector<unsigned char> table(tableSize);
        if (!ReadExact(read, context_.base + tableOffset, table.data(), table.size())) return false;
        for (std::size_t i = 0; i < sectionCount; ++i) {
            const auto* section = table.data() + i * 40;
            if (!(Value<std::uint32_t>(section, 36) & 0x20000000U)) continue;
            const auto rva = Value<std::uint32_t>(section, 12);
            auto size = Value<std::uint32_t>(section, 8);
            if (!size) size = Value<std::uint32_t>(section, 16);
            if (!size || rva >= image.size || size > image.size - rva) return false;
            image.executable.push_back({ rva, size });
        }
        return !image.executable.empty();
    }

    static bool ReadName(const Reader& read, const Decrypt& decrypt, Address pool,
        std::uint32_t index, std::string& name, const char*& reason) {
        // Only the existing, evidenced layout is supported; do not guess alternate layouts.
        const Address slotOffset = 8 + static_cast<Address>(index >> 18) * 8;
        Address block = 0;
        if (!ValidRange(pool, static_cast<std::size_t>(slotOffset + sizeof(block))) ||
            !ReadExact(read, pool + slotOffset, &block, sizeof(block)) || !ValidRange(block, kBlockBytes) || (block & 1)) {
            reason = "block pointer unreadable/invalid";
            return false;
        }
        const auto offset = 2U * (index & 0x3FFFFU);
        std::uint16_t header = 0;
        if (!ReadExact(read, block + offset, &header, sizeof(header))) {
            reason = "entry header unreadable";
            return false;
        }
        const unsigned int length = header >> 6;
        if (!length || length > 1023 || length > kBlockBytes - offset - sizeof(header)) {
            reason = "entry length outside [1,1023] or crosses block end";
            return false;
        }
        if (header & 1U) {
            reason = "wide-name layout is unsupported";
            return false;
        }
        std::array<unsigned char, 1024> buffer{};
        if (!ReadExact(read, block + offset + sizeof(header), buffer.data(), length)) {
            reason = "entry payload short/unreadable";
            return false;
        }
        decrypt(length, buffer.data());
        for (unsigned int i = 0; i < length; ++i) {
            if (buffer[i] < 0x20 || buffer[i] == 0x7F) {
                reason = "decoded name contains NUL/control bytes";
                return false;
            }
        }
        name.assign(reinterpret_cast<const char*>(buffer.data()), length);
        return true;
    }

    static bool ValidatePool(const Reader& read, const Decrypt& decrypt, Address pool) {
        std::string first;
        const char* reason = nullptr;
        return ReadName(read, decrypt, pool, 0, first, reason) && first == "None";
    }
    void Adopt(Address pool, const Logger& log, Clock::time_point now, const char* source) {
        pool_ = pool;
        names_.clear();
        failures_.clear();
        nextPoolCheck_ = now + std::chrono::seconds(2);
        char message[192];
        std::snprintf(message, sizeof(message), "%s: RVA=0x%llX, entry[0]=None",
            source, static_cast<unsigned long long>(pool - context_.base));
        if (log) log(message);
    }
    void RestartScan() {
        scanSection_ = 0;
        scanOffset_ = 0;
        scanFinished_ = false;
        nextScan_ = Clock::time_point{};
    }
    void InvalidatePool() {
        pool_ = 0;
        names_.clear();
        failures_.clear();
    }
    void Reset(const Context& context) {
        context_ = context;
        InvalidatePool();
        haveImage_ = false;
        image_ = Image{};
        nextImageCheck_ = Clock::time_point{};
        nextHintCheck_ = Clock::time_point{};
        nextPoolCheck_ = Clock::time_point{};
        nextDiagnostic_ = Clock::time_point{};
        RestartScan();
    }
    void Diagnose(const Logger& log, Clock::time_point now, const char* message) {
        if (log && now >= nextDiagnostic_) {
            log(message);
            nextDiagnostic_ = now + std::chrono::seconds(10);
        }
    }

    void ScanSlice(const Reader& read, const Decrypt& decrypt, const Logger& log, Clock::time_point now) {
        if (scanFinished_) RestartScan();
        // At most 512 KiB of full reads and 15 ms of CPU/Reader work per slice.
        // A synchronous Reader call itself cannot be interrupted by this deadline.
        struct Cooldown {
            Clock::time_point& next;
            const bool& finished;
            Clock::time_point started;
            Clock::time_point logicalNow;
            ~Cooldown() {
                // Cool down AFTER even a slow synchronous Reader has returned.
                next = logicalNow + (Clock::now() - started) +
                    std::chrono::milliseconds(finished ? 10000 : 100);
            }
        } cooldown{ nextScan_, scanFinished_, Clock::now(), now };
        const auto deadline = cooldown.started + std::chrono::milliseconds(15);
        std::vector<unsigned char> buffer(kChunkBytes + kSignatureBytes - 1);
        std::size_t chunks = 0;
        std::size_t candidates = 0;
        while (scanSection_ < image_.executable.size() && chunks < 8 && Clock::now() < deadline) {
            const Section& section = image_.executable[scanSection_];
            if (scanOffset_ >= section.size || section.size - scanOffset_ < kSignatureBytes) {
                ++scanSection_;
                scanOffset_ = 0;
                continue;
            }
            const auto remaining = static_cast<std::size_t>(section.size - scanOffset_);
            auto amount = (std::min)(buffer.size(), remaining);
            Address address = context_.base + section.rva + scanOffset_;
            ++chunks;
            if (!ReadExact(read, address, buffer.data(), amount)) {
                // A single unavailable page must not discard the rest of a large chunk.
                amount = (std::min)(remaining, static_cast<std::size_t>(4096 + kSignatureBytes - 1));
                if (!ReadExact(read, address, buffer.data(), amount)) {
                    const auto pageRemaining = static_cast<std::size_t>(4096 - (address & 4095));
                    amount = (std::min)(remaining, pageRemaining);
                    if (!ReadExact(read, address, buffer.data(), amount)) {
                        scanOffset_ += static_cast<std::uint32_t>(amount);
                        Diagnose(log, now, "executable scan encountered unreadable bytes; skipping only that page, completed scans retry in 10s");
                        continue;
                    }
                }
            }
            const std::size_t positions = amount >= kSignatureBytes ? amount - kSignatureBytes + 1 : 0;
            for (std::size_t i = 0; i < positions; ++i) {
                if ((i & 4095U) == 0 && Clock::now() >= deadline) {
                    scanOffset_ += static_cast<std::uint32_t>(i);
                    return;
                }
                const auto* p = buffer.data() + i;
                // 48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 C6
                if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x0D || p[7] != 0xE8 ||
                    p[12] != 0x48 || p[13] != 0x8B || p[14] != 0xF0 || p[15] != 0xC6) continue;
                const auto displacement = Value<std::int32_t>(p, 3);
                const Address rip = address + i + 7;
                const auto signedCandidate = static_cast<std::int64_t>(rip) + displacement;
                if (signedCandidate >= static_cast<std::int64_t>(context_.base)) {
                    const Address candidate = static_cast<Address>(signedCandidate);
                    if (candidate - context_.base < image_.size && ValidatePool(read, decrypt, candidate)) {
                        Adopt(candidate, log, now, "signature + None validated");
                        return;
                    }
                }
                if (++candidates >= 32 || Clock::now() >= deadline) {
                    scanOffset_ += static_cast<std::uint32_t>(i + 1);
                    return;
                }
            }
            scanOffset_ += static_cast<std::uint32_t>(positions ? positions : amount);
        }
        if (scanSection_ >= image_.executable.size()) scanFinished_ = true;
    }

    std::mutex mutex_;
    Context context_{};
    Image image_{};
    bool haveImage_ = false;
    Address pool_ = 0;
    std::unordered_map<int, std::string> names_;
    std::unordered_map<int, Clock::time_point> failures_;
    std::size_t scanSection_ = 0;
    std::uint32_t scanOffset_ = 0;
    bool scanFinished_ = false;
    Clock::time_point nextImageCheck_{};
    Clock::time_point nextHintCheck_{};
    Clock::time_point nextPoolCheck_{};
    Clock::time_point nextScan_{};
    Clock::time_point nextDiagnostic_{};
};
} // namespace name_pool
