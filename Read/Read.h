#pragma once
#include "../Update/Update.h"
#include <vector>
#include "../struct.h"

void GetData();
std::string GetFname(int Index);
void ScatterData();
void ScatterBoxData();
void UpMode();
void 雷达线程();
void CR3线程();
void ScatterCamera();
namespace Map {
    extern uintptr_t MapObj;
    extern uintptr_t MiniMapObj;
    extern char DrawMap;
    extern Mapinfo Map;
    extern float CurrentScale;
    extern FVector MiniMapinfo;

    bool GetMapObject(uintptr_t PlayerController);
    void GetMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction);
    void GetMiniMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction);
}
