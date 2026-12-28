#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace dead_body {

// 死亡盒归属分类；Unknown 表示当前证据不足，不能把其当作玩家或 AI。
enum class Kind { Unknown, Player, AI, Boss };
// 三态布尔值用于区分“明确否”和“尚未读到”，避免失败读取被误判为 false。
enum class Flag { Unknown, No, Yes };

inline Flag ReadFlag(bool success, std::uint8_t value)
{
    if (!success || value > 1) return Flag::Unknown;
    return value == 1 ? Flag::Yes : Flag::No;
}

// SDK1206: InventoryPickup_DeadBody::KillInfo and OwnerPlayerState.
// Gate these fields on the matching layout rather than applying them to other builds.
namespace sdk1206 {
// 以下偏移只适用于 SDK1206 的死亡盒与归属玩家状态布局。
inline constexpr std::uint64_t kPlayerName = 0x28C8;
inline constexpr std::uint64_t kIsAI = 0x2A12;
inline constexpr std::uint64_t kOwnerPlayerState = 0x2A30;
inline constexpr std::uint64_t kKillInfo = 0x2688;
inline constexpr std::uint64_t kTakerFlags = 0x12C;
}

inline bool HasIdentityLayout(std::uint64_t playerNameOffset, std::uint64_t isAIOffset)
{
    return playerNameOffset == sdk1206::kPlayerName && isAIOffset == sdk1206::kIsAI;
}

struct VictimFlags
{
    std::uint8_t player = 0;
    std::uint8_t aiLab = 0;
    std::uint8_t robotAI = 0;
    std::uint8_t boss = 0;
};
static_assert(sizeof(VictimFlags) == 4, "KillInfo victim flags must be contiguous bytes");

inline Kind VictimKind(bool success, const VictimFlags& flags)
{
    if (!success || flags.player > 1 || flags.aiLab > 1 || flags.robotAI > 1 || flags.boss > 1)
        return Kind::Unknown;
    // Robot AIs can also have PlayerStates/player flags; explicit AI flags win here.
    if (flags.boss) return Kind::Boss;
    if (flags.aiLab || flags.robotAI) return Kind::AI;
    if (flags.player) return Kind::Player;
    return Kind::Unknown; // Unreplicated/all-zero KillInfo is not proof of a player.
}

struct Evidence
{
    // 汇总多个独立来源的证据；分类器会按可信度依次裁决。
    Kind victim = Kind::Unknown;
    Flag ownerPlayerStateAI = Flag::Unknown;
    Flag actorAI = Flag::Unknown;
    bool hasPlayerName = false;
    bool ownerBoss = false;
};

inline Kind Classify(const Evidence& evidence)
{
    if (evidence.victim == Kind::AI && evidence.ownerBoss) return Kind::Boss;
    if (evidence.victim != Kind::Unknown) return evidence.victim;
    if (evidence.ownerPlayerStateAI == Flag::No) return Kind::Player;
    if (evidence.ownerPlayerStateAI == Flag::Yes)
        return evidence.ownerBoss ? Kind::Boss : Kind::AI;
    // A validated player name is stronger than the lone bIsAI fallback byte.
    if (evidence.hasPlayerName) return Kind::Player;
    if (evidence.actorAI == Flag::No) return Kind::Player;
    if (evidence.actorAI == Flag::Yes) return evidence.ownerBoss ? Kind::Boss : Kind::AI;
    return Kind::Unknown;
}

inline bool IsVisible(Kind kind, bool players, bool ai, bool bosses)
{
    switch (kind) {
    case Kind::Player: return players;
    case Kind::AI: return ai;
    case Kind::Boss: return bosses;
    case Kind::Unknown: return players || ai || bosses;
    }
    return false;
}

inline bool IsBlank(const std::wstring& value)
{
    for (wchar_t ch : value) {
        if (ch != L' ') return false;
    }
    return true;
}

inline wchar_t ToLowerAscii(wchar_t ch)
{
    return (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch - L'A' + L'a') : ch;
}

inline bool StartsWithAsciiNoCase(const std::wstring& value, const wchar_t* prefix)
{
    std::size_t i = 0;
    for (; prefix[i] != L'\0'; ++i) {
        if (i >= value.size() || ToLowerAscii(value[i]) != ToLowerAscii(prefix[i]))
            return false;
    }
    return true;
}

inline std::wstring UnescapeQuoted(const std::wstring& value, std::size_t begin, std::size_t end)
{
    std::wstring result;
    result.reserve(end > begin ? end - begin : 0);
    for (std::size_t i = begin; i < end; ++i) {
        if (value[i] == L'\\' && i + 1 < end && (value[i + 1] == L'"' || value[i + 1] == L'\\')) {
            result.push_back(value[i + 1]);
            ++i;
        } else {
            result.push_back(value[i]);
        }
    }
    return result;
}

inline std::wstring SanitizePlayerName(const std::wstring& raw)
{
    // UE 本地化文本包装不是真实玩家名：能安全提取引号内文本时提取，
    // 否则直接丢弃，避免把占位符显示在阵亡列表或雷达中。
    if (StartsWithAsciiNoCase(raw, L"INVTEXT(")) {
        if (raw.size() >= 11 && StartsWithAsciiNoCase(raw, L"INVTEXT(\"") &&
            raw.compare(raw.size() - 2, 2, L"\")") == 0) {
            const std::wstring inner = UnescapeQuoted(raw, 9, raw.size() - 2);
            return IsBlank(inner) ? std::wstring() : inner;
        }
        return {};
    }
    if (StartsWithAsciiNoCase(raw, L"NSLOCTEXT(") || StartsWithAsciiNoCase(raw, L"LOCTEXT(")) {
        const std::size_t openParen = raw.find(L'(');
        if (raw.size() >= 11 && openParen != std::wstring::npos &&
            raw.compare(raw.size() - 2, 2, L"\")") == 0) {
            const std::size_t end = raw.size() - 2;
            std::size_t i = end;
            while (i > openParen + 1) {
                --i;
                if (raw[i] == L'"') {
                    std::size_t backslashes = 0;
                    for (std::size_t j = i; j > openParen + 1 && raw[j - 1] == L'\\'; --j)
                        ++backslashes;
                    if (backslashes % 2 == 0) {
                        const std::wstring inner = UnescapeQuoted(raw, i + 1, end);
                        return IsBlank(inner) ? std::wstring() : inner;
                    }
                }
            }
        }
        return {};
    }
    if (StartsWithAsciiNoCase(raw, L"LOCTABLE(")) {
        return {};
    }
    return IsBlank(raw) ? std::wstring() : raw;
}

// Read FString in full and reject partial/invalid data instead of turning it into an identity.
template <typename Read, typename ValidPointer>
inline std::wstring ReadPlayerName(std::uint64_t field, Read read, ValidPointer validPointer)
{
    struct StringHeader {
        std::uint64_t data = 0;
        std::int32_t length = 0;
        std::int32_t capacity = 0;
    } header;
    static_assert(sizeof(StringHeader) == 16, "FString header layout");
    if (!field || !read(field, &header, sizeof(header)) || !validPointer(header.data) ||
        header.length < 2 || header.length > 64 || header.capacity < header.length)
        return {};

    std::array<wchar_t, 64> text{};
    if (!read(header.data, text.data(), static_cast<std::size_t>(header.length) * sizeof(wchar_t)) ||
        text[header.length - 1] != L'\0')
        return {};
    bool hasText = false;
    for (int i = 0; i < header.length - 1; ++i) {
        if (text[i] < L' ' || text[i] == L'\x7F') return {};
        if (text[i] != L' ') hasText = true;
    }
    return hasText ? SanitizePlayerName(std::wstring(text.data(), static_cast<std::size_t>(header.length - 1)))
                   : std::wstring();
}

} // namespace dead_body
