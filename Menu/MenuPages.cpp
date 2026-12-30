#include "MenuPages.h"
#include "Menu.h"
#include "MenuTheme.h"
#include "MenuWidgets.h"
#include "../AimBot/AimBot.h"
#include "../Draw/Draw.h"
#include "../Function/Function.h"
#include "../Function/LoggerConfig.h"
#include "../KmBox/Bpro/KmBox.h"
#include "../KmBox/Net/kmboxNet.h"
#include "../Memory/Mem.h"
#include "../Memory/AtkBackend.h"
#include "../Platform/Atk/AtkFeatureRuntime.h"
#include "../Radar/Radar.h"
#include "../Read/Positions.h"
#include "../RTModel/RTModel.h"
#include "../Update/Update.h"
#include <Windows.h>
#include <Shellapi.h>
#include <algorithm>
#include <future>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <fstream>
#include <string>
#include <vector>

namespace MenuPages {
namespace {

// 模型加载 future 和二维码纹理都只允许 ImGui 主线程访问；
// 后台任务只运行模型加载函数，不直接触碰菜单状态。
std::future<void> g_modelLoad;
ID3D11ShaderResourceView* g_radarQrTexture = nullptr;
Radar::QRCodeImage g_radarQrImage{};
std::string g_radarQrUrl;
std::chrono::steady_clock::time_point g_radarQrRetryAt{};

void CopyTextToClipboard(const char* text) {
    if (!text) return;
    if (!OpenClipboard(nullptr)) return;
    const size_t bytes = std::strlen(text) + 1;
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (hMem) {
        char* pMem = static_cast<char*>(GlobalLock(hMem));
        if (pMem) {
            std::memcpy(pMem, text, bytes);
            GlobalUnlock(hMem);
            EmptyClipboard();
            SetClipboardData(CF_TEXT, hMem);
        } else {
            GlobalFree(hMem);
        }
    }
    CloseClipboard();
}

void OpenUrl(const char* url) {
    if (url && *url) ShellExecuteA(nullptr, "open", url, nullptr, nullptr, SW_SHOW);
}

void ReleaseQrTexture() {
    if (g_radarQrTexture) {
        g_radarQrTexture->Release();
        g_radarQrTexture = nullptr;
    }
}

void RefreshRadarQr(const std::string& host, const std::string& ip,
                    const std::string& port, const std::string& roomId,
                    const std::string& accessToken) {
    // URL 由 Radar 适配层统一构造；相同地址在生成失败后按两秒间隔重试，
    // 新地址生成失败则先释放旧纹理，避免界面展示过期二维码。
    const std::string url = Radar::BuildWebUrl(host, ip, port, roomId, accessToken);
    const auto now = std::chrono::steady_clock::now();
    if (url == g_radarQrUrl) {
        if (g_radarQrTexture || now < g_radarQrRetryAt) return;
    }
    // Never display the previous URL if creating the new image fails.
    ReleaseQrTexture();
    g_radarQrUrl = url;
    g_radarQrRetryAt = now + std::chrono::seconds(2);

    g_radarQrImage = Radar::GenerateQRCode(host, ip, port, roomId, accessToken);
    if (!Radar::SaveQRCodeToPNG(g_radarQrImage, "Radar.png")) return;
    if (LoadTextureFromFile("Radar.png", &g_radarQrTexture,
                            &g_radarQrImage.width, &g_radarQrImage.height)) {
        g_radarQrRetryAt = (std::chrono::steady_clock::time_point::max)();
    }
}

// UI 线程拥有 future，并在按钮轮询或关闭菜单时统一观察加载异常。
bool FinishModelLoad(bool wait) {
    if (!g_modelLoad.valid()) return true;
    if (!wait && g_modelLoad.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
        return false;
    try {
        g_modelLoad.get();
    } catch (const std::exception& error) {
        LOG_ERROR("菜单", "后台模型加载失败：%s", error.what());
    } catch (...) {
        LOG_ERROR("菜单", "后台模型加载失败：未知异常。");
    }
    return true;
}

void LaunchOfflineModelLoader(void (*loader)()) {
    // 不允许并发启动第二个加载任务；旧任务完成并取走异常后才能创建新任务。
    if (!loader || !FinishModelLoad(false)) return;
    try {
        g_modelLoad = std::async(std::launch::async, loader);
        MenuUI::ToastInfo(u8"已开始后台加载模型...", 3500);
    } catch (const std::exception& error) {
        LOG_ERROR("菜单", "无法启动后台加载任务：%s", error.what());
        MenuUI::ToastError(u8"无法启动后台加载任务");
    }
}

// 扳机命中框预设只允许当前有效的 17 个骨骼索引，排除不存在或无效的 7、11。
constexpr int kAllValidBones[17] = { 0, 1, 2, 3, 4, 5, 6, 8, 9, 10, 12, 13, 14, 15, 16, 17, 18 };

void ApplyTriggerPreset(bool hb[19], int preset) {
    for (int idx : kAllValidBones) hb[idx] = false;
    if (preset == 0) {
        hb[0] = true; // 仅头部
    } else if (preset == 1) {
        hb[0] = true; hb[1] = true; hb[2] = true; // 头+胸
    } else if (preset == 2) {
        hb[0] = true; hb[1] = true; hb[2] = true; hb[3] = true; hb[5] = true; hb[9] = true; // 上半身
    } else {
        for (int idx : kAllValidBones) hb[idx] = true; // 全身
    }
}

int DetectTriggerPreset(const bool hb[19]) {
    int cnt = 0;
    bool onlyHead = hb[0];
    bool headChest = hb[0] && hb[1] && hb[2];
    bool upper = hb[0] && hb[1] && hb[2] && hb[3] && hb[5] && hb[9];
    for (int idx : kAllValidBones) {
        if (hb[idx]) ++cnt;
        if (idx != 0 && hb[idx]) onlyHead = false;
        if (idx != 0 && idx != 1 && idx != 2 && hb[idx]) headChest = false;
        if (idx != 0 && idx != 1 && idx != 2 && idx != 3 && idx != 5 && idx != 9 && hb[idx]) upper = false;
    }
    if (onlyHead)  return 0;
    if (headChest && cnt == 3) return 1;
    if (upper && cnt == 6)     return 2;
    if (cnt == 17)             return 3;
    return 1;
}

struct ContainerEntry {
    ID3D11ShaderResourceView** tex;
    const char* label;
    bool* enabled;
    float* color;
    bool highValue;
};

std::vector<ContainerEntry> GetContainerEntries() {
    return {
        { &D快递箱,     u8"快递箱",     &开关.快递箱,     开关.快递箱颜色,     false },
        { &D医疗包,     u8"医疗包",     &开关.医疗包,     开关.医疗包颜色,     false },
        { &D收纳盒,     u8"收纳盒",     &开关.收纳盒,     开关.收纳盒颜色,     false },
        { &D电脑机箱,   u8"电脑机箱",   &开关.电脑机箱,   开关.电脑机箱颜色,   true  },
        { &D垃圾箱,     u8"垃圾箱",     &开关.垃圾箱,     开关.垃圾箱颜色,     false },
        { &D抽屉柜,     u8"抽屉柜",     &开关.抽屉柜,     开关.抽屉柜颜色,     false },
        { &D一件衣服,   u8"一件衣服",   &开关.一件衣服,   开关.一件衣服颜色,   false },
        { &D保险箱,     u8"保险箱",     &开关.保险箱,     开关.保险箱颜色,     true  },
        { &D大武器箱,   u8"大武器箱",   &开关.大武器箱,   开关.大武器箱颜色,   true  },
        { &D旅行包,     u8"旅行包",     &开关.旅行包,     开关.旅行包颜色,     false },
        { &D鸟窝,       u8"鸟窝",       &开关.鸟窝,       开关.鸟窝颜色,       true  },
        { &D弹药箱,     u8"弹药箱",     &开关.弹药箱,     开关.弹药箱颜色,     false },
        { &D高级旅行箱, u8"高级旅行箱", &开关.高级旅行箱, 开关.高级旅行箱颜色, true  },
        { &D工具柜,     u8"工具柜",     &开关.工具柜,     开关.工具柜颜色,     false },
        { &D服务器,     u8"服务器",     &开关.服务器,     开关.服务器颜色,     true  },
        { &D手提箱,     u8"手提箱",     &开关.手提箱,     开关.手提箱颜色,     false },
        { &D医疗物资堆, u8"医疗物资堆", &开关.医疗物资堆, 开关.医疗物资堆颜色, true  },
        { &D航空储物箱, u8"航空储物箱", &开关.航空储物箱, 开关.航空储物箱颜色, true  },
        { &D藏匿物,     u8"藏匿物",     &开关.藏匿物,     开关.藏匿物颜色,     true  },
        { &D野外物资箱, u8"野外物资箱", &开关.野外物资箱, 开关.野外物资箱颜色, false },
        { &D小保险箱,   u8"小保险箱",   &开关.小保险箱,   开关.小保险箱颜色,   true  },
        { &D登山包,     u8"登山包",     &开关.登山包,     开关.登山包颜色,     false },
        { &D高级储物箱, u8"高级储物箱", &开关.高级储物箱, 开关.高级储物箱颜色, true  },
    };
}

} // namespace

void Shutdown() {
    // 退出前等待异步模型任务，并显式释放由菜单持有的 D3D 纹理对象。
    FinishModelLoad(true);
    ReleaseQrTexture();
    g_radarQrImage = {};
    g_radarQrUrl.clear();
    g_radarQrRetryAt = {};
}

void SaveAllConfigs() {
    // 旧版功能字段在保存前强制关闭；扳机距离始终跟随自瞄距离。
    开关.自定义样式 = false;
    开关.在线模型 = false;
    for (auto& w : 武器) {
        w.扳机距离 = w.自瞄距离;
    }
    if (!SaveConfig(开关, "Config.ini")) {
        LOG_ERROR("配置", "保存 Config.ini 失败。");
        MenuUI::ToastError(u8"无法保存 Config.ini，请检查文件和目录的写入权限");
        return;
    }
    if (!SaveWeaponConfig(武器, "WeaponConfig.ini")) {
        LOG_ERROR("配置", "保存 WeaponConfig.ini 失败。");
        MenuUI::ToastError(u8"Config.ini 已保存，WeaponConfig.ini 保存失败");
        return;
    }
    MenuUI::ToastSuccess(u8"配置已保存", 2800);
}

void ReloadAllConfigs() {
    // 两个配置文件分别记录加载结果，任一缺失或格式无效都要明确告警。
    bool configLoaded = false;
    bool weaponsLoaded = false;
    std::ifstream cfg("Config.ini");
    if (cfg.is_open()) {
        cfg.close();
        configLoaded = LoadSelectedConfig(开关, "Config.ini");
        app_log::LoadConfigLevel("Config.ini");
        if (开关.离线模型 && !开关.离线模型自动加载 && !开关.离线模型手动加载) {
            开关.离线模型自动加载 = true;
        }
        开关.自定义样式 = false;
        开关.在线模型 = false;
        开关.白色主题 = true;
    }
    std::ifstream wep("WeaponConfig.ini");
    if (wep.is_open()) {
        wep.close();
        weaponsLoaded = LoadWeaponConfig(武器, "WeaponConfig.ini");
        for (auto& cfg : 武器) SanitizeWeaponConfig(cfg);
    }
    if (!configLoaded || !weaponsLoaded) {
        MenuUI::ToastWarning(u8"配置未完整加载，请检查配置文件是否存在、内容是否有效");
        return;
    }
    MenuUI::ToastInfo(u8"已重新加载配置文件", 2800);
}

void ReconnectGame() {
    // 重连只刷新进程会话，并清空名称缓存，避免新进程复用旧索引映射。
    static const char* kProcess = "DeltaForceClient-Win64-Shipping.exe";
    const bool ok = mem::ReconnectProcess(kProcess);
    ClearFnameCache();
    if (ok) MenuUI::ToastSuccess(u8"已重新连接游戏进程", 3000);
    else    MenuUI::ToastWarning(u8"重连失败，请确认游戏已处于大厅/对局中", 4000);
}

void RenderVisualsPage(int subtab, float availWidth) {
    const float gap = MenuTheme::kGridGap;
    const float colW = (availWidth - gap) * 0.5f;

    if (subtab == 0) {
        // 玩家
        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_p_basic", u8"基础绘制", colW, u8"点击色块调色", MenuUI::Icon::User);
        MenuUI::ColorToggle(u8"方框", &开关.玩家方框, 开关.玩家方框颜色);
        MenuUI::ColorToggle(u8"射线", &开关.玩家射线, 开关.玩家射线颜色);
        MenuUI::ColorToggle(u8"骨骼", &开关.玩家骨骼, 开关.玩家骨骼颜色);
        MenuUI::ColorToggle(u8"头部圆圈", &开关.玩家头部, 开关.玩家头部颜色);
        MenuUI::ColorToggle(u8"视线方向", &开关.玩家视线, 开关.玩家视线颜色);
        MenuUI::ColorToggle(u8"距离", &开关.玩家距离, 开关.玩家距离颜色);
        MenuUI::ColorToggle(u8"名称", &开关.玩家名称, 开关.玩家名称颜色);
        MenuUI::Toggle(u8"团队编号", &开关.玩家团队, u8"按队伍编号自动配色");
        MenuUI::Toggle(u8"干员英雄", &开关.玩家英雄, u8"颜色与玩家名称保持一致");
        MenuUI::Toggle(u8"头甲耐久", &开关.玩家头甲, u8"在人物顶部显示头盔耐久|护甲耐久；1~6级依次为白、绿、蓝、紫、金、红。");
        MenuUI::ColorToggle(u8"手持武器", &开关.玩家手持, 开关.玩家手持颜色, u8"在人物顶部、头甲数值上方显示枪械名称。");
        MenuUI::ColorToggle(u8"生命血条", &开关.玩家健康, 开关.玩家健康颜色);
        MenuUI::ColorToggle(u8"被瞄警示线", &开关.被瞄射线, 开关.被瞄射线颜色);
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_p_style", u8"样式与细节", colW, nullptr, MenuUI::Icon::Palette);
        MenuUI::SliderFloat(u8"透视距离", &开关.玩家显示距离, 0.0f, 1000.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.玩家文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::SliderFloat(u8"方框粗细", &开关.玩家方框粗细, 0.5f, 6.0f, "%.1f", " px");
        MenuUI::SliderFloat(u8"骨骼粗细", &开关.玩家骨骼粗细, 0.5f, 6.0f, "%.1f", " px");
        MenuUI::ColorRow(u8"可视状态颜色", 开关.玩家可视颜色, u8"目标处于无遮挡可视状态时使用的颜色");
        static const char* const kBoxTypes[] = { u8"常规方框", u8"四角方框" };
        static const char* const kBarTypes[] = { u8"渐变填充", u8"纯色填充" };
        static const char* const kBarPos[]   = { u8"顶部", u8"底部", u8"左侧", u8"右侧" };
        MenuUI::Dropdown(u8"方框样式", &开关.玩家方框类型, kBoxTypes, 2);
        MenuUI::Dropdown(u8"血条样式", &开关.玩家健康类型, kBarTypes, 2);
        MenuUI::Dropdown(u8"血条位置", &开关.血条位置, kBarPos, 4);
        MenuUI::EndCard();

        MenuUI::BeginCard("vis_p_warn", u8"屏外预警", colW, nullptr,
                          MenuUI::Icon::Bell, &MenuTheme::kGold, &MenuTheme::kGoldSoft);
        MenuUI::ColorToggle(u8"启用屏外预警", &开关.玩家预警, 开关.玩家预警颜色);
        MenuUI::Toggle(u8"显示预警距离", &开关.绘制预警距离);
        MenuUI::SliderFloat(u8"预警半径", &开关.玩家预警大小, 40.0f, 600.0f, "%.0f", " px");
        MenuUI::SliderFloat(u8"预警范围", &开关.玩家预警距离, 0.0f, 600.0f, "%.0f", " m");
        MenuUI::EndCard();
        ImGui::EndGroup();
    } else if (subtab == 1) {
        // AI / BOSS
        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_boss", u8"BOSS 绘制", colW, u8"高威胁目标",
                          MenuUI::Icon::Crown, &MenuTheme::kGold, &MenuTheme::kGoldSoft, 560.0f);
        MenuUI::ColorToggle(u8"方框", &开关.老大方框, 开关.老大方框颜色);
        MenuUI::ColorToggle(u8"射线", &开关.老大射线, 开关.老大射线颜色);
        MenuUI::ColorToggle(u8"骨骼", &开关.老大骨骼, 开关.老大骨骼颜色);
        MenuUI::ColorToggle(u8"头部圆圈", &开关.老大头部, 开关.老大头部颜色);
        MenuUI::ColorToggle(u8"距离", &开关.老大距离, 开关.老大距离颜色);
        MenuUI::ColorToggle(u8"名称", &开关.老大名称, 开关.老大名称颜色);
        MenuUI::ColorToggle(u8"生命血条", &开关.老大健康, 开关.老大健康颜色);
        MenuUI::Toggle(u8"头甲（≥4级）", &开关.老大头甲, u8"头甲等级未达到 4 级时自动隐藏，按品质自动配色");
        MenuUI::SectionLabel(u8"显示参数");
        MenuUI::SliderFloat(u8"透视距离", &开关.老大显示距离, 0.0f, 800.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.老大文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_ai", u8"人机绘制", colW, u8"普通 AI",
                          MenuUI::Icon::Bot, &MenuTheme::kViolet, &MenuTheme::kVioletSoft, 560.0f);
        MenuUI::ColorToggle(u8"方框", &开关.人机方框, 开关.人机方框颜色);
        MenuUI::ColorToggle(u8"射线", &开关.人机射线, 开关.人机射线颜色);
        MenuUI::ColorToggle(u8"骨骼", &开关.人机骨骼, 开关.人机骨骼颜色);
        MenuUI::ColorToggle(u8"头部圆圈", &开关.人机头部, 开关.人机头部颜色);
        MenuUI::ColorToggle(u8"距离", &开关.人机距离, 开关.人机距离颜色);
        MenuUI::ColorToggle(u8"名称", &开关.人机名称, 开关.人机名称颜色);
        MenuUI::ColorToggle(u8"生命血条", &开关.人机健康, 开关.人机健康颜色);
        MenuUI::Toggle(u8"头甲（≥4级）", &开关.人机头甲, u8"头甲等级未达到 4 级时自动隐藏，按品质自动配色");
        MenuUI::SectionLabel(u8"显示参数");
        MenuUI::SliderFloat(u8"透视距离", &开关.人机显示距离, 0.0f, 800.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.人机文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::Toggle(u8"智能过滤", &开关.人机智能过滤, u8"隐藏不可与你发生交互的人机");
        MenuUI::EndCard();
        ImGui::EndGroup();
    } else {
        // 世界与战斗
        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_world", u8"地图点位与准星", colW, nullptr,
                          MenuUI::Icon::MapPin, &MenuTheme::kSuccess, &MenuTheme::kSuccessSoft);
        MenuUI::ColorToggle(u8"密码锁 / 电脑密码", &开关.密码显示, 开关.密码锁颜色);
        MenuUI::ColorToggle(u8"撤离点", &开关.撤离点显示, 开关.撤离点颜色);
        MenuUI::ColorToggle(u8"拉闸点", &开关.拉闸点显示, 开关.拉闸点颜色);
        MenuUI::Toggle(u8"中心准星", &开关.显示准星);
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("vis_combat", u8"战斗模式屏蔽项", colW, u8"开启战斗模式时生效",
                          MenuUI::Icon::Shield, &MenuTheme::kDanger, &MenuTheme::kDangerSoft);
        MenuUI::Toggle(u8"屏蔽距离", &开关.屏蔽距离);
        MenuUI::Toggle(u8"屏蔽队伍编号", &开关.屏蔽队伍);
        MenuUI::Toggle(u8"屏蔽英雄名称", &开关.屏蔽英雄);
        MenuUI::Toggle(u8"屏蔽玩家名称", &开关.屏蔽名称);
        MenuUI::Toggle(u8"屏蔽头甲信息", &开关.屏蔽头甲);
        MenuUI::Toggle(u8"屏蔽手持武器", &开关.屏蔽手持);
        MenuUI::Toggle(u8"屏蔽人机", &开关.屏蔽人机);
        MenuUI::Toggle(u8"屏蔽 BOSS", &开关.屏蔽老大);
        MenuUI::Toggle(u8"屏蔽高价值物资表", &开关.屏蔽高价值物资表);
        MenuUI::SliderFloat(u8"完整信息距离", &开关.完整信息距离, 0.0f, 600.0f, "%.0f", " m");
        MenuUI::EndCard();
        ImGui::EndGroup();
    }
}

void RenderLootPage(int subtab, float availWidth) {
    const float gap = MenuTheme::kGridGap;
    const float colW = (availWidth - gap) * 0.5f;

    if (subtab == 0) {
        // 地面物资
        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_ground", u8"地面物资", colW, u8"右键或点色条调色",
                          MenuUI::Icon::Gem, &MenuTheme::kSuccess, &MenuTheme::kSuccessSoft);
        MenuUI::Toggle(u8"物品名称", &开关.物品名称);
        MenuUI::Toggle(u8"物品图片", &开关.物品图片);
        MenuUI::Toggle(u8"物品距离", &开关.物品距离);
        MenuUI::Toggle(u8"物品价值", &开关.物品价值);

        MenuUI::SectionLabel(u8"品质筛选");
        {
            const float innerW = ImGui::CalcItemWidth();
            const float tGap = 8.0f;
            const float tileW = (innerW - tGap * 2.0f) / 3.0f;
            const float rowX = ImGui::GetCursorPosX();
            struct TierDef { const char* code; const char* name; bool* on; float* col; };
            const TierDef tiers[6] = {
                { "T1", u8"一级 常规", &开关.一级物品, 开关.一级物品颜色 },
                { "T2", u8"二级 精良", &开关.二级物品, 开关.二级物品颜色 },
                { "T3", u8"三级 稀有", &开关.三级物品, 开关.三级物品颜色 },
                { "T4", u8"四级 史诗", &开关.四级物品, 开关.四级物品颜色 },
                { "T5", u8"五级 传说", &开关.五级物品, 开关.五级物品颜色 },
                { "T6", u8"六级 绝密", &开关.六级物品, 开关.六级物品颜色 },
            };
            for (int i = 0; i < 6; ++i) {
                const int col = i % 3;
                if (col > 0) ImGui::SameLine(0.0f, tGap);
                else ImGui::SetCursorPosX(rowX);
                MenuUI::QualityTierCard(tiers[i].code, tiers[i].name, tiers[i].on, tiers[i].col, tileW);
            }
        }

        MenuUI::SectionLabel(u8"过滤与尺寸");
        MenuUI::SliderFloat(u8"最低价格", &开关.物品价格过滤, 0.0f, 50.0f, "%.0f", " w");
        MenuUI::SliderFloat(u8"透视距离", &开关.物品显示距离, 0.0f, 300.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.物品文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::SliderFloat(u8"图片缩放", &开关.图片大小比例, 0.2f, 4.0f, "%.2f", " x");
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_hvt", u8"高价值物资表", colW, nullptr,
                          MenuUI::Icon::Trophy, &MenuTheme::kGold, &MenuTheme::kGoldSoft);
        MenuUI::Toggle(u8"启用物资表", &开关.高价值物资表);
        MenuUI::SliderFloat(u8"最低价格", &开关.高价值物资表价格过滤, 0.0f, 50.0f, "%.0f", " w");
        MenuUI::SliderInt(u8"最大显示数量", &开关.高价值物资表数量过滤, 0, 50, u8" 项");
        MenuUI::SliderFloat(u8"整体缩放", &开关.大小比例, 0.3f, 4.0f, "%.2f", " x");
        MenuUI::SliderFloat(u8"列表左边距", &开关.列表左边, 0.0f, (std::max)(1920.0f, GameCamera.ScreenSize.X), "%.0f", " px");
        MenuUI::SliderFloat(u8"列表顶边距", &开关.列表顶边, 0.0f, (std::max)(1080.0f, GameCamera.ScreenSize.Y), "%.0f", " px");
        MenuUI::EndCard();
        ImGui::EndGroup();
    } else if (subtab == 1) {
        // 容器筛选（定制画廊式复合组件）
        auto entries = GetContainerEntries();
        static int s_catFilter = 0;
        static char s_searchBuf[64]{};

        int enabledTotal = 0;
        for (const auto& e : entries) if (*e.enabled) ++enabledTotal;
        char countBadge[48]{};
        std::snprintf(countBadge, sizeof(countBadge), u8"已选 %d / %zu", enabledTotal, entries.size());

        MenuUI::BeginCard("loot_containers", u8"物资容器筛选", availWidth, countBadge, MenuUI::Icon::Package);
        {
            const float innerW = ImGui::CalcItemWidth();

            // Row 1: Category filter segmented control + Search input
            static const char* const kCats[] = { u8"全部", u8"高价值", u8"常规", u8"已启用" };
            const float segW = 290.0f;
            const float srchW = (std::max)(160.0f, innerW - segW - 12.0f);
            MenuUI::SegmentedControl("cont_cat_seg", kCats, 4, s_catFilter, segW, 34.0f);
            ImGui::SameLine(0.0f, 12.0f);
            MenuUI::SearchInput("cont_search", u8"搜索容器名称...", s_searchBuf, sizeof(s_searchBuf), srchW);

            // Row 2: Quick batch action buttons + right-aligned hint
            const float btnH = 30.0f;
            const ImVec2 btnRowPos = ImGui::GetCursorScreenPos();
            if (MenuUI::Button(u8"全选", 86.0f, btnH, MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Check)) {
                for (auto& e : entries) *e.enabled = true;
            }
            ImGui::SameLine(0.0f, 8.0f);
            if (MenuUI::Button(u8"全不选", 94.0f, btnH, MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::XMark)) {
                for (auto& e : entries) *e.enabled = false;
            }
            ImGui::SameLine(0.0f, 8.0f);
            if (MenuUI::Button(u8"仅高价值", 108.0f, btnH, MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Sparkles)) {
                for (auto& e : entries) *e.enabled = e.highValue;
            }
            ImGui::SameLine(0.0f, 8.0f);
            if (MenuUI::Button(u8"反选", 86.0f, btnH, MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Shuffle)) {
                for (auto& e : entries) *e.enabled = !*e.enabled;
            }

            {
                const char* hintTxt = u8"点击卡片开关 · 右键或点色条调色";
                ImFont* hf = font::calibri_regular ? font::calibri_regular : ImGui::GetFont();
                const ImVec2 hsz = hf->CalcTextSizeA(12.0f, 1000.0f, 0.0f, hintTxt);
                ImGui::GetWindowDrawList()->AddText(
                    hf, 12.0f,
                    ImVec2(btnRowPos.x + innerW - hsz.x, btnRowPos.y + (btnH - hsz.y) * 0.5f),
                    ImGui::GetColorU32(MenuTheme::kTextMuted), hintTxt);
            }

            {
                const ImVec2 divPos = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddLine(
                    ImVec2(divPos.x, divPos.y + 4.0f),
                    ImVec2(divPos.x + innerW, divPos.y + 4.0f),
                    ImGui::GetColorU32(MenuTheme::kDivider), 1.0f);
                ImGui::Dummy(ImVec2(innerW, 8.0f));
            }

            // Filtered entries
            std::vector<ContainerEntry*> visible;
            visible.reserve(entries.size());
            const bool hasSearch = (s_searchBuf[0] != '\0');
            for (auto& e : entries) {
                if (s_catFilter == 1 && !e.highValue) continue;
                if (s_catFilter == 2 && e.highValue) continue;
                if (s_catFilter == 3 && !*e.enabled) continue;
                if (hasSearch && std::strstr(e.label, s_searchBuf) == nullptr) continue;
                visible.push_back(&e);
            }

            if (visible.empty()) {
                const ImVec2 eMin = ImGui::GetCursorScreenPos();
                const ImVec2 eMax(eMin.x + innerW, eMin.y + 84.0f);
                ImDrawList* dl = ImGui::GetWindowDrawList();
                dl->AddRectFilled(eMin, eMax, ImGui::GetColorU32(MenuTheme::kControlBg), 10.0f);
                dl->AddRect(eMin, eMax, ImGui::GetColorU32(MenuTheme::kCardBorder), 10.0f, 0, 1.0f);
                const char* emptyTxt = u8"没有匹配的容器，试试切换筛选或清空搜索词";
                ImFont* ef = font::calibri_regular ? font::calibri_regular : ImGui::GetFont();
                const ImVec2 esz = ef->CalcTextSizeA(13.5f, 1000.0f, 0.0f, emptyTxt);
                dl->AddText(ef, 13.5f, ImVec2(eMin.x + (innerW - esz.x) * 0.5f, eMin.y + (84.0f - esz.y) * 0.5f),
                            ImGui::GetColorU32(MenuTheme::kTextMuted), emptyTxt);
                ImGui::Dummy(ImVec2(innerW, 84.0f));
            } else {
                constexpr int kCols = 4;
                const float tileGap = 12.0f;
                const float tileW = (innerW - tileGap * (kCols - 1)) / static_cast<float>(kCols);
                const float rowStartX = ImGui::GetCursorPosX();
                for (size_t i = 0; i < visible.size(); ++i) {
                    const int col = static_cast<int>(i % kCols);
                    if (col > 0) ImGui::SameLine(0.0f, tileGap);
                    else ImGui::SetCursorPosX(rowStartX);
                    ContainerEntry& e = *visible[i];
                    MenuUI::ContainerGalleryCard(*e.tex, e.label, e.enabled, e.color, e.highValue, tileW);
                }
            }

            // Keep 开关.容器全选 synced accurately across ALL 23 entries (independent of active filter).
            bool allOn = true;
            for (const auto& e : entries) {
                if (!*e.enabled) { allOn = false; break; }
            }
            开关.容器全选 = allOn;
        }
        MenuUI::EndCard();

        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_c_disp", u8"容器显示", colW, nullptr, MenuUI::Icon::Eye);
        MenuUI::Toggle(u8"容器图片", &开关.容器图片);
        MenuUI::Toggle(u8"容器名称", &开关.容器名称);
        MenuUI::Toggle(u8"容器距离", &开关.容器距离);
        MenuUI::Toggle(u8"忽略已开启", &开关.容器忽略开启);
        MenuUI::ColorRow(u8"已开容器颜色", 开关.已开容器颜色);
        MenuUI::SliderFloat(u8"透视距离", &开关.容器显示距离, 0.0f, 200.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.容器文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_c_inside", u8"容器内物品", colW, nullptr, MenuUI::Icon::BoxOpen);
        MenuUI::Toggle(u8"启用容器内物品", &开关.容器内物品);
        MenuUI::Toggle(u8"列表式呈现", &开关.容器内列表式呈现, u8"在屏幕固定位置以列表显示");
        MenuUI::Toggle(u8"绘制式呈现", &开关.容器内绘制式呈现, u8"直接绘制在容器上方");
        MenuUI::SliderFloat(u8"最低价格", &开关.容器内价格过滤, 0.0f, 50.0f, "%.0f", " w");
        MenuUI::SliderFloat(u8"显示距离", &开关.容器内显示距离, 0.0f, 300.0f, "%.0f", " m");
        if (开关.容器内列表式呈现) {
            MenuUI::SliderFloat(u8"列表缩放", &开关.容器内列表大小比例, 0.3f, 4.0f, "%.2f", " x");
            MenuUI::SliderFloat(u8"列表左边距", &开关.容器内列表左边, 0.0f, (std::max)(1920.0f, GameCamera.ScreenSize.X), "%.0f", " px");
            MenuUI::SliderFloat(u8"列表顶边距", &开关.容器内列表顶边, 0.0f, (std::max)(1080.0f, GameCamera.ScreenSize.Y), "%.0f", " px");
        }
        MenuUI::EndCard();
        ImGui::EndGroup();
    } else {
        // 尸体盒子
        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_corpse", u8"尸体标注", colW, nullptr, MenuUI::Icon::Skull);
        MenuUI::ColorToggle(u8"玩家盒子", &开关.玩家尸体, 开关.玩家尸体颜色);
        MenuUI::ColorToggle(u8"人机盒子", &开关.人机尸体, 开关.人机尸体颜色);
        MenuUI::ColorToggle(u8"BOSS 盒子", &开关.老大尸体, 开关.老大尸体颜色);
        MenuUI::Toggle(u8"显示名称", &开关.尸体名称);
        MenuUI::Toggle(u8"显示距离", &开关.尸体距离);
        MenuUI::SliderFloat(u8"透视距离", &开关.尸体显示距离, 0.0f, 300.0f, "%.0f", " m");
        MenuUI::SliderFloat(u8"文本大小", &开关.尸体文本大小, 8.0f, 24.0f, "%.0f", " px");
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        ImGui::BeginGroup();
        MenuUI::BeginCard("loot_box_in", u8"盒内物品", colW, nullptr, MenuUI::Icon::BoxOpen);
        MenuUI::Toggle(u8"启用盒内物品", &开关.盒内物品);
        MenuUI::Toggle(u8"列表式呈现", &开关.盒内列表式呈现, u8"在屏幕固定位置以列表显示");
        MenuUI::Toggle(u8"绘制式呈现", &开关.盒内绘制式呈现, u8"直接绘制在盒子上方");
        MenuUI::SliderFloat(u8"最低价格", &开关.盒内过滤价格, 0.0f, 10.0f, "%.0f", " w");
        MenuUI::SliderFloat(u8"显示距离", &开关.盒内显示距离, 0.0f, 300.0f, "%.0f", " m");
        if (开关.盒内列表式呈现) {
            MenuUI::SliderFloat(u8"列表缩放", &开关.盒内列表大小比例, 0.3f, 4.0f, "%.2f", " x");
            MenuUI::SliderFloat(u8"列表左边距", &开关.盒内列表左边, 0.0f, (std::max)(1920.0f, GameCamera.ScreenSize.X), "%.0f", " px");
            MenuUI::SliderFloat(u8"列表顶边距", &开关.盒内列表顶边, 0.0f, (std::max)(1080.0f, GameCamera.ScreenSize.Y), "%.0f", " px");
        }
        MenuUI::EndCard();
        ImGui::EndGroup();
    }
}

void RenderRadarPage(float availWidth) {
    // 雷达页面只编辑连接参数并展示二维码/网址；真正的网络外发由 Radar 与 Server 负责。
    const float gap = MenuTheme::kGridGap;
    const float colW = (availWidth - gap) * 0.5f;
    Radar::SetEnabled(开关.网页雷达);

    // Top row: 大地图雷达 & 小地图雷达
    ImGui::BeginGroup();
    MenuUI::BeginCard("radar_big", u8"大地图雷达", colW, nullptr, MenuUI::Icon::Map,
                      nullptr, nullptr, 368.0f);
    MenuUI::Toggle(u8"启用大地图雷达", &开关.绘制大地图雷达);
    MenuUI::Toggle(u8"打开地图时屏蔽透视", &开关.大地图雷达屏蔽绘制);
    MenuUI::Toggle(u8"显示自己", &开关.显示自己);
    MenuUI::Toggle(u8"显示迷雾玩家", &开关.大地图显示迷雾玩家, u8"超距玩家保留最后已知位置并叠加 \"?\"");
    MenuUI::SliderFloat(u8"字体大小", &开关.大地图雷达字体大小, 8.0f, 32.0f, "%.0f", " px");
    MenuUI::SliderFloat(u8"圆点大小", &开关.大地图雷达圆点大小, 4.0f, 24.0f, "%.0f", " px");
    MenuUI::EndCard();
    ImGui::EndGroup();

    ImGui::SameLine(0.0f, gap);

    ImGui::BeginGroup();
    MenuUI::BeginCard("radar_mini", u8"小地图雷达", colW, nullptr,
                      MenuUI::Icon::Compass, &MenuTheme::kSuccess, &MenuTheme::kSuccessSoft, 368.0f);
    MenuUI::Toggle(u8"启用小地图雷达", &开关.绘制雷达);
    MenuUI::Toggle(u8"显示人机", &开关.绘制人机雷达);
    MenuUI::SliderFloat(u8"中心 X", &开关.雷达左边, 0.0f, (std::max)(1920.0f, GameCamera.ScreenSize.X), "%.0f", " px");
    MenuUI::SliderFloat(u8"中心 Y", &开关.雷达顶边, 0.0f, (std::max)(1080.0f, GameCamera.ScreenSize.Y), "%.0f", " px");
    MenuUI::EndCard();
    ImGui::EndGroup();

    // Bottom row: 网页雷达（外链配置）
    MenuUI::BeginCard("radar_web", u8"网页雷达（外链配置）", availWidth, nullptr,
                      MenuUI::Icon::Globe, &MenuTheme::kViolet, &MenuTheme::kVioletSoft);
    {
        if (开关.网页雷达) MenuUI::StatusPill(u8"已连接", MenuTheme::kSuccessSoft, MenuTheme::kSuccess);
        else               MenuUI::StatusPill(u8"未连接", MenuTheme::kControlHover, MenuTheme::kTextSecondary);

        const float innerW = ImGui::CalcItemWidth();
        const bool showQr = 开关.网页雷达 && std::strcmp(开关.网页雷达IP, "127.0.0.1") != 0;
        const float leftW = showQr ? (innerW - 160.0f) : innerW;
        const float rowGap = 12.0f;

        ImGui::BeginGroup();
        ImGui::PushItemWidth(leftW);

        MenuUI::TextInput("##web_room", u8"房间号", u8"留空使用 default",
                          开关.WebRadarRoomId, sizeof(开关.WebRadarRoomId));
        if (Radar::IsValidRoomId(开关.WebRadarRoomId)) {
            ImGui::TextDisabled(u8"最多 32 位；仅支持字母、数字、-、_。相同房间号互通数据。");
        } else {
            ImGui::TextColored(ImVec4(1.0f, 0.38f, 0.32f, 1.0f),
                               u8"房间号格式无效；允许字母、数字、-、_，最多 32 位。");
        }

        // IP & Port on one row
        const float portW = 132.0f;
        const float ipW = (std::max)(140.0f, leftW - portW - rowGap);
        ImGui::PushItemWidth(ipW);
        MenuUI::TextInput("##web_ip", u8"服务器 IP / 域名", u8"例如 127.0.0.1", 开关.网页雷达IP, sizeof(开关.网页雷达IP));
        ImGui::PopItemWidth();
        ImGui::SameLine(0.0f, rowGap);
        ImGui::PushItemWidth(portW);
        MenuUI::TextInput("##web_port", u8"端口", u8"9000", 开关.网页雷达端口, sizeof(开关.网页雷达端口));
        ImGui::PopItemWidth();

        MenuUI::TextInput("##web_token", u8"访问令牌", u8"远程服务器必填；仅支持字母、数字、-、_",
                          开关.WebRadarToken, sizeof(开关.WebRadarToken));
        Radar::SetConnectionConfig(开关.网页雷达IP, std::atoi(开关.网页雷达端口),
                                   开关.WebRadarToken, 开关.WebRadarRoomId);

        MenuUI::SliderFloat(u8"传输延迟", &开关.雷达传输延迟, 5.0f, 100.0f, "%.0f", " ms",
                            u8"越小同步越快，但对服务器带宽与性能要求更高");

        const float btnW = (leftW - rowGap) * 0.5f;
        if (开关.网页雷达) {
            if (MenuUI::Button(u8"断开连接", btnW, 36.0f, MenuUI::ButtonKind::Danger, false, MenuUI::Icon::Unlink)) {
                开关.网页雷达 = false;
                Radar::SetEnabled(false);
                Sleep(100);
                Radar::Disconnect();
                MenuUI::ToastInfo(u8"网页雷达已断开");
            }
            ImGui::SameLine(0.0f, rowGap);
            if (MenuUI::Button(u8"复制网页地址", btnW, 36.0f, MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Copy)) {
                const std::string host = std::string(开关.网页雷达IP) + ":" + 开关.网页雷达端口;
                const std::string url = Radar::BuildWebUrl(host, 开关.网页雷达IP,
                                                           开关.网页雷达端口,
                                                           开关.WebRadarRoomId,
                                                           开关.WebRadarToken);
                CopyTextToClipboard(url.c_str());
                MenuUI::ToastSuccess(u8"已复制网页雷达地址到剪贴板");
            }
        } else {
            if (MenuUI::Button(u8"连接雷达服务器", btnW, 36.0f, MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Link)) {
                const int rc = Radar::Connect(开关.网页雷达IP, std::atoi(开关.网页雷达端口),
                                              开关.WebRadarToken);
                if (rc == 0 || rc == 1) {
                    开关.网页雷达 = true;
                    Radar::SetEnabled(true);
                    MenuUI::ToastSuccess(u8"网页雷达已连接");
                } else {
                    MenuUI::ToastError(u8"网页雷达连接失败，请检查 IP 和端口");
                }
            }
            ImGui::SameLine(0.0f, rowGap);
            if (MenuUI::Button(u8"复制网页地址", btnW, 36.0f, MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Copy)) {
                const std::string host = std::string(开关.网页雷达IP) + ":" + 开关.网页雷达端口;
                const std::string url = Radar::BuildWebUrl(host, 开关.网页雷达IP,
                                                           开关.网页雷达端口,
                                                           开关.WebRadarRoomId,
                                                           开关.WebRadarToken);
                CopyTextToClipboard(url.c_str());
                MenuUI::ToastSuccess(u8"已复制网页雷达地址到剪贴板");
            }
        }
        Radar::SetEnabled(开关.网页雷达);
        ImGui::PopItemWidth();
        ImGui::EndGroup();

        if (showQr) {
            const std::string host = std::string(开关.网页雷达IP) + ":" + 开关.网页雷达端口;
            RefreshRadarQr(host, 开关.网页雷达IP, 开关.网页雷达端口,
                           开关.WebRadarRoomId, 开关.WebRadarToken);
            if (g_radarQrTexture) {
                ImGui::SameLine(0.0f, 18.0f);
                ImGui::BeginGroup();
                ImGui::Image(reinterpret_cast<ImTextureID>(g_radarQrTexture), ImVec2(142.0f, 142.0f));
                ImGui::EndGroup();
            }
        }
    }
    MenuUI::EndCard();
}

void RenderAimPage(int subtab, float availWidth) {
    const float gap = MenuTheme::kGridGap;
    const float colW = (availWidth - gap) * 0.5f;

    if (subtab == 0) {
        // 目标跟踪与触发控制（融合页，共用带状态点的武器选择器）
        static int weaponIdx = 0;
        // 菜单默认停留在步枪页；如果当前手持的是其他枪型，自动切到对应页，
        // 避免用户改了“判断子弹 > 0”等选项却只改到别的枪型配置。
        {
            int currentWeaponType = -1;
            {
                std::shared_lock<std::shared_mutex> pl(PlayerLock);
                currentWeaponType = GData::LPlayere.WeaponType;
            }
            static int lastWeaponType = -1;
            if (currentWeaponType != lastWeaponType) {
                lastWeaponType = currentWeaponType;
                if (currentWeaponType >= 0 && currentWeaponType < 7) {
                    weaponIdx = currentWeaponType;
                }
            }
        }
        static const char* const kGunTypes[] = {
            u8"步枪", u8"冲锋枪", u8"霰弹枪", u8"轻机枪", u8"射手步枪", u8"狙击步枪", u8"手枪"
        };
        bool activeDots[7]{};
        for (int i = 0; i < 7; ++i) {
            activeDots[i] = 武器[i].启用自瞄 || 武器[i].启用扳机;
        }
        const float syncBtnW = 132.0f;
        MenuUI::WeaponTabBar("aim_wep_bar", kGunTypes, activeDots, 7, weaponIdx, availWidth - syncBtnW - 12.0f);
        ImGui::SameLine(0.0f, 12.0f);
        if (MenuUI::Button(u8"同步全部", syncBtnW, 38.0f, MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Sync)) {
            const 武器配置 src = 武器[weaponIdx];
            for (int i = 0; i < 7; ++i) 武器[i] = src;
            MenuUI::ToastSuccess(u8"已同步当前枪型配置到全部枪型");
        }
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (MenuTheme::kGridGap - ImGui::GetStyle().ItemSpacing.y));

        武器配置& cfg = 武器[weaponIdx];
        static const char* const kHitboxLogic[] = { u8"顺序优先", u8"准星优先", u8"优先部位" };
        static const char* const kPriorityBone[] = { u8"头", u8"胸", u8"裆", u8"膝盖" };

        // Left: 目标跟踪配置
        ImGui::BeginGroup();
        MenuUI::BeginCard("aim_left", u8"自瞄配置", colW, kGunTypes[weaponIdx], MenuUI::Icon::Crosshair);
        MenuUI::Toggle(u8"启用自瞄", &cfg.启用自瞄);
        MenuUI::SectionLabel(u8"快捷键");
        MenuUI::Keybind(u8"自瞄按键 1", &cfg.自瞄按键1);
        MenuUI::Keybind(u8"自瞄按键 2", &cfg.自瞄按键2);
        MenuUI::Keybind(u8"强制锁头", &cfg.锁头按键);

        MenuUI::SectionLabel(u8"行为开关");
        MenuUI::Toggle(u8"绘制自瞄范围", &cfg.显示范围);
        MenuUI::Toggle(u8"动态范围（随倍镜）", &cfg.自瞄动态范围);
        MenuUI::Toggle(u8"绘制锁定射线", &cfg.自瞄射线);
        MenuUI::Toggle(u8"启用目标预判", &cfg.启用预判,
                       u8"自瞄与扳机共用：按玩家预判延迟外推目标移动；子弹飞行时间只参与竖直下坠");
        MenuUI::Toggle(u8"无视掩体", &cfg.忽略障碍, u8"跳过掩体可见性判断");
        MenuUI::Toggle(u8"忽略人机", &cfg.忽略人机);
        MenuUI::Toggle(u8"忽略倒地", &cfg.忽略倒地);
        MenuUI::Toggle(u8"持续锁定目标", &cfg.持续锁定);
        MenuUI::Toggle(u8"判断子弹 > 0", &cfg.判断子弹, u8"自瞄与扳机共用：开启后子弹数为0时不会自瞄或触发开火");
        MenuUI::Toggle(u8"判断开镜", &cfg.判断开镜);
        MenuUI::Toggle(u8"算法压枪", &cfg.算法压枪);

        MenuUI::SectionLabel(u8"核心参数");
        MenuUI::SliderFloat(u8"单次移动最大值 X", &cfg.单次移动最大值X, 0.0f, 640.0f, "%.0f", " px",
                            u8"每个新相机帧最多发送的水平像素；X 轴独立限幅");
        MenuUI::SliderFloat(u8"单次移动最大值 Y", &cfg.单次移动最大值Y, 0.0f, 640.0f, "%.0f", " px",
                            u8"每个新相机帧最多发送的垂直像素；Y 轴独立限幅");
        MenuUI::SliderFloat(u8"玩家预判延迟", &cfg.玩家预判延迟, 0.0f, 300.0f, "%.0f", " ms",
                            u8"只按目标玩家速度外推该时长；与子弹飞行时间无关");
        MenuUI::SliderFloat(u8"自瞄范围", &cfg.自瞄范围, 32.0f, 640.0f, "%.0f", " px");
        MenuUI::SliderFloat(u8"最大距离", &cfg.自瞄距离, 20.0f, 350.0f, "%.0f", " m");
        cfg.扳机距离 = cfg.自瞄距离;
        MenuUI::SliderFloat(u8"切目标延迟", &cfg.切换目标延迟, 0.0f, 3000.0f, "%.0f", " ms");

        MenuUI::SectionLabel(u8"命中部位");
        MenuUI::Dropdown(u8"命中框逻辑##aim", &cfg.命中框逻辑, kHitboxLogic, 3);
        if (cfg.命中框逻辑 == 2) {
            cfg.开启优先部位 = true;
            MenuUI::Dropdown(u8"优先部位##aim", &cfg.自瞄部位, kPriorityBone, 4,
                             u8"目标露头时优先锁头，否则锁离准星最近部位");
            MenuUI::Keybind(u8"切换优先部位", &cfg.切换部位按键);
        } else {
            cfg.开启优先部位 = false;
            MenuUI::BodyHitboxSelector("aim_hb", cfg.命中框逻辑 == 0 ? cfg.hitbox : cfg.hitbox2,
                                       ImGui::CalcItemWidth());
        }
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        // Right: 触发控制配置（精简高频核心项，磁性吸附按需展开）
        ImGui::BeginGroup();
        MenuUI::BeginCard("trg_right", u8"扳机配置", colW, kGunTypes[weaponIdx],
                          MenuUI::Icon::Zap, &MenuTheme::kGold, &MenuTheme::kGoldSoft);
        MenuUI::Toggle(u8"启用扳机", &cfg.启用扳机);
        MenuUI::Keybind(u8"扳机按键", &cfg.扳机按键1, u8"按住该按键时触发自动开火");
        MenuUI::Keybind(u8"扳机强制锁头", &cfg.扳机锁头按键, u8"按住时扳机强制锁定头部");

        MenuUI::SectionLabel(u8"触发部位");
        {
            static const char* const kTrgParts[] = { u8"仅头部", u8"头+胸", u8"上半身", u8"全身" };
            int trgPreset = DetectTriggerPreset(cfg.扳机hitbox);
            if (MenuUI::SegmentedControl("trg_part_seg", kTrgParts, 4, trgPreset, ImGui::CalcItemWidth(), 32.0f)) {
                cfg.扳机命中框逻辑 = 0;
                cfg.扳机开启优先部位 = false;
                ApplyTriggerPreset(cfg.扳机hitbox, trgPreset);
            }
        }

        MenuUI::SectionLabel(u8"基础参数");
        MenuUI::SliderFloat(u8"扳机最小持续时间", &cfg.扳机最小持续时间, 0.0f, 2000.0f, "%.0f", " ms",
                            u8"触发后至少保持按下该时长；目标离窗或失效时到时长才释放，松开扳机键立即释放");

        MenuUI::SectionLabel(u8"过滤条件");
        MenuUI::Toggle(u8"忽略人机##trg", &cfg.扳机忽略人机);
        MenuUI::Toggle(u8"忽略倒地##trg", &cfg.扳机忽略倒地);
        MenuUI::Toggle(u8"仅开镜触发##trg", &cfg.扳机判断开镜);

        MenuUI::SectionLabel(u8"磁性吸附");
        MenuUI::Toggle(u8"启用磁性扳机", &cfg.磁性扳机,
                       u8"长按自定义按键时直接进入自瞄，沿用左侧步长、预判与范围，不参与开火判定");
        if (cfg.磁性扳机) {
            MenuUI::Keybind(u8"磁性扳机按键", &cfg.磁性扳机按键,
                            u8"长按此键等效于开启自瞄；默认左 Shift");
        }
        MenuUI::EndCard();
        ImGui::EndGroup();
    } else {
        // 输入设备与模型
        ImGui::BeginGroup();
        MenuUI::BeginCard("aim_hw", u8"键鼠输出外设", colW, nullptr, MenuUI::Icon::Mouse);
        {
            const bool hid_selected =
                开关.输入设备 == 输入设备模式::AtkHid;
            if (hid_selected && atk_features::InputReady())
                MenuUI::StatusPill(u8"当前输出：ATK HID", MenuTheme::kSuccessSoft, MenuTheme::kSuccess);
            else if (开关.输入设备 == 输入设备模式::KmBoxNet && KmBoxNet状态)
                MenuUI::StatusPill(u8"当前输出：KmBox-NET", MenuTheme::kSuccessSoft, MenuTheme::kSuccess);
            else if (开关.输入设备 == 输入设备模式::KmBoxBPro && KmBoxBPro状态)
                MenuUI::StatusPill(u8"当前输出：KmBox-Bpro 串口", MenuTheme::kSuccessSoft, MenuTheme::kSuccess);
            else
                MenuUI::StatusPill(u8"当前输出：本地 SendInput 回退", MenuTheme::kWarningSoft, MenuTheme::kWarning);

            static const char* const kInputDevices[] = {
                "KmBox-NET", u8"KmBox-Bpro 串口", u8"ATK HID"
            };
            int inputDevice = static_cast<int>(开关.输入设备);
            if (MenuUI::Dropdown(u8"选择输入设备", &inputDevice, kInputDevices,
                                 IM_ARRAYSIZE(kInputDevices),
                                 u8"HID 模式无额外参数")) {
                inputDevice = std::clamp(inputDevice, 0, 2);
                开关.输入设备 = static_cast<输入设备模式>(inputDevice);
            }

            if (开关.输入设备 == 输入设备模式::KmBoxNet) {
                MenuUI::TextInput("##km_ip", u8"IP 地址", "192.168.2.188", 开关.IP, sizeof(开关.IP));
                MenuUI::TextInput("##km_port", u8"端口", "88888", 开关.Port, sizeof(开关.Port));
                MenuUI::TextInput("##km_uuid", "UUID", "888888", 开关.UUID, sizeof(开关.UUID));
                MenuUI::Toggle(u8"启动时自动连接 NET", &开关.自动连接Net);

                if (KmBoxNet状态) {
                    if (MenuUI::Button(u8"移动测试 (+100, +100)", 0.0f, 36.0f,
                                       MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Play)) {
                        Move(100, 100);
                        MenuUI::ToastInfo(u8"已发送移动测试，请观察鼠标是否移动");
                    }
                } else {
                    if (MenuUI::Button(u8"连接 KmBox-NET", 0.0f, 36.0f,
                                       MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Link)) {
                        if (ping(开关.IP)) {
                            const int result = kmNet_init(开关.IP, 开关.Port, 开关.UUID);
                            if (result == 0) {
                                KmBoxNet状态 = true;
                                MenuUI::ToastSuccess(u8"KmBox-NET 连接成功");
                            } else {
                                KmBoxNet状态 = false;
                                MenuUI::ToastError(u8"KmBox-NET 连接失败，请检查参数");
                            }
                        } else {
                            KmBoxNet状态 = false;
                            MenuUI::ToastError(u8"无法 Ping 通盒子 IP，请检查网络连接");
                        }
                    }
                }
            } else if (开关.输入设备 == 输入设备模式::KmBoxBPro) {
                MenuUI::TextInput("##km_baud", u8"波特率", "115200", 开关.波特率, sizeof(开关.波特率));
                MenuUI::SliderFloat(u8"Bpro 调用延迟", &开关.Bpro延迟, 0.0f, 30.0f, "%.0f", " ms",
                                    u8"过小可能导致盒子卡死");

                if (KmBoxBPro状态) {
                    if (MenuUI::Button(u8"移动测试 (+100, +100)", 0.0f, 36.0f,
                                       MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Play)) {
                        Move(100, 100);
                        MenuUI::ToastInfo(u8"已发送移动测试，请观察鼠标是否移动");
                    }
                } else {
                    std::vector<std::string> comPorts = list_com_ports();
                    if (!comPorts.empty()) {
                        开关.COM = std::clamp(开关.COM, 0, static_cast<int>(comPorts.size()) - 1);
                        std::vector<const char*> names;
                        names.reserve(comPorts.size());
                        for (const auto& p : comPorts) names.push_back(p.c_str());
                        MenuUI::Dropdown(u8"串口选择", &开关.COM, names.data(), static_cast<int>(names.size()));
                    } else {
                        MenuUI::InfoRow(u8"串口列表", u8"未检测到 COM 设备");
                    }

                    const float btnW = (ImGui::CalcItemWidth() - 10.0f) * 0.5f;
                    if (MenuUI::Button(u8"自动扫描连接", btnW, 36.0f,
                                       MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Search)) {
                        std::string dev = scan_devices("-SERIAL");
                        if (dev.size() > 3) {
                            const int num = std::atoi(dev.substr(3).c_str());
                            if (KmBox::Init(num, std::atoi(开关.波特率))) {
                                KmBoxBPro状态 = true;
                                MenuUI::ToastSuccess(u8"KmBox-Bpro 连接成功");
                            } else {
                                KmBoxBPro状态 = false;
                                MenuUI::ToastError(u8"KmBox-Bpro 连接失败");
                            }
                        } else {
                            MenuUI::ToastWarning(u8"未自动扫描到串口盒子");
                        }
                    }
                    ImGui::SameLine(0.0f, 10.0f);
                    if (MenuUI::Button(u8"连接所选串口", btnW, 36.0f,
                                       MenuUI::ButtonKind::Secondary, comPorts.empty(), MenuUI::Icon::Link)) {
                        const std::string& port = comPorts[开关.COM];
                        if (port.size() > 3 && KmBox::Init(std::atoi(port.substr(3).c_str()), std::atoi(开关.波特率))) {
                            KmBoxBPro状态 = true;
                            MenuUI::ToastSuccess(u8"串口设备连接成功");
                        } else {
                            KmBoxBPro状态 = false;
                            MenuUI::ToastError(u8"串口设备连接失败");
                        }
                    }
                }
            }
        }
        MenuUI::EndCard();
        ImGui::EndGroup();

        ImGui::SameLine(0.0f, gap);

        // Right: 离线碰撞模型（仅保留离线 PhysX）
        ImGui::BeginGroup();
        MenuUI::BeginCard("aim_model", u8"离线碰撞模型（掩体检测）", colW, nullptr,
                          MenuUI::Icon::Layers, &MenuTheme::kViolet, &MenuTheme::kVioletSoft);
        {
            开关.在线模型 = false;
            MenuUI::Toggle(u8"启用离线模型", &开关.离线模型, u8"基于本地 LModes 碰撞网格做射线遮挡检测");

            if (!模型文件存在) {
                MenuUI::StatusPill(u8"未检测到 LModes 目录", MenuTheme::kWarningSoft, MenuTheme::kWarning);
                if (MenuUI::Button(u8"下载离线模型", 0.0f, 36.0f,
                                   MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Download)) {
                    OpenUrl("https://pan.ffsup.com/s/B9os9?path=%2F");
                }
            } else if (开关.离线模型) {
                int mode = 开关.离线模型手动加载 ? 1 : 0;
                static const char* const kModes[] = { u8"自动加载", u8"手动加载" };
                if (MenuUI::SegmentedControl("model_mode", kModes, 2, mode, ImGui::CalcItemWidth())) {
                    开关.离线模型自动加载 = (mode == 0);
                    开关.离线模型手动加载 = (mode == 1);
                }
                if (!开关.离线模型自动加载 && !开关.离线模型手动加载) 开关.离线模型自动加载 = true;

                const bool offlineLoading = !FinishModelLoad(false) ||
                                             RTModel::IsOfflineLoading();
                if (已有模型加载)
                    MenuUI::StatusPill(u8"模型已加载", MenuTheme::kSuccessSoft, MenuTheme::kSuccess);
                else if (offlineLoading)
                    MenuUI::StatusPill(u8"正在加载模型...", MenuTheme::kAccentSoft, MenuTheme::kAccent);
                else
                    MenuUI::StatusPill(u8"当前未加载模型", MenuTheme::kControlHover, MenuTheme::kTextSecondary);

                if (开关.离线模型自动加载) {
                    const std::string currentModel = RTModel::CurrentModelName();
                    MenuUI::InfoRow(u8"当前地图模型", currentModel.empty() ? u8"等待进图" : currentModel.c_str());
                } else if (offlineLoading || 已有模型加载) {
                    if (!模型可卸载) {
                        MenuUI::Button(u8"正在加载中...", 0.0f, 36.0f,
                                       MenuUI::ButtonKind::Secondary, true, MenuUI::Icon::Refresh);
                    } else if (MenuUI::Button(u8"卸载已加载模型", 0.0f, 36.0f,
                                              MenuUI::ButtonKind::Danger, false, MenuUI::Icon::Trash)) {
                        if (RTModel::DelModel()) {
                            模型可卸载 = false;
                            MenuUI::ToastInfo(u8"已卸载碰撞模型");
                        }
                    }
                } else {
                    const float btnGap = 10.0f;
                    const float btnW = (ImGui::CalcItemWidth() - btnGap) * 0.5f;
                    struct MapBtn { const char* name; void (*fn)(); };
                    const MapBtn maps[] = {
                        { u8"靶场",     RTModel::bachang       },
                        { u8"零号大坝", RTModel::linghaodaba   },
                        { u8"长弓溪谷", RTModel::changgongxigu },
                        { u8"巴克什",   RTModel::bakeshen      },
                        { u8"航天基地", RTModel::hangtianjidi  },
                        { u8"潮汐监狱", RTModel::chaoxijianyu  },
                    };
                    for (size_t i = 0; i < 6; ++i) {
                        if ((i % 2) == 1) ImGui::SameLine(0.0f, btnGap);
                        if (MenuUI::Button(maps[i].name, btnW, 34.0f,
                                           MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Map)) {
                            LaunchOfflineModelLoader(maps[i].fn);
                        }
                    }
                }
            }
        }
        MenuUI::EndCard();
        ImGui::EndGroup();
    }
}

void RenderSystemPage(float availWidth) {
    const float gap = MenuTheme::kGridGap;
    const float colW = (availWidth - gap) * 0.5f;

    ImGui::BeginGroup();
    MenuUI::BeginCard("sys_keys", u8"全局快捷键", colW, nullptr, MenuUI::Icon::Keyboard);
    MenuUI::Keybind(u8"显示 / 隐藏菜单", &开关.菜单按键);
    MenuUI::Keybind(u8"切换战斗模式", &开关.战斗按键);
    MenuUI::Keybind(u8"退出程序", &开关.退出按键);
    MenuUI::InfoRow(u8"战术面板", u8"长按 F1 显示");
    MenuUI::EndCard();

    MenuUI::BeginCard("sys_hud", u8"显示与右上角水印", colW, nullptr, MenuUI::Icon::Monitor);
    MenuUI::Toggle(u8"融合器模式（纯黑背景）", &开关.融合器模式);
    MenuUI::SliderFloat(u8"水印左边距（-1 自动靠右）", &开关.信息显示左边, -1.0f,
                        (std::max)(1920.0f, GameCamera.ScreenSize.X), "%.0f", " px");
    MenuUI::SliderFloat(u8"水印顶边距", &开关.信息显示顶边, 0.0f,
                        (std::max)(1080.0f, GameCamera.ScreenSize.Y), "%.0f", " px");
    MenuUI::SliderFloat(u8"水印字体大小", &开关.信息字体大小, 10.0f, 36.0f, "%.0f", " px");
    MenuUI::EndCard();

    MenuUI::BeginCard("sys_protect", u8"系统保护", colW, nullptr,
                      MenuUI::Icon::Shield, &MenuTheme::kAccent,
                      &MenuTheme::kAccentSoft);
    MenuUI::Toggle(u8"反截图", &开关.反截图,
                   u8"仅保护 AFG 覆盖层；不会写入配置文件。");
    MenuUI::EndCard();

    MenuUI::BeginCard("sys_logs", u8"日志输出", colW, u8"立即生效，保存全部配置后保留", MenuUI::Icon::Activity);
    static const char* const kLogLevels[] = {
        u8"TRACE - 详细追踪", u8"DEBUG - 调试统计", u8"INFO - 运行信息（默认）",
        u8"WARN - 警告", u8"ERROR - 错误", u8"FATAL - 致命错误", u8"OFF - 关闭"
    };
    int logLevel = static_cast<int>(app_log::GetLevel());
    if (MenuUI::Dropdown(u8"日志输出级别", &logLevel, kLogLevels, IM_ARRAYSIZE(kLogLevels),
                         u8"显示所选级别及以上的日志。TRACE 输出量较大，建议短时使用；OFF 仅关闭已接入统一入口的日志。")) {
        app_log::SetLevel(static_cast<app_log::Level>(logLevel));
        MenuUI::ToastInfo(u8"日志输出级别已更新", 2200);
    }
    MenuUI::InfoRow(u8"当前生效级别", app_log::LevelName(app_log::GetLevel()));
    MenuUI::EndCard();
    ImGui::EndGroup();

    ImGui::SameLine(0.0f, gap);

    ImGui::BeginGroup();
    MenuUI::BeginCard("sys_status", u8"运行状态与配置", colW, nullptr,
                      MenuUI::Icon::Activity, &MenuTheme::kSuccess, &MenuTheme::kSuccessSoft);
    const char* backendName = atk_backend::ActiveModeLabel();
    char pidBuf[32]{};
    std::snprintf(pidBuf, sizeof(pidBuf), "%d", DmaData::PID);
    const std::string curMap = 开关.当前地图.get();
    const int es = GamePositions::PositionEncryptionState();
    const bool enc = (es == 2) || (es == 0 && 开关.已加密);
    char fpsBuf[32]{};
    std::snprintf(fpsBuf, sizeof(fpsBuf), "%.0f FPS", ImGui::GetIO().Framerate);

    MenuUI::InfoRow(u8"读取后端", backendName);
    MenuUI::InfoRow(u8"目标进程 PID", pidBuf);
    MenuUI::InfoRow(u8"当前地图", curMap.empty() ? u8"未知" : curMap.c_str());
    MenuUI::InfoRow(u8"坐标加密", enc ? u8"已加密" : u8"明文 / 未知");
    MenuUI::InfoRow(u8"渲染帧率", fpsBuf);

    ImGui::Dummy(ImVec2(0.0f, 4.0f));
    if (MenuUI::Button(u8"保存全部配置", 0.0f, 36.0f,
                       MenuUI::ButtonKind::Primary, false, MenuUI::Icon::Save)) {
        SaveAllConfigs();
    }
    if (MenuUI::Button(u8"重新加载配置", 0.0f, 36.0f,
                       MenuUI::ButtonKind::Secondary, false, MenuUI::Icon::Refresh)) {
        ReloadAllConfigs();
    }
    if (MenuUI::Button(u8"换号重连游戏", 0.0f, 36.0f,
                       MenuUI::ButtonKind::Danger, false, MenuUI::Icon::Link)) {
        ReconnectGame();
    }
    MenuUI::Tooltip(u8"切换账号回到大厅后点击生效");
    MenuUI::EndCard();
    ImGui::EndGroup();
}

} // namespace MenuPages
