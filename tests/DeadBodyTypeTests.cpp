#include "../Update/DeadBodyType.h"
#include <cstring>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

void Require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

struct Memory
{
    std::map<std::uint64_t, std::vector<unsigned char>> blocks;

    template <typename T> void Put(std::uint64_t address, const T& value)
    {
        std::vector<unsigned char> bytes(sizeof(value));
        std::memcpy(bytes.data(), &value, sizeof(value));
        blocks[address] = std::move(bytes);
    }

    bool Read(std::uint64_t address, void* out, std::size_t size) const
    {
        const auto it = blocks.find(address);
        if (it == blocks.end() || it->second.size() < size) return false;
        std::memcpy(out, it->second.data(), size);
        return true;
    }
};

int main()
{
    using namespace dead_body;
    Require(ReadFlag(true, 0) == Flag::No && ReadFlag(true, 1) == Flag::Yes, "boolean flag values");
    for (const auto value : { 2, 4, 0x80, 0xFF })
        Require(ReadFlag(true, static_cast<std::uint8_t>(value)) == Flag::Unknown,
                "arbitrary nonzero byte accepted as AI");
    Require(ReadFlag(false, 0) == Flag::Unknown && ReadFlag(false, 1) == Flag::Unknown,
            "failed read accepted as a boolean");
    Require(HasIdentityLayout(0x28C8, 0x2A12), "SDK1206 identity layout not recognized");
    Require(!HasIdentityLayout(0, 0) && !HasIdentityLayout(0x28C8, 0) &&
            !HasIdentityLayout(0, 0x2A12) && !HasIdentityLayout(0x28D8, 0x2A12),
            "SDK1206 fields enabled for an unsupported layout");

    Require(VictimKind(true, { 1, 0, 0, 0 }) == Kind::Player, "player death record");
    Require(VictimKind(true, { 0, 1, 0, 0 }) == Kind::AI, "AI laboratory death record");
    Require(VictimKind(true, { 1, 0, 1, 0 }) == Kind::AI, "robot with PlayerState treated as human");
    Require(VictimKind(true, { 1, 0, 0, 1 }) == Kind::Boss, "boss death record");
    Require(VictimKind(true, {}) == Kind::Unknown, "all-zero death record guessed player");
    Require(VictimKind(false, { 1, 0, 0, 0 }) == Kind::Unknown, "failed death record read");
    Require(VictimKind(true, { 1, 0, 2, 0 }) == Kind::Unknown, "corrupt death record");

    Evidence evidence;
    Require(Classify(evidence) == Kind::Unknown, "missing evidence guessed identity");
    evidence.actorAI = Flag::Yes;
    Require(Classify(evidence) == Kind::AI, "confirmed AI fallback lost");
    evidence.hasPlayerName = true;
    Require(Classify(evidence) == Kind::Player, "player name did not override lone AI byte");
    evidence.ownerPlayerStateAI = Flag::Yes;
    Require(Classify(evidence) == Kind::AI, "named bot was treated as human");
    evidence.ownerPlayerStateAI = Flag::No;
    Require(Classify(evidence) == Kind::Player, "owner PlayerState did not override AI byte");
    evidence.victim = Kind::Player;
    evidence.ownerPlayerStateAI = Flag::Yes;
    evidence.ownerBoss = true;
    Require(Classify(evidence) == Kind::Player, "victim player overridden by stale actor/owner fields");
    evidence.victim = Kind::AI;
    evidence.ownerBoss = false;
    evidence.ownerPlayerStateAI = Flag::No;
    Require(Classify(evidence) == Kind::AI, "victim AI overridden by looter/player name");
    evidence.ownerBoss = true;
    Require(Classify(evidence) == Kind::Boss, "owner boss fallback lost");
    evidence.victim = Kind::Boss;
    Require(Classify(evidence) == Kind::Boss, "boss overridden by player identity");

    Require(IsVisible(Kind::Player, true, false, false), "player toggle hides player");
    Require(!IsVisible(Kind::Player, false, true, true), "AI toggle enables player");
    Require(IsVisible(Kind::AI, false, true, false), "AI toggle hides AI");
    Require(!IsVisible(Kind::AI, true, false, true), "player toggle enables AI");
    Require(IsVisible(Kind::Boss, false, false, true), "boss toggle hides boss");
    Require(!IsVisible(Kind::Boss, true, true, false), "nonboss toggle enables boss");
    Require(!IsVisible(Kind::Unknown, false, false, false), "all toggles off enables unknown");

    Memory memory;
    struct StringHeader { std::uint64_t data; std::int32_t length; std::int32_t capacity; };
    constexpr std::uint64_t headerAddress = 0x10000;
    constexpr std::uint64_t nameAddress = 0x20000;
    StringHeader header{ nameAddress, 6, 6 };
    const wchar_t playerName[] = L"Alpha";
    memory.Put(headerAddress, header);
    memory.Put(nameAddress, playerName);
    const auto readName = [&]() {
        return ReadPlayerName(headerAddress,
            [&](std::uint64_t address, void* out, std::size_t size) { return memory.Read(address, out, size); },
            [](std::uint64_t address) { return address >= 0x10000 && address < 0x800000000000ULL; });
    };
    Require(readName() == L"Alpha", "valid player FString rejected");
    memory.blocks.erase(nameAddress);
    Require(readName().empty(), "missing player name was accepted");
    memory.Put(nameAddress, L"Al");
    Require(readName().empty(), "short read accepted as player name");
    memory.Put(nameAddress, L"AlphaX");
    Require(readName().empty(), "unterminated player name accepted");
    memory.Put(nameAddress, L"Al\0ha");
    Require(readName().empty(), "embedded null accepted as player name");
    memory.Put(nameAddress, L"Al\nha");
    Require(readName().empty(), "control character accepted as player name");
    memory.Put(nameAddress, L"     ");
    Require(readName().empty(), "blank name accepted as player identity");
    memory.Put(nameAddress, playerName);
    header.capacity = 4;
    memory.Put(headerAddress, header);
    Require(readName().empty(), "invalid FString capacity accepted");
    for (const auto length : { -1, 0, 1, 65, 0x7FFFFFFF }) {
        header.length = header.capacity = length;
        memory.Put(headerAddress, header);
        Require(readName().empty(), "invalid FString length accepted");
    }
    header = { 0, 6, 6 };
    memory.Put(headerAddress, header);
    Require(readName().empty(), "invalid name pointer accepted");
    memory.blocks.erase(headerAddress);
    Require(readName().empty(), "missing FString header accepted");

    std::cout << "PASS: corpse identity precedence, human/AI/boss flags, failed/corrupt reads, "
                 "independent visibility, validated player names\n";
}
