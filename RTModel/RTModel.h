#pragma once
#include <PxPhysicsAPI.h>
#include <vector>
#include <string>
#include <cstddef>
#include "../Memory/Mem.h"
#include "../ImguiBase/imguibase.h"
#include <atomic>
#include <unordered_map>

// RTModel 的加载状态供读取线程判断当前地图模型是否可用、是否可安全卸载。
extern std::atomic<bool> 已有模型加载;
extern std::atomic<bool> 模型可卸载;
// 当前采集或已加载的碰撞网格集合；pzmode 为最近一次更新的临时模型。
extern std::vector<Ver> vccc;
extern Ver pzmode;
extern FVector HitPos;
extern uint32_t Time;

// RTModel 管理本地 PhysX 碰撞场景：
// 1. 从离线地图文件或在线关卡数据构建三角网格；
// 2. 为自瞄可见性与射线查询提供统一入口；
// 3. 后台线程预计算骨骼可见性，绘制线程只读缓存。
// 它只做空间查询，不采集游戏对象，也不决定 AimBot 最终瞄准哪个目标。
namespace RTModel
{
    // 创建空 PhysX 场景、物理对象工厂和烹饪器，不加载具体地图。
    void Init();

    // 释放并重建场景，同时清空当前地图的模型与可见性缓存。
    bool DelModel();

    // 清理由在线场景更新生成的模型；离线模型保持不变。
    bool ClearOnlineModel();

    // 从离线网格文件加载地图到本地 PhysX 场景。
    bool OfflineUpdate(std::string Name);

    // 加载是否正在进行，供采集线程避免并发切换地图。
    bool IsOfflineLoading();

    // 返回当前离线加载的地图显示名。
    std::string CurrentModelName();

    // 从在线关卡场景提取网格并增量更新本地碰撞模型。
    void OfflineUpdate3(uint64_t PxScene, std::uint32_t sceneTime,
                        std::uint64_t world);

    // 在目标进程中定位 PhysX 场景对象；输出时间戳用于判断场景是否已更新。
    uint64_t ResolvePxScene(uint32_t* outSceneTime = nullptr);

    // 查询世界两点之间是否无遮挡；该接口会按需把地图坐标转换到场景坐标。
    bool IsVisible(FVector Start, FVector End);

    // 与 IsVisible 相同但输出碰撞调试信息，主要用于模型与坐标排障。
    bool DeBugIsVisible(FVector Start, FVector End);

    // 读取后台射线线程发布的单骨骼可见性；没有结果时返回 false。
    bool GetBoneVis(uint64_t objaddr, int idx);

    // 启动/停止后台可见性线程；停止由 g_exitRequested 统一广播。
    void StartRayThread();
    void StopRayThread();

    // 把采集到的 vccc 去重并持久化到 models.bin。
    void addmodels();

    // 预置离线地图入口，文件名对应 LModes/ 下的网格数据。
    void bachang();
    void linghaodaba();
    void changgongxigu();
    void bakeshen();
    void hangtianjidi();
    void chaoxijianyu();
}
