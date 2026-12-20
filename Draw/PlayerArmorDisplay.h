#pragma once

#include "../Imgui/IMGUI/imgui.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace player_armor {

inline constexpr const char* kPreviewLabel = "45|12";
inline constexpr const char* kLegacyHelmetLabel = u8"\u5934(45)";
inline constexpr const char* kLegacyArmorLabel = u8"\u7532(12)";

inline bool IsPreviewLabel(const std::string& name)
{
    return name == kPreviewLabel || name == kLegacyHelmetLabel || name == kLegacyArmorLabel;
}

inline int NormalizeLevel(int level)
{
    return level >= 1 && level <= 6 ? level : 0;
}

// Armor colors are fixed and independent of the configurable loot palette.
inline ImU32 LevelColor(int level)
{
    static const ImU32 colors[] = {
        IM_COL32(160, 160, 160, 255), // No equipment / unknown
        IM_COL32(255, 255, 255, 255), // White
        IM_COL32(80, 200, 120, 255),  // Green
        IM_COL32(64, 160, 255, 255),  // Blue
        IM_COL32(186, 85, 255, 255),  // Purple
        IM_COL32(255, 215, 0, 255),   // Gold
        IM_COL32(255, 64, 64, 255),   // Red
    };
    return colors[NormalizeLevel(level)];
}

inline std::string FormatValue(int level, float durability, bool showDurability)
{
    if (level == 0) return "0";
    if (!showDurability) return std::to_string(level);
    if (!std::isfinite(durability) || durability <= 0.0f) return "0";
    const double value = (std::min)(static_cast<double>(durability),
                                   static_cast<double>((std::numeric_limits<int>::max)()));
    return std::to_string(static_cast<int>(value));
}

struct Label
{
    std::string helmet;
    std::string armor;
    int helmetLevel = 0;
    int armorLevel = 0;
    bool visible = false;

    std::string Text() const
    {
        return visible ? helmet + "|" + armor : std::string();
    }
};

inline Label MakeLabel(int helmetLevel, float helmetHp, int armorLevel, float armorHp,
                       bool showDurability)
{
    Label label;
    label.helmetLevel = NormalizeLevel(helmetLevel);
    label.armorLevel = NormalizeLevel(armorLevel);
    label.visible = label.helmetLevel != 0 || label.armorLevel != 0;
    label.helmet = FormatValue(label.helmetLevel, helmetHp, showDurability);
    label.armor = FormatValue(label.armorLevel, armorHp, showDurability);
    return label;
}

// The same three-segment layout is used by the live overlay and its preview.
template <typename DrawText>
inline void DrawLabel(ImFont* font, float fontSize, ImVec2 position, const Label& label,
                      DrawText drawText)
{
    if (!label.visible || !font || fontSize <= 0.0f) return;
    drawText(position, LevelColor(label.helmetLevel), label.helmet.c_str());
    position.x += ImGui::CountTextSize(font, label.helmet.c_str(), fontSize).x;
    drawText(position, IM_COL32(255, 255, 255, 255), "|");
    position.x += ImGui::CountTextSize(font, "|", fontSize).x;
    drawText(position, LevelColor(label.armorLevel), label.armor.c_str());
}

// Keep the helmet's saved placement when upgrading old, separate armor items.
template <typename Item>
inline void NormalizePreviewItems(std::vector<Item>& items)
{
    auto anchor = std::find_if(items.begin(), items.end(), [](const Item& item) {
        return item.name == kPreviewLabel;
    });
    if (anchor == items.end()) {
        anchor = std::find_if(items.begin(), items.end(), [](const Item& item) {
            return item.name == kLegacyHelmetLabel;
        });
    }
    if (anchor == items.end()) {
        anchor = std::find_if(items.begin(), items.end(), [](const Item& item) {
            return IsPreviewLabel(item.name);
        });
    }
    if (anchor == items.end()) return;

    const auto anchorIndex = static_cast<size_t>(anchor - items.begin());
    anchor->name = kPreviewLabel;
    for (size_t i = items.size(); i-- > 0;) {
        if (i != anchorIndex && IsPreviewLabel(items[i].name)) {
            items.erase(items.begin() + i);
        }
    }
}

} // namespace player_armor
