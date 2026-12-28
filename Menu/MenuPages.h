#pragma once

namespace MenuPages {

// 关闭菜单持有的异步资源和临时纹理。
void Shutdown();

// 把当前内存中的配置写回磁盘；失败时由底层日志记录具体文件。
void SaveAllConfigs();

// 从磁盘重新加载配置到运行时开关，并执行旧值范围修正。
void ReloadAllConfigs();

// 触发游戏连接复检，不直接修改内存后端句柄。
void ReconnectGame();

// 以下页面函数仅构建本页 ImGui 控件；availWidth 为内容区可用宽度，
// subtab 用于同一导航页内的二级分类，不承担页面导航状态持久化。
void RenderVisualsPage(int subtab, float availWidth);
void RenderLootPage(int subtab, float availWidth);
void RenderRadarPage(float availWidth);
void RenderAimPage(int subtab, float availWidth);
void RenderSystemPage(float availWidth);

} // namespace MenuPages
