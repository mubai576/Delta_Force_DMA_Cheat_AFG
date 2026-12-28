#pragma once
#include "../Game/Offsets.h"
#include "../Update/Update.h"
#include <vector>
#include <atomic>
#include "../struct.h"

// Read 是桌面端的采集与解析层：负责从游戏进程获取对象、属性、坐标和地图信息，
// 并在本层完成坐标解密和地图投影。采集与解析本身不负责渲染，也不对外发送雷达数据。
// 相机链路已迁移到 Acquisition/Pipelines/CameraPipeline，其余采集链路仍从本入口运行。
void GetData();
std::string GetFname(int Index);
void ScatterData();
// 每秒采集玩家坐标数据的次数（ScatterData 采集循环的实际频率，包含解密开销）。
float CoordinateCollectFps();
void ScatterBoxData();
void UpMode();
// 兼容现有 GData 路径的雷达桥接线程：复制快照、转换为 Radar DTO 后触发发送。
// 目标结构由 Features/RadarLink 读取统一观测数据面，届时移除这条过渡路径。
void 雷达线程();
void CR3线程();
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
