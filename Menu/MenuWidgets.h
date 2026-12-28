#pragma once
#include <cstddef>
#include <d3d11.h>
#include "../Imgui/IMGUI/imgui.h"
#include "MenuTheme.h"

namespace MenuUI {

// 图标、按钮语义和复合控件是菜单页面的统一表现层，
// 不直接持有业务配置所有权；值通过指针或引用由调用方传入。
enum class Icon {
    None = 0,
    BrandLogo,
    // Navigation / Page
    Eye, Package, Radar, Crosshair, Sliders,
    // Card / Domain
    User, Palette, Bell, Crown, Bot, MapPin, Shield,
    Gem, Trophy, Skull, BoxOpen, Map, Compass, Globe,
    Zap, Mouse, Layers, Keyboard, Monitor, Activity,
    // Actions / Utilities
    Save, Refresh, Link, Unlink, Copy, Sync,
    Check, XMark, Sparkles, Shuffle, Play, Download, Trash, Search
};

struct NavDef {
    const char* id;
    const char* label;
    Icon icon;
};

enum class ButtonKind {
    Primary = 0,
    Secondary,
    Danger
};

// 以 center 为中心、以 size 为外接尺寸绘制矢量图标。
void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col);

// 查询虚拟键名称，并对 0..255 范围做边界检查。
const char* KeyName(int vk);

// 语义化通知封装，避免旧代码把错误级别误用成其他 Toast 类型。
void ToastSuccess(const char* msg, int ms = 3000);
void ToastWarning(const char* msg, int ms = 3500);
void ToastError(const char* msg, int ms = 4500);
void ToastInfo(const char* msg, int ms = 3000);

// 为上一个 ImGui 项显示统一的浅色悬停提示。
void Tooltip(const char* text);

// 动态高度白色卡片容器：双层面阴影、细边框和可选图标徽标。
void BeginCard(const char* id, const char* title, float width, const char* subtitle = nullptr,
               Icon icon = Icon::None, const ImVec4* iconAccent = nullptr, const ImVec4* iconBg = nullptr,
               float minHeight = 0.0f);
void EndCard();

// 侧栏导航：活动项使用带平滑过渡的胶囊高亮。
bool SidebarNav(const char* id, const NavDef* items, int count, int& activeIdx, float width);

// 胶囊式分段选择器，活动滑块使用平滑位移动画。
bool SegmentedControl(const char* id, const char* const* labels, int count, int& current,
                      float totalWidth = 0.0f, float height = 34.0f);

// 带平滑动画的整行胶囊开关。
bool Toggle(const char* label, bool* value, const char* tooltip = nullptr);

// 标签、可点击色块和开关组合成一行。
bool ColorToggle(const char* label, bool* value, float col[4], const char* tooltip = nullptr);

// 只包含标签与可点击色块的颜色行。
bool ColorRow(const char* label, float col[4], const char* tooltip = nullptr);

// 细轨滑块：显示动画填充、光晕滑块和右上角数值标签。
bool SliderFloat(const char* label, float* value, float minVal, float maxVal,
                 const char* fmt = "%.0f", const char* unit = "", const char* tooltip = nullptr);
bool SliderInt(const char* label, int* value, int minVal, int maxVal,
               const char* unit = "", const char* tooltip = nullptr);

// 白色下拉框：带旋转箭头和自绘圆角弹层。
bool Dropdown(const char* label, int* current, const char* const* items, int count, const char* tooltip = nullptr);

// 按键绑定捕获控件：监听时显示脉冲轮廓，Esc 取消，Del/Backspace 清空。
bool Keybind(const char* label, int* vkCode, const char* tooltip = nullptr);

// 带悬停/按下动画及可选前置图标的通用按钮。
bool Button(const char* label, float width = 0.0f, float height = 36.0f,
            ButtonKind kind = ButtonKind::Secondary, bool disabled = false, Icon icon = Icon::None);

// 带标签和聚焦动画的单行文本输入框，显式携带缓冲区长度以防越界。
bool TextInput(const char* id, const char* label, const char* hint, char* buf, size_t bufSize);

// 带前置放大镜和清除按钮的搜索输入框。
bool SearchInput(const char* id, const char* hint, char* buf, size_t bufSize, float width = 0.0f);

// 用于多选网格的紧凑动画标签按钮。
bool ChipToggle(const char* id, const char* label, bool* value, float width, float height = 30.0f);

// 容器筛选的纵向复合卡片：高价值标记、勾选环、图标底座和颜色标签。
bool ContainerGalleryCard(ID3D11ShaderResourceView* tex, const char* label, bool* enabled,
                          float col[4], bool highValue, float width);

// 地面物资品质等级的复合卡片：左侧色条、等级徽标、勾选环和颜色标签。
bool QualityTierCard(const char* tierCode, const char* label, bool* enabled, float col[4], float width);

// 武器分段标签栏：活动项平滑滑动，并用绿点表示该槽位配置已启用。
bool WeaponTabBar(const char* id, const char* const* labels, const bool* activeDots,
                  int count, int& current, float totalWidth);

// 可交互人体命中框选择器，提供快捷预设以及图形/列表两种编辑模式。
void BodyHitboxSelector(const char* id, bool* hitboxArr, float width);

// 状态胶囊徽标，可选择是否在左侧显示彩色圆点。
void StatusPill(const char* text, const ImVec4& bg, const ImVec4& fg, bool withDot = true);

// 诊断信息的紧凑键值行，底部带浅色分隔线。
void InfoRow(const char* key, const char* value);

// 卡片内部的次级标题，带强调色短条和延伸分隔线。
void SectionLabel(const char* text);

} // namespace MenuUI
