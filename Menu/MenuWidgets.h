#pragma once
#include <cstddef>
#include <d3d11.h>
#include "../Imgui/IMGUI/imgui.h"
#include "MenuTheme.h"

namespace MenuUI {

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

// Draw a crisp vector icon centered at `center` with bounding diameter `size`.
void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col);

// Bounds-checked virtual-key label lookup (0..255).
const char* KeyName(int vk);

// Semantic toast helpers (fixed from legacy ImGuiToastType_Error misuse).
void ToastSuccess(const char* msg, int ms = 3000);
void ToastWarning(const char* msg, int ms = 3500);
void ToastError(const char* msg, int ms = 4500);
void ToastInfo(const char* msg, int ms = 3000);

// Clean light-theme hover tooltip for the last item.
void Tooltip(const char* text);

// Dynamic-height white card container with soft 2-layer shadow, hairline border & optional icon badge.
void BeginCard(const char* id, const char* title, float width, const char* subtitle = nullptr,
               Icon icon = Icon::None, const ImVec4* iconAccent = nullptr, const ImVec4* iconBg = nullptr,
               float minHeight = 0.0f);
void EndCard();

// Sidebar navigation list with smoothly gliding active pill and hover transitions.
bool SidebarNav(const char* id, const NavDef* items, int count, int& activeIdx, float width);

// Pill-style segmented control with gliding elevated white active thumb.
bool SegmentedControl(const char* id, const char* const* labels, int count, int& current,
                      float totalWidth = 0.0f, float height = 34.0f);

// Smooth animated capsule toggle switch (full-width row).
bool Toggle(const char* label, bool* value, const char* tooltip = nullptr);

// Label + clickable color swatch + animated capsule toggle.
bool ColorToggle(const char* label, bool* value, float col[4], const char* tooltip = nullptr);

// Standalone label + clickable color swatch row.
bool ColorRow(const char* label, float col[4], const char* tooltip = nullptr);

// Modern thin-track sliders with animated fill, halo knob, and top-right value pill.
bool SliderFloat(const char* label, float* value, float minVal, float maxVal,
                 const char* fmt = "%.0f", const char* unit = "", const char* tooltip = nullptr);
bool SliderInt(const char* label, int* value, int minVal, int maxVal,
               const char* unit = "", const char* tooltip = nullptr);

// Clean white select box with rotating chevron & custom-drawn rounded popup list.
bool Dropdown(const char* label, int* current, const char* const* items, int count, const char* tooltip = nullptr);

// Pill keybind capture widget with pulsing halo while listening (ESC cancels, Del/Back clears).
bool Keybind(const char* label, int* vkCode, const char* tooltip = nullptr);

// Modern styled button with hover/press animation and optional leading icon.
bool Button(const char* label, float width = 0.0f, float height = 36.0f,
            ButtonKind kind = ButtonKind::Secondary, bool disabled = false, Icon icon = Icon::None);

// Labeled single-line text input with animated focus ring using exact buffer size.
bool TextInput(const char* id, const char* label, const char* hint, char* buf, size_t bufSize);

// Search bar input with leading magnifier icon and clear button.
bool SearchInput(const char* id, const char* hint, char* buf, size_t bufSize, float width = 0.0f);

// Compact chip button with smooth animation for multi-select grids.
bool ChipToggle(const char* id, const char* label, bool* value, float width, float height = 30.0f);

// Composite vertical visual card for container screening (high-value badge, check ring, pedestal icon, color pill).
bool ContainerGalleryCard(ID3D11ShaderResourceView* tex, const char* label, bool* enabled,
                          float col[4], bool highValue, float width);

// Composite rarity tier tile for ground loot quality levels (left bar, tier code badge, check ring, color pill).
bool QualityTierCard(const char* tierCode, const char* label, bool* enabled, float col[4], float width);

// Weapon segmented tab bar with gliding active thumb and green status dots for enabled weapon configs.
bool WeaponTabBar(const char* id, const char* const* labels, const bool* activeDots,
                  int count, int& current, float totalWidth);

// Interactive anatomical human hitbox selector with quick presets and visual/list mode toggle.
void BodyHitboxSelector(const char* id, bool* hitboxArr, float width);

// Status pill badge with optional colored dot.
void StatusPill(const char* text, const ImVec4& bg, const ImVec4& fg, bool withDot = true);

// Compact key/value row for diagnostics with faint bottom divider.
void InfoRow(const char* key, const char* value);

// Subtle section subheading inside a card with accent bar and extending hairline.
void SectionLabel(const char* text);

} // namespace MenuUI
