#include "../Draw/PlayerArmorDisplay.h"
#include <cstdlib>
#include <iostream>
#include <stdexcept>

// Deterministic font metrics keep these tests independent of a graphics device.
ImFont::ImFont() = default;
ImFont::~ImFont() = default;

namespace ImGui {
void MemFree(void* ptr) { std::free(ptr); }

ImVec2 CountTextSize(const ImFont*, const char* text, float fontSize)
{
    float width = 0.0f;
    for (; *text; ++text) width += fontSize * (*text == '|' ? 0.25f : 0.5f);
    return ImVec2(width, fontSize);
}
} // namespace ImGui

void Require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

struct PreviewItem
{
    std::string name;
    int position;
    int number;
};

int main()
{
    using namespace player_armor;
    const ImU32 colors[] = {
        IM_COL32(255, 255, 255, 255), IM_COL32(80, 200, 120, 255),
        IM_COL32(64, 160, 255, 255), IM_COL32(186, 85, 255, 255),
        IM_COL32(255, 215, 0, 255), IM_COL32(255, 64, 64, 255),
    };
    for (int level = 1; level <= 6; ++level) {
        Require(LevelColor(level) == colors[level - 1], "incorrect tier color");
    }
    Require(LevelColor(-1) == LevelColor(0) && LevelColor(7) == LevelColor(0),
            "invalid tier color did not use fallback");

    Require(MakeLabel(4, 45.9f, 3, 12.9f, true).Text() == "45|12", "durability format");
    Require(MakeLabel(4, 45.0f, 3, 12.0f, false).Text() == "4|3", "level format");
    Require(MakeLabel(4, 0.0f, 6, 0.0f, true).Text() == "0|0", "broken armor disappeared");
    Require(MakeLabel(0, 99.0f, 5, 120.0f, true).Text() == "0|120", "missing helmet slot");
    Require(MakeLabel(6, 45.0f, 0, 99.0f, true).Text() == "45|0", "missing body armor slot");
    const auto unequipped = MakeLabel(0, 99.0f, 0, 99.0f, true);
    Require(!unequipped.visible && unequipped.Text().empty(), "unequipped label visible");
    Require(MakeLabel(-1, 99.0f, 7, 99.0f, false).Text().empty(), "invalid tiers visible");
    const float nan = (std::numeric_limits<float>::quiet_NaN)();
    const float inf = (std::numeric_limits<float>::infinity)();
    Require(MakeLabel(1, nan, 2, inf, true).Text() == "0|0", "nonfinite durability");
    Require(MakeLabel(1, -12.0f, 2, 0.9f, true).Text() == "0|0", "negative or fractional durability");
    Require(MakeLabel(1, (std::numeric_limits<float>::max)(), 2, 12.0f, true).Text() ==
            std::to_string((std::numeric_limits<int>::max)()) + "|12", "durability overflow");

    struct Segment { ImVec2 position; ImU32 color; std::string text; };
    std::vector<Segment> segments;
    ImFont font;
    const auto collect = [&](const ImVec2& pos, ImU32 color, const char* text) {
        segments.push_back({ pos, color, text });
    };
    const auto label = MakeLabel(4, 45.0f, 3, 120.0f, true);
    DrawLabel(&font, 16.0f, ImVec2(100.0f, 200.0f), label, collect);
    Require(segments.size() == 3, "label was not split into three segments");
    Require(segments[0].text == "45" && segments[1].text == "|" && segments[2].text == "120",
            "helmet/separator/armor order");
    Require(segments[0].color == LevelColor(4) && segments[1].color == colors[0] &&
            segments[2].color == LevelColor(3), "independent segment colors");
    Require(segments[0].position.x == 100.0f && segments[1].position.x == 116.0f &&
            segments[2].position.x == 120.0f, "segment positioning");
    for (const auto& segment : segments) Require(segment.position.y == 200.0f, "segment baseline");
    segments.clear();
    DrawLabel(&font, 16.0f, ImVec2(), unequipped, collect);
    DrawLabel(nullptr, 16.0f, ImVec2(), label, collect);
    DrawLabel(&font, 0.0f, ImVec2(), label, collect);
    Require(segments.empty(), "hidden or invalid draw emitted segments");

    std::vector<PreviewItem> legacy = {
        { kLegacyArmorLabel, 3, 8 }, { "name", 0, 1 },
        { kLegacyHelmetLabel, 2, 7 }, { "distance", 1, 2 },
    };
    NormalizePreviewItems(legacy);
    Require(legacy.size() == 3 && legacy[0].name == "name" && legacy[1].name == kPreviewLabel &&
            legacy[2].name == "distance", "legacy pair migration");
    Require(legacy[1].position == 2 && legacy[1].number == 7, "helmet placement was not preserved");
    NormalizePreviewItems(legacy);
    Require(legacy.size() == 3, "migration is not idempotent");

    std::vector<PreviewItem> armorOnly = { { kLegacyArmorLabel, 3, 9 } };
    NormalizePreviewItems(armorOnly);
    Require(armorOnly.size() == 1 && armorOnly[0].name == kPreviewLabel &&
            armorOnly[0].position == 3, "body-only layout migration");
    std::vector<PreviewItem> duplicate = {
        { kLegacyHelmetLabel, 2, 7 }, { kPreviewLabel, 1, 4 }, { kLegacyArmorLabel, 3, 8 },
    };
    NormalizePreviewItems(duplicate);
    Require(duplicate.size() == 1 && duplicate[0].name == kPreviewLabel &&
            duplicate[0].position == 1 && duplicate[0].number == 4, "new layout was not preferred");
    std::vector<PreviewItem> unrelated = { { "name", 0, 1 } };
    NormalizePreviewItems(unrelated);
    Require(unrelated.size() == 1 && unrelated[0].name == "name", "unrelated layout changed");

    std::cout << "PASS: six tier colors, numeric formats, empty/broken armor, invalid data, "
                 "three-segment rendering, legacy layout migration\n";
}
