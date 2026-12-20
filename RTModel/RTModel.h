#pragma once
#include <PxPhysicsAPI.h>
#include <vector>
#include <string>
#include <cstddef>
#include "../Memory/Mem.h"
#include "../ImguiBase/imguibase.h"
#include <atomic>
#include <unordered_map>

extern std::atomic<bool> 已有模型加载;
extern std::atomic<bool> 模型可卸载;
extern std::vector<Ver> vccc;
extern Ver pzmode;
extern FVector HitPos;
extern uint32_t Time;
namespace RTModel
{
    void Init();
    bool DelModel();
    bool OfflineUpdate(std::string Name);
    bool IsOfflineLoading();
    std::string CurrentModelName();
    void OfflineUpdate3(uint64_t PxScene);
    uint64_t ResolvePxScene(uint32_t* outSceneTime = nullptr);

    bool IsVisible(FVector Start, FVector End);
    bool DeBugIsVisible(FVector Start, FVector End);
    bool GetBoneVis(uint64_t objaddr, int idx);
    void StartRayThread();
    void StopRayThread();
    void addmodels();
    void bachang();
    void linghaodaba();
    void changgongxigu();
    void bakeshen();
    void hangtianjidi();
    void chaoxijianyu();
}
