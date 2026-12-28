#pragma once
#include <array>
#include <string>
#include <vector>
#include "../Imguibase/imguibase.h"

// 九个武器槽共享同一配置结构；索引对应用户在菜单中维护的槽位。
extern std::array<武器配置, 9> 武器;

// Menu 只负责本地 ImGui 配置界面和页面切换，不直接读取游戏内存。
// 界面写入的开关和配置由采集、绘制及控制线程分别消费。
void Menu();

// 修正旧版本遗留/UI 范围外的武器配置值（例如旧滑杆上限为屏幕宽度时保存的 2560）
void SanitizeWeaponConfig(武器配置& cfg);
