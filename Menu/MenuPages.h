#pragma once

namespace MenuPages {

void Shutdown();
void SaveAllConfigs();
void ReloadAllConfigs();
void ReconnectGame();

void RenderVisualsPage(int subtab, float availWidth);
void RenderLootPage(int subtab, float availWidth);
void RenderRadarPage(float availWidth);
void RenderAimPage(int subtab, float availWidth);
void RenderSystemPage(float availWidth);

} // namespace MenuPages
