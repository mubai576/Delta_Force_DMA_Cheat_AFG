#pragma once

#include "../Imgui/IMGUI/imgui.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace player_armor {

// 预览项和旧版拆分标签都归并到这一个头盔|护甲文本项，避免重复显示。
inline constexpr const char* kPreviewLabel = "45|12";
inline constexpr const char* kWeaponPreviewLabel = "M4A1";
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

// 护甲等级颜色固定，不跟随用户配置的物资品质配色变化。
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

inline std::string FormatValue(int, float durability, bool equipped)
{
    // 未装备、负值和非有限耐久统一显示为 0；过大的整数先夹紧再取整，避免转换溢出。
    if (!equipped) return "0";
    if (!std::isfinite(durability) || durability <= 0.0f) return "0";
    const double value = (std::min)(static_cast<double>(durability),
                                   static_cast<double>((std::numeric_limits<int>::max)()));
    return std::to_string(static_cast<int>(value));
}

inline std::string FormatValue(int level, float durability)
{
    return FormatValue(level, durability, NormalizeLevel(level) != 0);
}

struct Label
{
    // 最终显示文本为“头盔|护甲”，两个等级同时决定各自数值颜色。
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
                       bool helmetEquipped, bool armorEquipped)
{
    Label label;
    label.helmetLevel = NormalizeLevel(helmetLevel);
    label.armorLevel = NormalizeLevel(armorLevel);
    // 是否显示由调用方的护甲开关和距离过滤决定；空槽仍显示 0，
    // 这样范围占位项与真实角色保持同一种三段布局。
    label.visible = true;
    label.helmet = FormatValue(label.helmetLevel, helmetHp, helmetEquipped);
    label.armor = FormatValue(label.armorLevel, armorHp, armorEquipped);
    return label;
}

inline Label MakeLabel(int helmetLevel, float helmetHp, int armorLevel, float armorHp)
{
    return MakeLabel(helmetLevel, helmetHp, armorLevel, armorHp,
                     NormalizeLevel(helmetLevel) != 0, NormalizeLevel(armorLevel) != 0);
}

// 从角色框顶部向上堆叠居中文本行，并为顶部血条预留 12 像素间隔。
class TopLabelLayout
{
public:
    TopLabelLayout(float centerX, float boxTop, float fontSize, bool topHealthBar)
        : centerX_(centerX), cursorY_(boxTop - (topHealthBar ? 12.0f : 4.0f)), fontSize_(fontSize)
    {
    }

    ImVec2 Next(float textWidth)
    {
        cursorY_ -= fontSize_;
        const ImVec2 position(centerX_ - textWidth * 0.5f, cursorY_);
        cursorY_ -= 2.0f;
        return position;
    }

    float Top() const { return cursorY_; }

private:
    float centerX_;
    float cursorY_;
    float fontSize_;
};

// 实时 ESP 与设置页预览共用三段式布局，保证两边宽度和颜色规则一致。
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

// 兼容旧版“头/甲”两个独立配置项：找到任一旧项后合并成新预览项，
// 并把护甲与武器预览统一移动到设置页顶部的共享区域。
template <typename Item>
inline void NormalizePreviewItems(std::vector<Item>& items, int topPosition)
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
    if (anchor != items.end()) {
        const auto anchorIndex = static_cast<size_t>(anchor - items.begin());
        anchor->name = kPreviewLabel;
        for (size_t i = items.size(); i-- > 0;) {
            if (i != anchorIndex && IsPreviewLabel(items[i].name)) {
                items.erase(items.begin() + i);
            }
        }
    }

    for (auto& item : items) {
        if (IsPreviewLabel(item.name) || item.name == kWeaponPreviewLabel) {
            item.position = topPosition;
        }
    }
}

} // namespace player_armor
