#include "Menu.h"
#include "MenuTheme.h"
#include "MenuWidgets.h"
#include "MenuPages.h"
#include "../AimBot/AimBot.h"
#include "../Draw/Draw.h"
#include "../Function/Function.h"
#include "../KmBox/Bpro/KmBox.h"
#include "../KmBox/Net/kmboxNet.h"
#include "../Memory/Mem.h"
#include "../Memory/AtkBackend.h"
#include "../Platform/Atk/AtkFeatureRuntime.h"
#include "../Read/Positions.h"
#include "../Read/Read.h"
#include "../Update/Update.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// Menu 模块只构建本地配置界面。配置数据由 Function 的读写函数持久化，
// 采集、渲染和控制模块通过各自的同步机制读取这些开关，不持有菜单对象。
std::array<武器配置, 9> 武器 = {};

namespace {

// 首次进入菜单时惰性加载配置，避免在静态初始化阶段访问文件系统。
bool g_configLoaded = false;
bool g_weaponConfigLoaded = false;
int g_activePage = 0;
int g_visualSubtab = 0;
int g_lootSubtab = 0;
int g_aimSubtab = 0;

} // namespace

void SanitizeWeaponConfig(武器配置& cfg) {
    // 旧版本曾把像素半径保存为屏幕宽度量级；统一压回当前控件上限，
    // 同时修正 NaN 与所有会影响瞄准数值稳定性的范围。
    auto clampRange = [](float& value, float def) {
        if (!std::isfinite(value)) value = def;
        value = std::clamp(value, 32.0f, 640.0f);
    };
    auto clampValue = [](float& value, float def, float minimum, float maximum) {
        if (!std::isfinite(value)) value = def;
        value = std::clamp(value, minimum, maximum);
    };
    clampRange(cfg.自瞄范围, 50.0f);
    clampRange(cfg.扳机范围, 50.0f);
    clampValue(cfg.单次移动最大值X, 70.0f, 0.0f, 640.0f);
    clampValue(cfg.单次移动最大值Y, 50.0f, 0.0f, 640.0f);
    clampValue(cfg.玩家预判延迟, 0.0f, 0.0f, 300.0f);
    clampValue(cfg.扳机最小持续时间, 120.0f, 0.0f, 2000.0f);
    if (cfg.磁性扳机按键 < 0 || cfg.磁性扳机按键 > 255) {
        cfg.磁性扳机按键 = 0xA0;
    }
}

namespace {

// Smooth menu open & page transition states
bool  g_wasMenuOpen = false;
float g_openAlpha = 0.0f;
int   g_lastPageKey = -1;
float g_pageAnim = 1.0f;

bool CheckFolderExists(const char* folderName) {
    std::error_code ec;
    const auto p = std::filesystem::current_path(ec) / folderName;
    return !ec && std::filesystem::exists(p, ec) && std::filesystem::is_directory(p, ec);
}

const char* PriorityBoneName(int idx) {
    switch (idx) {
    case 0: return u8"头";
    case 1: return u8"胸";
    case 2: return u8"裆";
    case 3: return u8"膝盖";
    default: return u8"-";
    }
}

void AutoLoadConfigs() {
    // 配置、武器槽和 KmBox 自动连接都只尝试一次；后续修改由保存/重载按钮显式触发。
    if (!g_configLoaded) {
        if (CheckFolderExists("LModes")) 模型文件存在 = true;
        std::ifstream file("Config.ini");
        if (file.is_open()) {
            file.close();
            LoadSelectedConfig(开关, "Config.ini");
            if (开关.离线模型 && !开关.离线模型自动加载 && !开关.离线模型手动加载) {
                开关.离线模型自动加载 = true;
            }
        }
        // Removed features remain forced off for clean, predictable behavior.
        开关.自定义样式 = false;
        开关.在线模型 = false;
        开关.白色主题 = true;
        g_configLoaded = true;
    }

    if (!g_weaponConfigLoaded) {
        std::ifstream file("WeaponConfig.ini");
        if (file.is_open()) {
            file.close();
            LoadWeaponConfig(武器, "WeaponConfig.ini");
            for (auto& cfg : 武器) SanitizeWeaponConfig(cfg);
        }
        g_weaponConfigLoaded = true;
    }

    if (开关.自动连接Net && !KmBoxNet状态) {
        if (ping(开关.IP)) {
            const int result = kmNet_init(开关.IP, 开关.Port, 开关.UUID);
            if (result == 0) {
                KmBoxNet状态 = true;
                MenuUI::ToastSuccess(u8"KmBox-NET 自动连接成功", 3500);
            } else {
                KmBoxNet状态 = false;
                MenuUI::ToastError(u8"KmBox-NET 自动连接失败", 4500);
            }
        } else {
            开关.自动连接Net = false;
        }
    }
}

void RenderWatermark() {
    const int drawFps = static_cast<int>(ImGui::GetIO().Framerate + 0.5f);
    const int collectDps = static_cast<int>(PositionCollectFps() + 0.5f);
    std::string fpsLine = u8"FPS: " + std::to_string(drawFps) +
                          u8"  DPS: " + std::to_string(collectDps);

    std::string keyLine = std::string(MenuUI::KeyName(开关.菜单按键)) + u8" 显示/隐藏  " +
                          MenuUI::KeyName(开关.退出按键) + u8" 退出辅助";

    std::string mapLine = u8"当前游玩地图: " + 开关.当前地图.get();

    const int es = GamePositions::PositionEncryptionState();
    const bool enc = (es == 2) || (es == 0 && 开关.已加密);
    std::string encLine = std::string(u8"账号加密状态: ") + (enc ? u8"已加密 " : u8"未加密 ");

    std::vector<std::string> lines;
    lines.push_back(std::move(fpsLine));
    lines.push_back(std::move(keyLine));
    lines.push_back(std::move(mapLine));
    lines.push_back(std::move(encLine));

    if (开关.武器.命中框逻辑 == 2) {
        lines.push_back(std::string(MenuUI::KeyName(开关.武器.切换部位按键)) +
                        u8" 切换优先部位 ：" + PriorityBoneName(开关.武器.自瞄部位));
    }
    if (开关.武器.扳机命中框逻辑 == 2) {
        lines.push_back(std::string(MenuUI::KeyName(开关.武器.扳机切换部位按键)) +
                        u8" 切换扳机部位 ：" + PriorityBoneName(开关.武器.扳机部位));
    }

    const float fontSize = 开关.信息字体大小;
    const float topY = 开关.信息显示顶边;
    float leftX = 开关.信息显示左边;
    if (leftX < 0.0f) {
        float maxW = 0.0f;
        for (const auto& line : lines) {
            const float w = font::calibri_bold_hint
                ? font::calibri_bold_hint->CalcTextSizeA(fontSize, 100000.0f, 0.0f, line.c_str()).x
                : ImGui::CalcTextSize(line.c_str()).x;
            if (w > maxW) maxW = w;
        }
        leftX = (std::max)(0.0f, GameCamera.ScreenSize.X - maxW - 10.0f);
    }

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    for (size_t i = 0; i < lines.size(); ++i) {
        dl->AddText(font::calibri_bold_hint, fontSize,
                    ImVec2(leftX, topY + (fontSize + 3.0f) * static_cast<float>(i)),
                    ImColor(255, 255, 255), lines[i].c_str());
    }

    if (!开关.战斗模式) {
        const char* banner = u8"战斗模式中";
        const auto sz = ImGui::CountTextSize(font::calibri_bold_hint, banner, 18.0f);
        绘制字体描边(18.0f, static_cast<int>(px - (sz.x * 0.5f)), 100, ImColor(0, 168, 255), banner);
    }
}

void RenderMenuWindow() {
    // ImGui 状态只存在于渲染线程。打开动画和页面切换动画使用当前帧 DeltaTime，
    // 并夹紧长时间卡顿后的步长，避免动画瞬间跳到终点或产生负值。
    MenuTheme::Apply();

    const float dt = std::clamp(ImGui::GetIO().DeltaTime, 0.0f, 0.05f);
    if (!g_wasMenuOpen) {
        g_openAlpha = 0.0f;
        g_wasMenuOpen = true;
    }
    g_openAlpha = g_openAlpha + (1.0f - g_openAlpha) * (1.0f - std::exp(-16.0f * dt));
    if (g_openAlpha > 0.999f) g_openAlpha = 1.0f;

    const ImVec2 winSize(MenuTheme::kWindowWidth, MenuTheme::kWindowHeight);
    ImGui::SetNextWindowSize(winSize, ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2((GameCamera.ScreenSize.X - winSize.x) * 0.5f,
                                   (GameCamera.ScreenSize.Y - winSize.y) * 0.5f), ImGuiCond_FirstUseEver);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_openAlpha);
    ImGui::Begin("Menu", nullptr, window_flags);
    {
        const ImVec2 winPos = ImGui::GetWindowPos();
        const ImVec2 winMax(winPos.x + winSize.x, winPos.y + winSize.y);
        const float sbW = MenuTheme::kSidebarWidth;
        const float hdH = MenuTheme::kHeaderHeight;
        const float r = MenuTheme::kWindowRounding;

        ImDrawList* bg = ImGui::GetWindowDrawList();
        // 两层柔和外阴影
        bg->AddRectFilled(ImVec2(winPos.x, winPos.y + 8.0f), ImVec2(winMax.x, winMax.y + 8.0f),
                          ImGui::GetColorU32(ImVec4(0.059f, 0.090f, 0.165f, 0.07f)), r + 2.0f);
        bg->AddRectFilled(ImVec2(winPos.x, winPos.y + 3.0f), ImVec2(winMax.x, winMax.y + 3.0f),
                          ImGui::GetColorU32(MenuTheme::kShadowWindow), r);
        // 主画布使用轻微纵向渐变，把工作区与白色标题栏区分开。
        bg->AddRectFilled(winPos, winMax, ImGui::GetColorU32(MenuTheme::kCanvasBg), r);
        bg->AddRectFilledMultiColor(ImVec2(winPos.x + sbW, winPos.y + hdH), winMax,
                                    ImGui::GetColorU32(MenuTheme::kCanvasTop),
                                    ImGui::GetColorU32(MenuTheme::kCanvasTop),
                                    ImGui::GetColorU32(MenuTheme::kCanvasBottom),
                                    ImGui::GetColorU32(MenuTheme::kCanvasBottom),
                                    r, ImDrawFlags_RoundCornersBottomRight);
        // 左侧导航栏
        bg->AddRectFilled(winPos, ImVec2(winPos.x + sbW, winMax.y),
                          ImGui::GetColorU32(MenuTheme::kSidebarBg), r, ImDrawFlags_RoundCornersLeft);
        // 顶部标题栏
        bg->AddRectFilled(ImVec2(winPos.x + sbW, winPos.y), ImVec2(winMax.x, winPos.y + hdH),
                          ImGui::GetColorU32(MenuTheme::kCardBg), r, ImDrawFlags_RoundCornersTopRight);
        // Hairline dividers & outer border
        bg->AddLine(ImVec2(winPos.x + sbW, winPos.y), ImVec2(winPos.x + sbW, winMax.y),
                    ImGui::GetColorU32(MenuTheme::kCardBorder), 1.0f);
        bg->AddLine(ImVec2(winPos.x + sbW, winPos.y + hdH), ImVec2(winMax.x, winPos.y + hdH),
                    ImGui::GetColorU32(MenuTheme::kCardBorder), 1.0f);
        bg->AddRect(winPos, winMax, ImGui::GetColorU32(MenuTheme::kCardBorder), r, 0, 1.0f);

        ImFont* titleFont = font::calibri_bold_hint ? font::calibri_bold_hint : ImGui::GetFont();
        ImFont* capFont = font::calibri_regular ? font::calibri_regular : ImGui::GetFont();

        // ---- Sidebar Brand Block (aligned with 62px header band, 14px left rail) ----
        const ImVec2 logoMin(winPos.x + 14.0f, winPos.y + 13.0f);
        const ImVec2 logoMax(logoMin.x + 36.0f, logoMin.y + 36.0f);
        bg->AddRectFilled(ImVec2(logoMin.x, logoMin.y + 2.0f), ImVec2(logoMax.x, logoMax.y + 2.0f),
                          IM_COL32(37, 99, 235, 58), 10.0f);
        bg->AddRectFilled(logoMin, logoMax, ImGui::GetColorU32(MenuTheme::kAccent), 10.0f);
        // Subtle lighter top highlight rim
        bg->AddRectFilled(ImVec2(logoMin.x + 1.0f, logoMin.y + 1.0f),
                          ImVec2(logoMax.x - 1.0f, logoMin.y + 15.0f),
                          IM_COL32(255, 255, 255, 34), 9.0f, ImDrawFlags_RoundCornersTop);
        MenuUI::DrawIcon(bg, MenuUI::Icon::BrandLogo,
                         ImVec2((logoMin.x + logoMax.x) * 0.5f, (logoMin.y + logoMax.y) * 0.5f),
                         20.0f, IM_COL32(255, 255, 255, 255));

        bg->AddText(titleFont, 16.0f, ImVec2(logoMax.x + 11.0f, winPos.y + 13.0f),
                    ImGui::GetColorU32(MenuTheme::kTextPrimary), u8"AFG · 三角洲");
        bg->AddText(capFont, 12.0f, ImVec2(logoMax.x + 11.0f, winPos.y + 34.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), "Overlay Console");

        // Continuous horizontal line aligned with right header divider (y = winPos.y + hdH)
        bg->AddLine(ImVec2(winPos.x, winPos.y + hdH),
                    ImVec2(winPos.x + sbW, winPos.y + hdH),
                    ImGui::GetColorU32(MenuTheme::kCardBorder), 1.0f);

        // Small section caption gives the navigation list a clearer starting point.
        bg->AddText(capFont, 10.5f, ImVec2(winPos.x + 18.0f, winPos.y + 74.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), u8"功能导航");
        bg->AddLine(ImVec2(winPos.x + 78.0f, winPos.y + 81.0f),
                    ImVec2(winPos.x + sbW - 18.0f, winPos.y + 81.0f),
                    ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);

        // ---- Sidebar Navigation ----
        static const MenuUI::NavDef kNavItems[5] = {
            { "nav_vis",   u8"视觉透视",   MenuUI::Icon::Eye       },
            { "nav_loot",  u8"物资与容器", MenuUI::Icon::Package   },
            { "nav_radar", u8"雷达与地图", MenuUI::Icon::Radar     },
            { "nav_aim",   u8"瞄准与外设", MenuUI::Icon::Crosshair },
            { "nav_sys",   u8"系统与配置", MenuUI::Icon::Sliders   },
        };
        static const char* const kPageSubtitles[5] = {
            u8"玩家、AI/BOSS 与世界点位绘制",
            u8"地面物资、容器筛选画廊与尸体盒",
            u8"大小地图与网页外链雷达同步",
            u8"武器自瞄、磁性扳机与硬件外设",
            u8"快捷键、水印布局与运行诊断",
        };

        ImGui::SetCursorScreenPos(ImVec2(winPos.x + 14.0f, winPos.y + 92.0f));
        MenuUI::SidebarNav("main_nav", kNavItems, 5, g_activePage, sbW - 28.0f);

        // ---- Sidebar Footer: Live Status Card + Save Button + Hotkey Hint (14px rail) ----
        const int es = GamePositions::PositionEncryptionState();
        const bool enc = (es == 2) || (es == 0 && 开关.已加密);
        const char* backendShort = atk_backend::ActiveModeLabel();
        char fpsBuf[24]{};
        std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", ImGui::GetIO().Framerate);

        const ImVec2 scMin(winPos.x + 14.0f, winMax.y - 148.0f);
        const ImVec2 scMax(winPos.x + sbW - 14.0f, winMax.y - 84.0f);
        const float scDivY = scMin.y + 34.0f;
        bg->AddText(capFont, 10.5f, ImVec2(scMin.x + 2.0f, scMin.y - 18.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), u8"运行状态");
        bg->AddRectFilled(ImVec2(scMin.x, scMin.y + 1.5f), ImVec2(scMax.x, scMax.y + 1.5f),
                          ImGui::GetColorU32(MenuTheme::kCardShadowNear), 10.0f);
        bg->AddRectFilled(scMin, scMax, ImGui::GetColorU32(MenuTheme::kCardBg), 10.0f);
        bg->AddRect(scMin, scMax, ImGui::GetColorU32(MenuTheme::kCardBorder), 10.0f, 0, 1.0f);

        // Top row of live card (34px): status dot + backend + encryption pill
        const ImVec4 encBg = enc ? MenuTheme::kAccentSoft : MenuTheme::kSuccessSoft;
        const ImVec4 encFg = enc ? MenuTheme::kAccent : MenuTheme::kSuccess;
        const float topRowMidY = scMin.y + 17.0f;
        const ImVec2 bsz = titleFont->CalcTextSizeA(12.5f, 160.0f, 0.0f, backendShort);
        bg->AddCircleFilled(ImVec2(scMin.x + 13.0f, topRowMidY), 3.5f, ImGui::GetColorU32(encFg), 12);
        bg->AddText(titleFont, 12.5f, ImVec2(scMin.x + 22.0f, topRowMidY - bsz.y * 0.5f - 1.0f),
                    ImGui::GetColorU32(MenuTheme::kTextPrimary), backendShort);

        const char* encTxt = enc ? u8"加密" : u8"明文";
        const ImVec2 esz = capFont->CalcTextSizeA(11.5f, 100.0f, 0.0f, encTxt);
        const float epW = esz.x + 16.0f;
        const float epH = 20.0f;
        const ImVec2 epMin(scMax.x - 10.0f - epW, topRowMidY - epH * 0.5f);
        const ImVec2 epMax(scMax.x - 10.0f, topRowMidY + epH * 0.5f);
        bg->AddRectFilled(epMin, epMax, ImGui::GetColorU32(encBg), epH * 0.5f);
        bg->AddText(capFont, 11.5f,
                    ImVec2(epMin.x + (epW - esz.x) * 0.5f, epMin.y + (epH - esz.y) * 0.5f - 1.0f),
                    ImGui::GetColorU32(encFg), encTxt);

        // Divider + bottom row (30px): live FPS
        bg->AddLine(ImVec2(scMin.x + 10.0f, scDivY),
                    ImVec2(scMax.x - 10.0f, scDivY),
                    ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);
        const float botRowMidY = (scDivY + scMax.y) * 0.5f;
        const char* fpsLabel = u8"实时帧率";
        const ImVec2 flsz = capFont->CalcTextSizeA(12.0f, 100.0f, 0.0f, fpsLabel);
        bg->AddText(capFont, 12.0f, ImVec2(scMin.x + 12.0f, botRowMidY - flsz.y * 0.5f - 1.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), fpsLabel);
        const ImVec2 fsz = titleFont->CalcTextSizeA(12.0f, 100.0f, 0.0f, fpsBuf);
        bg->AddText(titleFont, 12.0f, ImVec2(scMax.x - 12.0f - fsz.x, botRowMidY - fsz.y * 0.5f - 1.0f),
                    ImGui::GetColorU32(MenuTheme::kTextPrimary), fpsBuf);

        // Primary Save button + hotkey hint
        ImGui::SetCursorScreenPos(ImVec2(winPos.x + 14.0f, winMax.y - 72.0f));
        if (MenuUI::Button(u8"保存配置", sbW - 28.0f, 36.0f,
                           MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Save)) {
            MenuPages::SaveAllConfigs();
        }
        char hintBuf[64]{};
        std::snprintf(hintBuf, sizeof(hintBuf), u8"%s 显示/隐藏菜单", MenuUI::KeyName(开关.菜单按键));
        const ImVec2 hsz = capFont->CalcTextSizeA(12.0f, 1000.0f, 0.0f, hintBuf);
        bg->AddText(capFont, 12.0f,
                    ImVec2(winPos.x + (sbW - hsz.x) * 0.5f, winMax.y - 25.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), hintBuf);

        // ---- Header (mirrors 62px sidebar band: 36x36 badge at y+13, title y+13, subtitle y+34) ----
        const int safePage = std::clamp(g_activePage, 0, 4);
        const ImVec2 hbMin(winPos.x + sbW + 22.0f, winPos.y + 13.0f);
        const ImVec2 hbMax(hbMin.x + 36.0f, hbMin.y + 36.0f);
        bg->AddRectFilled(hbMin, hbMax, ImGui::GetColorU32(MenuTheme::kAccentSoft), 10.0f);
        MenuUI::DrawIcon(bg, kNavItems[safePage].icon,
                         ImVec2((hbMin.x + hbMax.x) * 0.5f, (hbMin.y + hbMax.y) * 0.5f),
                         18.0f, ImGui::GetColorU32(MenuTheme::kAccent));

        bg->AddText(titleFont, 16.0f, ImVec2(hbMax.x + 12.0f, winPos.y + 13.0f),
                    ImGui::GetColorU32(MenuTheme::kTextPrimary), kNavItems[safePage].label);
        bg->AddText(capFont, 12.0f, ImVec2(hbMax.x + 12.0f, winPos.y + 34.0f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), kPageSubtitles[safePage]);

        const float headerRight = winMax.x - 22.0f;
        if (g_activePage == 0) {
            static const char* const kVisSubs[] = { u8"玩家", u8"AI / BOSS", u8"世界与战斗" };
            const float segW = 310.0f;
            ImGui::SetCursorScreenPos(ImVec2(headerRight - segW, winPos.y + (hdH - 34.0f) * 0.5f));
            MenuUI::SegmentedControl("hdr_vis_sub", kVisSubs, 3, g_visualSubtab, segW, 34.0f);
        } else if (g_activePage == 1) {
            static const char* const kLootSubs[] = { u8"地面物资", u8"容器筛选", u8"尸体盒子" };
            const float segW = 310.0f;
            ImGui::SetCursorScreenPos(ImVec2(headerRight - segW, winPos.y + (hdH - 34.0f) * 0.5f));
            MenuUI::SegmentedControl("hdr_loot_sub", kLootSubs, 3, g_lootSubtab, segW, 34.0f);
        } else if (g_activePage == 3) {
            static const char* const kAimSubs[] = { u8"自瞄与扳机", u8"外设与模型" };
            const float segW = 240.0f;
            ImGui::SetCursorScreenPos(ImVec2(headerRight - segW, winPos.y + (hdH - 34.0f) * 0.5f));
            MenuUI::SegmentedControl("hdr_aim_sub", kAimSubs, 2, g_aimSubtab, segW, 34.0f);
        }

        // ---- Page/Subtab Transition Animation ----
        const int curSub = (g_activePage == 0) ? g_visualSubtab
                         : (g_activePage == 1) ? g_lootSubtab
                         : (g_activePage == 3) ? g_aimSubtab : 0;
        const int pageKey = g_activePage * 16 + curSub;
        if (pageKey != g_lastPageKey) {
            g_lastPageKey = pageKey;
            g_pageAnim = 0.0f;
        }
        g_pageAnim = g_pageAnim + (1.0f - g_pageAnim) * (1.0f - std::exp(-15.0f * dt));
        if (g_pageAnim > 0.999f) g_pageAnim = 1.0f;

        // ---- Scrollable Content ----
        const float padX = 22.0f;
        const float padY = 20.0f;
        const ImVec2 contentPos(winPos.x + sbW, winPos.y + hdH);
        const ImVec2 contentSize(winSize.x - sbW, winSize.y - hdH);

        ImGui::SetCursorScreenPos(contentPos);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
        if (ImGui::BeginChild(false, "##menu_content", "", contentSize, false, ImGuiWindowFlags_AlwaysUseWindowPadding))
        {
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, g_openAlpha * (0.35f + 0.65f * g_pageAnim));
            const float slideOffset = (1.0f - g_pageAnim) * 10.0f;
            if (slideOffset > 0.2f) {
                ImGui::Dummy(ImVec2(0.0f, slideOffset));
            }
            const float availW = (std::max)(200.0f, ImGui::GetContentRegionAvail().x);
            switch (g_activePage) {
            case 0: MenuPages::RenderVisualsPage(g_visualSubtab, availW); break;
            case 1: MenuPages::RenderLootPage(g_lootSubtab, availW);      break;
            case 2: MenuPages::RenderRadarPage(availW);                   break;
            case 3: MenuPages::RenderAimPage(g_aimSubtab, availW);        break;
            case 4: MenuPages::RenderSystemPage(availW);                  break;
            default: break;
            }
            ImGui::Dummy(ImVec2(0.0f, 8.0f));
            ImGui::PopStyleVar();
        }
        ImGui::EndChild(false);
        ImGui::PopStyleVar();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

} // namespace

void Menu() {
    // 每帧同步当前武器的槽位配置；PlayerLock 只保护读取和回写单个字段。
    uint64_t menuWeaponId = 0;
    { std::shared_lock<std::shared_mutex> pl(PlayerLock); menuWeaponId = GData::LPlayere.WeaponID; }
    const int menuWeaponType = getWeaponType(menuWeaponId);
    { std::unique_lock<std::shared_mutex> pl(PlayerLock); GData::LPlayere.WeaponType = menuWeaponType; }
    开关.武器 = 武器[std::clamp(menuWeaponType, 0, static_cast<int>(武器.size()) - 1)];
    开关.武器.扳机距离 = 开关.武器.自瞄距离;

    监控热键(开关);
    SetTacticalPanelVisible(key.IsKeyDown(VK_F1));
    AutoLoadConfigs();
    atk_features::Configure(atk_features::BuildRuntimeSettings(
        开关.输入设备 == 输入设备模式::AtkHid, 开关.反截图));

    // 菜单绘制与通知属于本地 ImGui 生命周期；即使菜单隐藏，仍继续输出水印和 ESP。
    if (开关.显示菜单) {
        RenderMenuWindow();
        ImGui::RenderNotifications();
    } else {
        g_wasMenuOpen = false;
    }

    RenderWatermark();
    Draw();
}
