#pragma once
#include <array>
#include <string>
#include <vector>
#include "../Imguibase/imguibase.h"

extern std::array<武器配置, 9> 武器;

void Menu();

// 修正旧版本遗留/UI 范围外的武器配置值（例如旧滑杆上限为屏幕宽度时保存的 2560）
void SanitizeWeaponConfig(武器配置& cfg);
