#pragma once
#include "../Update/Update.h"
#include <vector>
#include <atomic>
#include "../struct.h"

void GetData();
std::string GetFname(int Index);
void ScatterData();
// 每秒采集玩家坐标数据的次数（ScatterData 采集循环的实际频率，包含解密开销）。
float CoordinateCollectFps();
void ScatterBoxData();
void UpMode();
void 雷达线程();
void CR3线程();
void ScatterCamera();
namespace Map {
    extern std::atomic<uintptr_t> MapObj;
    extern std::atomic<uintptr_t> MiniMapObj;
    extern std::atomic<char> DrawMap;
    extern Mapinfo Map;
    extern float CurrentScale;

    bool GetMapObject(uintptr_t PlayerController);
    // Clears all per-match map state (map view pointers, Mapinfo, zoom/UV,
    // world origin and the big-map fog cache). Call on Uworld change.
    void ResetForWorld();
    void GetMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction);
    void GetMiniMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction);
}
