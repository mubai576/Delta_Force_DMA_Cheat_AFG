#pragma once
#include "../Imgui/IMGUI/imgui.h"
#include "../Imgui/IMGUI/imgui_settings.h"

namespace MenuTheme {

// 菜单统一浅色主题。颜色集中于此处，页面与控件不应自行硬编码视觉值。
inline const ImVec4 kSidebarBg     = ImVec4(0.937f, 0.949f, 0.969f, 1.00f); // #EFF2F7
inline const ImVec4 kCanvasBg      = ImVec4(0.965f, 0.973f, 0.984f, 1.00f); // #F6F8FB
inline const ImVec4 kCanvasTop     = ImVec4(0.976f, 0.984f, 0.996f, 1.00f); // #F9FBFE
inline const ImVec4 kCanvasBottom  = ImVec4(0.949f, 0.961f, 0.980f, 1.00f); // #F2F5FA
inline const ImVec4 kCardBg        = ImVec4(1.000f, 1.000f, 1.000f, 1.00f); // #FFFFFF
inline const ImVec4 kCardBorder    = ImVec4(0.886f, 0.910f, 0.941f, 1.00f); // #E2E8F0
inline const ImVec4 kDivider       = ImVec4(0.910f, 0.929f, 0.953f, 1.00f); // #E8EDF3
inline const ImVec4 kControlBg     = ImVec4(0.973f, 0.980f, 0.988f, 1.00f); // #F8FAFC
inline const ImVec4 kControlHover  = ImVec4(0.945f, 0.961f, 0.976f, 1.00f); // #F1F5F9
inline const ImVec4 kControlBorder = ImVec4(0.824f, 0.855f, 0.898f, 1.00f); // #D2DAE5
inline const ImVec4 kTrackBg       = ImVec4(0.878f, 0.902f, 0.933f, 1.00f); // #E0E6EE
inline const ImVec4 kToggleOff     = ImVec4(0.796f, 0.835f, 0.882f, 1.00f); // #CBD5E1
inline const ImVec4 kSegTrackBg    = ImVec4(0.914f, 0.933f, 0.961f, 1.00f); // #E9EEF5

inline const ImVec4 kTextPrimary   = ImVec4(0.067f, 0.094f, 0.153f, 1.00f); // #111827
inline const ImVec4 kTextSecondary = ImVec4(0.392f, 0.455f, 0.545f, 1.00f); // #64748B
inline const ImVec4 kTextMuted     = ImVec4(0.580f, 0.639f, 0.722f, 1.00f); // #94A3B8

inline const ImVec4 kAccent        = ImVec4(0.145f, 0.388f, 0.922f, 1.00f); // #2563EB
inline const ImVec4 kAccentHover   = ImVec4(0.114f, 0.306f, 0.847f, 1.00f); // #1D4ED8
inline const ImVec4 kAccentSoft    = ImVec4(0.937f, 0.965f, 1.000f, 1.00f); // #EFF6FF
inline const ImVec4 kAccentBorder  = ImVec4(0.749f, 0.859f, 0.996f, 1.00f); // #BFDBFE

inline const ImVec4 kSuccess       = ImVec4(0.086f, 0.639f, 0.290f, 1.00f); // #16A34A
inline const ImVec4 kSuccessSoft   = ImVec4(0.925f, 0.992f, 0.961f, 1.00f); // #ECFDF5
inline const ImVec4 kWarning       = ImVec4(0.851f, 0.467f, 0.024f, 1.00f); // #D97706
inline const ImVec4 kWarningSoft   = ImVec4(1.000f, 0.984f, 0.922f, 1.00f); // #FFFBEB
inline const ImVec4 kDanger        = ImVec4(0.863f, 0.149f, 0.149f, 1.00f); // #DC2626
inline const ImVec4 kDangerHover   = ImVec4(0.725f, 0.110f, 0.110f, 1.00f); // #B91C1C
inline const ImVec4 kDangerSoft    = ImVec4(0.996f, 0.949f, 0.949f, 1.00f); // #FEF2F2

inline const ImVec4 kShadowWindow   = ImVec4(0.059f, 0.090f, 0.165f, 0.14f); // soft slate shadow
inline const ImVec4 kShadowCard     = ImVec4(0.059f, 0.090f, 0.165f, 0.05f);
inline const ImVec4 kCardShadowNear = ImVec4(0.059f, 0.090f, 0.165f, 0.045f);
inline const ImVec4 kCardShadowFar  = ImVec4(0.059f, 0.090f, 0.165f, 0.025f);
inline const ImVec4 kAccentGlow     = ImVec4(0.145f, 0.388f, 0.922f, 0.160f);

inline const ImVec4 kGold           = ImVec4(0.851f, 0.467f, 0.024f, 1.00f); // #D97706
inline const ImVec4 kGoldSoft       = ImVec4(0.996f, 0.953f, 0.780f, 1.00f); // #FEF3C7
inline const ImVec4 kGoldBorder     = ImVec4(0.992f, 0.902f, 0.541f, 1.00f); // #FDE68A
inline const ImVec4 kViolet         = ImVec4(0.486f, 0.227f, 0.929f, 1.00f); // #7C3AED
inline const ImVec4 kVioletSoft     = ImVec4(0.961f, 0.953f, 1.000f, 1.00f); // #F5F3FF

// 固定窗口和卡片布局度量，供 Menu.cpp 与复合控件共同使用。
inline constexpr float kWindowWidth     = 1080.0f;
inline constexpr float kWindowHeight    = 700.0f;
inline constexpr float kSidebarWidth    = 216.0f;
inline constexpr float kHeaderHeight    = 62.0f;
inline constexpr float kWindowRounding  = 14.0f;
inline constexpr float kCardRounding    = 12.0f;
inline constexpr float kControlRounding = 8.0f;
inline constexpr float kCardPadding     = 18.0f;
inline constexpr float kGridGap         = 18.0f;

// 兼容旧配置中以 0..255 保存的颜色数组，并统一夹紧到 ImGui 使用的 0..1。
inline ImVec4 NormalizeColor(const float col[4]) {
    const bool byteScale = (col[0] > 1.001f || col[1] > 1.001f || col[2] > 1.001f || col[3] > 1.001f);
    const float div = byteScale ? 255.0f : 1.0f;
    auto clamp01 = [](float v) {
        if (v < 0.0f) return 0.0f;
        if (v > 1.0f) return 1.0f;
        return v;
    };
    return ImVec4(clamp01(col[0] / div), clamp01(col[1] / div), clamp01(col[2] / div), clamp01(col[3] / div));
}

inline void NormalizeColorInPlace(float col[4]) {
    const ImVec4 n = NormalizeColor(col);
    col[0] = n.x;
    col[1] = n.y;
    col[2] = n.z;
    col[3] = n.w;
}

inline void Apply() {
    // 同时设置原生 ImGui 样式和旧版 c::* 主题令牌，
    // 保证分叉控件、提示框与新版页面的视觉状态一致。
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowPadding     = ImVec2(0.0f, 0.0f);
    style.FramePadding      = ImVec2(12.0f, 7.0f);
    style.ItemSpacing       = ImVec2(10.0f, 10.0f);
    style.ItemInnerSpacing  = ImVec2(6.0f, 6.0f);
    style.WindowBorderSize  = 0.0f;
    style.ChildBorderSize   = 0.0f;
    style.PopupBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;
    style.WindowRounding    = kWindowRounding;
    style.ChildRounding     = 0.0f;
    style.FrameRounding     = kControlRounding;
    style.PopupRounding     = 10.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding      = 6.0f;
    style.ScrollbarSize     = 6.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                 = kTextPrimary;
    colors[ImGuiCol_TextDisabled]         = kTextMuted;
    colors[ImGuiCol_WindowBg]             = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ChildBg]              = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_PopupBg]              = kCardBg;
    colors[ImGuiCol_Border]               = kCardBorder;
    colors[ImGuiCol_BorderShadow]         = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_FrameBg]              = kControlBg;
    colors[ImGuiCol_FrameBgHovered]       = kControlHover;
    colors[ImGuiCol_FrameBgActive]        = kCardBg;
    colors[ImGuiCol_Button]               = kControlBg;
    colors[ImGuiCol_ButtonHovered]        = kControlHover;
    colors[ImGuiCol_ButtonActive]         = kAccentSoft;
    colors[ImGuiCol_Header]               = kAccentSoft;
    colors[ImGuiCol_HeaderHovered]        = kControlHover;
    colors[ImGuiCol_HeaderActive]         = kAccentSoft;
    colors[ImGuiCol_Separator]            = kDivider;
    colors[ImGuiCol_ScrollbarBg]          = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_ScrollbarGrab]        = ImVec4(0.58f, 0.64f, 0.72f, 0.40f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.39f, 0.45f, 0.55f, 0.60f);
    colors[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.28f, 0.33f, 0.41f, 0.80f);
    colors[ImGuiCol_CheckMark]            = kAccent;
    colors[ImGuiCol_SliderGrab]           = kAccent;
    colors[ImGuiCol_SliderGrabActive]     = kAccentHover;
    colors[ImGuiCol_TextSelectedBg]       = ImVec4(0.145f, 0.388f, 0.922f, 0.18f);

    // Keep legacy c::* tokens in sync for forked InputTextEx, notify.h, and 悬浮提示.
    c::accent                = kAccent;
    c::shadow                = kShadowWindow;
    c::white_light           = kControlBorder;
    c::bg::background        = kCanvasBg;
    c::bg::outline           = kCardBorder;
    c::bg::top_bg            = kSidebarBg;
    c::bg::rounding          = kWindowRounding;
    c::child::background     = kCardBg;
    c::child::border         = kCardBorder;
    c::child::lines          = kDivider;
    c::child::rounding       = kCardRounding;
    c::checkbox::background  = kControlBg;
    c::checkbox::outline     = kControlBorder;
    c::checkbox::mark        = kCardBg;
    c::checkbox::rounding    = kControlRounding;
    c::slider::background    = kTrackBg;
    c::slider::rounding      = kControlRounding;
    c::button::background    = kCardBg;
    c::button::outline       = kCardBorder;
    c::button::rounding      = 8.0f;
    c::combo::background     = kControlBg;
    c::combo::outline        = kControlBorder;
    c::combo::rounding       = kControlRounding;
    c::keybind::background   = kControlBg;
    c::keybind::rounding     = kControlRounding;
    c::input::background     = kControlBg;
    c::input::outline        = kControlBorder;
    c::input::rounding       = kControlRounding;
    c::picker::background    = kCardBg;
    c::picker::rounding      = kControlRounding;
    c::tabs::line            = kDivider;
    c::text::text_active     = kTextPrimary;
    c::text::text_hov        = kTextSecondary;
    c::text::text            = kTextSecondary;
    c::scrollbar::bar_active = ImVec4(0.28f, 0.33f, 0.41f, 0.80f);
    c::scrollbar::bar_hov    = ImVec4(0.39f, 0.45f, 0.55f, 0.60f);
    c::scrollbar::bar        = ImVec4(0.58f, 0.64f, 0.72f, 0.40f);
    c::popup_elements::filling = ImVec4(1.0f, 1.0f, 1.0f, 0.96f);
    c::popup_elements::cog     = kTextPrimary;
}

} // namespace MenuTheme
