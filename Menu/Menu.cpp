#include "Menu.h"
#include"../Memory/Mem.h"
#include"../KmBox/Bpro/KmBox.h"
#include"../KmBox/Net/kmboxNet.h"
#include "../IMGUI/esp_preview.h"
#include <devguid.h>
#include <SetupAPI.h>
#include "../Draw/Draw.h"
#include "../Function/Function.h"
#include "../AimBot/AimBot.h"
#include "../RTModel/RTModel.h"
#include "../Update/Update.h"
#include "../Radar/Radar.h"
#include "../Read/Coordinates.h"

const char* top_tabs_char[] = { u8"透视视觉", u8"自动瞄准",u8"辅助配置" };
const char* top_tabs_icon_char[] = { "c", "o", "f" };

const char* top_label = top_tabs_char[0];
const char* top_icon = top_tabs_icon_char[0];
static float tab_alpha = 0.f; /* */ static float tab_add; /* */ static int active_tab = 0; static float anim = 0.f; static float alpha = 0.f;
int tabs = 0;
bool tmpbar1 = false;
bool 自动载入配置 = false;
bool 自动载入配置2 = false;
std::array<武器配置, 9> 武器 = {};
//是否选中血条
bool active = false;

const char* keys2[] =
{
    "-",
    "MOUSE LEFT",
    "MOUSE RIGHT",
    "CN",
    "MOUSE 3",
    "MOUSE 4",
    "MOUSE 5",
    "-",
    "BACK",
    "TAB",
    "-",
    "-",
    "CLEAR",
    "ENTER",
    "-",
    "-",
    "SHIFT",
    "CTRL",
    "Menu",
    "Pause",
    "CAPS",
    "KAN",
    "-",
    "JUN",
    "FIN",
    "KAN",
    "-",
    "ESC",
    "CON",
    "NCO",
    "ACC",
    "MAD",
    "SPACE",
    "PGU",
    "PGD",
    "END",
    "HOME",
    "LEFT",
    "UP",
    "RIGHT",
    "DOWN",
    "SEL",
    "PRI",
    "EXE",
    "PRI",
    "INS",
    "DEL",
    "HEL",
    "0",
    "1",
    "2",
    "3",
    "4",
    "5",
    "6",
    "7",
    "8",
    "9",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "A",
    "B",
    "C",
    "D",
    "E",
    "F",
    "G",
    "H",
    "I",
    "J",
    "K",
    "L",
    "M",
    "N",
    "O",
    "P",
    "Q",
    "R",
    "S",
    "T",
    "U",
    "V",
    "W",
    "X",
    "Y",
    "Z",
    "LWIN",
    "RWIN",
    "APP",
    "-",
    "SLE",
    "NUM0",
    "NUM1",
    "NUM2",
    "NUM3",
    "NUM4",
    "NUM5",
    "NUM6",
    "NUM7",
    "NUM8",
    "NUM9",
    "MUL",
    "ADD",
    "SEP",
    "MIN",
    "DEL",
    "DIV",
    "F1",
    "F2",
    "F3",
    "F4",
    "F5",
    "F6",
    "F7",
    "F8",
    "F9",
    "F10",
    "F11",
    "F12",
    "F13",
    "F14",
    "F15",
    "F16",
    "F17",
    "F18",
    "F19",
    "F20",
    "F21",
    "F22",
    "F23",
    "F24",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "NUM",
    "SCR",
    "EQU",
    "MAS",
    "TOY",
    "OYA",
    "OYA",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "LEFT SHIFT",
    "RIGHT SHIFT",
    "LEFT CTRL",
    "RIGHT CTRL",
    "LEFT ALT",
    "RIGHT ALT",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    ";",
    "=",
    "<",
    "-",
    ">",
    "/",
    "~",
    "[",
    "]",
    "\\",
    ";",
    "'",
    ",",
    ".",
    "/",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "-",
    "[",
    "|",
    "]",
    "'",
    "-",
};

// 打开浏览器的函数
void OpenBrowser(const char* url) {
    ShellExecuteA(0, 0, url, 0, 0, SW_SHOW);
}

bool CheckFolderExists(const std::string& folderName) {
    // 获取当前运行目录
    std::filesystem::path currentPath = std::filesystem::current_path();

    // 拼接目标文件夹路径
    std::filesystem::path folderPath = currentPath / folderName;

    // 检查文件夹是否存在
    return std::filesystem::exists(folderPath) && std::filesystem::is_directory(folderPath);
}

bool 关闭曲线 = false;
bool 模型加载中;
ID3D11ShaderResourceView* 二维码 = NULL;
D3DX11_IMAGE_LOAD_INFO info;
ID3DX11ThreadPump* pump{ nullptr };
Radar::QRCodeImage 雷达二维码;

//菜单绘制
void Menu() {

    uint64_t menuWeaponId = 0;
    { std::shared_lock<std::shared_mutex> _pl(PlayerLock); menuWeaponId = GData::LPlayere.WeaponID; }
    const int menuWeaponType = getWeaponType(menuWeaponId);
    { std::unique_lock<std::shared_mutex> _pl(PlayerLock); GData::LPlayere.WeaponType = menuWeaponType; }
    开关.武器 = 武器[menuWeaponType];

    监控热键(开关);

    if (!自动载入配置)
    {
        if (CheckFolderExists("LModes")) {
            模型文件存在 = true;
        }

        std::ifstream file("Config.ini");
        if (!file.is_open()) {
            自动载入配置 = true;
        }
        else
        {
            LoadSelectedConfig(开关, "Config.ini");
            std::ifstream file("Draw.json");
            if (file.is_open()) {
                esp->text = esp->LoadFromJson("Draw.json");
                esp->merge_top_enabled = 开关.顶部启用合并;
                esp->merge_bottom_enabled = 开关.底部启用合并;
                esp->merge_top_count = 开关.顶部合并数量;
                esp->merge_bottom_count = 开关.底部合并数量;
            }
            自动载入配置 = true;
        }
    }

    if (!自动载入配置2)
    {
        std::ifstream file("WeaponConfig.ini");
        if (!file.is_open()) {
            自动载入配置2 = true;
        }
        else
        {
            LoadWeaponConfig(武器, "WeaponConfig.ini");
            自动载入配置2 = true;
        }
    }

    if (开关.自动连接Net)
    {
        if (!KmBoxNet状态)
        {
            if (ping(开关.IP)) {
                int result = kmNet_init(开关.IP, 开关.Port, 开关.UUID);
                if (result != 0) {
                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-NET连接失败!" });
                    KmBoxNet状态 = false;
                }
                else {
                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-NET连接成功!" });
                    KmBoxNet状态 = true;
                }
            }
            else {

                printf("自动连接盒子失败了请检查盒子是否断开了\n");
                开关.自动连接Net = false;
            }
        }
    }

    if (开关.自动连接bpro)
    {
        if (!KmBoxBPro状态)
        {
            std::string deviceStr = scan_devices("-SERIAL");  // 将 const char* 转换为 std::string
            if (deviceStr != "")
            {
                std::string numberPart = deviceStr.substr(3);  // 从第四个字符开始截取到字符串末尾
                int deviceNumber = std::stoi(numberPart);

                if (!KmBox::Init(deviceNumber, atoi(开关.波特率))) {
                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接失败!" });
                    KmBoxBPro状态 = false;
                }
                else {
                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接成功!" });
                    KmBoxBPro状态 = true;
                }
            }
            else
            {
                ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro找不到指定设备，请联系管理员" });
            }
        }
    }

    if (开关.显示菜单)
    {
        if (主机鼠标控制中) {
            ImGuiIO& io = ImGui::GetIO();
            // 指针顶点（三角形部分）
            const float size = 10.0f;        // 鼠标指针大小
            ImVec2 pos = io.MousePos;        // 鼠标位置
            ImVec2 tip(pos.x, pos.y);        // 指针尖端
            ImVec2 left(pos.x - size, pos.y + size);  // 左下方
            ImVec2 right(pos.x + size, pos.y + size); // 右下方
            // 绘制填充的鼠标指针（白色主体）
            ImGui::GetForegroundDrawList()->AddTriangleFilled(tip, left, right, IM_COL32(255, 255, 255, 255));
            // 再加描边（蓝色轮廓）
            ImGui::GetForegroundDrawList()->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 255), 1.0f);  // 2px 描边
        }


        ImGuiStyle* style = &ImGui::GetStyle();
        static float color[4] = { 254 / 255.f, 255 / 255.f, 162 / 255.f, 1.f };
        c::accent = { color[0], color[1], color[2], 1.f };
        //printf("%f %f %f %f \n", color[0], color[1], color[2], color[3]);
        style->WindowPadding = ImVec2(0, 0);
        style->ItemSpacing = ImVec2(10, 10);
        style->WindowBorderSize = 0;
        style->ScrollbarSize = 12.f;

        ImGui::SetNextWindowSize(ImVec2(c::bg::size));

        ImGui::Begin("Menu", nullptr, window_flags);
        {
            //主题颜色调整
            if (开关.白色主题 == false)
            {
                c::shadow = ImColor(12, 12, 12, 255);          // 阴影调亮但仍保持深灰
                c::bg::background = ImColor(28, 28, 28, 255);  // 主背景从16→28提升可读性
                c::bg::outline = ImColor(54, 54, 54, 255);     // 轮廓线适度提亮
                c::bg::top_bg = ImColor(40, 40, 45, 255);      // 顶栏增加微弱的层次感
                c::child::background = ImColor(35, 35, 35, 255); // 子窗口灰度提升
                c::child::border = ImColor(50, 50, 50, 255);   // 边框亮度+24
                c::child::lines = ImColor(60, 60, 60, 255);    // 分隔线保持中等灰
                c::checkbox::background = ImColor(45, 45, 45, 255); // 控件基础亮度提升
                c::checkbox::outline = ImColor(55, 55, 55, 255);
                c::slider::background = ImColor(45, 45, 45, 255);
                c::button::background = ImColor(45, 45, 45, 255);  // 按钮统一调亮
                c::button::outline = ImColor(60, 60, 60, 255);    // 交互元素轮廓更分明
                c::combo::background = ImColor(45, 45, 45, 255);
                c::keybind::background = ImColor(45, 45, 45, 255);
                c::input::outline = ImColor(60, 60, 60, 255);
                c::tabs::line = ImColor(60, 60, 60, 255);        // 导航条更清晰

                // 保留原始文字透明度层次（通过提高背景明度自动增强对比）
                c::text::text_active = ImColor(240, 240, 240, 255); // 文字微调为暖灰

                c::text::text_hov = ImColor(255, 255, 255, 185);
                c::text::text = ImColor(255, 255, 255, 75);
                c::scrollbar::bar_active = ImColor(255, 255, 255, 145);
                c::scrollbar::bar_hov = ImColor(255, 255, 255, 125);
                c::scrollbar::bar = ImColor(255, 255, 255, 75);
                c::popup_elements::filling = ImColor(10, 10, 10, 170);
            }
            else if (开关.白色主题 == true)
            {
                c::shadow = ImColor(2, 2, 2, 30);
                c::bg::background = ImColor(243, 243, 243, 255);
                c::bg::outline = ImColor(223, 223, 223, 255);
                c::bg::top_bg = ImColor(223, 223, 223, 255);
                c::child::background = ImColor(234, 234, 234, 255);
                c::child::border = ImColor(230, 230, 230, 255);
                c::child::lines = ImColor(239, 239, 239, 255);
                c::checkbox::background = ImColor(251, 251, 251, 255);
                c::checkbox::outline = ImColor(229, 229, 229, 255);
                c::checkbox::mark = ImColor(255, 255, 255, 255);
                c::slider::background = ImColor(251, 251, 251, 255);
                c::button::background = ImColor(251, 251, 251, 255);
                c::button::outline = ImColor(229, 229, 229, 255);
                c::combo::background = ImColor(251, 251, 251, 255);
                c::combo::outline = ImColor(229, 229, 229, 255);
                c::keybind::background = ImColor(251, 251, 251, 255);
                c::input::background = ImColor(251, 251, 251, 255);
                c::input::outline = ImColor(229, 229, 229, 255);
                c::picker::background = ImColor(251, 251, 251, 255);
                c::tabs::line = ImColor(229, 229, 229, 255);
                c::text::text_active = ImColor(0, 0, 0, 255);
                c::text::text_hov = ImColor(0, 0, 0, 185);
                c::text::text = ImColor(0, 0, 0, 75);
                c::scrollbar::bar_active = ImColor(255, 255, 255, 145);
                c::scrollbar::bar_hov = ImColor(255, 255, 255, 125);
                c::scrollbar::bar = ImColor(255, 255, 255, 75);
                c::popup_elements::filling = ImColor(235, 235, 235, 170);
            }

            const ImVec2& pos = ImGui::GetWindowPos();
            const ImVec2& region = ImGui::GetContentRegionMax();
            const ImVec2& spacing = style->ItemSpacing;

            GetBackgroundDrawList()->AddRectFilled(pos, pos + ImVec2(region), ImGui::GetColorU32(c::bg::background), c::bg::rounding);
            GetBackgroundDrawList()->AddText(font::icomoon_menu, 16.f, pos + ImVec2(20, 12), GetColorU32(c::text::text_hov), "z");
            GetBackgroundDrawList()->AddText(font::calibri_bold, 11.f, pos + ImVec2(44, 12), GetColorU32(c::text::text_hov), u8"AFG-三角洲行动");
            GetBackgroundDrawList()->AddRectFilled(pos + ImVec2(0, 40), pos + ImVec2(region.x, 41), ImGui::GetColorU32(c::bg::outline), c::bg::rounding);
            GetBackgroundDrawList()->AddRectFilled(pos + ImVec2(0, region.y - 70), pos + ImVec2(region.x, region.y - 69), ImGui::GetColorU32(c::bg::outline), c::bg::rounding);
            SetCursorPos(ImVec2(region.x / 3, region.y - 60));
            BeginGroup();

            //Tabs控制
            for (int i = 0; i < 3; ++i) {

                if (ImGui::Tabs(tabs == i, top_tabs_icon_char[i], top_tabs_char[i], ImVec2(75, 60))) {
                    {
                        tabs = i;
                        top_label = top_tabs_char[i];
                        top_icon = top_tabs_icon_char[i];
                    }
                }
                ImGui::SameLine(0, 10.f);
            }
            EndGroup();

            SetCursorPos(ImVec2(region.x - 85, region.y - 60));

            PushFont(font::icomoon_menu);

            //切换主题颜色按钮

            if (ImGui::Button("e", ImVec2(CalcTextSize("e").x, CalcTextSize("e").y), false))
            {
                开关.白色主题 = !开关.白色主题;
            }



            ImGui::SameLine();

            //中英文切换
            if (ImGui::Button("k", ImVec2(CalcTextSize("k").x, CalcTextSize("k").y), false));
            PopFont();

            tab_alpha = ImLerp(tab_alpha, (tabs == active_tab) ? 1.f : 0.f, 15.f * ImGui::GetIO().DeltaTime);
            if (tab_alpha < 0.01f && tab_add < 0.01f) active_tab = tabs;
            anim = ImLerp(anim, (tabs == active_tab) ? 1.f : 0.f, 6.f * ImGui::GetIO().DeltaTime);


            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, tab_alpha * style->Alpha);
            {
                if (active_tab == 0)
                {
                    GetBackgroundDrawList()->AddRectFilled(pos + ImVec2(190, 40), pos + ImVec2(191, region.y - 70), ImGui::GetColorU32(c::bg::outline), c::bg::rounding);

                    ImGui::SetCursorPos(ImVec2(0, 180 - (anim * 120)));

                    ImGui::BeginGroup();
                    static int esptab = 0;
                    if (ImGui::SubTabs2(esptab == 0, u8"人物绘制", ImVec2(190, 40))) esptab = 0;
                    if (ImGui::SubTabs2(esptab == 1, u8"BOSS绘制", ImVec2(190, 40))) esptab = 1;
                    if (ImGui::SubTabs2(esptab == 2, u8"人机绘制", ImVec2(190, 40))) esptab = 2;
                    if (ImGui::SubTabs2(esptab == 3, u8"物品绘制", ImVec2(190, 40))) esptab = 3;
                    if (ImGui::SubTabs2(esptab == 4, u8"雷达绘制", ImVec2(190, 40))) esptab = 4;
                    if (ImGui::SubTabs2(esptab == 5, u8"更多绘制", ImVec2(190, 40))) esptab = 5;
                    ImGui::EndGroup();

                    ImGui::SetCursorPos(ImVec2(region.x - (tab_alpha * region.x - 205), 180 - (anim * 120)));

                    ImGui::BeginChild(false, "Child", "o", ImVec2(955, 565));
                    {
                        if (esptab == 0)
                        {
                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"显示", ImVec2(305, 0));
                                {
                                    ImGui::Pickerbox(u8"显示方框", &开关.玩家方框, 开关.玩家方框颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示射线", &开关.玩家射线, 开关.玩家射线颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示骨骼", &开关.玩家骨骼, 开关.玩家骨骼颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头部", &开关.玩家头部, 开关.玩家头部颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示视线", &开关.玩家视线, 开关.玩家骨骼颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示距离", &开关.玩家距离, 开关.玩家距离颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示名稱", &开关.玩家名称, 开关.玩家名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示團隊", &开关.玩家团队, 开关.玩家名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示英雄", &开关.玩家英雄, 开关.玩家名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头甲", &开关.玩家头甲, 开关.玩家名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示耐久", &开关.玩家头甲耐久, 开关.玩家名称颜色, picker_flags);

                                    ImGui::Pickerbox(u8"显示手持", &开关.玩家手持, 开关.玩家手持颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示健康", &开关.玩家健康, 开关.玩家健康颜色, picker_flags);
                                    ImGui::Pickerbox(u8"被瞄射线", &开关.被瞄射线, 开关.被瞄射线颜色, picker_flags);

                                }
                                ImGui::CustomEndChild();

                                ImGui::CustomBeginChild(u8"屏外预警", ImVec2(305, 0));
                                {
                                    ImGui::Pickerbox(u8"屏外预警", &开关.玩家预警, 开关.玩家预警颜色, picker_flags);
                                    ImGui::Checkbox(u8"绘制距离", &开关.绘制预警距离);                                 
                                    ImGui::SliderFloat(u8"预警大小", &开关.玩家预警大小, 0, 1000, "%.2f");
                                    ImGui::SliderFloat(u8"预警距离", &开关.玩家预警距离, 0, 1000, "%.2f");

                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"细节", ImVec2(305, 0));
                                {
                                    ImGui::SliderFloat(u8"透视距离", &开关.玩家显示距离, 0, 1000, "%.0f");
                                    ImGui::SliderFloat(u8"文本大小", &开关.玩家文本大小, 0, 20, "%.0f");

                                    ImGui::SliderFloat(u8"方框粗細", &开关.玩家方框粗细, 0, 10, "%.1f");
                                    ImGui::SliderFloat(u8"骨骼粗細", &开关.玩家骨骼粗细, 0, 10, "%.1f");
                                }
                                ImGui::CustomEndChild();

                                ImGui::CustomBeginChild(u8"调整", ImVec2(305, 0));
                                {

                                    if (ImGui::ColorEdit4(u8"可视颜色", (float*)开关.玩家可视颜色, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview));
                                    const char* boxtype[] = { u8"常規",u8"四角" };
                                    ImGui::Combo(u8"方框类型", &开关.玩家方框类型, boxtype, IM_ARRAYSIZE(boxtype));
                                    const char* bartype[] = { u8"漸變填充",u8"全色填充" };
                                    ImGui::Combo(u8"健康类型", &开关.玩家健康类型, bartype, IM_ARRAYSIZE(bartype));

                                }
                                ImGui::CustomEndChild();

                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginChild(true, u8"透视样式", "o", ImVec2(315, 460), false, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoMove);
                            {
                                ImGui::Checkbox(u8"自定义样式", &开关.自定义样式);


                                if (开关.自定义样式) {

                                    ImVec2 childpos = ImGui::GetCursorScreenPos();
                                    ImVec2 childsize = GetContentRegionMax();

                                    ImVec2 pos = ImVec2(65, 45);
                                    ImVec2 size = ImVec2(135, 300);
                                    esp->fill_box(pos, size);
                                    esp->initialize_preview(childpos + pos, size, true, 开关.玩家健康);
                                    开关.血条位置 = esp->bar[0].position;
                                }
                                else
                                {
                                    static ImVec2 bonexy[15] = {
                                        {130,80},
                                        {130,95},
                                        {130,181},
                                        {130,110},
                                        {110,110},
                                        {80,170},
                                        {130,110},
                                        {150,110},
                                        {180,170},
                                        {130,180},
                                        {115,180},
                                        {115,300},
                                        {130,180},
                                        {145,180},
                                        {145,300},
                                    };

                                    ImVec2 childpos = ImGui::GetCursorScreenPos();
                                    ImVec2 childsize = GetContentRegionMax();
                                    ImVec2 pos = ImVec2(65, 45);
                                    ImVec2 size = ImVec2(135, 300);

                                    ImVec4 box;
                                    box.x = childpos.x + pos.x;
                                    box.y = childpos.y + pos.y;
                                    box.w = size.x;
                                    box.z = size.y;

                                    int textindex = 0;

                                    if (开关.玩家方框)
                                    {
                                        if (开关.玩家方框类型 == 0)
                                        {
                                            ImGui::GetWindowDrawList()->AddRect(childpos + pos, childpos + pos + size, To_ImColor(开关.玩家方框颜色), 0, 0, 开关.玩家方框粗细);
                                        }
                                        else if (开关.玩家方框类型 == 1)
                                        {
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos, childpos + pos + ImVec2(0, size.y / 3), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos, childpos + pos + ImVec2(size.x / 3, 0), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos + ImVec2(size.x * 2 / 3, 0), childpos + pos + ImVec2(size.x, 0), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos + ImVec2(size.x, 0), childpos + pos + ImVec2(size.x, size.y / 3), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos + ImVec2(size.x, size.y * 2 / 3), childpos + pos + size, To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos + size, childpos + pos + size - ImVec2(size.x / 3, 0), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(childpos + pos + ImVec2(size.x / 3, size.y), ImVec2(childpos.x + pos.x, childpos.y + pos.y + size.y), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                            ImGui::GetWindowDrawList()->AddLine(ImVec2(childpos.x + pos.x, childpos.y + pos.y + size.y), childpos + pos + ImVec2(0, size.y * 2 / 3), To_ImColor(开关.玩家方框颜色), 开关.玩家方框粗细);
                                        }
                                    }

                                    if (开关.玩家骨骼)
                                    {
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[1], childpos + bonexy[2], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[3], childpos + bonexy[4], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[4], childpos + bonexy[5], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[6], childpos + bonexy[7], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[7], childpos + bonexy[8], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[9], childpos + bonexy[10], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[10], childpos + bonexy[11], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[12], childpos + bonexy[13], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                        ImGui::GetWindowDrawList()->AddLine(childpos + bonexy[13], childpos + bonexy[14], To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                    }

                                    if (开关.玩家头部)
                                    {
                                        ImGui::GetWindowDrawList()->AddCircle(childpos + bonexy[0], 135 / 8, To_ImColor(开关.玩家头部颜色), 0, 开关.玩家骨骼粗细);
                                    }

                                    if (开关.玩家距离)
                                    {
                                        textindex++;
                                        const ImVec2 text_size = ImGui::CountTextSize(font::calibri_bold_hint, "135M", 开关.玩家文本大小);
                                        ImGui::GetWindowDrawList()->AddText(font::calibri_bold_hint, 开关.玩家文本大小, ImVec2(box.x + (size.x / 2) - (text_size.x / 2), box.y + box.z + ((开关.玩家文本大小 - 2) * textindex)), To_ImColor(开关.玩家距离颜色), u8"135M");
                                    }

                                    if (开关.玩家名称 || 开关.玩家团队)
                                    {
                                        textindex++;
                                        std::string a = "";

                                        if (开关.玩家团队)
                                        {
                                            a += "[1]-";
                                        }

                                        if (开关.玩家名称)
                                        {
                                            a += u8"玩家名稱";
                                        }

                                        const ImVec2 text_size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                                        ImGui::GetWindowDrawList()->AddText(font::calibri_bold_hint, 开关.玩家文本大小, ImVec2(box.x + (size.x / 2) - (text_size.x / 2), box.y + box.z + ((开关.玩家文本大小 - 2) * textindex) + 3), To_ImColor(开关.玩家名称颜色), a.c_str());
                                    }

                                    if (开关.玩家健康)
                                    {
                                        // 定义四个矩形区域，分别是上、下、左、右框
                                        const ImRect box_top = ImRect(childpos + pos - ImVec2(0, 80), childpos + pos + ImVec2(size.x, 0)); // 上框
                                        const ImRect box_bottom = ImRect(childpos + pos + ImVec2(0, size.y), childpos + pos + size + ImVec2(0, 80)); // 下框
                                        const ImRect box_left = ImRect(childpos + pos - ImVec2(80, 0), childpos + pos + ImVec2(0, size.y)); // 左框
                                        const ImRect box_right = ImRect(childpos + pos + ImVec2(size.x, 0), childpos + pos + size + ImVec2(80, 0)); // 右框

                                        // 判断鼠标是否悬停在这些矩形区域上，并相应地更新 `esp->hovered_area` 为对应区域
                                        if (ImGui::IsMouseHoveringRect(box_top.Min, box_top.Max)) esp->hovered_area = 0; // 上区域
                                        if (ImGui::IsMouseHoveringRect(box_bottom.Min, box_bottom.Max)) esp->hovered_area = 1; // 下区域
                                        if (ImGui::IsMouseHoveringRect(box_left.Min, box_left.Max)) esp->hovered_area = 2; // 左区域
                                        if (ImGui::IsMouseHoveringRect(box_right.Min, box_right.Max)) esp->hovered_area = 3; // 右区域

                                        // 设置进度条的大小
                                        const float bar_size = 3.f;
                                        // 获取条的位置相对窗口的位置
                                        const ImVec2 box_pos = childpos + pos - ImGui::GetWindowPos();


                                        ImVec2 positions[]{
                                            ImVec2(box_pos.x, box_pos.y - 5.f - bar_size),  // 上边
                                            ImVec2(box_pos.x, box_pos.y + size.y + 5.f),  // 下边
                                            ImVec2(box_pos.x - 5.f - bar_size, box_pos.y),  // 左边
                                            ImVec2(box_pos.x + size.x + 5.f, box_pos.y),  // 右边
                                        };

                                        // 定义条的大小数组
                                        ImVec2 bar_sizes[]{
                                            ImVec2(size.x, bar_size),  // 上条
                                            ImVec2(size.x, bar_size),  // 下条
                                            ImVec2(bar_size, size.y),  // 左条
                                            ImVec2(bar_size, size.y),  // 右条
                                        };

                                        if (!tmpbar1)
                                        {
                                            esp->bar[0].position = 开关.血条位置;
                                            tmpbar1 = true;
                                        }


                                        // 根据当前位置平滑地插值到目标位置，模拟条的动画效果
                                        esp->bar[0].location.x = ImLerp(esp->bar[0].location.x, positions[esp->bar[0].position].x, ImGui::GetIO().DeltaTime * 10);
                                        esp->bar[0].location.y = ImLerp(esp->bar[0].location.y, positions[esp->bar[0].position].y, ImGui::GetIO().DeltaTime * 10);

                                        // 假设当前血量和最大血量是这样的变量
                                        float 当前血量 = 80;  // 当前血量
                                        float 最大血量 = 100.f;  // 最大血量

                                        // 计算血量填充比例
                                        float 血量比例 = 当前血量 / 最大血量;  // 比例，0到1之间

                                        // 设置条的尺寸
                                        float 填充宽度 = size.x * 血量比例;  // 横向条的填充宽度（根据血量比例）
                                        float 填充高度 = size.y * 血量比例;  // 从底部开始填充，所以是 1.0 - 血量比例

                                        // 定义血条的矩形位置（不变，依然是原始尺寸）
                                        ImRect rect = ImRect(ImGui::GetWindowPos() + esp->bar[0].location, ImGui::GetWindowPos() + esp->bar[0].location + bar_sizes[esp->bar[0].position]);

                                        //边框
                                        ImGui::GetWindowDrawList()->AddRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.6f));


                                        // 如果鼠标悬停在条上且点击了左键，并且窗口被悬停，则激活该条
                                        if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsMouseClicked(0) && ImGui::IsWindowHovered())
                                            active = true;

                                        // 如果鼠标悬停在条上并且窗口被悬停，绘制阴影和边框
                                        if (ImGui::IsMouseHoveringRect(rect.Min, rect.Max) && ImGui::IsWindowHovered())
                                        {
                                            ImGui::GetWindowDrawList()->AddShadowRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.8f), 18, ImVec2(0, 0));  // 阴影
                                            ImGui::GetWindowDrawList()->AddRect(rect.Min, rect.Max, ImGui::GetColorU32(c::accent, 0.6f));  // 边框
                                        }

                                        // 如果条被激活，绘制填充矩形并更新条的位置
                                        if (active)
                                        {
                                            ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetMousePos() - ImVec2(rect.GetWidth() / 2, rect.GetHeight() / 2), ImGui::GetMousePos() + ImVec2(rect.GetWidth() / 2, rect.GetHeight() / 2), To_ImColor(开关.玩家健康颜色)); // 填充颜色
                                            esp->bar[0].position = esp->hovered_area;  // 更新条的位置为当前悬停的区域

                                            // 如果鼠标释放，关闭条的激活状态
                                            if (ImGui::IsMouseReleased(0))
                                            {
                                                active = false;
                                            }
                                        }

                                        开关.血条位置 = esp->bar[0].position;
                                        // 如果条选中未被激活，则根据当前的类型绘制不同的健康条填充
                                        if (!active)
                                        {
                                            //健康条填充左边右边
                                            if (开关.血条位置 == position_left || 开关.血条位置 == position_right)
                                            {
                                                // 绘制分隔线
                                                float interval = rect.GetHeight() / 7;
                                                for (int i = 1; i <= 6; i++)
                                                {
                                                    ImVec2 start = ImVec2(rect.Min.x, rect.Min.y + i * interval);
                                                    ImVec2 end = ImVec2(rect.Max.x, rect.Min.y + i * interval);
                                                    ImGui::GetWindowDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);  // 绘制水平分隔线
                                                }

                                                ImRect fill_rect = ImRect(rect.Min.x, rect.Max.y - 填充高度, rect.Max.x, rect.Max.y);
                                                if (开关.玩家健康类型 == 0)
                                                    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(fill_rect.Min, fill_rect.Max, ImColor(252, 245, 222), ImColor(252, 245, 222), To_ImColor(开关.玩家健康颜色), To_ImColor(开关.玩家健康颜色)); // 渐变填充
                                                else if (开关.玩家健康类型 == 1)
                                                    ImGui::GetWindowDrawList()->AddRectFilled(fill_rect.Min, fill_rect.Max, To_ImColor(开关.玩家健康颜色));  // 单色填充
                                            }

                                            //健康条填充上边下边
                                            if (开关.血条位置 == position_top || 开关.血条位置 == position_bottom)
                                            {
                                                // 绘制分隔线
                                                float interval = rect.GetWidth() / 7;
                                                for (int i = 1; i <= 6; i++)
                                                {
                                                    ImVec2 start = ImVec2(rect.Min.x + i * interval, rect.Min.y);
                                                    ImVec2 end = ImVec2(rect.Min.x + i * interval, rect.Max.y);
                                                    ImGui::GetWindowDrawList()->AddLine(start, end, IM_COL32(0, 0, 0, 255), 1.0f);  // 绘制垂直分隔线
                                                }
                                                ImRect fill_rect = ImRect(rect.Min, rect.Min + ImVec2(填充宽度, rect.GetHeight())); // 横向填充
                                                if (开关.玩家健康类型 == 0)
                                                    ImGui::GetWindowDrawList()->AddRectFilledMultiColor(fill_rect.Min, fill_rect.Max, To_ImColor(开关.玩家健康颜色), ImColor(252, 245, 222), ImColor(252, 245, 222), To_ImColor(开关.玩家健康颜色));  // 渐变填充
                                                else if (开关.玩家健康类型 == 1)
                                                    ImGui::GetWindowDrawList()->AddRectFilled(fill_rect.Min, fill_rect.Max, To_ImColor(开关.玩家健康颜色));  // 单色填充
                                            }

                                        }
                                    }

                                }

                            }

                            ImGui::EndChild(true);
                        }
                        if (esptab == 1)
                        {
                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"显示", ImVec2(305, 0));
                                {
                                    ImGui::Pickerbox(u8"显示方框", &开关.老大方框, 开关.老大方框颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示射线", &开关.老大射线, 开关.老大射线颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示骨骼", &开关.老大骨骼, 开关.老大骨骼颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头部", &开关.老大头部, 开关.老大头部颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示距离", &开关.老大距离, 开关.老大距离颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示名稱", &开关.老大名称, 开关.老大名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示健康", &开关.老大健康, 开关.老大健康颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头甲", &开关.老大头甲, 开关.老大名称颜色, picker_flags);
                                    悬浮提示(u8"头甲等级未达到4级以上自动不显示");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"数值", ImVec2(305, 0));
                                {
                                    ImGui::SliderFloat(u8"透视距离", &开关.老大显示距离, 0, 800, "%.0f");
                                    ImGui::SliderFloat(u8"文本大小", &开关.老大文本大小, 0, 20, "%.0f");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                        }
                        if (esptab == 2)
                        {
                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"显示", ImVec2(305, 0));
                                {
                                    ImGui::Pickerbox(u8"显示方框", &开关.人机方框, 开关.人机方框颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示射线", &开关.人机射线, 开关.人机射线颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示骨骼", &开关.人机骨骼, 开关.人机骨骼颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头部", &开关.人机头部, 开关.人机头部颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示距离", &开关.人机距离, 开关.人机距离颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示名稱", &开关.人机名称, 开关.人机名称颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示健康", &开关.人机健康, 开关.人机健康颜色, picker_flags);
                                    ImGui::Pickerbox(u8"显示头甲", &开关.人机头甲, 开关.人机名称颜色, picker_flags);
                                    悬浮提示(u8"头甲等级未达到4级以上自动不显示");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"数值", ImVec2(305, 0));
                                {
                                    ImGui::SliderFloat(u8"透视距离", &开关.人机显示距离, 0, 800, "%.0f");
                                    ImGui::SliderFloat(u8"文本大小", &开关.人机文本大小, 0, 20, "%.0f");
                                    ImGui::Checkbox(u8"智能过滤", &开关.人机智能过滤);
                                    悬浮提示(u8"该选项为人机智能过滤,不会显示能与你发生交互的人机");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                        }
                        if (esptab == 3)
                        {

                            static int subtab = 0;
                            const char* gun_types[] = { u8"收集物", u8"尸体盒子", u8"容器盒子" };

                            for (int i = 0; i < 3; ++i)
                            {
                                // 创建每个tab，subtab根据当前循环的index判断
                                if (ImGui::Tab_child(subtab == i, gun_types[i], ImVec2(125, 20), 15, 0))
                                {
                                    subtab = i;
                                }
                                if (i < 2) ImGui::SameLine(); // 每个tab之间保持同样的间隔
                            }

                            if (subtab == 0)
                            {
                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"物品", ImVec2(225, 0));
                                    {
                                        ImGui::Checkbox(u8"物品名稱", &开关.物品名称);
                                        ImGui::Checkbox(u8"物品图片", &开关.物品图片);
                                        ImGui::Checkbox(u8"物品距离", &开关.物品距离);
                                        ImGui::Checkbox(u8"物品价值", &开关.物品价值);
                                        ImGui::Pickerbox(u8"一级物品", &开关.一级物品, 开关.一级物品颜色, picker_flags);
                                        ImGui::Pickerbox(u8"二级物品", &开关.二级物品, 开关.二级物品颜色, picker_flags);
                                        ImGui::Pickerbox(u8"三级物品", &开关.三级物品, 开关.三级物品颜色, picker_flags);
                                        ImGui::Pickerbox(u8"四级物品", &开关.四级物品, 开关.四级物品颜色, picker_flags);
                                        ImGui::Pickerbox(u8"五级物品", &开关.五级物品, 开关.五级物品颜色, picker_flags);
                                        ImGui::Pickerbox(u8"六级物品", &开关.六级物品, 开关.六级物品颜色, picker_flags);

                                        ImGui::SliderFloat(u8"价格过滤(单位:w)", &开关.物品价格过滤, 0, 50, "%.0f");
                                        ImGui::SliderFloat(u8"透视距离", &开关.物品显示距离, 0, 300, "%.0f");
                                        ImGui::SliderFloat(u8"文本大小", &开关.物品文本大小, 0, 20, "%.0f");
                                        ImGui::SliderFloat(u8"图片大小", &开关.图片大小比例, 0, 10, "%.3f");

                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();

                                ImGui::SameLine();
                                ImGui::BeginGroup();
                                {

                                    ImGui::CustomBeginChild(u8"高价值物资表", ImVec2(225, 0));
                                    {
                                        ImGui::Checkbox(u8"高价值物资表", &开关.高价值物资表);
                                        ImGui::SliderFloat(u8"大小比例", &开关.大小比例, 0, 10, "%.3f");

                                        ImGui::SliderFloat(u8"列表左边", &开关.列表左边, 0, GameCamera.ScreenSize.X, "%.0f");
                                        ImGui::SliderFloat(u8"列表顶边", &开关.列表顶边, 0, GameCamera.ScreenSize.Y, "%.0f");
                                        ImGui::SliderFloat(u8"价格过滤(单位:w)", &开关.高价值物资表价格过滤, 0, 50, "%.0f");
                                        ImGui::SliderInt(u8"显示数量", &开关.高价值物资表数量过滤, 0, 50);

                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();
                            }

                            if (subtab == 1)
                            {

                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"尸体", ImVec2(225, 0));
                                    {
                                        ImGui::Pickerbox(u8"玩家尸体", &开关.玩家尸体, 开关.玩家尸体颜色, picker_flags);
                                        ImGui::Pickerbox(u8"人机尸体", &开关.人机尸体, 开关.人机尸体颜色, picker_flags);
                                        ImGui::Pickerbox(u8"BOSS尸体", &开关.老大尸体, 开关.老大尸体颜色, picker_flags);

                                        ImGui::Checkbox(u8"尸体名称", &开关.尸体名称);
                                        ImGui::Checkbox(u8"尸体距离", &开关.尸体距离);

                                        ImGui::SliderFloat(u8"透视距离", &开关.尸体显示距离, 0, 300, "%.0f");
                                        ImGui::SliderFloat(u8"文本大小", &开关.尸体文本大小, 0, 20, "%.0f");
                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();

                                ImGui::SameLine();
                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"盒内", ImVec2(225, 0));
                                    {
                                        ImGui::Checkbox(u8"盒内物品", &开关.盒内物品);
                                        ImGui::Checkbox(u8"列表式呈现", &开关.盒内列表式呈现);
                                        悬浮提示(u8"会以列表形式显示在屏幕上");
                                        ImGui::Checkbox(u8"绘制式呈现", &开关.盒内绘制式呈现);
                                        悬浮提示(u8"会以绘制形式显示在盒子上");

                                        ImGui::SliderFloat(u8"价格过滤(单位:w)", &开关.盒内过滤价格, 0, 10, "%.0f");
                                        ImGui::SliderFloat(u8"盒内距离", &开关.盒内显示距离, 0, 300, "%.0f");
                                        if (开关.盒内列表式呈现)
                                        {
                                            ImGui::SliderFloat(u8"大小比例", &开关.盒内列表大小比例, 0, 10, "%.3f");
                                            ImGui::SliderFloat(u8"列表左边", &开关.盒内列表左边, 0, GameCamera.ScreenSize.X, "%.0f");
                                            ImGui::SliderFloat(u8"列表顶边", &开关.盒内列表顶边, 0, GameCamera.ScreenSize.Y, "%.0f");
                                        }
                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();
                            }

                            //ImGui::SameLine();
                            if (subtab == 2)
                            {
                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"容器筛选(右键可调色)", ImVec2(480, 0));
                                    {
                                        static bool checkbox[15];
                                        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10, -10));
                                        static float sp = 0.0f;
                                        ImVec2 mousePos = ImGui::GetMousePos();

                                        ImGui::SetCursorPosX(85);
                                        ImGui::Hive_Checkbox(D快递箱, u8"快递箱", &开关.快递箱, 开关.快递箱颜色,ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"快递箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D医疗包, u8"医疗包", &开关.医疗包, 开关.医疗包颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"医疗包").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D收纳盒, u8"收纳盒", &开关.收纳盒, 开关.收纳盒颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"收纳盒").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D电脑机箱, u8"电脑机箱", &开关.电脑机箱, 开关.电脑机箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"电脑机箱").x, mousePos.y - 40));

                                        ImGui::SetCursorPosX(45);
                                        ImGui::Hive_Checkbox(D垃圾箱, u8"垃圾箱", &开关.垃圾箱, 开关.垃圾箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"垃圾箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D抽屉柜, u8"抽屉柜", &开关.抽屉柜, 开关.抽屉柜颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"抽屉柜").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D一件衣服, u8"一件衣服", &开关.一件衣服, 开关.一件衣服颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"一件衣服").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D保险箱, u8"保险箱", &开关.保险箱, 开关.保险箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"保险箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D大武器箱, u8"大武器箱", &开关.大武器箱, 开关.大武器箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"大武器箱").x, mousePos.y - 40));

                                        ImGui::SetCursorPosX(0);
                                        ImGui::Hive_Checkbox(D旅行包, u8"旅行包", &开关.旅行包, 开关.旅行包颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"旅行包").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D鸟窝, u8"鸟窝", &开关.鸟窝, 开关.鸟窝颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"鸟窝").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D弹药箱, u8"弹药箱", &开关.弹药箱, 开关.弹药箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"弹药箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D高级旅行箱, u8"高级旅行箱", &开关.高级旅行箱, 开关.高级旅行箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"高级旅行箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D工具柜, u8"工具柜", &开关.工具柜, 开关.工具柜颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"工具柜").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D服务器, u8"服务器", &开关.服务器, 开关.服务器颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"服务器").x, mousePos.y - 40));

                                        ImGui::SetCursorPosX(45);
                                        ImGui::Hive_Checkbox(D手提箱, u8"手提箱", &开关.手提箱, 开关.手提箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"手提箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D医疗物资堆, u8"医疗物资堆", &开关.医疗物资堆, 开关.医疗物资堆颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"医疗物资堆").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D航空储物箱, u8"航空储物箱", &开关.航空储物箱, 开关.航空储物箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"航空储物箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D藏匿物, u8"藏匿物", &开关.藏匿物, 开关.藏匿物颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"藏匿物").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D野外物资箱, u8"野外物资箱", &开关.野外物资箱, 开关.野外物资箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"野外物资箱").x, mousePos.y - 40));

                                        ImGui::SetCursorPosX(85);
                                        ImGui::Hive_Checkbox(D小保险箱, u8"小保险箱", &开关.小保险箱, 开关.小保险箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"小保险箱").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D登山包, u8"登山包", &开关.登山包, 开关.登山包颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"登山包").x, mousePos.y - 40));
                                        ImGui::SameLine(0, sp);
                                        ImGui::Hive_Checkbox(D高级储物箱, u8"高级储物箱", &开关.高级储物箱, 开关.高级储物箱颜色, ImVec2(80, 80), 40, mousePos, ImVec2(mousePos.x - CalcTextSize(u8"高级储物箱").x, mousePos.y - 40));

                                        ImGui::PopStyleVar();
                                        ImGui::Checkbox(u8"全选", &开关.容器全选);

                                        if (开关.容器全选)
                                        {
                                            开关.快递箱 = true;
                                            开关.医疗包 = true;
                                            开关.收纳盒 = true;
                                            开关.电脑机箱 = true;
                                            开关.垃圾箱 = true;
                                            开关.抽屉柜 = true;
                                            开关.一件衣服 = true;
                                            开关.保险箱 = true;
                                            开关.大武器箱 = true;
                                            开关.旅行包 = true;
                                            开关.鸟窝 = true;
                                            开关.弹药箱 = true;
                                            开关.高级旅行箱 = true;
                                            开关.工具柜 = true;
                                            开关.服务器 = true;
                                            开关.手提箱 = true;
                                            开关.医疗物资堆 = true;
                                            开关.航空储物箱 = true;
                                            开关.藏匿物 = true;
                                            开关.野外物资箱 = true;
                                            开关.小保险箱 = true;
                                            开关.登山包 = true;
                                            开关.高级储物箱 = true;
                                        }
                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();

                                ImGui::SameLine();
                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"容器细节调整", ImVec2(220, 0));
                                    {
                                        ImGui::Checkbox(u8"容器图片", &开关.容器图片);
                                        ImGui::Checkbox(u8"容器名稱", &开关.容器名称);
                                        ImGui::Checkbox(u8"容器距离", &开关.容器距离);
                                        ImGui::Checkbox(u8"忽略开启", &开关.容器忽略开启);
                                        if (ImGui::ColorEdit4(u8"已开容器颜色", (float*)开关.已开容器颜色, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview));
                                        ImGui::SliderFloat(u8"透视距离", &开关.容器显示距离, 0, 200, "%.0f");
                                        ImGui::SliderFloat(u8"文本大小", &开关.容器文本大小, 0, 20, "%.0f");

                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();


                                ImGui::SameLine();
                                ImGui::BeginGroup();
                                {
                                    ImGui::CustomBeginChild(u8"容器内", ImVec2(220, 0));
                                    {
                                        ImGui::Checkbox(u8"容器内物品", &开关.容器内物品);
                                        ImGui::Checkbox(u8"列表式呈现", &开关.容器内列表式呈现);
                                        悬浮提示(u8"会以列表形式显示在屏幕上");
                                        ImGui::Checkbox(u8"绘制式呈现", &开关.容器内绘制式呈现);
                                        悬浮提示(u8"会以绘制形式显示在容器上");

                                        ImGui::SliderFloat(u8"价格过滤(单位:w)", &开关.容器内价格过滤, 0, 50, "%.0f");
                                        ImGui::SliderFloat(u8"容器内距离", &开关.容器内显示距离, 0, 300, "%.0f");

                                        if (开关.容器内列表式呈现)
                                        {
                                            ImGui::SliderFloat(u8"大小比例", &开关.容器内列表大小比例, 0, 10, "%.3f");
                                            ImGui::SliderFloat(u8"列表左边", &开关.容器内列表左边, 0, GameCamera.ScreenSize.X, "%.0f");
                                            ImGui::SliderFloat(u8"列表顶边", &开关.容器内列表顶边, 0, GameCamera.ScreenSize.Y, "%.0f");

                                        }
                                    }
                                    ImGui::CustomEndChild();
                                }
                                ImGui::EndGroup();


                            }
                        }
                        if (esptab == 4)
                        {
                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"小雷達", ImVec2(265, 0));
                                {
                                    ImGui::Checkbox(u8"绘制雷达", &开关.绘制雷达);
                                    ImGui::Checkbox(u8"绘制人机", &开关.绘制人机雷达);

                                    ImGui::SliderFloat(u8"雷达左边", &开关.雷达左边, 0, GameCamera.ScreenSize.X, "%.0f");
                                    ImGui::SliderFloat(u8"雷达顶边", &开关.雷达顶边, 0, GameCamera.ScreenSize.Y, "%.0f");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"大地图雷达", ImVec2(265, 0));
                                {
                                    ImGui::Checkbox(u8"绘制雷达", &开关.绘制大地图雷达);
                                    ImGui::Checkbox(u8"屏蔽绘制", &开关.大地图雷达屏蔽绘制);
                                    ImGui::Checkbox(u8"显示自己", &开关.显示自己);
                                    ImGui::Checkbox(u8"显示迷雾玩家", &开关.大地图显示迷雾玩家);

                                    ImGui::SliderFloat(u8"字体大小", &开关.大地图雷达字体大小, 0, 40, "%.0f");
                                    ImGui::SliderFloat(u8"圆点大小", &开关.大地图雷达圆点大小, 0, 40, "%.0f");

                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();


                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"网页大地图雷達", ImVec2(265, 0));
                                {
                                    ImGui::InputTextEx(u8"##IP/", u8"网页雷达IP", 开关.网页雷达IP, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                    ImGui::InputTextEx(u8"##端口/", u8"网页雷达端口", 开关.网页雷达端口, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                    ImGui::SliderFloat(u8"雷达传输延迟", &开关.雷达传输延迟, 5, 100, "%.0f");
                                    悬浮提示(u8"此为网页雷达的传输延迟，调节越小传输延迟越小，越小对服务器要求更高");

                                    if (开关.网页雷达)
                                    {
                                        if (ImGui::Button_icon("d", u8"断开雷达连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35))) {
                                            开关.网页雷达 = false;
                                            Sleep(100);
                                            Radar::Disconnect();
                                            printf("网页雷达已断开\n");

                                        }

                                        if (strcmp(开关.网页雷达IP, "127.0.0.1") != 0)
                                        {
                                            ImGui::SetCursorPosX(50);
                                            ImGui::Image((void*)(intptr_t)二维码, ImVec2(165, 165));

                                            if (ImGui::Button_icon("d", u8"复制网页地址", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35))) {
                                                char url[128] = "";
                                                sprintf(url, "http://%s:%s/?version=10&ip=%s&port=%s", 开关.网页雷达IP, 开关.网页雷达端口, 开关.网页雷达IP, 开关.网页雷达端口);
                                                // 复制到剪贴板（Windows API）

                                                if (OpenClipboard(nullptr)) {
                                                    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, strlen(url) + 1);
                                                    if (hMem) {
                                                        char* pMem = (char*)GlobalLock(hMem);
                                                        strcpy(pMem, url);
                                                        GlobalUnlock(hMem);
                                                        EmptyClipboard();
                                                        SetClipboardData(CF_TEXT, hMem);
                                                        CloseClipboard();
                                                        printf("已复制到剪贴板: %s\n", url); // 调试输出
                                                    }
                                                    else {
                                                        CloseClipboard();
                                                    }
                                                }

                                            }
                                        }
                                        else
                                        {
                                            ImGui::TextColored(c::text::text, u8"检测到您可能是本地部署,如果是请点击下方\n复制网页地址粘贴到浏览器打开\n即可访问雷达(不可共享)\n\n如果您是本地部署且启用隧道试图共享给队友\n请发送隧道日志内的ip端口给您的队友");
                                            if (ImGui::Button_icon("d", u8"复制网页地址", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35))) {
                                                char url[128] = "";
                                                sprintf(url, "http://%s:%s/?version=10&ip=%s&port=%s", 开关.网页雷达IP, 开关.网页雷达端口, 开关.网页雷达IP, 开关.网页雷达端口);
                                                // 复制到剪贴板（Windows API）

                                                if (OpenClipboard(nullptr)) {
                                                    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, strlen(url) + 1);
                                                    if (hMem) {
                                                        char* pMem = (char*)GlobalLock(hMem);
                                                        strcpy(pMem, url);
                                                        GlobalUnlock(hMem);
                                                        EmptyClipboard();
                                                        SetClipboardData(CF_TEXT, hMem);
                                                        CloseClipboard();
                                                        printf("已复制到剪贴板: %s\n", url); // 调试输出
                                                    }
                                                    else {
                                                        CloseClipboard();
                                                    }
                                                }

                                            }

                                        }
                                    }
                                    else {
                                        if (ImGui::Button_icon("d", u8"连接雷达服务器", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35))) {

                                            if (Radar::Connect(开关.网页雷达IP, atoi(开关.网页雷达端口)) == 0) {
                                                开关.网页雷达 = true;
                                                printf("网页雷达已连接\n");
                                                if (strcmp(开关.网页雷达IP, "127.0.0.1") != 0)
                                                {
                                                    std::string aa = "";
                                                    aa += 开关.网页雷达IP;
                                                    aa += ":";
                                                    aa += 开关.网页雷达端口;

                                                    雷达二维码 = Radar::GenerateQRCode(aa, 开关.网页雷达IP, 开关.网页雷达端口);
                                                    Radar::SaveQRCodeToPNG(雷达二维码, "Radar.png");
                                                    LoadTextureFromFile("Radar.png", &二维码, &雷达二维码.width, &雷达二维码.height);
                                                }
                                            }
                                        }
                                    }
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                        }
                        if (esptab == 5) {

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"更多绘制", ImVec2(265, 0));
                                {
                                    ImGui::Pickerbox(u8"密码显示", &开关.密码显示, 开关.密码锁颜色, picker_flags);
                                    ImGui::Pickerbox(u8"撤离点显示", &开关.撤离点显示, 开关.撤离点颜色, picker_flags);
                                    ImGui::Pickerbox(u8"拉闸点显示", &开关.拉闸点显示, 开关.拉闸点颜色, picker_flags);
                                    ImGui::Checkbox(u8"显示准星", &开关.显示准星);
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();

                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"战斗模式", ImVec2(265, 0));
                                {
                                    ImGui::Checkbox(u8"屏蔽距离", &开关.屏蔽距离);
                                    ImGui::Checkbox(u8"屏蔽队伍", &开关.屏蔽队伍);
                                    ImGui::Checkbox(u8"屏蔽英雄", &开关.屏蔽英雄);
                                    ImGui::Checkbox(u8"屏蔽名称", &开关.屏蔽名称);
                                    ImGui::Checkbox(u8"屏蔽头甲", &开关.屏蔽头甲);
                                    ImGui::Checkbox(u8"屏蔽手持", &开关.屏蔽手持);
                                    ImGui::Checkbox(u8"屏蔽人机", &开关.屏蔽人机);
                                    ImGui::Checkbox(u8"屏蔽BOSS", &开关.屏蔽老大);
                                    ImGui::Checkbox(u8"屏蔽高资表", &开关.屏蔽高价值物资表);

                                    

                                    ImGui::SliderFloat(u8"完整信息距离", &开关.完整信息距离, 0, 600, "%.0f");

                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                        }
                    }
                    ImGui::EndChild();

                }
                else if (active_tab == 1)
                {
                    GetBackgroundDrawList()->AddRectFilled(pos + ImVec2(190, 40), pos + ImVec2(191, region.y - 70), ImGui::GetColorU32(c::bg::outline), c::bg::rounding);

                    ImGui::SetCursorPos(ImVec2(0, 180 - (anim * 120)));

                    ImGui::BeginGroup();
                    static int aimtab = 0;
                    if (ImGui::SubTabs2(aimtab == 0, u8"主要配置", ImVec2(190, 40))) aimtab = 0;
                    if (ImGui::SubTabs2(aimtab == 1, u8"自瞄配置", ImVec2(190, 40))) aimtab = 1;
                    if (ImGui::SubTabs2(aimtab == 2, u8"扳机配置", ImVec2(190, 40))) aimtab = 2;
                    if (ImGui::SubTabs2(aimtab == 3, u8"压枪配置", ImVec2(190, 40))) aimtab = 3;

                    ImGui::EndGroup();

                    ImGui::SetCursorPos(ImVec2(region.x - (tab_alpha * region.x - 205), 180 - (anim * 120)));

                    ImGui::BeginChild(false, "Child", "o", ImVec2(955, 570));
                    {
                        if (aimtab == 0)
                        {
                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"硬件", ImVec2(380, 0));
                                {
                                    static int subtab = 0;

                                    if (ImGui::Tab_child(subtab == 0, "KmBox-NET", ImVec2(110, 35), 15, 0)) subtab = 0;
                                    ImGui::SameLine();
                                    if (ImGui::Tab_child(subtab == 1, "KmBox-Bpro", ImVec2(110, 35), 15, 3)) subtab = 1;
                                    ImGui::SameLine();
                                    if (ImGui::Tab_child(subtab == 2, u8"其他盒子", ImVec2(110, 35), 15, 3)) subtab = 2;

                                    if (subtab == 0)
                                    {
                                        ImGui::InputTextEx("##IP/", u8"在此处输入您的IP", 开关.IP, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                        ImGui::InputTextEx("##Port/", u8"在此处输入您的PORT", 开关.Port, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                        ImGui::InputTextEx("##UUID/", u8"在此处输入您的UUID", 开关.UUID, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                        if (KmBoxNet状态)
                                        {
                                            ImGui::BeginDisabled();
                                            ImGui::Button_icon("d", u8"已连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35));
                                            ImGui::EndDisabled();

                                            if (ImGui::Button_icon("d", u8"移动测试", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                Move(100, 100);
                                                ImGui::InsertNotification({ ImGuiToastType_Error, 3500, u8"已执行移动测试,请观察主机鼠标是否移动" });
                                            }

                                            ImGui::Checkbox(u8"自动连接NET盒子", &开关.自动连接Net);
                                        }
                                        else {

                                            if (ImGui::Button_icon("d", u8"连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                if (ping(开关.IP)) {
                                                    int result = kmNet_init(开关.IP, 开关.Port, 开关.UUID);
                                                    if (result != 0) {
                                                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-NET连接失败!" });
                                                        KmBoxNet状态 = false;
                                                    }
                                                    else {
                                                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-NET连接成功!" });
                                                        KmBoxNet状态 = true;
                                                    }
                                                }
                                                else {

                                                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-NET连接失败!! 请检查副机是否能与盒子通信 或者参数是否填写正确" });
                                                    KmBoxNet状态 = false;
                                                }
                                            }
                                            ImGui::TextColored(c::text::text, u8"测试移动/请连接之后再尝试");
                                        }
                                    }

                                    if (subtab == 1)
                                    {
                                        if (KmBoxBPro状态)
                                        {
                                            ImGui::SliderFloat(u8"Bpro调用速率", &开关.Bpro延迟, 0, 30, "%.0f");
                                            悬浮提示(u8"用于调节Bpro盒子调用速度，太小会导致盒子死机");


                                            ImGui::BeginDisabled();
                                            ImGui::Button_icon("d", u8"已连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35));
                                            ImGui::EndDisabled();

                                            if (ImGui::Button_icon("d", u8"移动测试", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                Move(100, 100);
                                                ImGui::InsertNotification({ ImGuiToastType_Error, 3500, u8"已执行移动测试,请观察主机鼠标是否移动" });
                                            }

                                            ImGui::Checkbox(u8"自动连接B+盒子", &开关.自动连接bpro);
                                        }
                                        else
                                        {
                                            ImGui::InputTextEx("##波特/", u8"在此输入波特率", 开关.波特率, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                            if (ImGui::Button_icon("d", u8"连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::string deviceStr = scan_devices("-SERIAL");  // 将 const char* 转换为 std::string
                                                if (deviceStr != "")
                                                {
                                                    std::string numberPart = deviceStr.substr(3);  // 从第四个字符开始截取到字符串末尾
                                                    int deviceNumber = std::stoi(numberPart);

                                                    if (!KmBox::Init(deviceNumber, atoi(开关.波特率))) {
                                                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接失败!" });
                                                        KmBoxBPro状态 = false;
                                                    }
                                                    else {
                                                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接成功!" });
                                                        KmBoxBPro状态 = true;
                                                    }
                                                }
                                                else
                                                {
                                                    ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro找不到指定设备，请联系管理员" });
                                                }

                                            }

                                            ImGui::TextColored(c::text::text, u8"测试移动/请连接之后再尝试");
                                        }

                                        

                                    }

                                    if (subtab == 2)
                                    {
                                        if (KmBoxBPro状态)
                                        {
                                            ImGui::BeginDisabled();
                                            ImGui::Button_icon("d", u8"已连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35));
                                            ImGui::EndDisabled();

                                            if (ImGui::Button_icon("d", u8"移动测试", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                Move(100, 100);
                                                ImGui::InsertNotification({ ImGuiToastType_Error, 3500, u8"已执行移动测试,请观察主机鼠标是否移动" });
                                            }

                                            //ImGui::Checkbox(u8"自动连接B+盒子", &开关.自动连接bpro);
                                        }
                                        else
                                        {

                                            std::vector<std::string> comPorts = list_com_ports(); // 获取串口列表
                                            if (comPorts.empty()) {
                                                ImGui::Text("No COM ports found."); // 如果没有找到串口，显示提示信息
                                            }
                                            else {

                                                std::vector<const char*> portNames;
                                                for (const std::string& port : comPorts) {
                                                    portNames.push_back(port.c_str());
                                                }

                                                ImGui::InputTextEx("##波特/", u8"在此输入波特率", 开关.波特率, 64, ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 30), ImGuiInputTextFlags_NoLabel);
                                                // 创建 Combo
                                                if (ImGui::Combo("Select COM Port", &开关.COM, portNames.data(), portNames.size())) {
                                                }

                                                std::string selectedPort = comPorts[开关.COM];
                                                if (ImGui::Button_icon("d", u8"连接", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                                {
                                                    if (selectedPort != "")
                                                    {
                                                        std::string numberPart = selectedPort.substr(3);  // 从第四个字符开始截取到字符串末尾
                                                        int deviceNumber = std::stoi(numberPart);

                                                        if (!KmBox::Init(deviceNumber, atoi(开关.波特率))) {
                                                            ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接失败!" });
                                                            KmBoxBPro状态 = false;
                                                        }
                                                        else {
                                                            ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro连接成功!" });
                                                            KmBoxBPro状态 = true;
                                                        }
                                                    }
                                                    else
                                                    {
                                                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"KmBox-Bpro找不到指定设备，请联系管理员" });
                                                    }

                                                }

                                                ImGui::TextColored(c::text::text, u8"测试移动/请连接之后再尝试");
                                            }
                                        }
                                    }

                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();

                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"掩体漏打专用模型", ImVec2(225, 0));
                            {
                                if (!开关.离线模型)
                                {
                                    ImGui::Checkbox(u8"在线模型(半成品)", &开关.在线模型);
                                    悬浮提示(u8"不太推荐使用,因为只适用于小部分用户,而且bug比较多\n基于读取游戏数据的实时模型\n非常吃副机性能以及板子速度\n如开启后出现掉帧卡顿以及\n一系列BUG说明您不适合使用");
                                }

                                if (!开关.在线模型)
                                {
                                    ImGui::Checkbox(u8"离线模型", &开关.离线模型);
                                    悬浮提示(u8"基于读取辅助目录下已下载好的缓存模型文件\n对低配用户非常友好，模型精度也很高,\n想不出现BUG的尽量使用离线模型");
                                }

                                if (开关.在线模型)
                                {
                                    ImGui::TextColored(c::text::text, u8"已使用在线模型\n如果切换地图\n落地可能会加载慢\n属于正常现象");
                                }

                                if (开关.离线模型 && !模型文件存在)
                                {
                                    ImGui::TextColored(c::text::text, u8"未检测到离线模型文件\n请下载后解压到辅助目录下\n再重新打开辅助");

                                    if (ImGui::Button_icon("d", u8"下载离线模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                    {
                                        OpenBrowser("https://pan.ffsup.com/s/B9os9?path=%2F");
                                    }
                                }
                                else if (开关.离线模型 && 模型文件存在)
                                {
                                    if (!开关.离线模型手动加载)
                                    {
                                        ImGui::Checkbox(u8"自动加载", &开关.离线模型自动加载);
                                    }

                                    if (开关.离线模型自动加载)
                                    {
                                        悬浮提示(u8"全自动识别地图进行自动加载模型\n可能会在落地时卡顿十秒左右.");
                                        ImGui::TextColored(c::text::text, u8"离线模型已初始化完毕\n进入对局会自动加载");
                                    }

                                    if (!开关.离线模型自动加载)
                                    {
                                        ImGui::Checkbox(u8"手动加载", &开关.离线模型手动加载);
                                        悬浮提示(u8"需要手动在进图前加载模型\n如果不切换地图无须重复加载");
                                    }

                                    if (开关.离线模型手动加载)
                                    {
                                        if (模型加载中)
                                        {
                                            if (模型可卸载 == false)
                                            {
                                                ImGui::BeginDisabled();
                                                ImGui::Button_icon("d", u8"正在加载模型中", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35));
                                                ImGui::EndDisabled();
                                            }
                                            else
                                            {
                                                if (ImGui::Button_icon("d", u8"卸载已加载模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                                {
                                                    if (RTModel::DelModel())
                                                    {
                                                        模型可卸载 = false;
                                                        模型加载中 = false;
                                                    }
                                                }
                                            }
                                        }
                                        else
                                        {
                                            if (ImGui::Button_icon("d", u8"加载靶场模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::thread modelThread(RTModel::bachang); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }

                                            if (ImGui::Button_icon("d", u8"加载零号大坝模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                // 创建新线程加载模型
                                                std::thread modelThread(RTModel::linghaodaba); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }

                                            if (ImGui::Button_icon("d", u8"加载长弓溪谷模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::thread modelThread(RTModel::changgongxigu); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }

                                            if (ImGui::Button_icon("d", u8"加载巴克什模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::thread modelThread(RTModel::bakeshen); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }

                                            if (ImGui::Button_icon("d", u8"加载航天基地模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::thread modelThread(RTModel::hangtianjidi); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }

                                            if (ImGui::Button_icon("d", u8"加载潮汐监狱模型", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                                            {
                                                std::thread modelThread(RTModel::chaoxijianyu); // 启动加载模型的线程
                                                modelThread.detach(); // 分离线程，让它独立运行
                                                模型加载中 = true;
                                            }
                                        }
                                    }
                                }
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                        }

                        if (aimtab == 1)
                        {
                            static int subtab = 0;
                            const char* gun_types[] = { u8"步枪", u8"冲锋枪", u8"霰弹枪", u8"轻机枪", u8"射手步枪", u8"狙击步枪", u8"手抢" };

                            for (int i = 0; i < 7; ++i)
                            {
                                // 创建每个tab，subtab根据当前循环的index判断
                                if (ImGui::Tab_child(subtab == i, gun_types[i], ImVec2(125, 20), 15, 0))
                                {
                                    subtab = i;
                                }
                                if (i < 6) ImGui::SameLine(); // 每个tab之间保持同样的间隔
                            }

                            武器配置& 配置 = 武器[subtab];

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"按键", ImVec2(230, 0));
                                {
                                    ImGui::Keybind(u8"自瞄按键1", &配置.自瞄按键1);
                                    ImGui::Keybind(u8"自瞄按键2", &配置.自瞄按键2);
                                    ImGui::Keybind(u8"切换部位按键", &配置.切换部位按键);
                                    悬浮提示(u8"按下后会切换当前自瞄的优先部位");
                                    ImGui::Keybind(u8"锁头按键", &配置.锁头按键);
                                    悬浮提示(u8"按下后会强制锁定头部");
                                }
                                ImGui::CustomEndChild();

                                ImGui::CustomBeginChild(u8"其他", ImVec2(225, 0));
                                {
                                    ImGui::Checkbox(u8"判断子弹", &配置.判断子弹);
                                    悬浮提示(u8"开启后子弹为0时将不会自瞄");
                                    ImGui::Checkbox(u8"判断开镜", &配置.判断开镜);
                                    悬浮提示(u8"开启后如果没有开镜将不会自瞄");
                                    ImGui::Checkbox(u8"算法压枪", &配置.算法压枪);
                                    悬浮提示(u8"纯算法去压制枪械的后坐力");
                                    ImGui::SliderFloat(u8"算法压枪强度", &配置.算法压枪强度, 0.0, 4, "%.3f");
                                    悬浮提示(u8"用于暂时调节压枪飞头皮，压枪过压问题");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"功能", ImVec2(190, 0));
                            {
                                ImGui::Checkbox(u8"启用自瞄", &配置.启用自瞄);
                                ImGui::Checkbox(u8"绘制范围", &配置.显示范围);
                                ImGui::Checkbox(u8"动态范围", &配置.自瞄动态范围);
                                悬浮提示(u8"动态范围会随着倍镜的大小来改变自瞄范围大小");
                                ImGui::Checkbox(u8"绘制射线", &配置.自瞄射线);
                                悬浮提示(u8"从准星绘制一条线到被瞄准目标身上");
                                ImGui::Checkbox(u8"启用预判", &配置.启用预判);
                                悬浮提示(u8"锁定敌人时会有个提前量，更好的打击移动目标");
                                ImGui::Checkbox(u8"无视掩体", &配置.忽略障碍);
                                悬浮提示(u8"强行关闭掩体的一切判断，会隔墙锁人");

                                ImGui::Checkbox(u8"不锁人机", &配置.忽略人机);
                                ImGui::Checkbox(u8"不锁倒地", &配置.忽略倒地);

                                ImGui::Checkbox(u8"持续锁定", &配置.持续锁定);
                                悬浮提示(u8"开启后会持续锁定目标中途不会锁到其他目标");
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                            ImGui::SameLine();
                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"调整", ImVec2(225, 0));
                            {
                                ImGui::SliderFloat(u8"切换目标延迟", &配置.切换目标延迟, 0.0, 5000, "%.0f");
                                悬浮提示(u8"目标丢失后停顿多少毫秒后再去寻找新目标");

                                ImGui::SliderFloat(u8"自瞄範圍", &配置.自瞄范围, 0.0, GameCamera.ScreenSize.X, "%.0f");
                                ImGui::SliderFloat(u8"X軸平滑度", &配置.自瞄平滑X, 0.0, 200, "%.0f");
                                悬浮提示(u8"自瞄左右拉枪的速度，越大越快");
                                ImGui::SliderFloat(u8"Y軸平滑度", &配置.自瞄平滑Y, 0.0, 200, "%.0f");
                                悬浮提示(u8"自瞄上下拉枪的速度，越大越快");
                                ImGui::SliderFloat(u8"自瞄频率", &配置.自瞄强度, 0.0, 100, "%.0f");
                                悬浮提示(u8"如果自瞄太抖请调大,越大越平稳");
                                ImGui::SliderFloat(u8"自瞄距离", &配置.自瞄距离, 0.0, 1000, "%.0f");
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                            /*ImGui::SameLine();

                            ImGui::BeginGroup();
                            
                            ImGui::EndGroup();*/


                            ImGui::SameLine();
                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"命中框选择", ImVec2(255, 0));
                            {
                                if (配置.命中框逻辑 != 2)
                                {
                                    ImGui::Image(texture::playermoder, ImVec2(228, 409));
                                }
                                
                                const char* HitBoxtpy[] = { u8"顺序优先",u8"准星优先",u8"优先部位" };
                                ImGui::Combo(u8"命中框逻辑", &配置.命中框逻辑, HitBoxtpy, IM_ARRAYSIZE(HitBoxtpy));

                                if (配置.命中框逻辑 == 2)
                                {
                                    配置.开启优先部位 = true;
                                    const char* aimtype2[] = { u8"头",u8"胸",u8"裆",u8"膝盖" };
                                    ImGui::Combo(u8"自瞄优先部位", &配置.自瞄部位, aimtype2, IM_ARRAYSIZE(aimtype2));
                                    悬浮提示(u8"如果敌人露头会优先锁定头部，否则是锁定离准星最近部位");
                                }
                                else
                                {
                                    配置.开启优先部位 = false;
                                }

                                if (配置.命中框逻辑 == 0)
                                {
                                    ImGui::SetCursorPos(ImVec2(120, 25));
                                    ImGui::Checkbox2(u8"头部", &配置.hitbox[0]);

                                    ImGui::SetCursorPos(ImVec2(120, 70));
                                    ImGui::Checkbox2(u8"脖子", &配置.hitbox[1]);

                                    ImGui::SetCursorPos(ImVec2(120, 110));
                                    ImGui::Checkbox2(u8"胸腔", &配置.hitbox[2]);

                                    ImGui::SetCursorPos(ImVec2(120, 150));
                                    ImGui::Checkbox2(u8"胃部", &配置.hitbox[3]);

                                    ImGui::SetCursorPos(ImVec2(120, 190));
                                    ImGui::Checkbox2(u8"裆部", &配置.hitbox[4]);


                                    ImGui::SetCursorPos(ImVec2(160, 90));
                                    ImGui::Checkbox2(u8"右肩", &配置.hitbox[5]);

                                    ImGui::SetCursorPos(ImVec2(180, 140));
                                    ImGui::Checkbox2(u8"右肘", &配置.hitbox[6]);

                                    ImGui::SetCursorPos(ImVec2(210, 180));
                                    ImGui::Checkbox2(u8"右腕", &配置.hitbox[8]);

                                    ImGui::SetCursorPos(ImVec2(80, 90));
                                    ImGui::Checkbox2(u8"左肩", &配置.hitbox[9]);

                                    ImGui::SetCursorPos(ImVec2(60, 140));
                                    ImGui::Checkbox2(u8"左肘", &配置.hitbox[10]);

                                    ImGui::SetCursorPos(ImVec2(30, 180));
                                    ImGui::Checkbox2(u8"左腕", &配置.hitbox[12]);


                                    ImGui::SetCursorPos(ImVec2(145, 220));
                                    ImGui::Checkbox2(u8"右腿", &配置.hitbox[13]);

                                    ImGui::SetCursorPos(ImVec2(150, 300));
                                    ImGui::Checkbox2(u8"右膝", &配置.hitbox[14]);

                                    ImGui::SetCursorPos(ImVec2(150, 380));
                                    ImGui::Checkbox2(u8"右踝", &配置.hitbox[15]);


                                    ImGui::SetCursorPos(ImVec2(95, 220));
                                    ImGui::Checkbox2(u8"左腿", &配置.hitbox[16]);

                                    ImGui::SetCursorPos(ImVec2(90, 300));
                                    ImGui::Checkbox2(u8"左膝", &配置.hitbox[17]);

                                    ImGui::SetCursorPos(ImVec2(90, 380));
                                    ImGui::Checkbox2(u8"左踝", &配置.hitbox[18]);
                                }

                                if (配置.命中框逻辑 == 1)
                                {
                                    ImGui::SetCursorPos(ImVec2(120, 25));
                                    ImGui::Checkbox2(u8"头部", &配置.hitbox2[0]);

                                    ImGui::SetCursorPos(ImVec2(120, 70));
                                    ImGui::Checkbox2(u8"脖子", &配置.hitbox2[1]);

                                    ImGui::SetCursorPos(ImVec2(120, 110));
                                    ImGui::Checkbox2(u8"胸腔", &配置.hitbox2[2]);

                                    ImGui::SetCursorPos(ImVec2(120, 150));
                                    ImGui::Checkbox2(u8"胃部", &配置.hitbox2[3]);

                                    ImGui::SetCursorPos(ImVec2(120, 190));
                                    ImGui::Checkbox2(u8"裆部", &配置.hitbox2[4]);


                                    ImGui::SetCursorPos(ImVec2(160, 90));
                                    ImGui::Checkbox2(u8"右肩", &配置.hitbox2[5]);

                                    ImGui::SetCursorPos(ImVec2(180, 140));
                                    ImGui::Checkbox2(u8"右肘", &配置.hitbox2[6]);

                                    ImGui::SetCursorPos(ImVec2(210, 180));
                                    ImGui::Checkbox2(u8"右腕", &配置.hitbox2[8]);

                                    ImGui::SetCursorPos(ImVec2(80, 90));
                                    ImGui::Checkbox2(u8"左肩", &配置.hitbox2[9]);

                                    ImGui::SetCursorPos(ImVec2(60, 140));
                                    ImGui::Checkbox2(u8"左肘", &配置.hitbox2[10]);

                                    ImGui::SetCursorPos(ImVec2(30, 180));
                                    ImGui::Checkbox2(u8"左腕", &配置.hitbox2[12]);


                                    ImGui::SetCursorPos(ImVec2(145, 220));
                                    ImGui::Checkbox2(u8"右腿", &配置.hitbox2[13]);

                                    ImGui::SetCursorPos(ImVec2(150, 300));
                                    ImGui::Checkbox2(u8"右膝", &配置.hitbox2[14]);

                                    ImGui::SetCursorPos(ImVec2(150, 380));
                                    ImGui::Checkbox2(u8"右踝", &配置.hitbox2[15]);


                                    ImGui::SetCursorPos(ImVec2(95, 220));
                                    ImGui::Checkbox2(u8"左腿", &配置.hitbox2[16]);

                                    ImGui::SetCursorPos(ImVec2(90, 300));
                                    ImGui::Checkbox2(u8"左膝", &配置.hitbox2[17]);

                                    ImGui::SetCursorPos(ImVec2(90, 380));
                                    ImGui::Checkbox2(u8"左踝", &配置.hitbox2[18]);
                                }
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                        }

                        if (aimtab == 2)
                        {
                            static int subtab = 0;
                            const char* gun_types[] = { u8"步枪", u8"冲锋枪", u8"霰弹枪", u8"轻机枪", u8"射手步枪", u8"狙击步枪", u8"手抢" };

                            for (int i = 0; i < 7; ++i)
                            {
                                // 创建每个tab，subtab根据当前循环的index判断
                                if (ImGui::Tab_child(subtab == i, gun_types[i], ImVec2(125, 20), 15, 0))
                                {
                                    subtab = i;
                                }
                                if (i < 6) ImGui::SameLine(); // 每个tab之间保持同样的间隔
                            }

                            武器配置& 配置 = 武器[subtab];

                            ImGui::BeginGroup();
                            {
                                ImGui::CustomBeginChild(u8"按键", ImVec2(230, 0));
                                {
                                    ImGui::Keybind(u8"扳机按键1", &配置.扳机按键1);
                                    ImGui::Keybind(u8"扳机按键2", &配置.扳机按键2);
                                    ImGui::Keybind(u8"切换部位按键", &配置.扳机切换部位按键);
                                    悬浮提示(u8"按下后会切换当前扳机的优先部位");
                                    ImGui::Keybind(u8"锁头按键", &配置.扳机锁头按键);
                                    悬浮提示(u8"按下后会强制锁定头部");
                                }
                                ImGui::CustomEndChild();

                                ImGui::CustomBeginChild(u8"其他", ImVec2(225, 0));
                                {
                                    ImGui::Checkbox(u8"判断子弹", &配置.扳机判断子弹);
                                    悬浮提示(u8"开启后子弹为0时将不会扳机");
                                    ImGui::Checkbox(u8"判断开镜", &配置.扳机判断开镜);
                                    悬浮提示(u8"开启后如果没有开镜将不会扳机");
                                    ImGui::Checkbox(u8"算法压枪", &配置.扳机算法压枪);
                                    悬浮提示(u8"纯算法去压制枪械的后坐力");
                                    ImGui::SliderFloat(u8"算法压枪强度", &配置.扳机算法压枪强度, 0.0, 4, "%.3f");
                                    悬浮提示(u8"用于暂时调节压枪飞头皮，压枪过压问题");
                                }
                                ImGui::CustomEndChild();
                            }
                            ImGui::EndGroup();
                            ImGui::SameLine();

                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"功能", ImVec2(190, 0));
                            {
                                ImGui::Checkbox(u8"启用扳机", &配置.启用扳机);
                                悬浮提示(u8"单独的扳机功能，不带自瞄效果,会自动开枪");
                                ImGui::Checkbox(u8"磁性扳机", &配置.磁性扳机);
                                悬浮提示(u8"拥有自瞄效果的扳机功能");
                                ImGui::Checkbox(u8"绘制范围", &配置.扳机显示范围);
                                ImGui::Checkbox(u8"动态范围", &配置.扳机动态范围);
                                悬浮提示(u8"动态范围会随着倍镜的大小来改变扳机范围大小");
                                ImGui::Checkbox(u8"启用预判", &配置.扳机启用预判);
                                悬浮提示(u8"锁定敌人时会有个提前量，更好的打击移动目标");

                                ImGui::Checkbox(u8"不锁人机", &配置.扳机忽略人机);
                                ImGui::Checkbox(u8"不锁倒地", &配置.扳机忽略倒地);

                                ImGui::Checkbox(u8"持续锁定", &配置.扳机持续锁定);
                                悬浮提示(u8"开启后会持续锁定目标中途不会锁到其他目标");
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                            ImGui::SameLine();
                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"调整", ImVec2(225, 0));
                            {
                                ImGui::SliderFloat(u8"切换目标延迟", &配置.扳机切换目标延迟, 0.0, 5000, "%.0f");
                                悬浮提示(u8"目标丢失后停顿多少毫秒后再去寻找新目标");

                                ImGui::SliderFloat(u8"扳机範圍", &配置.扳机范围, 0.0, GameCamera.ScreenSize.X, "%.0f");
                                ImGui::SliderFloat(u8"X軸平滑度", &配置.扳机平滑X, 0.0, 200, "%.0f");
                                悬浮提示(u8"扳机左右拉枪的速度，越大越快");
                                ImGui::SliderFloat(u8"Y軸平滑度", &配置.扳机平滑Y, 0.0, 200, "%.0f");
                                悬浮提示(u8"扳机上下拉枪的速度，越大越快");
                                ImGui::SliderFloat(u8"磁扳频率", &配置.扳机强度, 0.0, 100, "%.0f");
                                悬浮提示(u8"如果磁性扳机太抖请调大,越大越平稳");

                                ImGui::SliderFloat(u8"扳机距离", &配置.扳机距离, 0.0, 1000, "%.0f");

                                ImGui::SliderFloat(u8"持续按住时间", &配置.持续按住时间, 0.0, 2000, "%.0f");
                                悬浮提示(u8"扳机开火持续按住多久才抬手的延迟");
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                            ImGui::SameLine();
                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"命中框选择", ImVec2(255, 0));
                            {
                                if (配置.扳机命中框逻辑 != 2)
                                {
                                    ImGui::Image(texture::playermoder, ImVec2(228, 409));
                                }

                                const char* HitBoxtpy[] = { u8"顺序优先",u8"准星优先",u8"优先部位" };
                                ImGui::Combo(u8"命中框逻辑", &配置.扳机命中框逻辑, HitBoxtpy, IM_ARRAYSIZE(HitBoxtpy));

                                if (配置.扳机命中框逻辑 == 2)
                                {
                                    配置.扳机开启优先部位 = true;
                                    const char* aimtype2[] = { u8"头",u8"胸",u8"裆",u8"膝盖" };
                                    ImGui::Combo(u8"扳机优先部位", &配置.扳机部位, aimtype2, IM_ARRAYSIZE(aimtype2));
                                    悬浮提示(u8"如果敌人露头会优先锁定头部，否则是锁定离准星最近部位");
                                }
                                else
                                {
                                    配置.扳机开启优先部位 = false;
                                }

                                if (配置.扳机命中框逻辑 == 0)
                                {
                                    ImGui::SetCursorPos(ImVec2(120, 25));
                                    ImGui::Checkbox2(u8"头部", &配置.扳机hitbox[0]);

                                    ImGui::SetCursorPos(ImVec2(120, 70));
                                    ImGui::Checkbox2(u8"脖子", &配置.扳机hitbox[1]);

                                    ImGui::SetCursorPos(ImVec2(120, 110));
                                    ImGui::Checkbox2(u8"胸腔", &配置.扳机hitbox[2]);

                                    ImGui::SetCursorPos(ImVec2(120, 150));
                                    ImGui::Checkbox2(u8"胃部", &配置.扳机hitbox[3]);

                                    ImGui::SetCursorPos(ImVec2(120, 190));
                                    ImGui::Checkbox2(u8"裆部", &配置.扳机hitbox[4]);


                                    ImGui::SetCursorPos(ImVec2(160, 90));
                                    ImGui::Checkbox2(u8"右肩", &配置.扳机hitbox[5]);

                                    ImGui::SetCursorPos(ImVec2(180, 140));
                                    ImGui::Checkbox2(u8"右肘", &配置.扳机hitbox[6]);

                                    ImGui::SetCursorPos(ImVec2(210, 180));
                                    ImGui::Checkbox2(u8"右腕", &配置.扳机hitbox[8]);

                                    ImGui::SetCursorPos(ImVec2(80, 90));
                                    ImGui::Checkbox2(u8"左肩", &配置.扳机hitbox[9]);

                                    ImGui::SetCursorPos(ImVec2(60, 140));
                                    ImGui::Checkbox2(u8"左肘", &配置.扳机hitbox[10]);

                                    ImGui::SetCursorPos(ImVec2(30, 180));
                                    ImGui::Checkbox2(u8"左腕", &配置.扳机hitbox[12]);


                                    ImGui::SetCursorPos(ImVec2(145, 220));
                                    ImGui::Checkbox2(u8"右腿", &配置.扳机hitbox[13]);

                                    ImGui::SetCursorPos(ImVec2(150, 300));
                                    ImGui::Checkbox2(u8"右膝", &配置.扳机hitbox[14]);

                                    ImGui::SetCursorPos(ImVec2(150, 380));
                                    ImGui::Checkbox2(u8"右踝", &配置.扳机hitbox[15]);


                                    ImGui::SetCursorPos(ImVec2(95, 220));
                                    ImGui::Checkbox2(u8"左腿", &配置.扳机hitbox[16]);

                                    ImGui::SetCursorPos(ImVec2(90, 300));
                                    ImGui::Checkbox2(u8"左膝", &配置.扳机hitbox[17]);

                                    ImGui::SetCursorPos(ImVec2(90, 380));
                                    ImGui::Checkbox2(u8"左踝", &配置.扳机hitbox[18]);
                                }

                                if (配置.扳机命中框逻辑 == 1)
                                {
                                    ImGui::SetCursorPos(ImVec2(120, 25));
                                    ImGui::Checkbox2(u8"头部", &配置.扳机hitbox2[0]);

                                    ImGui::SetCursorPos(ImVec2(120, 70));
                                    ImGui::Checkbox2(u8"脖子", &配置.扳机hitbox2[1]);

                                    ImGui::SetCursorPos(ImVec2(120, 110));
                                    ImGui::Checkbox2(u8"胸腔", &配置.扳机hitbox2[2]);

                                    ImGui::SetCursorPos(ImVec2(120, 150));
                                    ImGui::Checkbox2(u8"胃部", &配置.扳机hitbox2[3]);

                                    ImGui::SetCursorPos(ImVec2(120, 190));
                                    ImGui::Checkbox2(u8"裆部", &配置.扳机hitbox2[4]);


                                    ImGui::SetCursorPos(ImVec2(160, 90));
                                    ImGui::Checkbox2(u8"右肩", &配置.扳机hitbox2[5]);

                                    ImGui::SetCursorPos(ImVec2(180, 140));
                                    ImGui::Checkbox2(u8"右肘", &配置.扳机hitbox2[6]);

                                    ImGui::SetCursorPos(ImVec2(210, 180));
                                    ImGui::Checkbox2(u8"右腕", &配置.扳机hitbox2[8]);

                                    ImGui::SetCursorPos(ImVec2(80, 90));
                                    ImGui::Checkbox2(u8"左肩", &配置.扳机hitbox2[9]);

                                    ImGui::SetCursorPos(ImVec2(60, 140));
                                    ImGui::Checkbox2(u8"左肘", &配置.扳机hitbox2[10]);

                                    ImGui::SetCursorPos(ImVec2(30, 180));
                                    ImGui::Checkbox2(u8"左腕", &配置.扳机hitbox2[12]);


                                    ImGui::SetCursorPos(ImVec2(145, 220));
                                    ImGui::Checkbox2(u8"右腿", &配置.扳机hitbox2[13]);

                                    ImGui::SetCursorPos(ImVec2(150, 300));
                                    ImGui::Checkbox2(u8"右膝", &配置.扳机hitbox2[14]);

                                    ImGui::SetCursorPos(ImVec2(150, 380));
                                    ImGui::Checkbox2(u8"右踝", &配置.扳机hitbox2[15]);


                                    ImGui::SetCursorPos(ImVec2(95, 220));
                                    ImGui::Checkbox2(u8"左腿", &配置.扳机hitbox2[16]);

                                    ImGui::SetCursorPos(ImVec2(90, 300));
                                    ImGui::Checkbox2(u8"左膝", &配置.扳机hitbox2[17]);

                                    ImGui::SetCursorPos(ImVec2(90, 380));
                                    ImGui::Checkbox2(u8"左踝", &配置.扳机hitbox2[18]);
                                }
                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                        }

                        if (aimtab == 3)
                        {
                            ImGui::BeginGroup();
                            ImGui::CustomBeginChild(u8"功能", ImVec2(335, 0));
                            {
                                ImGui::Checkbox(u8"模拟压枪", &开关.模拟压枪);
                                悬浮提示(u8"基于自瞄盒子的单独压枪，类似宏");
                                ImGui::Checkbox(u8"调试计时", &开关.调试计时);
                                悬浮提示(u8"用于打印第二阶段延迟");

                            }
                            ImGui::CustomEndChild();
                            ImGui::EndGroup();

                            ImGui::SameLine();
                            ImGui::BeginGroup();

                            ImGui::CustomBeginChild(u8"调整", ImVec2(335, 0));
                            {
                                uint64_t menuWeaponID = 0; float menuFov = 0.0f;
                                { std::shared_lock<std::shared_mutex> _pl(PlayerLock); menuWeaponID = GData::LPlayere.WeaponID; }
                                { std::shared_lock<std::shared_mutex> _cl(CamLock); menuFov = GData::ACamera.FOV; }
                                std::string wep = u8"当前枪械为:";
                                wep += GetWeaponName(menuWeaponID);
                                wep += u8" 倍镜的FOV为:";
                                wep += std::to_string(int(menuFov));
                                ImGui::Text(wep.c_str());
                                ImGui::SliderFloat(u8"压枪X軸力度", &开关.压枪X軸力度, 0.0, 100, "%.0f");
                                ImGui::SliderFloat(u8"压枪Y軸力度", &开关.压枪Y軸力度, 0.0, 100, "%.0f");
                                ImGui::SliderFloat(u8"第二阶段延迟", &开关.第二阶段延迟, 0.0, 100, "%.0f");
                                ImGui::SliderFloat(u8"第二阶段X軸力度", &开关.第二阶段X軸力度, 0.0, 100, "%.0f");
                                ImGui::SliderFloat(u8"第二阶段Y軸力度", &开关.第二阶段Y軸力度, 0.0, 100, "%.0f");
                                if (ImGui::Button_icon("b", u8"保存当前武器设置", ImVec2(GetContentRegionMax().x - spacing.x, 35)))
                                {
                                    WeaponConfig currentConfig{};
                                    { std::shared_lock<std::shared_mutex> _pl(PlayerLock); currentConfig.WeaponID = GData::LPlayere.WeaponID; }
                                    { std::shared_lock<std::shared_mutex> _cl(CamLock); currentConfig.FOV = int(GData::ACamera.FOV); }
                                    currentConfig.XAxisStrength = 开关.压枪X軸力度;
                                    currentConfig.YAxisStrength = 开关.压枪Y軸力度;
                                    currentConfig.SecondStageDelay = 开关.第二阶段延迟;
                                    currentConfig.SecondStageXAxisStrength = 开关.第二阶段X軸力度;
                                    currentConfig.SecondStageYAxisStrength = 开关.第二阶段Y軸力度;
                                    SaveWeaponConfig("weapon_configs.txt", currentConfig);
                                }
                            }

                            ImGui::CustomEndChild();
                            ImGui::EndGroup();
                        }

                    }
                    ImGui::EndChild();
                }
                else if (active_tab == 2)
                {

                    ImGui::SetCursorPos(ImVec2(40, 180 - (anim * 120)));

                    ImGui::BeginGroup();
                    ImGui::CustomBeginChild(u8"按键", ImVec2(225, 0));
                    {
                        ImGui::Keybind(u8"菜单按键", &开关.菜单按键);
                        ImGui::Keybind(u8"战斗按键", &开关.战斗按鍵);
                        ImGui::Keybind(u8"退出按键", &开关.退出按键);
                    }
                    ImGui::CustomEndChild();
                    ImGui::EndGroup();

                    ImGui::SameLine();

                    ImGui::BeginGroup();
                    {
                        ImGui::CustomBeginChild(u8"设置", ImVec2(225, 0));
                        {
                            ImGui::Checkbox(u8"国际服", &开关.国际服);

                            ImGui::Checkbox(u8"台服", &开关.台服);


                            ImGui::Checkbox(u8"融合器", &开关.融合器模式);
                            ImGui::Checkbox(u8"垂直同步", &开关.垂直同步);

                            ImGui::SliderFloat(u8"信息左边", &开关.信息显示左边, -1, GameCamera.ScreenSize.X, "%.0f");
                            ImGui::SliderFloat(u8"信息顶边", &开关.信息显示顶边, 0, GameCamera.ScreenSize.Y, "%.0f");
                            ImGui::SliderFloat(u8"信息字体大小", &开关.信息字体大小, 0, 100, "%.0f");

                            if (ImGui::Button_icon("d", u8"换号重连", ImVec2(ImGui::GetContentRegionMax().x - style->WindowPadding.x, 35)))
                            {
                                static const char* Process = "DeltaForceClient-Win64-Shipping.exe";
                                mem::ReconnectProcess(Process);
                                ClearFnameCache();
                            }
                            悬浮提示(u8"换号需要等到大厅后按下该按按钮才有效果");
                        }
                        ImGui::CustomEndChild();

                    }
                    ImGui::EndGroup();

                    ImGui::SameLine();

                    ImGui::BeginGroup();
                    {
                        ImGui::CustomBeginChild(u8"字体设置", ImVec2(225, 0));
                        {
                            ImGui::SliderFloat(u8"字体描边粗细", &开关.字体描边粗细, 0.0, 5, "%.0f");
                            if (ImGui::ColorEdit4(u8"字体描边颜色", (float*)开关.字体描边颜色, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_AlphaBar | ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_AlphaPreview));
                            ImGui::Checkbox(u8"使用自定义字体", &开关.自定义字体);
                            悬浮提示(u8"自定义字体不能是中文命名\n比如你微软雅黑.ttf\n你要重命名1234.ttf\n abcd.ttf,qwer.ttf以此类推\n");
                            if (开关.自定义字体)
                            {
                                std::vector<const char*> fontFileNames;
                                for (const std::string& font : zdyfonts) {
                                    fontFileNames.push_back(font.c_str());  // 将 std::string 转换为 const char* 并添加到数组中
                                }
                                ImGui::Combo(u8"字体列表", &开关.字体序号, fontFileNames.data(), zdyfonts.size());
                                font::calibri_bold_hint = font::calibri_zdyfonts[开关.字体序号];
                            }
                            else
                            {
                                font::calibri_bold_hint = font::calibri_bold_hint2;
                            }
                        }
                        ImGui::CustomEndChild();
                    }
                    ImGui::EndGroup();

                    ImGui::SetCursorPos(ImVec2(40 + 430 + 100, 500));
                    if (ImGui::Button_icon("a", u8"存储配置", ImVec2(120, 35)))
                    {
                        开关.顶部启用合并 = esp->merge_top_enabled;
                        开关.底部启用合并 = esp->merge_bottom_enabled;
                        开关.顶部合并数量 = esp->merge_top_count;
                        开关.底部合并数量 = esp->merge_bottom_count;
                        esp->Sava("Draw.json");
                        SaveConfig(开关, "Config.ini");
                        SaveWeaponConfig(武器, "WeaponConfig.ini");
                        ImGui::InsertNotification({ ImGuiToastType_Error, 5500, u8"存储配置成功!" });
                    }
                }
            }
            ImGui::PopStyleVar();
        }
        ImGui::End();

        ImGui::RenderNotifications();
    }

    std::string FPS;
    FPS += u8"当前每秒FPS值:";
    FPS += std::to_string(int(ImGui::GetIO().Framerate));

    std::string 显示隐藏;
    显示隐藏 += keys2[开关.菜单按键];
    显示隐藏 += u8" 显示/隐藏  ";

    显示隐藏 += keys2[开关.退出按键];
    显示隐藏 += u8" 退出辅助";

    std::string 当前对局 = "";
    当前对局 += u8"当前游玩地图: ";
    当前对局 += 开关.当前地图.get();

    std::string 加密状态;
    加密状态 += u8"账号加密状态: ";
    {
        // [加密状态修复] 按实际解密路径显示：2=加密坐标 1=明文坐标 0=未知(回退旧判定)
        const int _es = GameCoordinates::CoordEncryptionState();
        const bool _enc = (_es == 2) || (_es == 0 && 开关.已加密);
        加密状态 += _enc ? u8"已加密 " : u8"未加密 ";
    }

    std::vector<std::string> 信息行;
    信息行.push_back(FPS);
    信息行.push_back(显示隐藏);
    信息行.push_back(当前对局);
    信息行.push_back(加密状态);

    if (开关.武器.命中框逻辑 == 2)
    {
        std::string 自瞄部位 = "";
        自瞄部位 += keys2[开关.武器.切换部位按键];
        自瞄部位 += u8" 切换优先部位 ：";

        if (开关.武器.自瞄部位 == 0)
        {
            自瞄部位 += u8"头";
        }
        if (开关.武器.自瞄部位 == 1)
        {
            自瞄部位 += u8"胸";
        }
        if (开关.武器.自瞄部位 == 2)
        {
            自瞄部位 += u8"裆";
        }
        if (开关.武器.自瞄部位 == 3)
        {
            自瞄部位 += u8"膝盖";
        }
        信息行.push_back(自瞄部位);
    }
    if (开关.武器.扳机命中框逻辑 == 2)
    {
        std::string 扳机部位 = "";
        扳机部位 += keys2[开关.武器.扳机切换部位按键];
        扳机部位 += u8" 切换扳机部位 ：";

        if (开关.武器.扳机部位 == 0)
        {
            扳机部位 += u8"头";
        }
        if (开关.武器.扳机部位 == 1)
        {
            扳机部位 += u8"胸";
        }
        if (开关.武器.扳机部位 == 2)
        {
            扳机部位 += u8"裆";
        }
        if (开关.武器.扳机部位 == 3)
        {
            扳机部位 += u8"膝盖";
        }
        信息行.push_back(扳机部位);
    }

    const float 信息字体大小 = 开关.信息字体大小;
    const float 信息顶边 = 开关.信息显示顶边;
    float 信息左边 = 开关.信息显示左边;
    if (信息左边 < 0.0f)
    {
        // Default: align the whole info block to the top-right corner.
        float 最宽行 = 0.0f;
        for (const auto& 行 : 信息行)
        {
            const float 宽 = font::calibri_bold_hint
                ? font::calibri_bold_hint->CalcTextSizeA(信息字体大小, 100000.0f, 0.0f, 行.c_str()).x
                : ImGui::CalcTextSize(行.c_str()).x;
            if (宽 > 最宽行) 最宽行 = 宽;
        }
        const float 右边距 = 10.0f;
        信息左边 = GameCamera.ScreenSize.X - 最宽行 - 右边距;
        if (信息左边 < 0.0f) 信息左边 = 0.0f;
    }
    auto* 信息绘制列表 = ImGui::GetForegroundDrawList();
    for (std::size_t i = 0; i < 信息行.size(); ++i)
    {
        信息绘制列表->AddText(font::calibri_bold_hint, 信息字体大小,
            { 信息左边, 信息顶边 + (信息字体大小 + 3.0f) * static_cast<float>(i) },
            ImColor{ 255,255,255 }, 信息行[i].c_str());
    }

    if (!开关.战斗模式)
    {
        std::string a = "";
        a += u8"战斗模式中";
        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 18);
        绘制字体描边(18, px - (Size.x / 2), 100, ImColor{ 0,168,255 }, a.c_str());
    }

   /* if (KmBoxNet状态 == true && 关闭曲线 == false)
    {
        kmNet_Trace(0, 0);
        关闭曲线 = true;
    }*/

    Draw();
}
