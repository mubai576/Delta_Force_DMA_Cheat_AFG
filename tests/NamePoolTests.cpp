#include "../Function/NamePool.hpp"
#include <atomic>
#include <climits>
#include <iostream>
#include <stdexcept>
#include <thread>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(#x); } while (false)

// The unchanged source cipher is an XOR; test fixtures use the same key formulas.
void Cipher(unsigned int n, unsigned char* p) {
    unsigned int key = 0;
    switch (n % 9) {
    case 0: key = n + (n & 0x1F) + 0x80; break;
    case 1: key = n + (n ^ 0xDF) + 0x80; break;
    case 2: key = n + (n | 0xCF) + 0x80; break;
    case 3: key = 33 * n + 0x80; break;
    case 4: key = n + (n >> 2) + 0x80; break;
    case 5: key = 3 * (n - 41); break;
    case 6: key = n + ((4 * n) | 5) + 0x80; break;
    case 7: key = n + ((n >> 4) | 7) + 0x80; break;
    case 8: key = n + (n ^ 0xC) + 0x80; break;
    }
    if (n && *p) for (unsigned int i = 0; i < n; ++i) p[i] ^= static_cast<unsigned char>(key) | 0x7F;
}

struct Fixture {
    using Address = name_pool::Address;
    Address base = 0x100000000ULL;
    static constexpr std::uint32_t poolRva = 0x22000;
    static constexpr std::uint32_t blockRva = 0x40000;
    std::vector<unsigned char> memory = std::vector<unsigned char>(0xD0000);
    std::vector<std::pair<Address, Address>> denied;
    std::vector<std::string> logs;
    std::size_t reads = 0;
    std::size_t maxRead = 0;
    int scanDelayMilliseconds = 0;
    name_pool::Resolver resolver;
    name_pool::Context context{base, 42, poolRva, 1, 7};
    name_pool::Clock::time_point now{std::chrono::seconds(1000)};
    Fixture() {
        Put<std::uint16_t>(0, 0x5A4D); Put<std::uint32_t>(0x3C, 0x80);
        Put<std::uint32_t>(0x80, 0x4550); Put<std::uint16_t>(0x84, 0x8664);
        Put<std::uint16_t>(0x86, 2); Put<std::uint32_t>(0x88, 1); Put<std::uint16_t>(0x94, 240);
        Put<std::uint16_t>(0x98, 0x20B); Put<std::uint32_t>(0x98 + 56, 0x30000);
        Put<std::uint32_t>(0x98 + 60, 0x1000); Put<std::uint32_t>(0x98 + 64, 99);
        const std::size_t section = 0x188;
        Put<std::uint32_t>(section + 8, 0x20000); Put<std::uint32_t>(section + 12, 0x1000);
        Put<std::uint32_t>(section + 36, 0x60000020);
        Put<std::uint32_t>(section + 40 + 8, 0xF000); Put<std::uint32_t>(section + 40 + 12, 0x21000);
        Put<std::uint32_t>(section + 40 + 36, 0xC0000040);
        Put<Address>(poolRva + 8, base + blockRva);
        Name(0, "None"); Name(16, "Rifle");
    }
    template<typename T> void Put(std::size_t offset, T value) { std::memcpy(memory.data() + offset, &value, sizeof(value)); }
    void Name(std::uint32_t index, const std::string& value) {
        const auto start = blockRva + 2 * index;
        Put<std::uint16_t>(start, static_cast<std::uint16_t>(value.size() << 6));
        std::memcpy(memory.data() + start + 2, value.data(), value.size());
        Cipher(static_cast<unsigned int>(value.size()), memory.data() + start + 2);
    }
    void Signature(std::uint32_t rva, std::uint32_t target) {
        const unsigned char bytes[]{0x48,0x8D,0x0D,0,0,0,0,0xE8,0,0,0,0,0x48,0x8B,0xF0,0xC6};
        std::memcpy(memory.data() + rva, bytes, sizeof(bytes));
        Put<std::int32_t>(rva + 3, static_cast<std::int32_t>(target) - static_cast<std::int32_t>(rva + 7));
    }
    bool Read(Address address, void* out, std::size_t size) {
        ++reads; maxRead = (std::max)(maxRead, size);
        if (scanDelayMilliseconds && address >= base + 0x1000 && address < base + 0x21000) {
            const int delay = scanDelayMilliseconds; scanDelayMilliseconds = 0;
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        }
        if (address < base || address - base > memory.size() || size > memory.size() - static_cast<std::size_t>(address - base)) return false;
        for (const auto& range : denied) if (address < range.second && address + size > range.first) {
            // A partial reader mutation must never escape as a successful name.
            if (size) std::memset(out, 0x77, size / 2);
            return false;
        }
        std::memcpy(out, memory.data() + address - base, size); return true;
    }
    std::string Get(int index) {
        return resolver.Resolve(context, index,
            [this](Address a, void* b, std::size_t n) { return Read(a,b,n); }, Cipher,
            [this](const std::string& s) { logs.push_back(s); }, now);
    }
    void Advance(int milliseconds) { now += std::chrono::milliseconds(milliseconds); }
};

int main() {
    int groups = 0;
    {
        Fixture f;
        CHECK(f.Get(16) == "Rifle"); const auto reads = f.reads;
        CHECK(f.Get(16) == "Rifle"); CHECK(f.reads == reads);
        CHECK(f.Get(-1) == "None"); CHECK(f.reads == reads);
        CHECK(f.Get(INT_MAX) == "None");
        f.Name(16, "Actor"); f.resolver.ClearCache(); CHECK(f.Get(16) == "Actor");
        CHECK(f.maxRead < 1024); ++groups;
    }
    {
        Fixture f;
        const auto payload = f.base + f.blockRva + 34;
        f.denied.push_back({payload, payload + 5});
        CHECK(f.Get(16) == "None"); const auto reads = f.reads;
        f.denied.clear(); f.Advance(100); CHECK(f.Get(16) == "None"); CHECK(f.reads == reads);
        f.Advance(401); CHECK(f.Get(16) == "Rifle"); ++groups;
    }
    {
        Fixture f;
        f.Put<std::uint16_t>(f.blockRva + 32, 0); CHECK(f.Get(16) == "None");
        f.Advance(501); f.Put<std::uint16_t>(f.blockRva + 32, (5 << 6) | 1); CHECK(f.Get(16) == "None");
        f.Advance(501); f.Name(16, std::string("A\0C", 3)); CHECK(f.Get(16) == "None");
        f.Advance(501); f.Name(16, "Actor"); CHECK(f.Get(16) == "Actor");
        f.Name(1000, std::string(1023, 'A')); CHECK(f.Get(1000) == std::string(1023, 'A'));
        f.Put<std::uint16_t>(f.blockRva + 0x7FFFE, 4 << 6); CHECK(f.Get(0x3FFFF) == "None");
        ++groups;
    }
    {
        Fixture f;
        CHECK(f.Get(16) == "Rifle"); f.Name(16, "Actor"); ++f.context.pid; CHECK(f.Get(16) == "Actor");
        f.Name(16, "Other"); ++f.context.version; CHECK(f.Get(16) == "Other");
        f.Name(16, "Third"); ++f.context.readerIdentity; CHECK(f.Get(16) == "Third");
        f.Name(16, "Build"); f.Put<std::uint32_t>(0x88, 2); f.Advance(5001); CHECK(f.Get(16) == "Build");
        f.Name(16, "Moved"); f.base += 0x100000000ULL; f.context.base = f.base;
        f.Put<Fixture::Address>(f.poolRva + 8, f.base + f.blockRva); CHECK(f.Get(16) == "Moved");
        ++groups;
    }
    {
        Fixture f;
        f.context.hintRva = 0x25000;
        f.Signature(0x1020, 0x23000); // Decoy: no valid None entry.
        f.Signature(0x1000 + 65530, f.poolRva); // Crosses the 64 KiB scanner boundary.
        CHECK(f.Get(16) == "Rifle");
        CHECK(f.logs.back().find("signature + None validated") != std::string::npos);
        CHECK(f.maxRead <= 64 * 1024 + 15); ++groups;
    }
    {
        Fixture f;
        // Negative RIP displacement from a later executable instruction to an earlier pool.
        f.context.hintRva = 0; const auto earlier = 0x800U;
        f.Put<Fixture::Address>(earlier + 8, f.base + f.blockRva);
        f.Signature(0x1200, earlier); CHECK(f.Get(16) == "Rifle"); ++groups;
    }
    {
        Fixture f; f.context.hintRva = 0x25000;
        f.Signature(0x24000, f.poolRva); // Valid pattern in non-executable data must be ignored.
        CHECK(f.Get(16) == "None"); const auto reads = f.reads;
        for (int i = 0; i < 200; ++i) CHECK(f.Get(16) == "None");
        CHECK(f.reads == reads); CHECK(f.maxRead <= 64 * 1024 + 15);
        f.Advance(101); CHECK(f.Get(16) == "None");
        ++groups;
    }
    {
        Fixture f; CHECK(f.Get(16) == "Rifle");
        f.denied.push_back({f.base, f.base + 64}); f.Advance(5001); CHECK(f.Get(16) == "None");
        f.denied.clear(); f.Name(16, "Retry"); f.Advance(1001); CHECK(f.Get(16) == "Retry");
        ++groups;
    }
    {
        Fixture f; f.context.hintRva = 0;
        f.Signature(0x15000, f.poolRva);
        f.denied.push_back({f.base + 0x2000, f.base + 0x3000});
        std::string result;
        for (int i = 0; i < 40; ++i) { result = f.Get(16); if (result == "Rifle") break; f.Advance(101); }
        CHECK(result == "Rifle"); ++groups;
    }
    {
        Fixture f;
        f.Name(0, "Fake"); CHECK(f.Get(16) == "None");
        CHECK(!f.logs.empty()); f.Name(0, "None"); f.Advance(10001); CHECK(f.Get(16) == "Rifle");
        ++groups;
    }
    {
        Fixture f; CHECK(f.Get(16) == "Rifle"); std::atomic<bool> correct{true};
        std::vector<std::thread> threads;
        for (int t = 0; t < 8; ++t) threads.emplace_back([&] {
            for (int i = 0; i < 500; ++i) if (f.Get(16) != "Rifle") correct = false;
        });
        threads.emplace_back([&] { for (int i = 0; i < 300; ++i) f.resolver.ClearCache(); });
        for (auto& thread : threads) thread.join(); CHECK(correct); CHECK(f.Get(16) == "Rifle"); ++groups;
    }
    {
        Fixture f;
        for (unsigned int length = 1; length <= 27; ++length) {
            const auto index = 1000 + length * 64;
            const std::string name(length, static_cast<char>('A' + length % 26));
            f.Name(index, name); CHECK(f.Get(static_cast<int>(index)) == name);
        }
        ++groups;
    }
    {
        Fixture f; f.context.hintRva = 0;
        for (std::uint32_t i = 0; i < 48; ++i) f.Signature(0x1000 + i * 32, 0x23000);
        f.Signature(0x1000 + 48 * 32, f.poolRva);
        CHECK(f.Get(16) == "None"); const auto reads = f.reads;
        CHECK(f.Get(16) == "None"); CHECK(f.reads == reads);
        f.Advance(101); CHECK(f.Get(16) == "Rifle"); ++groups;
    }
    {
        Fixture f; f.context.hintRva = 0; f.scanDelayMilliseconds = 40;
        CHECK(f.Get(16) == "None"); const auto reads = f.reads;
        // A slow read must still receive its full cooldown after returning.
        f.Advance(110); CHECK(f.Get(16) == "None"); CHECK(f.reads == reads);
        f.Advance(101); CHECK(f.Get(16) == "None"); CHECK(f.reads > reads); ++groups;
    }
    std::cout << "PASS: " << groups << " NamePool Reader test groups; cache/clear concurrency = 4000 resolves + 300 clears\n";
}
