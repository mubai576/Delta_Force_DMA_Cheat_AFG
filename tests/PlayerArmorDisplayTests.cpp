#include "../Draw/PlayerArmorDisplay.h"
#include "../Update/ArmorArrayLayout.h"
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
    Require(armor_data::ValidInfoCount(-1) == 0 && armor_data::ValidInfoCount(17) == 0,
            "invalid armor array count was accepted");
    Require(armor_data::ValidInfoCount(1) == 1 && armor_data::HasInfoSlot(1, 0) &&
            !armor_data::HasInfoSlot(1, 1) && armor_data::HasInfoSlot(2, 1) &&
            armor_data::ValidInfoCount(16) == 16 && armor_data::HasInfoSlot(16, 15) &&
            !armor_data::HasInfoSlot(16, 16) &&
            !armor_data::HasInfoSlot(-1, 0) && !armor_data::HasInfoSlot(17, 0),
            "armor array slot count is incorrect");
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

    Require(MakeLabel(4, 45.9f, 3, 12.9f).Text() == "45|12", "durability format");
    Require(MakeLabel(4, 45.0f, 3, 12.0f).Text() == "45|12", "single toggle must always show durability");
    Require(MakeLabel(4, 0.0f, 6, 0.0f).Text() == "0|0", "broken armor disappeared");
    Require(MakeLabel(0, 99.0f, 5, 120.0f).Text() == "0|120", "missing helmet slot");
    Require(MakeLabel(0, 99.0f, 5, 120.0f, true, true).Text() == "99|120",
            "equipped unknown-tier helmet durability was hidden");
    Require(MakeLabel(6, 45.0f, 0, 99.0f).Text() == "45|0", "missing body armor slot");
    Require(MakeLabel(0, 99.0f, 0, 99.0f, false, false).Text() == "0|0",
            "unworn armor attributes were displayed");
    const auto unequipped = MakeLabel(0, 99.0f, 0, 99.0f);
    Require(unequipped.visible && unequipped.Text() == "0|0", "empty armor slots disappeared");
    Require(MakeLabel(0, 0.0f, 0, 0.0f).Text() == "0|0", "range dummy levels disappeared");
    Require(MakeLabel(-1, 99.0f, 7, 99.0f).Text() == "0|0", "invalid tiers lack numeric fallback");
    const float nan = (std::numeric_limits<float>::quiet_NaN)();
    const float inf = (std::numeric_limits<float>::infinity)();
    Require(MakeLabel(1, nan, 2, inf).Text() == "0|0", "nonfinite durability");
    Require(MakeLabel(1, -12.0f, 2, 0.9f).Text() == "0|0", "negative or fractional durability");
    Require(MakeLabel(1, (std::numeric_limits<float>::max)(), 2, 12.0f).Text() ==
            std::to_string((std::numeric_limits<int>::max)()) + "|12", "durability overflow");

    struct Segment { ImVec2 position; ImU32 color; std::string text; };
    std::vector<Segment> segments;
    ImFont font;
    const auto collect = [&](const ImVec2& pos, ImU32 color, const char* text) {
        segments.push_back({ pos, color, text });
    };
    const auto label = MakeLabel(4, 45.0f, 3, 120.0f);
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
    Require(segments.size() == 3 && segments[0].text == "0" && segments[1].text == "|" &&
            segments[2].text == "0", "empty armor did not emit 0|0");
    Require(segments[0].color == LevelColor(0) && segments[2].color == LevelColor(0),
            "unknown armor used an equipment tier color");
    segments.clear();
    DrawLabel(&font, 16.0f, ImVec2(), Label{}, collect);
    DrawLabel(nullptr, 16.0f, ImVec2(), label, collect);
    DrawLabel(&font, 0.0f, ImVec2(), label, collect);
    Require(segments.empty(), "hidden or invalid draw emitted segments");

    TopLabelLayout top(200.0f, 300.0f, 14.0f, false);
    const auto armorPos = top.Next(40.0f);
    const auto weaponPos = top.Next(80.0f);
    Require(armorPos.x == 180.0f && armorPos.y == 282.0f, "armor is not centered above player");
    Require(weaponPos.x == 160.0f && weaponPos.y == 266.0f, "weapon is not above armor");
    Require(weaponPos.y + 14.0f < armorPos.y && armorPos.y + 14.0f < 300.0f,
            "top rows overlap each other or the player");
    Require(top.Top() == 264.0f, "custom top labels overlap equipment header");
    TopLabelLayout weaponOnly(200.0f, 300.0f, 14.0f, false);
    Require(weaponOnly.Next(80.0f).y == armorPos.y, "hidden armor reserved a blank row");
    TopLabelLayout withHealth(200.0f, 300.0f, 14.0f, true);
    Require(withHealth.Next(40.0f).y + 14.0f < 292.0f, "equipment overlaps the top health bar");
    TopLabelLayout downed(200.0f, 300.0f, 14.0f, false);
    const auto downedPos = downed.Next(42.0f);
    Require(downed.Next(40.0f).y + 14.0f < downedPos.y, "armor overlaps downed label");

    std::vector<PreviewItem> legacy = {
        { kLegacyArmorLabel, 3, 8 }, { "name", 0, 1 },
        { kLegacyHelmetLabel, 2, 7 }, { "distance", 1, 2 },
    };
    NormalizePreviewItems(legacy, 0);
    Require(legacy.size() == 3 && legacy[0].name == "name" && legacy[1].name == kPreviewLabel &&
            legacy[2].name == "distance", "legacy pair migration");
    Require(legacy[1].position == 0 && legacy[1].number == 7, "legacy armor did not move to top");
    NormalizePreviewItems(legacy, 0);
    Require(legacy.size() == 3, "migration is not idempotent");

    std::vector<PreviewItem> armorOnly = { { kLegacyArmorLabel, 3, 9 } };
    NormalizePreviewItems(armorOnly, 0);
    Require(armorOnly.size() == 1 && armorOnly[0].name == kPreviewLabel &&
            armorOnly[0].position == 0, "body-only layout migration");
    std::vector<PreviewItem> duplicate = {
        { kLegacyHelmetLabel, 2, 7 }, { kPreviewLabel, 1, 4 }, { kLegacyArmorLabel, 3, 8 },
    };
    NormalizePreviewItems(duplicate, 0);
    Require(duplicate.size() == 1 && duplicate[0].name == kPreviewLabel &&
            duplicate[0].position == 0 && duplicate[0].number == 4, "new layout was not preferred");
    std::vector<PreviewItem> unrelated = { { "name", 0, 1 } };
    NormalizePreviewItems(unrelated, 0);
    Require(unrelated.size() == 1 && unrelated[0].name == "name", "unrelated layout changed");
    std::vector<PreviewItem> equipment = { { kPreviewLabel, 1, 7 }, { kWeaponPreviewLabel, 3, 8 } };
    NormalizePreviewItems(equipment, 0);
    Require(equipment.size() == 2 && equipment[0].position == 0 && equipment[1].position == 0,
            "equipment preview did not move to top");
    std::vector<PreviewItem> weaponOnlyPreview = { { kWeaponPreviewLabel, 3, 8 } };
    NormalizePreviewItems(weaponOnlyPreview, 0);
    Require(weaponOnlyPreview[0].position == 0, "weapon-only preview did not move to top");

    std::cout << "PASS: six tier colors, numeric formats, empty/broken armor, invalid data, "
                 "three-segment rendering, top equipment layout, legacy layout migration\n";
}
