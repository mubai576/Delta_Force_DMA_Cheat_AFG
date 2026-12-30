#define IMGUI_DEFINE_MATH_OPERATORS
#include "MenuWidgets.h"
#include "../ImguiBase/imguibase.h"
#include "../Imgui/IMGUI/imgui_internal.h"
#include <Windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// 本文件实现 MenuWidgets.h 声明的全部控件。所有状态都只服务于 ImGui 主线程：
// 动画缓存按控件 ID 隔离，卡片分隔器使用固定池，避免 vector 重分配破坏底层指针。

namespace MenuUI {
namespace {

const char* const kKeyNames[256] = {
    "-", "LMB", "RMB", "CN", "MMB", "MB4", "MB5", "-",
    "BACK", "TAB", "-", "-", "CLEAR", "ENTER", "-", "-",
    "SHIFT", "CTRL", "ALT", "PAUSE", "CAPS", "KANA", "-", "JUNJA",
    "FINAL", "KANJI", "-", "ESC", "CONV", "NCONV", "ACC", "MODE",
    "SPACE", "PGUP", "PGDN", "END", "HOME", "LEFT", "UP", "RIGHT",
    "DOWN", "SEL", "PRINT", "EXEC", "SNAP", "INS", "DEL", "HELP",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
    "-", "-", "-", "-", "-", "-", "-",
    "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "LWIN", "RWIN", "APP", "-", "SLEEP",
    "NUM0", "NUM1", "NUM2", "NUM3", "NUM4", "NUM5", "NUM6", "NUM7", "NUM8", "NUM9",
    "MUL", "ADD", "SEP", "MIN", "DEC", "DIV",
    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    "F13", "F14", "F15", "F16", "F17", "F18", "F19", "F20", "F21", "F22", "F23", "F24",
    "-", "-", "-", "-", "-", "-", "-", "-",
    "NUMLK", "SCRLK", "EQU", "MAS", "TOY", "OYA", "OYA",
    "-", "-", "-", "-", "-", "-", "-", "-", "-",
    "LSHIFT", "RSHIFT", "LCTRL", "RCTRL", "LALT", "RALT",
    "-", "-", "-", "-", "-", "-", "-", "-", "-", "-",
    "-", "-", "-", "-", "-", "-", "-", "-", "-", "-",
    ";", "=", ",", "-", ".", "/", "`",
    "-", "-", "-", "-", "-", "-", "-", "-", "-", "-",
    "-", "-", "-", "-", "-", "-", "-", "-", "-", "-",
    "-", "-", "-", "-", "-", "-",
    "[", "\\", "]", "'", "-", "-", "-", "-", "-", "-"
};

ImFont* BodyFont()    { return font::calibri_regular ? font::calibri_regular : ImGui::GetFont(); }
ImFont* BoldFont()    { return font::calibri_bold_hint ? font::calibri_bold_hint : BodyFont(); }
ImFont* CaptionFont() { return BodyFont(); }

constexpr float kBodySize    = 14.0f;
constexpr float kTitleSize   = 15.0f;
constexpr float kCaptionSize = 12.0f;

constexpr float kPi = 3.14159265358979323846f;

ImVec2 MeasureText(ImFont* f, float sz, const char* text) {
    if (!text || !*text) return ImVec2(0.0f, sz);
    const char* end = ImGui::FindRenderedTextEnd(text);
    if (!f) return ImGui::CalcTextSize(text, end);
    return f->CalcTextSizeA(sz, 10000.0f, 0.0f, text, end);
}

void DrawTextLabel(ImDrawList* dl, ImFont* f, float sz, ImVec2 pos, ImU32 col, const char* text) {
    if (!dl || !text || !*text) return;
    const char* end = ImGui::FindRenderedTextEnd(text);
    const ImVec2 snapped(std::floor(pos.x + 0.5f), std::floor(pos.y + 0.5f));
    if (f) dl->AddText(f, sz, snapped, col, text, end);
    else   dl->AddText(snapped, col, text, end);
}

ImVec4 LerpVec4(const ImVec4& a, const ImVec4& b, float t) {
    return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                  a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t);
}

// 微软雅黑的中文字形上升高度会带来视觉偏上，因此补偿 1 像素做视觉居中。
float CenterTextY(float boxY, float boxH, float textH) {
    return boxY + (boxH - textH) * 0.5f - 1.0f;
}

ImVec4 WithAlpha(const ImVec4& c, float a) {
    return ImVec4(c.x, c.y, c.z, a);
}

// 与帧率无关的指数插值动画缓存；按 ImGui ID 保存进度，并在规模过大时清空。
std::unordered_map<ImGuiID, float> g_anim;

float AnimLerp(ImGuiID id, float target, float speed = 14.0f) {
    if (g_anim.size() > 2048) g_anim.clear();
    auto it = g_anim.find(id);
    if (it == g_anim.end()) {
        g_anim.emplace(id, target);
        return target;
    }
    const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.05f);
    const float k = 1.0f - std::exp(-speed * dt);
    float v = it->second + (target - it->second) * k;
    if (std::fabs(v - target) < 0.001f) v = target;
    it->second = v;
    return v;
}

// 每个命中框控件独立记忆展示模式：false 为人体图，true 为标签列表。
std::unordered_map<ImGuiID, bool> g_hitboxListMode;

// 固定的 ImDrawListSplitter 池；分隔器地址会被 ImGui 临时记录，
// 不能值存进 std::vector，否则扩容会破坏正在使用的指针。
constexpr int kMaxCardDepth = 8;
ImDrawListSplitter g_cardSplitters[kMaxCardDepth];

struct CardState {
    ImDrawList* dl = nullptr;
    ImVec2 startPos{};
    float width = 0.0f;
    float minHeight = 0.0f;
    int splitterIdx = -1;
};
std::vector<CardState> g_cardStack;

void DrawColorSwatchPopup(const char* popupId, float col[4], ImVec2 swatchMin, ImVec2 swatchMax,
                          float rounding = 5.0f, bool drawSwatch = true) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (drawSwatch) {
        const ImVec4 norm = MenuTheme::NormalizeColor(col);
        const ImU32 fill = ImGui::GetColorU32(ImVec4(norm.x, norm.y, norm.z, 1.0f));
        dl->AddRectFilled(swatchMin, swatchMax, fill, rounding);
        dl->AddRect(swatchMin, swatchMax, IM_COL32(15, 23, 42, 34), rounding, 0, 1.0f);
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 12.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 10.0f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, MenuTheme::kCardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, MenuTheme::kCardBorder);
    if (ImGui::BeginPopup(popupId)) {
        MenuTheme::NormalizeColorInPlace(col);

        // Curated quick-preset swatches
        static const ImVec4 kPresets[8] = {
            ImVec4(0.937f, 0.267f, 0.267f, 1.0f), // Red    #EF4444
            ImVec4(0.976f, 0.451f, 0.086f, 1.0f), // Orange #F97316
            ImVec4(0.918f, 0.702f, 0.031f, 1.0f), // Gold   #EAB308
            ImVec4(0.133f, 0.773f, 0.369f, 1.0f), // Green  #22C55E
            ImVec4(0.024f, 0.714f, 0.831f, 1.0f), // Cyan   #06B6D4
            ImVec4(0.145f, 0.388f, 0.922f, 1.0f), // Blue   #2563EB
            ImVec4(0.545f, 0.361f, 0.965f, 1.0f), // Violet #8B5CF6
            ImVec4(1.000f, 1.000f, 1.000f, 1.0f), // White  #FFFFFF
        };

        ImDrawList* pdl = ImGui::GetWindowDrawList();
        const float dotSz = 20.0f;
        const float gap = 6.0f;
        ImGui::PushID("presets");
        for (int i = 0; i < 8; ++i) {
            if (i > 0) ImGui::SameLine(0.0f, gap);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            const bool clicked = ImGui::InvisibleButton("##p", ImVec2(dotSz, dotSz));
            const bool hov = ImGui::IsItemHovered();
            ImGui::PopID();

            const ImVec2 c(p.x + dotSz * 0.5f, p.y + dotSz * 0.5f);
            const float r = hov ? (dotSz * 0.5f) : (dotSz * 0.44f);
            pdl->AddCircleFilled(c, r, ImGui::GetColorU32(kPresets[i]), 20);
            pdl->AddCircle(c, r, IM_COL32(15, 23, 42, hov ? 90 : 38), 20, hov ? 1.5f : 1.0f);

            const bool match = std::fabs(col[0] - kPresets[i].x) < 0.02f &&
                               std::fabs(col[1] - kPresets[i].y) < 0.02f &&
                               std::fabs(col[2] - kPresets[i].z) < 0.02f;
            if (match) {
                const ImU32 ck = (i == 7) ? IM_COL32(17, 24, 39, 255) : IM_COL32(255, 255, 255, 255);
                DrawIcon(pdl, Icon::Check, c, 11.0f, ck);
            }

            if (clicked) {
                col[0] = kPresets[i].x;
                col[1] = kPresets[i].y;
                col[2] = kPresets[i].z;
                if (col[3] <= 0.01f) col[3] = 1.0f;
            }
        }
        ImGui::PopID();

        const ImVec2 divP = ImGui::GetCursorScreenPos();
        const float divW = 8.0f * dotSz + 7.0f * gap;
        pdl->AddLine(ImVec2(divP.x, divP.y + 4.0f), ImVec2(divP.x + divW, divP.y + 4.0f),
                     ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);
        ImGui::Dummy(ImVec2(divW, 10.0f));

        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f));
        ImGui::ColorPicker4("##picker", col,
            ImGuiColorEditFlags_NoSidePreview |
            ImGuiColorEditFlags_AlphaBar |
            ImGuiColorEditFlags_NoSmallPreview |
            ImGuiColorEditFlags_AlphaPreview);
        ImGui::PopStyleVar();
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(2);
}

void DrawSwitchInternal(ImDrawList* dl, ImGuiID id, ImVec2 pos, bool checked, bool hovered) {
    const float w = 38.0f;
    const float h = 21.0f;
    const float target = checked ? 1.0f : 0.0f;
    const float t = AnimLerp(id, target, 16.0f);
    const float ht = AnimLerp(id + 0x9E3779u, hovered ? 1.0f : 0.0f, 16.0f);

    const ImVec4 offCol = LerpVec4(MenuTheme::kToggleOff, MenuTheme::kControlBorder, ht);
    const ImVec4 onCol  = LerpVec4(MenuTheme::kAccent, MenuTheme::kAccentHover, ht * 0.7f);
    const ImVec4 bg = LerpVec4(offCol, onCol, t);
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(bg), h * 0.5f);

    const float stretch = 4.0f * t * (1.0f - t);
    const float knobH = 15.0f;
    const float knobW = knobH + 3.2f * stretch;
    const float pad = 3.0f;
    const float travel = w - pad * 2.0f - knobW;
    const float kx0 = pos.x + pad + t * travel;
    const float ky0 = pos.y + (h - knobH) * 0.5f;

    dl->AddRectFilled(ImVec2(kx0, ky0 + 1.0f), ImVec2(kx0 + knobW, ky0 + knobH + 1.0f),
                      IM_COL32(15, 23, 42, 34), knobH * 0.5f);
    dl->AddRectFilled(ImVec2(kx0, ky0), ImVec2(kx0 + knobW, ky0 + knobH),
                      IM_COL32(255, 255, 255, 255), knobH * 0.5f);
}

// Anatomical hitbox node metadata (strictly using valid 17 indices — never 7 or 11).
struct HitboxNode {
    const char* label;
    int index;
    float nx;
    float ny;
};

constexpr HitboxNode kHitboxNodes[17] = {
    { u8"头部", 0,  0.50f, 0.13f },
    { u8"脖子", 1,  0.50f, 0.22f },
    { u8"胸腔", 2,  0.50f, 0.34f },
    { u8"胃部", 3,  0.50f, 0.45f },
    { u8"裆部", 4,  0.50f, 0.56f },
    { u8"右肩", 5,  0.35f, 0.27f },
    { u8"右肘", 6,  0.28f, 0.42f },
    { u8"右腕", 8,  0.23f, 0.56f },
    { u8"左肩", 9,  0.65f, 0.27f },
    { u8"左肘", 10, 0.72f, 0.42f },
    { u8"左腕", 12, 0.77f, 0.56f },
    { u8"右腿", 13, 0.42f, 0.67f },
    { u8"右膝", 14, 0.41f, 0.79f },
    { u8"右踝", 15, 0.40f, 0.90f },
    { u8"左腿", 16, 0.58f, 0.67f },
    { u8"左膝", 17, 0.59f, 0.79f },
    { u8"左踝", 18, 0.60f, 0.90f },
};

// Edges referencing indices in kHitboxNodes (0..16)
constexpr int kSkeletonEdges[][2] = {
    { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 },
    { 1, 5 }, { 5, 6 }, { 6, 7 },
    { 1, 8 }, { 8, 9 }, { 9, 10 },
    { 4, 11 }, { 11, 12 }, { 12, 13 },
    { 4, 14 }, { 14, 15 }, { 15, 16 },
};

bool MiniPillBtn(const char* id, const char* label, bool active, float height = 24.0f) {
    ImFont* f = active ? BoldFont() : CaptionFont();
    const ImVec2 ts = MeasureText(f, 12.0f, label);
    const float w = ts.x + 16.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    const ImGuiID wid = ImGui::GetID("##mp");
    const bool clicked = ImGui::InvisibleButton("##mp", ImVec2(w, height));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    const float actT = AnimLerp(wid, active ? 1.0f : 0.0f, 16.0f);
    const float hovT = AnimLerp(wid + 1u, hovered ? 1.0f : 0.0f, 16.0f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec4 bg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT),
                         MenuTheme::kAccentSoft, actT);
    ImVec4 bd = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccent, actT * 0.85f);
    ImVec4 tc = LerpVec4(LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kTextPrimary, hovT),
                         MenuTheme::kAccent, actT);

    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + height), ImGui::GetColorU32(bg), 6.0f);
    dl->AddRect(pos, ImVec2(pos.x + w, pos.y + height), ImGui::GetColorU32(bd), 6.0f, 0, 1.0f);
    DrawTextLabel(dl, f, 12.0f,
                  ImVec2(pos.x + (w - ts.x) * 0.5f, CenterTextY(pos.y, height, ts.y)),
                  ImGui::GetColorU32(tc), label);
    return clicked;
}

} // namespace

void DrawIcon(ImDrawList* dl, Icon icon, ImVec2 center, float size, ImU32 col) {
    if (!dl || icon == Icon::None || size <= 0.0f) return;
    const float s = size * 0.5f;
    const float t = std::clamp(size * 0.105f, 1.35f, 2.0f);
    auto P = [&](float nx, float ny) { return ImVec2(center.x + nx * s, center.y + ny * s); };

    switch (icon) {
    case Icon::None:
        break;

    case Icon::BrandLogo: {
        // Crisp delta emblem (outer triangle + inner chevron cutout accent)
        ImVec2 outer[3] = { P(0.0f, -0.88f), P(0.86f, 0.72f), P(-0.86f, 0.72f) };
        dl->AddPolyline(outer, 3, col, ImDrawFlags_Closed, t * 1.15f);
        ImVec2 inner[3] = { P(-0.36f, 0.36f), P(0.0f, -0.24f), P(0.36f, 0.36f) };
        dl->AddPolyline(inner, 3, col, 0, t);
        dl->AddCircleFilled(P(0.0f, 0.44f), s * 0.14f, col, 10);
        break;
    }

    case Icon::Eye:
        dl->PathClear();
        dl->PathArcTo(P(0.0f, 0.66f), s * 1.16f, -2.18f, -0.96f, 14);
        dl->PathStroke(col, 0, t);
        dl->PathClear();
        dl->PathArcTo(P(0.0f, -0.66f), s * 1.16f, 0.96f, 2.18f, 14);
        dl->PathStroke(col, 0, t);
        dl->AddCircle(center, s * 0.32f, col, 14, t);
        dl->AddCircleFilled(center, s * 0.11f, col, 8);
        break;

    case Icon::Package: {
        // Isometric 3D box
        ImVec2 hex[6] = {
            P(0.0f, -0.88f), P(0.78f, -0.44f), P(0.78f, 0.44f),
            P(0.0f, 0.88f), P(-0.78f, 0.44f), P(-0.78f, -0.44f)
        };
        dl->AddPolyline(hex, 6, col, ImDrawFlags_Closed, t);
        dl->AddLine(P(-0.78f, -0.44f), P(0.0f, 0.0f), col, t);
        dl->AddLine(P(0.78f, -0.44f), P(0.0f, 0.0f), col, t);
        dl->AddLine(P(0.0f, 0.0f), P(0.0f, 0.88f), col, t);
        dl->AddLine(P(-0.39f, -0.66f), P(0.39f, -0.22f), col, t * 0.85f);
        break;
    }

    case Icon::Radar:
        dl->AddCircle(center, s * 0.86f, col, 22, t);
        dl->AddCircle(center, s * 0.44f, col, 16, t * 0.9f);
        dl->AddLine(center, P(0.60f, -0.60f), col, t);
        dl->AddCircleFilled(P(0.32f, -0.32f), s * 0.14f, col, 10);
        break;

    case Icon::Crosshair:
        dl->AddCircle(center, s * 0.62f, col, 22, t);
        dl->AddLine(P(-0.96f, 0.0f), P(-0.42f, 0.0f), col, t);
        dl->AddLine(P(0.42f, 0.0f), P(0.96f, 0.0f), col, t);
        dl->AddLine(P(0.0f, -0.96f), P(0.0f, -0.42f), col, t);
        dl->AddLine(P(0.0f, 0.42f), P(0.0f, 0.96f), col, t);
        dl->AddCircleFilled(center, s * 0.12f, col, 10);
        break;

    case Icon::Sliders:
        for (int row = -1; row <= 1; ++row) {
            const float ny = row * 0.54f;
            const float kx = (row == 0 ? 0.34f : (row < 0 ? -0.32f : 0.06f));
            dl->AddLine(P(-0.84f, ny), P(0.84f, ny), col, t);
            dl->AddCircleFilled(P(kx, ny), s * 0.23f, col, 12);
        }
        break;

    case Icon::User:
        dl->AddCircle(P(0.0f, -0.34f), s * 0.34f, col, 16, t);
        dl->PathClear();
        dl->PathArcTo(P(0.0f, 0.92f), s * 0.72f, -2.55f, -0.59f, 16);
        dl->PathStroke(col, 0, t);
        break;

    case Icon::Palette:
        dl->AddCircle(center, s * 0.80f, col, 20, t);
        dl->AddCircleFilled(P(-0.34f, -0.22f), s * 0.13f, col, 10);
        dl->AddCircleFilled(P(0.06f, -0.40f), s * 0.13f, col, 10);
        dl->AddCircleFilled(P(0.38f, -0.06f), s * 0.13f, col, 10);
        dl->AddCircleFilled(P(0.16f, 0.36f), s * 0.16f, col, 10);
        break;

    case Icon::Bell:
        dl->PathClear();
        dl->PathArcTo(P(0.0f, -0.10f), s * 0.56f, kPi, kPi * 2.0f, 14);
        dl->PathLineTo(P(0.56f, 0.36f));
        dl->PathLineTo(P(0.76f, 0.54f));
        dl->PathLineTo(P(-0.76f, 0.54f));
        dl->PathLineTo(P(-0.56f, 0.36f));
        dl->PathStroke(col, ImDrawFlags_Closed, t);
        dl->AddCircleFilled(P(0.0f, 0.78f), s * 0.14f, col, 10);
        break;

    case Icon::Crown: {
        ImVec2 pts[7] = {
            P(-0.78f, 0.58f), P(-0.84f, -0.34f), P(-0.34f, 0.06f),
            P(0.0f, -0.64f),  P(0.34f, 0.06f),  P(0.84f, -0.34f),
            P(0.78f, 0.58f)
        };
        dl->AddPolyline(pts, 7, col, ImDrawFlags_Closed, t);
        dl->AddLine(P(-0.70f, 0.30f), P(0.70f, 0.30f), col, t * 0.8f);
        break;
    }

    case Icon::Bot:
        dl->AddLine(P(0.0f, -0.88f), P(0.0f, -0.46f), col, t);
        dl->AddCircleFilled(P(0.0f, -0.88f), s * 0.12f, col, 10);
        dl->AddRect(P(-0.74f, -0.44f), P(0.74f, 0.62f), col, s * 0.28f, 0, t);
        dl->AddCircleFilled(P(-0.30f, 0.04f), s * 0.13f, col, 10);
        dl->AddCircleFilled(P(0.30f, 0.04f), s * 0.13f, col, 10);
        dl->AddLine(P(-0.26f, 0.34f), P(0.26f, 0.34f), col, t * 0.9f);
        break;

    case Icon::MapPin:
        dl->PathClear();
        dl->PathArcTo(P(0.0f, -0.22f), s * 0.56f, kPi * 0.82f, kPi * 2.18f, 16);
        dl->PathLineTo(P(0.0f, 0.86f));
        dl->PathStroke(col, ImDrawFlags_Closed, t);
        dl->AddCircle(P(0.0f, -0.22f), s * 0.22f, col, 12, t);
        break;

    case Icon::Shield: {
        ImVec2 pts[6] = {
            P(0.0f, -0.86f), P(0.74f, -0.54f), P(0.72f, 0.10f),
            P(0.0f, 0.86f),  P(-0.72f, 0.10f), P(-0.74f, -0.54f)
        };
        dl->AddPolyline(pts, 6, col, ImDrawFlags_Closed, t);
        ImVec2 ck[3] = { P(-0.30f, 0.02f), P(-0.08f, 0.26f), P(0.34f, -0.22f) };
        dl->AddPolyline(ck, 3, col, 0, t);
        break;
    }

    case Icon::Gem: {
        ImVec2 pts[5] = {
            P(-0.46f, -0.66f), P(0.46f, -0.66f), P(0.84f, -0.14f),
            P(0.0f, 0.78f), P(-0.84f, -0.14f)
        };
        dl->AddPolyline(pts, 5, col, ImDrawFlags_Closed, t);
        dl->AddLine(P(-0.84f, -0.14f), P(0.84f, -0.14f), col, t * 0.85f);
        dl->AddLine(P(-0.28f, -0.14f), P(0.0f, 0.78f), col, t * 0.75f);
        dl->AddLine(P(0.28f, -0.14f), P(0.0f, 0.78f), col, t * 0.75f);
        break;
    }

    case Icon::Trophy:
        dl->PathClear();
        dl->PathLineTo(P(-0.48f, -0.72f));
        dl->PathLineTo(P(0.48f, -0.72f));
        dl->PathArcTo(P(0.0f, -0.18f), s * 0.48f, 0.0f, kPi, 14);
        dl->PathStroke(col, ImDrawFlags_Closed, t);
        dl->AddLine(P(0.0f, 0.30f), P(0.0f, 0.74f), col, t);
        dl->AddLine(P(-0.40f, 0.74f), P(0.40f, 0.74f), col, t);
        dl->AddRect(P(-0.80f, -0.56f), P(-0.48f, -0.06f), col, s * 0.14f, 0, t * 0.9f);
        dl->AddRect(P(0.48f, -0.56f), P(0.80f, -0.06f), col, s * 0.14f, 0, t * 0.9f);
        break;

    case Icon::Skull:
        dl->PathClear();
        dl->PathArcTo(P(0.0f, -0.12f), s * 0.66f, kPi * 0.72f, kPi * 2.28f, 18);
        dl->PathLineTo(P(0.42f, 0.72f));
        dl->PathLineTo(P(-0.42f, 0.72f));
        dl->PathStroke(col, ImDrawFlags_Closed, t);
        dl->AddCircleFilled(P(-0.26f, -0.06f), s * 0.15f, col, 10);
        dl->AddCircleFilled(P(0.26f, -0.06f), s * 0.15f, col, 10);
        dl->AddLine(P(-0.14f, 0.48f), P(-0.14f, 0.72f), col, t * 0.85f);
        dl->AddLine(P(0.14f, 0.48f), P(0.14f, 0.72f), col, t * 0.85f);
        break;

    case Icon::BoxOpen: {
        ImVec2 body[4] = { P(-0.68f, -0.06f), P(0.68f, -0.06f), P(0.68f, 0.72f), P(-0.68f, 0.72f) };
        dl->AddPolyline(body, 4, col, ImDrawFlags_Closed, t);
        dl->AddLine(P(-0.68f, -0.06f), P(-0.88f, -0.52f), col, t);
        dl->AddLine(P(-0.88f, -0.52f), P(-0.10f, -0.52f), col, t);
        dl->AddLine(P(-0.10f, -0.52f), P(0.0f, -0.06f), col, t);
        dl->AddLine(P(0.68f, -0.06f), P(0.88f, -0.52f), col, t);
        dl->AddLine(P(0.88f, -0.52f), P(0.10f, -0.52f), col, t);
        dl->AddLine(P(0.10f, -0.52f), P(0.0f, -0.06f), col, t);
        break;
    }

    case Icon::Map: {
        ImVec2 pts[4] = { P(-0.84f, -0.50f), P(-0.28f, -0.76f), P(0.28f, -0.44f), P(0.84f, -0.72f) };
        ImVec2 bot[4] = { P(-0.84f, 0.70f),  P(-0.28f, 0.44f),  P(0.28f, 0.76f),  P(0.84f, 0.48f) };
        dl->AddPolyline(pts, 4, col, 0, t);
        dl->AddPolyline(bot, 4, col, 0, t);
        for (int i = 0; i < 4; ++i) dl->AddLine(pts[i], bot[i], col, t);
        break;
    }

    case Icon::Compass: {
        dl->AddCircle(center, s * 0.82f, col, 22, t);
        ImVec2 ndl[4] = { P(0.38f, -0.38f), P(0.12f, 0.12f), P(-0.38f, 0.38f), P(-0.12f, -0.12f) };
        dl->AddPolyline(ndl, 4, col, ImDrawFlags_Closed, t);
        dl->AddCircleFilled(center, s * 0.10f, col, 8);
        break;
    }

    case Icon::Globe:
        dl->AddCircle(center, s * 0.80f, col, 22, t);
        dl->AddLine(P(-0.78f, 0.0f), P(0.78f, 0.0f), col, t * 0.9f);
        dl->PathClear();
        dl->PathArcTo(P(0.40f, 0.0f), s * 0.86f, kPi * 0.70f, kPi * 1.30f, 14);
        dl->PathStroke(col, 0, t * 0.9f);
        dl->PathClear();
        dl->PathArcTo(P(-0.40f, 0.0f), s * 0.86f, -kPi * 0.30f, kPi * 0.30f, 14);
        dl->PathStroke(col, 0, t * 0.9f);
        break;

    case Icon::Zap: {
        ImVec2 pts[6] = {
            P(0.12f, -0.88f), P(-0.66f, 0.10f), P(-0.04f, 0.10f),
            P(-0.14f, 0.88f), P(0.66f, -0.10f), P(0.04f, -0.10f)
        };
        dl->AddPolyline(pts, 6, col, ImDrawFlags_Closed, t);
        break;
    }

    case Icon::Mouse:
        dl->AddRect(P(-0.56f, -0.84f), P(0.56f, 0.84f), col, s * 0.56f, 0, t);
        dl->AddLine(P(0.0f, -0.44f), P(0.0f, -0.06f), col, t * 1.05f);
        break;

    case Icon::Layers: {
        ImVec2 top[4] = { P(0.0f, -0.78f), P(0.84f, -0.34f), P(0.0f, 0.10f), P(-0.84f, -0.34f) };
        dl->AddPolyline(top, 4, col, ImDrawFlags_Closed, t);
        ImVec2 mid[3] = { P(-0.84f, 0.12f), P(0.0f, 0.52f), P(0.84f, 0.12f) };
        dl->AddPolyline(mid, 3, col, 0, t);
        ImVec2 bot[3] = { P(-0.84f, 0.48f), P(0.0f, 0.88f), P(0.84f, 0.48f) };
        dl->AddPolyline(bot, 3, col, 0, t);
        break;
    }

    case Icon::Keyboard:
        dl->AddRect(P(-0.88f, -0.56f), P(0.88f, 0.56f), col, s * 0.18f, 0, t);
        for (int i = -2; i <= 2; ++i) {
            dl->AddCircleFilled(P(i * 0.28f, -0.16f), s * 0.08f, col, 8);
        }
        dl->AddLine(P(-0.42f, 0.24f), P(0.42f, 0.24f), col, t);
        break;

    case Icon::Monitor:
        dl->AddRect(P(-0.86f, -0.68f), P(0.86f, 0.38f), col, s * 0.16f, 0, t);
        dl->AddLine(P(0.0f, 0.38f), P(0.0f, 0.74f), col, t);
        dl->AddLine(P(-0.42f, 0.74f), P(0.42f, 0.74f), col, t);
        break;

    case Icon::Activity: {
        ImVec2 pts[6] = {
            P(-0.90f, 0.06f), P(-0.44f, 0.06f), P(-0.22f, -0.68f),
            P(0.18f, 0.72f),  P(0.44f, 0.06f),  P(0.90f, 0.06f)
        };
        dl->AddPolyline(pts, 6, col, 0, t);
        break;
    }

    case Icon::Save: {
        ImVec2 pts[5] = {
            P(-0.74f, -0.74f), P(0.44f, -0.74f), P(0.74f, -0.44f),
            P(0.74f, 0.74f),   P(-0.74f, 0.74f)
        };
        dl->AddPolyline(pts, 5, col, ImDrawFlags_Closed, t);
        dl->AddRect(P(-0.38f, -0.74f), P(0.24f, -0.26f), col, 0.0f, 0, t * 0.85f);
        dl->AddRect(P(-0.42f, 0.16f), P(0.42f, 0.74f), col, 0.0f, 0, t * 0.85f);
        break;
    }

    case Icon::Refresh:
        dl->PathClear();
        dl->PathArcTo(center, s * 0.68f, -0.5f, kPi * 1.48f, 18);
        dl->PathStroke(col, 0, t);
        dl->AddLine(P(0.10f, -0.68f), P(-0.22f, -0.92f), col, t);
        dl->AddLine(P(0.10f, -0.68f), P(-0.20f, -0.40f), col, t);
        break;

    case Icon::Link:
        dl->AddRect(P(-0.84f, -0.34f), P(-0.04f, 0.34f), col, s * 0.34f, 0, t);
        dl->AddRect(P(0.04f, -0.34f), P(0.84f, 0.34f), col, s * 0.34f, 0, t);
        dl->AddLine(P(-0.30f, 0.0f), P(0.30f, 0.0f), col, t);
        break;

    case Icon::Unlink:
        dl->AddRect(P(-0.86f, -0.34f), P(-0.14f, 0.34f), col, s * 0.34f, 0, t);
        dl->AddRect(P(0.14f, -0.34f), P(0.86f, 0.34f), col, s * 0.34f, 0, t);
        dl->AddLine(P(-0.56f, -0.70f), P(0.56f, 0.70f), col, t);
        break;

    case Icon::Copy:
        dl->AddRect(P(-0.36f, -0.36f), P(0.74f, 0.78f), col, s * 0.16f, 0, t);
        dl->AddLine(P(-0.74f, -0.78f), P(0.34f, -0.78f), col, t);
        dl->AddLine(P(-0.74f, -0.78f), P(-0.74f, 0.36f), col, t);
        dl->AddLine(P(0.34f, -0.78f), P(0.34f, -0.50f), col, t);
        dl->AddLine(P(-0.74f, 0.36f), P(-0.50f, 0.36f), col, t);
        break;

    case Icon::Sync:
        dl->PathClear();
        dl->PathArcTo(center, s * 0.68f, -2.5f, -0.3f, 14);
        dl->PathStroke(col, 0, t);
        dl->AddLine(P(0.64f, -0.18f), P(0.76f, -0.52f), col, t);
        dl->AddLine(P(0.64f, -0.18f), P(0.32f, -0.24f), col, t);
        dl->PathClear();
        dl->PathArcTo(center, s * 0.68f, 0.65f, 2.85f, 14);
        dl->PathStroke(col, 0, t);
        dl->AddLine(P(-0.64f, 0.18f), P(-0.76f, 0.52f), col, t);
        dl->AddLine(P(-0.64f, 0.18f), P(-0.32f, 0.24f), col, t);
        break;

    case Icon::Check: {
        ImVec2 ck[3] = { P(-0.62f, 0.04f), P(-0.18f, 0.50f), P(0.66f, -0.46f) };
        dl->AddPolyline(ck, 3, col, 0, t * 1.15f);
        break;
    }

    case Icon::XMark:
        dl->AddLine(P(-0.54f, -0.54f), P(0.54f, 0.54f), col, t * 1.1f);
        dl->AddLine(P(0.54f, -0.54f), P(-0.54f, 0.54f), col, t * 1.1f);
        break;

    case Icon::Sparkles: {
        ImVec2 star[8] = {
            P(-0.14f, -0.86f), P(0.06f, -0.18f), P(0.72f, 0.02f), P(0.06f, 0.22f),
            P(-0.14f, 0.90f),  P(-0.34f, 0.22f), P(-0.92f, 0.02f), P(-0.34f, -0.18f)
        };
        dl->AddPolyline(star, 8, col, ImDrawFlags_Closed, t * 0.95f);
        dl->AddLine(P(0.64f, -0.84f), P(0.64f, -0.44f), col, t * 0.85f);
        dl->AddLine(P(0.44f, -0.64f), P(0.84f, -0.64f), col, t * 0.85f);
        break;
    }

    case Icon::Shuffle:
        dl->AddLine(P(-0.80f, -0.46f), P(-0.22f, -0.46f), col, t);
        dl->AddLine(P(-0.22f, -0.46f), P(0.24f, 0.46f), col, t);
        dl->AddLine(P(0.24f, 0.46f), P(0.80f, 0.46f), col, t);
        dl->AddLine(P(-0.80f, 0.46f), P(-0.22f, 0.46f), col, t);
        dl->AddLine(P(-0.22f, 0.46f), P(0.24f, -0.46f), col, t);
        dl->AddLine(P(0.24f, -0.46f), P(0.80f, -0.46f), col, t);
        dl->AddLine(P(0.56f, -0.70f), P(0.82f, -0.46f), col, t);
        dl->AddLine(P(0.56f, -0.22f), P(0.82f, -0.46f), col, t);
        dl->AddLine(P(0.56f, 0.22f), P(0.82f, 0.46f), col, t);
        dl->AddLine(P(0.56f, 0.70f), P(0.82f, 0.46f), col, t);
        break;

    case Icon::Play: {
        ImVec2 tri[3] = { P(-0.46f, -0.72f), P(0.70f, 0.0f), P(-0.46f, 0.72f) };
        dl->AddPolyline(tri, 3, col, ImDrawFlags_Closed, t);
        break;
    }

    case Icon::Download:
        dl->AddLine(P(0.0f, -0.80f), P(0.0f, 0.26f), col, t);
        dl->AddLine(P(-0.40f, -0.10f), P(0.0f, 0.30f), col, t);
        dl->AddLine(P(0.40f, -0.10f), P(0.0f, 0.30f), col, t);
        dl->AddLine(P(-0.76f, 0.36f), P(-0.76f, 0.74f), col, t);
        dl->AddLine(P(-0.76f, 0.74f), P(0.76f, 0.74f), col, t);
        dl->AddLine(P(0.76f, 0.74f), P(0.76f, 0.36f), col, t);
        break;

    case Icon::Trash:
        dl->AddLine(P(-0.76f, -0.46f), P(0.76f, -0.46f), col, t);
        dl->AddLine(P(-0.30f, -0.76f), P(0.30f, -0.76f), col, t);
        dl->AddLine(P(-0.56f, -0.46f), P(-0.46f, 0.74f), col, t);
        dl->AddLine(P(0.56f, -0.46f), P(0.46f, 0.74f), col, t);
        dl->AddLine(P(-0.46f, 0.74f), P(0.46f, 0.74f), col, t);
        dl->AddLine(P(-0.18f, -0.14f), P(-0.14f, 0.42f), col, t * 0.85f);
        dl->AddLine(P(0.18f, -0.14f), P(0.14f, 0.42f), col, t * 0.85f);
        break;

    case Icon::Search:
        dl->AddCircle(P(-0.18f, -0.18f), s * 0.56f, col, 18, t);
        dl->AddLine(P(0.24f, 0.24f), P(0.80f, 0.80f), col, t * 1.15f);
        break;
    }
}

const char* KeyName(int vk) {
    if (vk < 0 || vk >= 256) return "-";
    return kKeyNames[vk];
}

void ToastSuccess(const char* msg, int ms) {
    ImGui::InsertNotification({ ImGuiToastType_Success, ms, "%s", msg ? msg : "" });
}

void ToastWarning(const char* msg, int ms) {
    ImGui::InsertNotification({ ImGuiToastType_Warning, ms, "%s", msg ? msg : "" });
}

void ToastError(const char* msg, int ms) {
    ImGui::InsertNotification({ ImGuiToastType_Error, ms, "%s", msg ? msg : "" });
}

void ToastInfo(const char* msg, int ms) {
    ImGui::InsertNotification({ ImGuiToastType_Info, ms, "%s", msg ? msg : "" });
}

void Tooltip(const char* text) {
    if (!text || !*text) return;
    if (!ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort)) return;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(11.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_PopupBg, MenuTheme::kCardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, MenuTheme::kCardBorder);
    ImGui::PushStyleColor(ImGuiCol_Text, MenuTheme::kTextPrimary);
    ImGui::BeginTooltip();
    ImGui::PushFont(CaptionFont());
    ImGui::PushTextWrapPos(280.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::EndTooltip();
    ImGui::PopStyleColor(3);
    ImGui::PopStyleVar(2);
}

void BeginCard(const char* id, const char* title, float width, const char* subtitle,
               Icon icon, const ImVec4* iconAccent, const ImVec4* iconBg, float minHeight) {
    ImGuiWindow* win = ImGui::GetCurrentWindow();
    ImDrawList* dl = win->DrawList;

    CardState st{};
    st.dl = dl;
    st.startPos = ImGui::GetCursorScreenPos();
    st.width = width;
    st.minHeight = minHeight;
    const int idx = static_cast<int>(g_cardStack.size());
    if (idx < kMaxCardDepth) {
        st.splitterIdx = idx;
        g_cardSplitters[idx].Split(dl, 2);
        g_cardSplitters[idx].SetCurrentChannel(dl, 1);
    }
    g_cardStack.push_back(st);

    const float pad = MenuTheme::kCardPadding;
    const ImVec2 cardStart = st.startPos;

    ImGui::PushID(id);
    ImGui::SetCursorScreenPos(ImVec2(cardStart.x + pad, cardStart.y + pad));
    ImGui::BeginGroup();
    ImGui::PushItemWidth((std::max)(40.0f, width - pad * 2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 10.0f));

    if (title && *title) {
        const ImVec2 tp = ImGui::GetCursorScreenPos();
        const ImVec2 ts = MeasureText(BoldFont(), kTitleSize, title);
        float headerH = ts.y;
        float textX = tp.x;

        if (icon != Icon::None) {
            const float badgeSz = 28.0f;
            headerH = (std::max)(headerH, badgeSz);
            const ImVec2 bMin(tp.x, tp.y + (headerH - badgeSz) * 0.5f);
            const ImVec2 bMax(bMin.x + badgeSz, bMin.y + badgeSz);
            const ImVec4 bgCol = iconBg ? *iconBg : MenuTheme::kAccentSoft;
            const ImVec4 fgCol = iconAccent ? *iconAccent : MenuTheme::kAccent;
            dl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(bgCol), 8.0f);
            DrawIcon(dl, icon, ImVec2((bMin.x + bMax.x) * 0.5f, (bMin.y + bMax.y) * 0.5f),
                     15.0f, ImGui::GetColorU32(fgCol));
            textX = tp.x + badgeSz + 10.0f;
        }

        DrawTextLabel(dl, BoldFont(), kTitleSize,
                      ImVec2(textX, CenterTextY(tp.y, headerH, ts.y)),
                      ImGui::GetColorU32(MenuTheme::kTextPrimary), title);

        if (subtitle && *subtitle) {
            const ImVec2 ss = MeasureText(CaptionFont(), kCaptionSize, subtitle);
            const float pillW = ss.x + 20.0f;
            const float pillH = 24.0f;
            const ImVec2 sMin(tp.x + width - pad * 2.0f - pillW, tp.y + (headerH - pillH) * 0.5f);
            const ImVec2 sMax(sMin.x + pillW, sMin.y + pillH);
            dl->AddRectFilled(sMin, sMax, ImGui::GetColorU32(MenuTheme::kControlBg), pillH * 0.5f);
            DrawTextLabel(dl, CaptionFont(), kCaptionSize,
                          ImVec2(sMin.x + (pillW - ss.x) * 0.5f, CenterTextY(sMin.y, pillH, ss.y)),
                          ImGui::GetColorU32(MenuTheme::kTextSecondary), subtitle);
        }

        const float lineY = tp.y + headerH + 12.0f;
        dl->AddLine(ImVec2(cardStart.x + pad, lineY),
                    ImVec2(cardStart.x + width - pad, lineY),
                    ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);
        ImGui::Dummy(ImVec2(width - pad * 2.0f, headerH + 14.0f));
    }
}

void EndCard() {
    if (g_cardStack.empty()) return;
    const CardState st = g_cardStack.back();
    g_cardStack.pop_back();

    ImGui::PopStyleVar();
    ImGui::PopItemWidth();
    ImGui::EndGroup();

    const float pad = MenuTheme::kCardPadding;
    const ImVec2 groupMax = ImGui::GetItemRectMax();
    const float contentH = (groupMax.y - st.startPos.y) + pad;
    const float cardHeight = (std::max)(48.0f, (std::max)(st.minHeight, contentH));
    const ImVec2 cardMin = st.startPos;
    const ImVec2 cardMax(cardMin.x + st.width, cardMin.y + cardHeight);

    ImDrawList* dl = st.dl ? st.dl : ImGui::GetWindowDrawList();
    if (st.splitterIdx >= 0) {
        g_cardSplitters[st.splitterIdx].SetCurrentChannel(dl, 0);
    }

    // 2-layer soft elevation shadow
    dl->AddRectFilled(ImVec2(cardMin.x, cardMin.y + 3.0f),
                      ImVec2(cardMax.x, cardMax.y + 3.0f),
                      ImGui::GetColorU32(MenuTheme::kCardShadowFar), MenuTheme::kCardRounding + 1.0f);
    dl->AddRectFilled(ImVec2(cardMin.x, cardMin.y + 1.0f),
                      ImVec2(cardMax.x, cardMax.y + 1.0f),
                      ImGui::GetColorU32(MenuTheme::kCardShadowNear), MenuTheme::kCardRounding);
    dl->AddRectFilled(cardMin, cardMax, ImGui::GetColorU32(MenuTheme::kCardBg), MenuTheme::kCardRounding);
    dl->AddRect(cardMin, cardMax, ImGui::GetColorU32(MenuTheme::kCardBorder), MenuTheme::kCardRounding, 0, 1.0f);

    if (st.splitterIdx >= 0) {
        g_cardSplitters[st.splitterIdx].Merge(dl);
    }

    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(cardMin.x, cardMax.y));
    const float remGap = (std::max)(0.0f, MenuTheme::kGridGap - ImGui::GetStyle().ItemSpacing.y);
    ImGui::Dummy(ImVec2(st.width, remGap));
}

bool SidebarNav(const char* id, const NavDef* items, int count, int& activeIdx, float width) {
    if (!items || count <= 0) return false;
    const float itemH = 42.0f;
    const float gap = 6.0f;
    const float totalH = count * itemH + (count - 1) * gap;
    const ImVec2 basePos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    bool changed = false;
    ImGui::PushID(id);
    const ImGuiID navAnimId = ImGui::GetID("##nav_y");
    const float targetY = static_cast<float>(std::clamp(activeIdx, 0, count - 1)) * (itemH + gap);
    const float curY = AnimLerp(navAnimId, targetY, 18.0f);

    // Draw gliding active pill + left indicator behind buttons
    const ImVec2 pillMin(basePos.x, basePos.y + curY);
    const ImVec2 pillMax(basePos.x + width, pillMin.y + itemH);
    dl->AddRectFilled(ImVec2(pillMin.x, pillMin.y + 1.0f), ImVec2(pillMax.x, pillMax.y + 1.0f),
                      IM_COL32(37, 99, 235, 18), 10.0f);
    dl->AddRectFilled(pillMin, pillMax, ImGui::GetColorU32(MenuTheme::kAccentSoft), 10.0f);
    dl->AddRect(pillMin, pillMax, ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentBorder, 0.6f)), 10.0f, 0, 1.0f);
    dl->AddRectFilled(ImVec2(pillMin.x, pillMin.y + 10.0f),
                      ImVec2(pillMin.x + 3.5f, pillMax.y - 10.0f),
                      ImGui::GetColorU32(MenuTheme::kAccent), 2.0f);

    for (int i = 0; i < count; ++i) {
        const ImVec2 rMin(basePos.x, basePos.y + i * (itemH + gap));
        const ImVec2 rMax(rMin.x + width, rMin.y + itemH);
        ImGui::SetCursorScreenPos(rMin);
        ImGui::PushID(items[i].id ? items[i].id : "##it");
        const ImGuiID itemId = ImGui::GetID("##btn");
        const bool clicked = ImGui::InvisibleButton("##btn", ImVec2(width, itemH));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        if (clicked && activeIdx != i) {
            activeIdx = i;
            changed = true;
        }

        const bool active = (activeIdx == i);
        const float hovT = AnimLerp(itemId, (!active && hovered) ? 1.0f : 0.0f, 16.0f);
        const float actT = AnimLerp(itemId + 0x517cc1u, active ? 1.0f : 0.0f, 18.0f);

        if (hovT > 0.01f) {
            dl->AddRectFilled(rMin, rMax,
                              ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.045f * hovT)), 10.0f);
        }

        const ImVec4 idleText = LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kTextPrimary, hovT);
        const ImVec4 colVec = LerpVec4(idleText, MenuTheme::kAccent, actT);
        const ImU32 col = ImGui::GetColorU32(colVec);

        DrawIcon(dl, items[i].icon, ImVec2(rMin.x + 24.0f, rMin.y + itemH * 0.5f), 17.0f, col);
        ImFont* f = active ? BoldFont() : BodyFont();
        const ImVec2 ts = MeasureText(f, kBodySize, items[i].label);
        DrawTextLabel(dl, f, kBodySize,
                      ImVec2(rMin.x + 44.0f, CenterTextY(rMin.y, itemH, ts.y)), col, items[i].label);
    }

    ImGui::PopID();
    ImGui::SetCursorScreenPos(basePos);
    ImGui::Dummy(ImVec2(width, totalH));
    return changed;
}

bool SegmentedControl(const char* id, const char* const* labels, int count, int& current,
                      float totalWidth, float height) {
    if (count <= 0) return false;
    const float h = height;
    const float pad = 3.5f;
    float w = totalWidth;
    if (w <= 0.0f) {
        float sum = 0.0f;
        for (int i = 0; i < count; ++i) {
            sum += MeasureText(BodyFont(), 13.0f, labels[i]).x + 26.0f;
        }
        w = sum + pad * 2.0f;
    }

    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h),
                      ImGui::GetColorU32(MenuTheme::kSegTrackBg), 9.0f);

    const float segW = (w - pad * 2.0f) / static_cast<float>(count);
    const int safeCur = std::clamp(current, 0, count - 1);
    bool changed = false;

    ImGui::PushID(id);
    const ImGuiID animXId = ImGui::GetID("##seg_x");
    const ImGuiID animWId = ImGui::GetID("##seg_w");
    const float targetX = pad + safeCur * segW;
    const float curX = AnimLerp(animXId, targetX, 18.0f);
    const float curW = AnimLerp(animWId, segW, 18.0f);

    // Gliding elevated white thumb
    const ImVec2 thMin(pos.x + curX, pos.y + pad);
    const ImVec2 thMax(thMin.x + curW, pos.y + h - pad);
    dl->AddRectFilled(ImVec2(thMin.x, thMin.y + 1.5f), ImVec2(thMax.x, thMax.y + 1.5f),
                      IM_COL32(15, 23, 42, 22), 7.0f);
    dl->AddRectFilled(thMin, thMax, ImGui::GetColorU32(MenuTheme::kCardBg), 7.0f);

    for (int i = 0; i < count; ++i) {
        const ImVec2 sMin(pos.x + pad + i * segW, pos.y + pad);
        const ImVec2 sMax(sMin.x + segW, pos.y + h - pad);
        ImGui::SetCursorScreenPos(sMin);
        ImGui::PushID(i);
        const ImGuiID segId = ImGui::GetID("##seg");
        const bool clicked = ImGui::InvisibleButton("##seg", ImVec2(segW, h - pad * 2.0f));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();
        if (clicked && current != i) {
            current = i;
            changed = true;
        }
        const bool active = (current == i);
        const float hovT = AnimLerp(segId, (!active && hovered) ? 1.0f : 0.0f, 16.0f);
        const ImVec4 textCol = active ? MenuTheme::kTextPrimary
                                      : LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kTextPrimary, hovT);
        ImFont* f = active ? BoldFont() : BodyFont();
        const ImVec2 ts = MeasureText(f, 13.0f, labels[i]);
        DrawTextLabel(dl, f, 13.0f,
                      ImVec2(sMin.x + (segW - ts.x) * 0.5f, CenterTextY(sMin.y, sMax.y - sMin.y, ts.y)),
                      ImGui::GetColorU32(textCol), labels[i]);
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(w, h));
    return changed;
}

bool Toggle(const char* label, bool* value, const char* tooltip) {
    const float w = ImGui::CalcItemWidth();
    const float h = 32.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##tog");
    const bool clicked = ImGui::InvisibleButton("##tog", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    if (clicked && value) *value = !*value;
    const float hovT = AnimLerp(id + 0x243f6au, hovered ? 1.0f : 0.0f, 16.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hovT > 0.01f) {
        dl->AddRectFilled(ImVec2(pos.x - 6.0f, pos.y), ImVec2(pos.x + w + 6.0f, pos.y + h),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.032f * hovT)), 7.0f);
    }
    const ImVec2 ts = MeasureText(BodyFont(), kBodySize, label);
    DrawTextLabel(dl, BodyFont(), kBodySize,
                  ImVec2(pos.x, CenterTextY(pos.y, h, ts.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), label);
    DrawSwitchInternal(dl, id, ImVec2(pos.x + w - 38.0f, pos.y + (h - 21.0f) * 0.5f),
                       value ? *value : false, hovered);
    Tooltip(tooltip);
    return clicked;
}

bool ColorToggle(const char* label, bool* value, float col[4], const char* tooltip) {
    const float w = ImGui::CalcItemWidth();
    const float h = 32.0f;
    const float swatchSz = 18.0f;
    const float swW = 38.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushID(label);
    const ImGuiID togId = ImGui::GetID("##tog");
    const float swatchX = pos.x + w - swW - 12.0f - swatchSz;
    const float swatchY = pos.y + (h - swatchSz) * 0.5f;

    const bool rowClicked = ImGui::InvisibleButton("##tog", ImVec2((std::max)(10.0f, swatchX - pos.x - 8.0f), h));
    const bool rowHov = ImGui::IsItemHovered();

    ImGui::SetCursorScreenPos(ImVec2(swatchX - 2.0f, swatchY - 2.0f));
    const bool swClicked = ImGui::InvisibleButton("##swatch", ImVec2(swatchSz + 4.0f, swatchSz + 4.0f));
    const bool swHov = ImGui::IsItemHovered();
    if (swClicked) ImGui::OpenPopup("##colpop");

    ImGui::SetCursorScreenPos(ImVec2(pos.x + w - swW, pos.y));
    const bool knobClicked = ImGui::InvisibleButton("##knob", ImVec2(swW, h));
    const bool knobHov = ImGui::IsItemHovered();

    if ((rowClicked || knobClicked) && value) *value = !*value;

    const float hovT = AnimLerp(togId + 0x243f6au, (rowHov || knobHov) ? 1.0f : 0.0f, 16.0f);
    if (hovT > 0.01f) {
        dl->AddRectFilled(ImVec2(pos.x - 6.0f, pos.y), ImVec2(pos.x + w + 6.0f, pos.y + h),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.032f * hovT)), 7.0f);
    }

    const ImVec2 ts = MeasureText(BodyFont(), kBodySize, label);
    DrawTextLabel(dl, BodyFont(), kBodySize,
                  ImVec2(pos.x, CenterTextY(pos.y, h, ts.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), label);

    const float swHovT = AnimLerp(togId + 0x85a308u, swHov ? 1.0f : 0.0f, 18.0f);
    DrawColorSwatchPopup("##colpop", col,
                         ImVec2(swatchX, swatchY),
                         ImVec2(swatchX + swatchSz, swatchY + swatchSz), 5.0f, true);
    if (swHovT > 0.01f) {
        dl->AddRect(ImVec2(swatchX - 2.0f, swatchY - 2.0f),
                    ImVec2(swatchX + swatchSz + 2.0f, swatchY + swatchSz + 2.0f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, swHovT)), 6.0f, 0, 1.5f);
    }

    DrawSwitchInternal(dl, togId, ImVec2(pos.x + w - swW, pos.y + (h - 21.0f) * 0.5f),
                       value ? *value : false, rowHov || knobHov);

    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(w, h));
    Tooltip(tooltip);
    return rowClicked || knobClicked;
}

bool ColorRow(const char* label, float col[4], const char* tooltip) {
    const float w = ImGui::CalcItemWidth();
    const float h = 32.0f;
    const float swatchSz = 20.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##clr");
    const bool clicked = ImGui::InvisibleButton("##clr", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    if (clicked) ImGui::OpenPopup("##colpop");

    const float hovT = AnimLerp(id, hovered ? 1.0f : 0.0f, 16.0f);
    if (hovT > 0.01f) {
        dl->AddRectFilled(ImVec2(pos.x - 6.0f, pos.y), ImVec2(pos.x + w + 6.0f, pos.y + h),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.032f * hovT)), 7.0f);
    }

    const ImVec2 ts = MeasureText(BodyFont(), kBodySize, label);
    DrawTextLabel(dl, BodyFont(), kBodySize,
                  ImVec2(pos.x, CenterTextY(pos.y, h, ts.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), label);
    const float sx = pos.x + w - swatchSz;
    const float sy = pos.y + (h - swatchSz) * 0.5f;
    DrawColorSwatchPopup("##colpop", col, ImVec2(sx, sy), ImVec2(sx + swatchSz, sy + swatchSz), 5.0f, true);
    if (hovT > 0.01f) {
        dl->AddRect(ImVec2(sx - 2.0f, sy - 2.0f),
                    ImVec2(sx + swatchSz + 2.0f, sy + swatchSz + 2.0f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, hovT)), 6.0f, 0, 1.5f);
    }
    ImGui::PopID();
    Tooltip(tooltip);
    return clicked;
}

bool SliderFloat(const char* label, float* value, float minVal, float maxVal,
                 const char* fmt, const char* unit, const char* tooltip) {
    const float w = ImGui::CalcItemWidth();
    const float h = 46.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##sld");
    ImGui::InvisibleButton("##sld", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    const bool active = ImGui::IsItemActive();
    ImGui::PopID();

    bool changed = false;
    if (active && value && maxVal > minVal) {
        const float pad = 7.0f;
        const float frac = std::clamp((ImGui::GetIO().MousePos.x - (pos.x + pad)) /
                                      (std::max)(1.0f, w - pad * 2.0f), 0.0f, 1.0f);
        const float next = minVal + frac * (maxVal - minVal);
        if (next != *value) {
            *value = next;
            changed = true;
        }
    }

    char valBuf[64]{};
    if (value) {
        char numBuf[48]{};
        std::snprintf(numBuf, sizeof(numBuf), fmt ? fmt : "%.0f", *value);
        std::snprintf(valBuf, sizeof(valBuf), "%s%s", numBuf, unit ? unit : "");
    }

    const float rawFrac = (value && maxVal > minVal)
        ? std::clamp((*value - minVal) / (maxVal - minVal), 0.0f, 1.0f) : 0.0f;
    const float dispFrac = active ? rawFrac : AnimLerp(id + 1u, rawFrac, 22.0f);
    const float actT = AnimLerp(id + 2u, active ? 1.0f : 0.0f, 16.0f);
    const float intT = AnimLerp(id + 3u, (active || hovered) ? 1.0f : 0.0f, 16.0f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 lsz = MeasureText(BodyFont(), 13.5f, label);
    const ImVec2 vsz = MeasureText(BoldFont(), kCaptionSize, valBuf);
    const float pillPadX = 9.0f;
    const float pillW = vsz.x + pillPadX * 2.0f;
    const float pillH = 22.0f;
    const ImVec2 pMin(pos.x + w - pillW, pos.y);
    const ImVec2 pMax(pos.x + w, pMin.y + pillH);

    DrawTextLabel(dl, BodyFont(), 13.5f, ImVec2(pos.x, CenterTextY(pos.y, pillH, lsz.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), label);

    const ImVec4 pillBg = LerpVec4(MenuTheme::kControlBg, MenuTheme::kAccentSoft, actT);
    const ImVec4 pillBd = LerpVec4(MenuTheme::kDivider, MenuTheme::kAccentBorder, actT);
    const ImVec4 pillFg = LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kAccent, (std::max)(actT, intT * 0.45f));
    dl->AddRectFilled(pMin, pMax, ImGui::GetColorU32(pillBg), 6.0f);
    dl->AddRect(pMin, pMax, ImGui::GetColorU32(pillBd), 6.0f, 0, 1.0f);
    DrawTextLabel(dl, BoldFont(), kCaptionSize,
                  ImVec2(pMin.x + (pillW - vsz.x) * 0.5f, CenterTextY(pMin.y, pillH, vsz.y)),
                  ImGui::GetColorU32(pillFg), valBuf);

    const float pad = 7.0f;
    const float trackY = pos.y + 34.0f;
    const float trackX0 = pos.x + pad;
    const float trackX1 = pos.x + w - pad;
    const float knobX = trackX0 + dispFrac * (trackX1 - trackX0);

    dl->AddRectFilled(ImVec2(trackX0, trackY - 2.5f), ImVec2(trackX1, trackY + 2.5f),
                      ImGui::GetColorU32(MenuTheme::kTrackBg), 2.5f);
    dl->AddRectFilled(ImVec2(trackX0, trackY - 2.5f), ImVec2(knobX, trackY + 2.5f),
                      ImGui::GetColorU32(LerpVec4(MenuTheme::kAccent, MenuTheme::kAccentHover, actT)), 2.5f);

    if (intT > 0.01f) {
        const float haloR = 7.5f + 5.5f * intT;
        dl->AddCircleFilled(ImVec2(knobX, trackY), haloR,
                            ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentGlow, MenuTheme::kAccentGlow.w * intT)), 20);
    }

    const float knobR = 5.5f + 2.0f * intT;
    dl->AddCircleFilled(ImVec2(knobX, trackY + 1.0f), knobR, IM_COL32(15, 23, 42, 30), 18);
    dl->AddCircleFilled(ImVec2(knobX, trackY), knobR, IM_COL32(255, 255, 255, 255), 18);
    dl->AddCircle(ImVec2(knobX, trackY), knobR,
                  ImGui::GetColorU32(LerpVec4(MenuTheme::kAccent, MenuTheme::kAccentHover, actT)), 18, 2.0f);

    Tooltip(tooltip);
    return changed;
}

bool SliderInt(const char* label, int* value, int minVal, int maxVal,
               const char* unit, const char* tooltip) {
    float fv = value ? static_cast<float>(*value) : 0.0f;
    const bool changed = SliderFloat(label, &fv, static_cast<float>(minVal),
                                     static_cast<float>(maxVal), "%.0f", unit, tooltip);
    if (changed && value) {
        const int iv = static_cast<int>(std::lround(fv));
        if (iv != *value) {
            *value = std::clamp(iv, minVal, maxVal);
            return true;
        }
    }
    return false;
}

bool Dropdown(const char* label, int* current, const char* const* items, int count, const char* tooltip) {
    const float w = ImGui::CalcItemWidth();
    const float h = 34.0f;
    const bool hasLabel = label && *label && label[0] != '#';
    const float labelH = hasLabel ? 21.0f : 0.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    if (hasLabel) {
        DrawTextLabel(dl, BodyFont(), 13.0f, pos,
                      ImGui::GetColorU32(MenuTheme::kTextSecondary), label);
    }

    const ImVec2 boxMin(pos.x, pos.y + labelH);
    const ImVec2 boxMax(pos.x + w, boxMin.y + h);

    ImGui::PushID(label ? label : "##dd");
    const ImGuiID ddId = ImGui::GetID("##ddb");
    ImGui::SetCursorScreenPos(boxMin);
    const bool clicked = ImGui::InvisibleButton("##ddb", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    if (clicked) ImGui::OpenPopup("##ddpop");

    const bool open = ImGui::IsPopupOpen("##ddpop");
    const float openT = AnimLerp(ddId + 1u, open ? 1.0f : 0.0f, 18.0f);
    const float hovT  = AnimLerp(ddId + 2u, hovered ? 1.0f : 0.0f, 16.0f);

    if (openT > 0.01f) {
        dl->AddRect(ImVec2(boxMin.x - 2.0f, boxMin.y - 2.0f),
                    ImVec2(boxMax.x + 2.0f, boxMax.y + 2.0f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentGlow, openT * 0.9f)),
                    MenuTheme::kControlRounding + 2.0f, 0, 2.5f);
    }

    const ImVec4 bg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT),
                               MenuTheme::kCardBg, openT);
    const ImVec4 bd = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccent, openT);
    dl->AddRectFilled(boxMin, boxMax, ImGui::GetColorU32(bg), MenuTheme::kControlRounding);
    dl->AddRect(boxMin, boxMax, ImGui::GetColorU32(bd), MenuTheme::kControlRounding, 0, open ? 1.5f : 1.0f);

    const char* preview = (current && items && count > 0 && *current >= 0 && *current < count)
        ? items[*current] : "-";
    const ImVec2 ts = MeasureText(BodyFont(), 13.5f, preview);
    DrawTextLabel(dl, BodyFont(), 13.5f,
                  ImVec2(boxMin.x + 12.0f, CenterTextY(boxMin.y, h, ts.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), preview);

    // Rotating 180-degree chevron
    const float cx = boxMax.x - 16.0f;
    const float cy = boxMin.y + h * 0.5f;
    const float yFlip = 1.0f - 2.0f * openT;
    const ImU32 cc = ImGui::GetColorU32(LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kAccent, openT));
    dl->AddLine(ImVec2(cx - 4.2f, cy - 2.1f * yFlip), ImVec2(cx, cy + 2.1f * yFlip), cc, 1.6f);
    dl->AddLine(ImVec2(cx, cy + 2.1f * yFlip), ImVec2(cx + 4.2f, cy - 2.1f * yFlip), cc, 1.6f);

    bool changed = false;
    ImGui::SetNextWindowPos(ImVec2(boxMin.x, boxMax.y + 5.0f));
    ImGui::SetNextWindowSize(ImVec2(w, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6.0f, 6.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 10.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4.0f, 3.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, MenuTheme::kCardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, MenuTheme::kCardBorder);
    if (ImGui::BeginPopup("##ddpop")) {
        ImDrawList* pdl = ImGui::GetWindowDrawList();
        const float rowW = ImGui::GetContentRegionAvail().x;
        const float rowH = 30.0f;
        for (int i = 0; i < count; ++i) {
            const ImVec2 rp = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            const ImGuiID rid = ImGui::GetID("##opt");
            const bool rClick = ImGui::InvisibleButton("##opt", ImVec2(rowW, rowH));
            const bool rHov = ImGui::IsItemHovered();
            ImGui::PopID();

            const bool selected = (current && *current == i);
            const float rhT = AnimLerp(rid, rHov ? 1.0f : 0.0f, 18.0f);
            if (selected) {
                pdl->AddRectFilled(rp, ImVec2(rp.x + rowW, rp.y + rowH),
                                   ImGui::GetColorU32(MenuTheme::kAccentSoft), 6.0f);
            } else if (rhT > 0.01f) {
                pdl->AddRectFilled(rp, ImVec2(rp.x + rowW, rp.y + rowH),
                                   ImGui::GetColorU32(WithAlpha(MenuTheme::kControlHover, rhT)), 6.0f);
            }

            ImFont* f = selected ? BoldFont() : BodyFont();
            const ImVec2 os = MeasureText(f, 13.0f, items[i]);
            DrawTextLabel(pdl, f, 13.0f,
                          ImVec2(rp.x + 10.0f, CenterTextY(rp.y, rowH, os.y)),
                          ImGui::GetColorU32(selected ? MenuTheme::kAccent : MenuTheme::kTextPrimary),
                          items[i]);

            if (selected) {
                DrawIcon(pdl, Icon::Check, ImVec2(rp.x + rowW - 14.0f, rp.y + rowH * 0.5f),
                         13.0f, ImGui::GetColorU32(MenuTheme::kAccent));
            }

            if (rClick) {
                if (current && *current != i) {
                    *current = i;
                    changed = true;
                }
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(2);
    ImGui::PopStyleVar(3);
    ImGui::PopID();

    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(w, labelH + h));
    Tooltip(tooltip);
    return changed;
}

bool Keybind(const char* label, int* vkCode, const char* tooltip) {
    static ImGuiID s_capturing = 0;
    static bool s_waitRelease = false;

    const float w = ImGui::CalcItemWidth();
    const float h = 34.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##kb");
    const bool clicked = ImGui::InvisibleButton("##kb", ImVec2(w, h));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    bool changed = false;
    bool listening = (s_capturing == id);
    if (clicked) {
        s_capturing = listening ? 0 : id;
        s_waitRelease = !listening;
        listening = (s_capturing == id);
    }

    if (listening && vkCode) {
        if (s_waitRelease) {
            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) s_waitRelease = false;
        } else {
            for (int vk = 1; vk < 256; ++vk) {
                if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) continue;
                if (vk == VK_LBUTTON && hovered && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0) continue;
                if ((GetAsyncKeyState(vk) & 0x8000) != 0) {
                    if (vk == VK_ESCAPE) {
                        // Cancel capture
                    } else if (vk == VK_DELETE || vk == VK_BACK) {
                        *vkCode = 0;
                        changed = true;
                    } else {
                        *vkCode = vk;
                        changed = true;
                    }
                    s_capturing = 0;
                    break;
                }
            }
        }
    }

    const float hovT = AnimLerp(id + 1u, hovered ? 1.0f : 0.0f, 16.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (hovT > 0.01f && !listening) {
        dl->AddRectFilled(ImVec2(pos.x - 6.0f, pos.y), ImVec2(pos.x + w + 6.0f, pos.y + h),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.032f * hovT)), 7.0f);
    }

    const char* keyTxt = listening ? u8"按下按键..." : (vkCode ? KeyName(*vkCode) : "-");
    const ImVec2 ksz = MeasureText(BoldFont(), kCaptionSize, keyTxt);
    const float pillW = (std::max)(66.0f, ksz.x + 22.0f);
    const float pillH = 26.0f;
    const ImVec2 pMin(pos.x + w - pillW, pos.y + (h - pillH) * 0.5f);
    const ImVec2 pMax(pos.x + w, pMin.y + pillH);

    const ImVec2 lsz = MeasureText(BodyFont(), kBodySize, label);
    DrawTextLabel(dl, BodyFont(), kBodySize,
                  ImVec2(pos.x, CenterTextY(pos.y, h, lsz.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), label);

    if (listening) {
        const float pulse = 0.5f + 0.5f * static_cast<float>(std::sin(ImGui::GetTime() * 5.5));
        dl->AddRect(ImVec2(pMin.x - 2.5f - pulse * 1.5f, pMin.y - 2.5f - pulse * 1.5f),
                    ImVec2(pMax.x + 2.5f + pulse * 1.5f, pMax.y + 2.5f + pulse * 1.5f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, 0.16f + 0.22f * pulse)),
                    9.0f, 0, 2.0f);
    }

    const ImVec4 pBg = listening ? MenuTheme::kAccentSoft
                                 : LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT);
    const ImVec4 pBd = listening ? MenuTheme::kAccent : MenuTheme::kControlBorder;
    dl->AddRectFilled(pMin, pMax, ImGui::GetColorU32(pBg), 7.0f);
    dl->AddRect(pMin, pMax, ImGui::GetColorU32(pBd), 7.0f, 0, listening ? 1.5f : 1.0f);
    DrawTextLabel(dl, BoldFont(), kCaptionSize,
                  ImVec2(pMin.x + (pillW - ksz.x) * 0.5f, CenterTextY(pMin.y, pillH, ksz.y)),
                  ImGui::GetColorU32(listening ? MenuTheme::kAccent : MenuTheme::kTextPrimary), keyTxt);

    Tooltip(tooltip);
    return changed;
}

bool Button(const char* label, float width, float height, ButtonKind kind, bool disabled, Icon icon) {
    const float w = width > 0.0f ? width : ImGui::CalcItemWidth();
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##btn");
    if (disabled) ImGui::BeginDisabled();
    const bool clicked = ImGui::InvisibleButton("##btn", ImVec2(w, height));
    const bool hovered = ImGui::IsItemHovered();
    const bool held = ImGui::IsItemActive();
    if (disabled) ImGui::EndDisabled();
    ImGui::PopID();

    const float hovT = AnimLerp(id + 1u, (!disabled && hovered) ? 1.0f : 0.0f, 18.0f);
    const float actT = AnimLerp(id + 2u, (!disabled && held) ? 1.0f : 0.0f, 24.0f);

    ImVec4 bg, border, text;
    if (kind == ButtonKind::Primary) {
        bg = LerpVec4(MenuTheme::kAccent, MenuTheme::kAccentHover, std::clamp(hovT * 0.7f + actT * 0.5f, 0.0f, 1.0f));
        border = bg;
        text = ImVec4(1.0f, 1.0f, 1.0f, 1.0f);
    } else if (kind == ButtonKind::Danger) {
        bg = LerpVec4(MenuTheme::kCardBg, MenuTheme::kDangerSoft, std::clamp(hovT * 0.85f + actT * 0.35f, 0.0f, 1.0f));
        border = LerpVec4(ImVec4(0.988f, 0.745f, 0.745f, 1.0f), MenuTheme::kDanger, hovT * 0.5f);
        text = MenuTheme::kDanger;
    } else {
        bg = LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT);
        bg = LerpVec4(bg, MenuTheme::kSegTrackBg, actT * 0.85f);
        border = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccentBorder, hovT * 0.65f);
        text = MenuTheme::kTextPrimary;
    }

    if (disabled) {
        bg.w *= 0.55f;
        border.w *= 0.55f;
        text.w *= 0.60f;
    }

    const float yOff = 0.8f * actT;
    const ImVec2 bMin(pos.x, pos.y + yOff);
    const ImVec2 bMax(pos.x + w, pos.y + height + yOff);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (kind == ButtonKind::Primary && !disabled) {
        dl->AddRectFilled(ImVec2(bMin.x, bMin.y + 2.5f), ImVec2(bMax.x, bMax.y + 2.5f),
                          ImGui::GetColorU32(ImVec4(0.145f, 0.388f, 0.922f, 0.22f * (1.0f - 0.5f * actT))),
                          MenuTheme::kControlRounding);
    }

    dl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(bg), MenuTheme::kControlRounding);
    dl->AddRect(bMin, bMax, ImGui::GetColorU32(border), MenuTheme::kControlRounding, 0, 1.0f);

    const ImVec2 ts = MeasureText(BoldFont(), 13.0f, label);
    const float iconSz = 14.0f;
    const float iconGap = 6.0f;
    const float contentW = (icon != Icon::None ? (iconSz + iconGap) : 0.0f) + ts.x;
    float cx = bMin.x + (w - contentW) * 0.5f;
    if (icon != Icon::None) {
        DrawIcon(dl, icon, ImVec2(cx + iconSz * 0.5f, bMin.y + height * 0.5f),
                 iconSz, ImGui::GetColorU32(text));
        cx += iconSz + iconGap;
    }
    DrawTextLabel(dl, BoldFont(), 13.0f,
                  ImVec2(cx, CenterTextY(bMin.y, height, ts.y)),
                  ImGui::GetColorU32(text), label);
    return !disabled && clicked;
}

bool TextInput(const char* id, const char* label, const char* hint, char* buf, size_t bufSize) {
    const float w = ImGui::CalcItemWidth();
    const bool hasLabel = label && *label;
    const float labelH = hasLabel ? 21.0f : 0.0f;
    const float h = 34.0f;
    const ImVec2 startPos = ImGui::GetCursorScreenPos();
    const ImVec2 boxMin(startPos.x, startPos.y + labelH);
    const ImVec2 boxMax(boxMin.x + w, boxMin.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::BeginGroup();
    if (hasLabel) {
        DrawTextLabel(dl, BodyFont(), 13.0f, startPos,
                      ImGui::GetColorU32(MenuTheme::kTextSecondary), label);
    }

    // Reserve backdrop slot via empty transparent legacy frame colors, then draw our animated frame behind/over
    const ImVec4 savedBg = c::input::background;
    const ImVec4 savedOl = c::input::outline;
    c::input::background = ImVec4(0, 0, 0, 0);
    c::input::outline    = ImVec4(0, 0, 0, 0);

    // Subtle pre-draw background (updated below once active/hover known on next frame via AnimLerp)
    const ImGuiID wid = ImGui::GetID(id);
    const float focPeek = (g_anim.find(wid + 0xA1u) != g_anim.end()) ? g_anim[wid + 0xA1u] : 0.0f;
    const float hovPeek = (g_anim.find(wid + 0xA2u) != g_anim.end()) ? g_anim[wid + 0xA2u] : 0.0f;
    const ImVec4 bg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovPeek),
                               MenuTheme::kCardBg, focPeek);
    dl->AddRectFilled(boxMin, boxMax, ImGui::GetColorU32(bg), MenuTheme::kControlRounding);

    ImGui::SetCursorScreenPos(boxMin);
    ImGui::PushFont(BodyFont());
    ImGui::PushStyleColor(ImGuiCol_Text, MenuTheme::kTextPrimary);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, MenuTheme::kTextMuted);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, 7.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, MenuTheme::kControlRounding);
    const bool changed = ImGui::InputTextEx(id, hint, buf, static_cast<int>(bufSize),
                                            ImVec2(w, h), ImGuiInputTextFlags_NoLabel);
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
    ImGui::PopFont();

    c::input::background = savedBg;
    c::input::outline    = savedOl;

    const float focT = AnimLerp(wid + 0xA1u, active ? 1.0f : 0.0f, 18.0f);
    AnimLerp(wid + 0xA2u, hovered ? 1.0f : 0.0f, 16.0f);

    if (focT > 0.01f) {
        dl->AddRect(ImVec2(boxMin.x - 2.0f, boxMin.y - 2.0f),
                    ImVec2(boxMax.x + 2.0f, boxMax.y + 2.0f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentGlow, focT)),
                    MenuTheme::kControlRounding + 2.0f, 0, 2.5f);
    }
    const ImVec4 bd = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccent, focT);
    dl->AddRect(boxMin, boxMax, ImGui::GetColorU32(bd), MenuTheme::kControlRounding, 0, focT > 0.3f ? 1.5f : 1.0f);

    ImGui::SetCursorScreenPos(startPos);
    ImGui::Dummy(ImVec2(w, labelH + h));
    ImGui::EndGroup();
    return changed;
}

bool SearchInput(const char* id, const char* hint, char* buf, size_t bufSize, float width) {
    const float w = width > 0.0f ? width : ImGui::CalcItemWidth();
    const float h = 34.0f;
    const ImVec2 boxMin = ImGui::GetCursorScreenPos();
    const ImVec2 boxMax(boxMin.x + w, boxMin.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushID(id);
    const ImGuiID wid = ImGui::GetID("##srch");
    const float focPeek = (g_anim.find(wid + 0xB1u) != g_anim.end()) ? g_anim[wid + 0xB1u] : 0.0f;
    const float hovPeek = (g_anim.find(wid + 0xB2u) != g_anim.end()) ? g_anim[wid + 0xB2u] : 0.0f;

    const ImVec4 bg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovPeek),
                               MenuTheme::kCardBg, focPeek);
    dl->AddRectFilled(boxMin, boxMax, ImGui::GetColorU32(bg), 9.0f);

    DrawIcon(dl, Icon::Search, ImVec2(boxMin.x + 17.0f, boxMin.y + h * 0.5f), 14.0f,
             ImGui::GetColorU32(LerpVec4(MenuTheme::kTextMuted, MenuTheme::kAccent, focPeek)));

    const bool hasText = (buf && buf[0] != '\0');
    const float rightReserve = hasText ? 28.0f : 8.0f;
    const float innerW = (std::max)(40.0f, w - 26.0f - rightReserve);

    const ImVec4 savedBg = c::input::background;
    const ImVec4 savedOl = c::input::outline;
    c::input::background = ImVec4(0, 0, 0, 0);
    c::input::outline    = ImVec4(0, 0, 0, 0);

    ImGui::SetCursorScreenPos(ImVec2(boxMin.x + 26.0f, boxMin.y));
    ImGui::PushFont(BodyFont());
    ImGui::PushStyleColor(ImGuiCol_Text, MenuTheme::kTextPrimary);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, MenuTheme::kTextMuted);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 7.0f));
    bool changed = ImGui::InputTextEx("##srch_in", hint, buf, static_cast<int>(bufSize),
                                      ImVec2(innerW, h), ImGuiInputTextFlags_NoLabel);
    const bool active = ImGui::IsItemActive();
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::PopFont();

    c::input::background = savedBg;
    c::input::outline    = savedOl;

    if (hasText) {
        const ImVec2 clrPos(boxMax.x - 24.0f, boxMin.y + (h - 20.0f) * 0.5f);
        ImGui::SetCursorScreenPos(clrPos);
        const bool clrClick = ImGui::InvisibleButton("##clr", ImVec2(20.0f, 20.0f));
        const bool clrHov = ImGui::IsItemHovered();
        const ImVec2 clrC(clrPos.x + 10.0f, clrPos.y + 10.0f);
        if (clrHov) dl->AddCircleFilled(clrC, 9.0f, ImGui::GetColorU32(MenuTheme::kSegTrackBg), 16);
        DrawIcon(dl, Icon::XMark, clrC, 10.0f,
                 ImGui::GetColorU32(clrHov ? MenuTheme::kTextPrimary : MenuTheme::kTextMuted));
        if (clrClick) {
            buf[0] = '\0';
            changed = true;
        }
    }

    const float focT = AnimLerp(wid + 0xB1u, active ? 1.0f : 0.0f, 18.0f);
    AnimLerp(wid + 0xB2u, hovered ? 1.0f : 0.0f, 16.0f);

    if (focT > 0.01f) {
        dl->AddRect(ImVec2(boxMin.x - 2.0f, boxMin.y - 2.0f),
                    ImVec2(boxMax.x + 2.0f, boxMax.y + 2.0f),
                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentGlow, focT)),
                    11.0f, 0, 2.5f);
    }
    const ImVec4 bd = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccent, focT);
    dl->AddRect(boxMin, boxMax, ImGui::GetColorU32(bd), 9.0f, 0, focT > 0.3f ? 1.5f : 1.0f);

    ImGui::PopID();
    ImGui::SetCursorScreenPos(boxMin);
    ImGui::Dummy(ImVec2(w, h));
    return changed;
}

bool ChipToggle(const char* id, const char* label, bool* value, float width, float height) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::PushID(id);
    const ImGuiID wid = ImGui::GetID("##chip");
    const bool clicked = ImGui::InvisibleButton("##chip", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    ImGui::PopID();

    if (clicked && value) *value = !*value;
    const bool on = value ? *value : false;
    const float onT = AnimLerp(wid, on ? 1.0f : 0.0f, 16.0f);
    const float hovT = AnimLerp(wid + 1u, hovered ? 1.0f : 0.0f, 16.0f);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec4 baseBg = LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT);
    const ImVec4 bg = LerpVec4(baseBg, MenuTheme::kAccentSoft, onT);
    const ImVec4 bd = LerpVec4(MenuTheme::kControlBorder, MenuTheme::kAccent, onT);
    const ImVec4 tc = LerpVec4(LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kTextPrimary, hovT),
                               MenuTheme::kAccent, onT);
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(bg), 7.0f);
    dl->AddRect(pos, ImVec2(pos.x + width, pos.y + height), ImGui::GetColorU32(bd), 7.0f, 0, on ? 1.35f : 1.0f);

    if (onT > 0.1f) {
        dl->AddCircleFilled(ImVec2(pos.x + 10.0f, pos.y + height * 0.5f), 2.5f * onT,
                            ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, onT)), 10);
    }

    ImFont* f = on ? BoldFont() : BodyFont();
    const ImVec2 ts = MeasureText(f, 12.5f, label);
    const float shift = 4.0f * onT;
    DrawTextLabel(dl, f, 12.5f,
                  ImVec2(pos.x + (width - ts.x) * 0.5f + shift, CenterTextY(pos.y, height, ts.y)),
                  ImGui::GetColorU32(tc), label);
    return clicked;
}

bool ContainerGalleryCard(ID3D11ShaderResourceView* tex, const char* label, bool* enabled,
                          float col[4], bool highValue, float width) {
    const float h = 116.0f;
    const float r = 12.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushID(label);
    const ImGuiID wid = ImGui::GetID("##cgcard");

    const float pillW = 24.0f;
    const float pillH = 12.0f;
    const float botMidY = pos.y + 99.0f;
    const ImVec2 cMin(pos.x + width - pillW - 10.0f, botMidY - pillH * 0.5f);
    const ImVec2 cMax(cMin.x + pillW, cMin.y + pillH);
    const ImVec2 pHitMin(cMin.x - 4.0f, cMin.y - 4.0f);
    const ImVec2 pHitMax(cMax.x + 4.0f, cMax.y + 4.0f);

    // Submit color pill FIRST so it cleanly takes priority over the full-card toggle button
    ImGui::SetCursorScreenPos(pHitMin);
    const bool colClick = ImGui::InvisibleButton("##cgcol", ImVec2(pHitMax.x - pHitMin.x, pHitMax.y - pHitMin.y));
    const bool colHov = ImGui::IsItemHovered();

    ImGui::SetCursorScreenPos(pos);
    const bool bodyClick = ImGui::InvisibleButton("##cgbody", ImVec2(width, h));
    const bool bodyHov = ImGui::IsItemHovered();
    const bool rClick = (bodyHov || colHov) && ImGui::IsMouseClicked(ImGuiMouseButton_Right);

    bool toggled = false;
    if (colClick || rClick) {
        ImGui::OpenPopup("##cgpop");
    } else if (bodyClick && !colHov && enabled) {
        *enabled = !*enabled;
        toggled = true;
    }

    const bool on = enabled ? *enabled : false;
    const float onT = AnimLerp(wid, on ? 1.0f : 0.0f, 16.0f);
    const float hovT = AnimLerp(wid + 1u, (bodyHov || colHov) ? 1.0f : 0.0f, 16.0f);
    const ImVec4 espCol = MenuTheme::NormalizeColor(col);

    // Subtle lift shadow
    if (onT > 0.02f || hovT > 0.02f) {
        const float sa = 0.03f * onT + 0.04f * hovT;
        dl->AddRectFilled(ImVec2(pos.x, pos.y + 2.5f), ImVec2(pos.x + width, pos.y + h + 2.5f),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, sa)), r);
    }

    const ImVec4 cardBg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT * 0.6f),
                                   MenuTheme::kCardBg, onT);
    const ImVec4 onBorder = LerpVec4(MenuTheme::kAccentBorder, WithAlpha(espCol, 0.68f), 0.35f);
    const ImVec4 cardBd = LerpVec4(LerpVec4(MenuTheme::kCardBorder, MenuTheme::kControlBorder, hovT),
                                   onBorder, onT);
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + h), ImGui::GetColorU32(cardBg), r);
    dl->AddRect(pos, ImVec2(pos.x + width, pos.y + h), ImGui::GetColorU32(cardBd), r, 0, on ? 1.5f : 1.0f);

    // Top-left: 高价值 badge (symmetrical 10px margin, midY = pos.y + 20)
    if (highValue) {
        const char* hvTxt = u8"高价值";
        const ImVec2 hvs = MeasureText(CaptionFont(), 12.0f, hvTxt);
        const float bw = hvs.x + 24.0f;
        const float bh = 20.0f;
        const ImVec2 bMin(pos.x + 10.0f, pos.y + 10.0f);
        const ImVec2 bMax(bMin.x + bw, bMin.y + bh);
        dl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(MenuTheme::kGoldSoft), bh * 0.5f);
        dl->AddRect(bMin, bMax, ImGui::GetColorU32(MenuTheme::kGoldBorder), bh * 0.5f, 0, 1.0f);
        DrawIcon(dl, Icon::Sparkles, ImVec2(bMin.x + 9.0f, bMin.y + bh * 0.5f),
                 10.0f, ImGui::GetColorU32(MenuTheme::kGold));
        DrawTextLabel(dl, CaptionFont(), 12.0f,
                      ImVec2(bMin.x + 17.0f, CenterTextY(bMin.y, bh, hvs.y)),
                      ImGui::GetColorU32(MenuTheme::kGold), hvTxt);
    }

    // Top-right: animated circular check indicator (right margin 10px, midY = pos.y + 20)
    const ImVec2 chkC(pos.x + width - 19.0f, pos.y + 20.0f);
    const float chkR = 9.0f;
    if (onT < 0.99f) {
        dl->AddCircleFilled(chkC, chkR, ImGui::GetColorU32(MenuTheme::kCardBg), 18);
        dl->AddCircle(chkC, chkR, ImGui::GetColorU32(MenuTheme::kControlBorder), 18, 1.2f);
    }
    if (onT > 0.02f) {
        dl->AddCircleFilled(chkC, chkR * (0.45f + 0.55f * onT),
                            ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, onT)), 18);
        DrawIcon(dl, Icon::Check, chkC, 10.5f * (0.5f + 0.5f * onT),
                 IM_COL32(255, 255, 255, static_cast<int>(255.0f * onT)));
    }

    // Center: 48x48 rounded icon pedestal (y = 34..82)
    const float pedSz = 48.0f;
    const ImVec2 pedMin(pos.x + (width - pedSz) * 0.5f, pos.y + 34.0f);
    const ImVec2 pedMax(pedMin.x + pedSz, pedMin.y + pedSz);
    const ImVec4 pedBg = LerpVec4(MenuTheme::kSegTrackBg,
                                  ImVec4(espCol.x * 0.14f + 0.86f, espCol.y * 0.14f + 0.86f, espCol.z * 0.14f + 0.86f, 1.0f),
                                  onT);
    dl->AddRectFilled(pedMin, pedMax, ImGui::GetColorU32(pedBg), 10.0f);

    if (tex) {
        const float imgSz = 40.0f;
        const ImVec2 iMin(pedMin.x + (pedSz - imgSz) * 0.5f, pedMin.y + (pedSz - imgSz) * 0.5f);
        const int alpha = static_cast<int>(115.0f + 140.0f * onT);
        dl->AddImage(tex, iMin, ImVec2(iMin.x + imgSz, iMin.y + imgSz),
                     ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, alpha));
    } else {
        DrawIcon(dl, Icon::Package, ImVec2((pedMin.x + pedMax.x) * 0.5f, (pedMin.y + pedMax.y) * 0.5f),
                 24.0f, ImGui::GetColorU32(on ? espCol : MenuTheme::kTextMuted));
    }

    // Bottom row: container label + interactive color pill
    ImFont* lf = on ? BoldFont() : BodyFont();
    const ImVec2 ls = MeasureText(lf, 12.5f, label);
    const ImVec4 clipRect(pos.x + 10.0f, botMidY - 11.0f, cMin.x - 6.0f, botMidY + 11.0f);
    dl->PushClipRect(ImVec2(clipRect.x, clipRect.y), ImVec2(clipRect.z, clipRect.w), true);
    DrawTextLabel(dl, lf, 12.5f,
                  ImVec2(pos.x + 10.0f, CenterTextY(botMidY - 9.0f, 18.0f, ls.y)),
                  ImGui::GetColorU32(on ? MenuTheme::kTextPrimary : MenuTheme::kTextSecondary), label);
    dl->PopClipRect();

    DrawColorSwatchPopup("##cgpop", col, cMin, cMax, pillH * 0.5f, true);
    if (colHov) {
        dl->AddRect(ImVec2(cMin.x - 2.0f, cMin.y - 2.0f), ImVec2(cMax.x + 2.0f, cMax.y + 2.0f),
                    ImGui::GetColorU32(MenuTheme::kAccent), pillH * 0.5f + 2.0f, 0, 1.4f);
    }

    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, h));
    return toggled;
}

bool QualityTierCard(const char* tierCode, const char* label, bool* enabled, float col[4], float width) {
    const float h = 60.0f;
    const float r = 10.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::PushID(label);
    const ImGuiID wid = ImGui::GetID("##qtcard");

    const float pillW = 22.0f;
    const float pillH = 10.0f;
    const ImVec2 cMin(pos.x + width - 32.0f, pos.y + 37.0f);
    const ImVec2 cMax(cMin.x + pillW, cMin.y + pillH);
    const ImVec2 pHitMin(cMin.x - 4.0f, cMin.y - 4.0f);
    const ImVec2 pHitMax(cMax.x + 4.0f, cMax.y + 4.0f);

    // Submit color pill FIRST so it cleanly takes priority over the card toggle button
    ImGui::SetCursorScreenPos(pHitMin);
    const bool colClick = ImGui::InvisibleButton("##qtcol", ImVec2(pHitMax.x - pHitMin.x, pHitMax.y - pHitMin.y));
    const bool colHov = ImGui::IsItemHovered();

    ImGui::SetCursorScreenPos(pos);
    const bool bodyClick = ImGui::InvisibleButton("##qtbody", ImVec2(width, h));
    const bool bodyHov = ImGui::IsItemHovered();
    const bool rClick = (bodyHov || colHov) && ImGui::IsMouseClicked(ImGuiMouseButton_Right);

    bool toggled = false;
    if (colClick || rClick) {
        ImGui::OpenPopup("##qtpop");
    } else if (bodyClick && !colHov && enabled) {
        *enabled = !*enabled;
        toggled = true;
    }

    const bool on = enabled ? *enabled : false;
    const float onT = AnimLerp(wid, on ? 1.0f : 0.0f, 16.0f);
    const float hovT = AnimLerp(wid + 1u, (bodyHov || colHov) ? 1.0f : 0.0f, 16.0f);
    const ImVec4 espCol = MenuTheme::NormalizeColor(col);

    const ImVec4 bg = LerpVec4(LerpVec4(MenuTheme::kControlBg, MenuTheme::kControlHover, hovT * 0.6f),
                               MenuTheme::kCardBg, onT);
    const ImVec4 bd = LerpVec4(MenuTheme::kCardBorder, WithAlpha(espCol, 0.70f), onT);
    dl->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + h), ImGui::GetColorU32(bg), r);
    dl->AddRect(pos, ImVec2(pos.x + width, pos.y + h), ImGui::GetColorU32(bd), r, 0, on ? 1.4f : 1.0f);

    // Left vertical tier bar
    const ImVec4 barCol = WithAlpha(espCol, 0.35f + 0.65f * onT);
    dl->AddRectFilled(ImVec2(pos.x + 6.0f, pos.y + 10.0f), ImVec2(pos.x + 9.5f, pos.y + 50.0f),
                      ImGui::GetColorU32(barCol), 2.0f);

    // Top row (midY = pos.y + 19): Tier code badge (T1..T6) + check ring
    const ImVec2 tcs = MeasureText(BoldFont(), 11.0f, tierCode);
    const float badgeW = tcs.x + 12.0f;
    const float badgeH = 18.0f;
    const ImVec2 bMin(pos.x + 16.0f, pos.y + 10.0f);
    const ImVec2 bMax(bMin.x + badgeW, bMin.y + badgeH);
    const ImVec4 tintBg(espCol.x * 0.16f + 0.84f, espCol.y * 0.16f + 0.84f, espCol.z * 0.16f + 0.84f, 1.0f);
    dl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(tintBg), 5.0f);
    DrawTextLabel(dl, BoldFont(), 11.0f,
                  ImVec2(bMin.x + (badgeW - tcs.x) * 0.5f, CenterTextY(bMin.y, badgeH, tcs.y)),
                  ImGui::GetColorU32(WithAlpha(espCol, 0.95f)), tierCode);

    // Top-right check ring (right margin 10px, midY = pos.y + 19)
    const ImVec2 chkC(pos.x + width - 18.0f, pos.y + 19.0f);
    const float chkR = 8.0f;
    if (onT < 0.99f) {
        dl->AddCircleFilled(chkC, chkR, ImGui::GetColorU32(MenuTheme::kCardBg), 16);
        dl->AddCircle(chkC, chkR, ImGui::GetColorU32(MenuTheme::kControlBorder), 16, 1.1f);
    }
    if (onT > 0.02f) {
        dl->AddCircleFilled(chkC, chkR * (0.45f + 0.55f * onT),
                            ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, onT)), 16);
        DrawIcon(dl, Icon::Check, chkC, 9.5f * (0.5f + 0.5f * onT),
                 IM_COL32(255, 255, 255, static_cast<int>(255.0f * onT)));
    }

    // Bottom row (midY = pos.y + 42): Label clipped cleanly before color pill
    ImFont* lf = on ? BoldFont() : BodyFont();
    const ImVec2 ls = MeasureText(lf, 12.5f, label);
    dl->PushClipRect(ImVec2(pos.x + 16.0f, pos.y + 31.0f), ImVec2(cMin.x - 5.0f, pos.y + 53.0f), true);
    DrawTextLabel(dl, lf, 12.5f,
                  ImVec2(pos.x + 16.0f, CenterTextY(pos.y + 33.0f, 18.0f, ls.y)),
                  ImGui::GetColorU32(on ? MenuTheme::kTextPrimary : MenuTheme::kTextSecondary), label);
    dl->PopClipRect();

    DrawColorSwatchPopup("##qtpop", col, cMin, cMax, pillH * 0.5f, true);
    if (colHov) {
        dl->AddRect(ImVec2(cMin.x - 1.5f, cMin.y - 1.5f), ImVec2(cMax.x + 1.5f, cMax.y + 1.5f),
                    ImGui::GetColorU32(MenuTheme::kAccent), pillH * 0.5f + 1.5f, 0, 1.3f);
    }

    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(width, h));
    return toggled;
}

bool WeaponTabBar(const char* id, const char* const* labels, const bool* activeDots,
                  int count, int& current, float totalWidth) {
    if (!labels || count <= 0) return false;
    const float h = 38.0f;
    const float pad = 4.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + totalWidth, pos.y + h),
                      ImGui::GetColorU32(MenuTheme::kSegTrackBg), 10.0f);

    const float segW = (totalWidth - pad * 2.0f) / static_cast<float>(count);
    const int safeCur = std::clamp(current, 0, count - 1);
    bool changed = false;

    ImGui::PushID(id);
    const float curX = AnimLerp(ImGui::GetID("##wx"), pad + safeCur * segW, 18.0f);
    const ImVec2 thMin(pos.x + curX, pos.y + pad);
    const ImVec2 thMax(thMin.x + segW, pos.y + h - pad);
    dl->AddRectFilled(ImVec2(thMin.x, thMin.y + 1.5f), ImVec2(thMax.x, thMax.y + 1.5f),
                      IM_COL32(15, 23, 42, 22), 8.0f);
    dl->AddRectFilled(thMin, thMax, ImGui::GetColorU32(MenuTheme::kCardBg), 8.0f);

    for (int i = 0; i < count; ++i) {
        const ImVec2 sMin(pos.x + pad + i * segW, pos.y + pad);
        const ImVec2 sMax(sMin.x + segW, pos.y + h - pad);
        ImGui::SetCursorScreenPos(sMin);
        ImGui::PushID(i);
        const ImGuiID wid = ImGui::GetID("##wtab");
        const bool clicked = ImGui::InvisibleButton("##wtab", ImVec2(segW, h - pad * 2.0f));
        const bool hovered = ImGui::IsItemHovered();
        ImGui::PopID();

        if (clicked && current != i) {
            current = i;
            changed = true;
        }

        const bool active = (current == i);
        const float hovT = AnimLerp(wid, (!active && hovered) ? 1.0f : 0.0f, 16.0f);
        const bool hasDot = (activeDots && activeDots[i]);

        ImFont* f = active ? BoldFont() : BodyFont();
        const ImVec2 ts = MeasureText(f, 13.0f, labels[i]);
        const float dotSpace = hasDot ? 9.0f : 0.0f;
        const float tx = sMin.x + (segW - ts.x + dotSpace) * 0.5f;
        const float ty = CenterTextY(sMin.y, sMax.y - sMin.y, ts.y);
        if (hasDot) {
            dl->AddCircleFilled(ImVec2(tx - 6.0f, sMin.y + (sMax.y - sMin.y) * 0.5f),
                                2.8f, ImGui::GetColorU32(MenuTheme::kSuccess), 10);
        }
        const ImVec4 tc = active ? MenuTheme::kTextPrimary
                                 : LerpVec4(MenuTheme::kTextSecondary, MenuTheme::kTextPrimary, hovT);
        DrawTextLabel(dl, f, 13.0f, ImVec2(tx, ty), ImGui::GetColorU32(tc), labels[i]);
    }
    ImGui::PopID();
    ImGui::SetCursorScreenPos(pos);
    ImGui::Dummy(ImVec2(totalWidth, h));
    return changed;
}

void BodyHitboxSelector(const char* id, bool* hitboxArr, float width) {
    if (!hitboxArr) return;
    ImGui::PushID(id);
    const ImGuiID modeKey = ImGui::GetID("##mode");
    if (g_hitboxListMode.size() > 64) g_hitboxListMode.clear();
    bool& listMode = g_hitboxListMode[modeKey];

    const ImVec2 startPos = ImGui::GetCursorScreenPos();
    const float startLocalX = ImGui::GetCursorPosX();

    // Compute active quick-preset highlight state
    bool isHeadOnly = true;
    bool isUpper = true;
    bool isAll = true;
    for (const auto& n : kHitboxNodes) {
        const int idx = n.index;
        const bool wantHead = (idx == 0);
        const bool wantUpper = (idx == 0 || idx == 1 || idx == 2 || idx == 3 || idx == 5 || idx == 9);
        if (hitboxArr[idx] != wantHead)  isHeadOnly = false;
        if (hitboxArr[idx] != wantUpper) isUpper = false;
        if (!hitboxArr[idx])             isAll = false;
    }

    // Top micro-toolbar: presets on left, view toggle on right
    if (MiniPillBtn("p_head", u8"仅头", isHeadOnly)) {
        for (const auto& n : kHitboxNodes) hitboxArr[n.index] = (n.index == 0);
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (MiniPillBtn("p_upper", u8"上半身", isUpper)) {
        for (const auto& n : kHitboxNodes) {
            const int idx = n.index;
            hitboxArr[idx] = (idx == 0 || idx == 1 || idx == 2 || idx == 3 || idx == 5 || idx == 9);
        }
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (MiniPillBtn("p_all", u8"全身", isAll)) {
        for (const auto& n : kHitboxNodes) hitboxArr[n.index] = true;
    }
    ImGui::SameLine(0.0f, 5.0f);
    if (MiniPillBtn("p_clr", u8"清空", false)) {
        for (const auto& n : kHitboxNodes) hitboxArr[n.index] = false;
    }

    // Right-aligned mode pills (match exact fonts used by MiniPillBtn)
    const float diagW = MeasureText(!listMode ? BoldFont() : CaptionFont(), 12.0f, u8"图示").x + 16.0f;
    const float listW = MeasureText(listMode ? BoldFont() : CaptionFont(), 12.0f, u8"列表").x + 16.0f;
    const float modeStartX = startPos.x + width - (diagW + 4.0f + listW);
    ImGui::SetCursorScreenPos(ImVec2(modeStartX, startPos.y));
    if (MiniPillBtn("m_diag", u8"图示", !listMode)) listMode = false;
    ImGui::SameLine(0.0f, 4.0f);
    if (MiniPillBtn("m_list", u8"列表", listMode)) listMode = true;

    ImGui::SetCursorScreenPos(ImVec2(startPos.x, startPos.y + 32.0f));

    if (!listMode) {
        // Visual interactive human diagram stage
        const float stageH = 248.0f;
        const ImVec2 sMin = ImGui::GetCursorScreenPos();
        const ImVec2 sMax(sMin.x + width, sMin.y + stageH);
        ImDrawList* dl = ImGui::GetWindowDrawList();

        dl->AddRectFilled(sMin, sMax, ImGui::GetColorU32(MenuTheme::kControlBg), 10.0f);
        dl->AddRect(sMin, sMax, ImGui::GetColorU32(MenuTheme::kCardBorder), 10.0f, 0, 1.0f);

        // Subtle architectural dot grid backdrop
        const ImU32 dotCol = IM_COL32(148, 163, 184, 52);
        for (float gx = sMin.x + 18.0f; gx < sMax.x - 10.0f; gx += 20.0f) {
            for (float gy = sMin.y + 18.0f; gy < sMax.y - 10.0f; gy += 20.0f) {
                dl->AddCircleFilled(ImVec2(gx, gy), 1.0f, dotCol, 6);
            }
        }

        // Aspect-fit body position frame inside stage
        const float bodyW = (std::min)(width - 28.0f, 220.0f);
        const float bodyX0 = sMin.x + (width - bodyW) * 0.5f;
        const float bodyY0 = sMin.y + 6.0f;
        const float bodyH = stageH - 12.0f;
        auto NP = [&](float nx, float ny) { return ImVec2(bodyX0 + nx * bodyW, bodyY0 + ny * bodyH); };

        // Subtle translucent human silhouette backdrop
        const ImU32 silCol = IM_COL32(148, 163, 184, 42);
        dl->AddCircleFilled(NP(0.50f, 0.13f), 17.5f, silCol, 24);
        dl->AddRectFilled(NP(0.39f, 0.24f), NP(0.61f, 0.58f), silCol, 14.0f);
        dl->AddLine(NP(0.35f, 0.27f), NP(0.28f, 0.42f), silCol, 16.0f);
        dl->AddLine(NP(0.28f, 0.42f), NP(0.23f, 0.56f), silCol, 13.0f);
        dl->AddLine(NP(0.65f, 0.27f), NP(0.72f, 0.42f), silCol, 16.0f);
        dl->AddLine(NP(0.72f, 0.42f), NP(0.77f, 0.56f), silCol, 13.0f);
        dl->AddLine(NP(0.42f, 0.59f), NP(0.41f, 0.79f), silCol, 16.0f);
        dl->AddLine(NP(0.41f, 0.79f), NP(0.40f, 0.91f), silCol, 13.0f);
        dl->AddLine(NP(0.58f, 0.59f), NP(0.59f, 0.79f), silCol, 16.0f);
        dl->AddLine(NP(0.59f, 0.79f), NP(0.60f, 0.91f), silCol, 13.0f);

        // Connecting skeleton bones
        for (const auto& e : kSkeletonEdges) {
            const HitboxNode& a = kHitboxNodes[e[0]];
            const HitboxNode& b = kHitboxNodes[e[1]];
            const bool bothOn = hitboxArr[a.index] && hitboxArr[b.index];
            dl->AddLine(NP(a.nx, a.ny), NP(b.nx, b.ny),
                        bothOn ? ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, 0.72f))
                               : IM_COL32(203, 213, 225, 255),
                        bothOn ? 2.4f : 1.8f);
        }

        // Interactive 17 hit nodes
        int hoveredNode = -1;
        for (int i = 0; i < 17; ++i) {
            const HitboxNode& n = kHitboxNodes[i];
            const ImVec2 nc = NP(n.nx, n.ny);
            ImGui::SetCursorScreenPos(ImVec2(nc.x - 11.0f, nc.y - 11.0f));
            ImGui::PushID(i);
            const ImGuiID nid = ImGui::GetID("##node");
            const bool clicked = ImGui::InvisibleButton("##node", ImVec2(22.0f, 22.0f));
            const bool hov = ImGui::IsItemHovered();
            ImGui::PopID();

            if (clicked) hitboxArr[n.index] = !hitboxArr[n.index];
            if (hov) hoveredNode = i;

            const bool on = hitboxArr[n.index];
            const float onT = AnimLerp(nid, on ? 1.0f : 0.0f, 18.0f);
            const float hovT = AnimLerp(nid + 1u, hov ? 1.0f : 0.0f, 18.0f);

            const float haloR = 8.5f + 4.5f * hovT + 1.5f * onT;
            if (onT > 0.02f || hovT > 0.02f) {
                dl->AddCircleFilled(nc, haloR,
                                    ImGui::GetColorU32(WithAlpha(MenuTheme::kAccentGlow, (0.45f * onT + 0.55f * hovT) * 1.15f)), 18);
            }

            const float r = (n.index == 0 ? 7.2f : 5.8f) + 1.6f * hovT;
            const ImVec4 fill = LerpVec4(MenuTheme::kCardBg, MenuTheme::kAccent, onT);
            const ImVec4 rim  = LerpVec4(MenuTheme::kTextMuted, MenuTheme::kAccent, (std::max)(onT, hovT));
            dl->AddCircleFilled(nc, r, ImGui::GetColorU32(fill), 18);
            dl->AddCircle(nc, r, ImGui::GetColorU32(rim), 18, on ? 1.6f : 1.5f);
            if (onT > 0.15f) {
                dl->AddCircleFilled(nc, r * 0.34f * onT,
                                    IM_COL32(255, 255, 255, static_cast<int>(255.0f * onT)), 12);
            }
        }

        // Hover floating badge in top-left of stage
        if (hoveredNode >= 0) {
            const HitboxNode& hn = kHitboxNodes[hoveredNode];
            const bool hon = hitboxArr[hn.index];
            char hbuf[64]{};
            std::snprintf(hbuf, sizeof(hbuf), u8"部位：%s（%s）", hn.label, hon ? u8"已启用" : u8"未启用");
            const ImVec2 hs = MeasureText(BoldFont(), 12.0f, hbuf);
            const ImVec2 bMin(sMin.x + 10.0f, sMin.y + 10.0f);
            const ImVec2 bMax(bMin.x + hs.x + 16.0f, bMin.y + 24.0f);
            dl->AddRectFilled(bMin, bMax, ImGui::GetColorU32(hon ? MenuTheme::kAccentSoft : MenuTheme::kCardBg), 6.0f);
            dl->AddRect(bMin, bMax, ImGui::GetColorU32(hon ? MenuTheme::kAccentBorder : MenuTheme::kCardBorder), 6.0f, 0, 1.0f);
            DrawTextLabel(dl, BoldFont(), 12.0f,
                          ImVec2(bMin.x + 8.0f, CenterTextY(bMin.y, 24.0f, hs.y)),
                          ImGui::GetColorU32(hon ? MenuTheme::kAccent : MenuTheme::kTextSecondary), hbuf);
        }

        // Track full stage rectangle inside parent ImGui group bounds
        ImGui::SetCursorScreenPos(sMin);
        ImGui::Dummy(ImVec2(width, stageH));
        ImGui::SetCursorScreenPos(ImVec2(sMin.x, sMax.y + 8.0f));
    } else {
        // Spacious 3-column animated chip list mode
        constexpr int kCols = 3;
        const float gap = 8.0f;
        const float chipW = (width - gap * (kCols - 1)) / static_cast<float>(kCols);
        for (int i = 0; i < 17; ++i) {
            const int col = i % kCols;
            if (col > 0) ImGui::SameLine(0.0f, gap);
            else ImGui::SetCursorPosX(startLocalX);
            char cid[24]{};
            std::snprintf(cid, sizeof(cid), "hb_%d", i);
            ChipToggle(cid, kHitboxNodes[i].label, &hitboxArr[kHitboxNodes[i].index], chipW, 30.0f);
        }
        ImGui::Dummy(ImVec2(0.0f, 2.0f));
    }

    // Bottom summary strip
    int selectedCount = 0;
    std::string preview;
    for (int i = 0; i < 17; ++i) {
        if (hitboxArr[kHitboxNodes[i].index]) {
            if (selectedCount > 0 && selectedCount < 4) preview += u8"、";
            if (selectedCount < 4) preview += kHitboxNodes[i].label;
            ++selectedCount;
        }
    }
    char sumBuf[160]{};
    if (selectedCount == 0) {
        std::snprintf(sumBuf, sizeof(sumBuf), u8"未选择任何部位");
    } else if (selectedCount > 4) {
        std::snprintf(sumBuf, sizeof(sumBuf), u8"已选 %d 个部位 · %s 等", selectedCount, preview.c_str());
    } else {
        std::snprintf(sumBuf, sizeof(sumBuf), u8"已选 %d 个部位 · %s", selectedCount, preview.c_str());
    }
    const ImVec2 sumPos = ImGui::GetCursorScreenPos();
    const ImVec2 ss = MeasureText(CaptionFont(), kCaptionSize, sumBuf);
    DrawTextLabel(ImGui::GetWindowDrawList(), CaptionFont(), kCaptionSize, sumPos,
                  ImGui::GetColorU32(selectedCount > 0 ? MenuTheme::kTextSecondary : MenuTheme::kWarning),
                  sumBuf);
    ImGui::Dummy(ImVec2(width, ss.y + 2.0f));

    ImGui::PopID();
}

void StatusPill(const char* text, const ImVec4& bg, const ImVec4& fg, bool withDot) {
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    const ImVec2 ts = MeasureText(CaptionFont(), kCaptionSize, text);
    const float dotSpace = withDot ? 12.0f : 0.0f;
    const float h = 24.0f;
    const float w = ts.x + 20.0f + dotSpace;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + h), ImGui::GetColorU32(bg), h * 0.5f);
    if (withDot) {
        dl->AddCircleFilled(ImVec2(pos.x + 11.0f, pos.y + h * 0.5f), 3.0f, ImGui::GetColorU32(fg), 12);
    }
    DrawTextLabel(dl, CaptionFont(), kCaptionSize,
                  ImVec2(pos.x + 10.0f + dotSpace, CenterTextY(pos.y, h, ts.y)),
                  ImGui::GetColorU32(fg), text);
    ImGui::Dummy(ImVec2(w, h));
}

void InfoRow(const char* key, const char* value) {
    const float w = ImGui::CalcItemWidth();
    const float h = 28.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ksz = MeasureText(BodyFont(), 13.0f, key);
    const ImVec2 vsz = MeasureText(BoldFont(), 13.0f, value);
    DrawTextLabel(dl, BodyFont(), 13.0f,
                  ImVec2(pos.x, CenterTextY(pos.y, h, ksz.y)),
                  ImGui::GetColorU32(MenuTheme::kTextSecondary), key);
    DrawTextLabel(dl, BoldFont(), 13.0f,
                  ImVec2(pos.x + w - vsz.x, CenterTextY(pos.y, h, vsz.y)),
                  ImGui::GetColorU32(MenuTheme::kTextPrimary), value);
    dl->AddLine(ImVec2(pos.x, pos.y + h - 0.5f), ImVec2(pos.x + w, pos.y + h - 0.5f),
                ImGui::GetColorU32(ImVec4(0.886f, 0.910f, 0.941f, 0.45f)), 1.0f);
    ImGui::Dummy(ImVec2(w, h));
}

void SectionLabel(const char* text) {
    const float w = ImGui::CalcItemWidth();
    const float h = 28.0f;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ts = MeasureText(BoldFont(), kCaptionSize, text);

    // Subtle left accent pill + bold muted label + extending hairline
    const float barY = pos.y + (h - 11.0f) * 0.5f;
    dl->AddRectFilled(ImVec2(pos.x, barY), ImVec2(pos.x + 3.0f, barY + 11.0f),
                      ImGui::GetColorU32(WithAlpha(MenuTheme::kAccent, 0.65f)), 1.5f);
    DrawTextLabel(dl, BoldFont(), kCaptionSize,
                  ImVec2(pos.x + 9.0f, CenterTextY(pos.y, h, ts.y)),
                  ImGui::GetColorU32(MenuTheme::kTextSecondary), text);
    const float lineX0 = pos.x + 9.0f + ts.x + 10.0f;
    if (lineX0 < pos.x + w) {
        dl->AddLine(ImVec2(lineX0, pos.y + h * 0.5f), ImVec2(pos.x + w, pos.y + h * 0.5f),
                    ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);
    }
    ImGui::Dummy(ImVec2(w, h));
}

} // namespace MenuUI
