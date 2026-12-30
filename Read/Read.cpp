#include"Read.h"
#include "../Function/Logger.h"
#include "../App/LegacyCameraAccess.h"
#include "../App/ObservationAccess.h"
#include "../Memory/Mem.h"
#include "../Memory/AtkChain.h"
#include "../Update/BoneBatch.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
#include "../Draw/Draw.h"
#include "../RTModel/RTModel.h"
#include "../Radar/Radar.h"
#include "Positions.h"
#include "PositionReader.hpp"
#include "BoxBatch.h"
#include "../Game/Offsets.h"
#include <atomic>
#include <unordered_map>
#include <cmath>
#include <array>
#include <algorithm>
#include <utility>
#include <memory>
#include <cstring>

namespace Map {
    std::atomic<uintptr_t> MapObj{ 0 };
    std::atomic<uintptr_t> MiniMapObj{ 0 };
    std::atomic<char> DrawMap{ 0 };
    Mapinfo Map;
    float CurrentScale;

    // 地图世界矩形（大地图投影用），由 ScatterData 读取填充
    FVector s_WC = { 0,0,0 };   // WorldCenter
    FVector s_WE = { 0,0,0 };   // WorldExtent（半幅）
    float   s_BigScale = 1.0f;  // 大地图缩放
    float   s_Zoom = 1.0f;      // 大地图当前缩放(BigScale@0x5B0)，用于相对位移缩放
    char    s_MapRectReady = 0; // 世界矩形是否可用
    FVector2D s_PlayerUV = { 0,0 };// 本人在地图上的 UV（取自小地图视图，小地图以本人为中心）

    bool GetMapObject(uintptr_t PlayerController) {
        // 新版 HudFramework 路径：
        //   PlayerController ->(+MyHUD 0x400) MyHUD(BaseHUD) ->(+0x4A8) HudManager
        //   ->(+0x130) HudEntity ->(+0x28) HudControllerMap(TMap<FName, controller*>)
        //   逐元素(stride 0x18: +0=FName key, +8=controller*) -> controller(+0x228) MapHUDView(控件)
        uintptr_t MyHUD = 0, hudMgr = 0, hudEnt = 0, elData = 0;
        int elMax = 0;
        bool chainDone = false;
        if (!mem::isCr3 && atk_chain::Available() &&
            mem::IsValidPointer(PlayerController)) {
            atk_chain::Item items[5]{};
            atk_chain::Result results[5]{};
            const std::int64_t oHud = static_cast<std::int64_t>(Off.MyHUD);
            const std::int64_t oMgr = static_cast<std::int64_t>(Off.HudManager);
            const std::int64_t oEnt = static_cast<std::int64_t>(Off.HudEntity);
            items[0].baseAddress = PlayerController;
            items[0].finalOffset = oHud;
            items[0].finalLength = sizeof(MyHUD);
            items[0].outputBuffer = &MyHUD;
            items[1].baseAddress = PlayerController;
            items[1].hopCount = 1;
            items[1].offsets[0] = oHud;
            items[1].finalOffset = oMgr;
            items[1].finalLength = sizeof(hudMgr);
            items[1].outputBuffer = &hudMgr;
            items[2].baseAddress = PlayerController;
            items[2].hopCount = 2;
            items[2].offsets[0] = oHud;
            items[2].offsets[1] = oMgr;
            items[2].finalOffset = oEnt;
            items[2].finalLength = sizeof(hudEnt);
            items[2].outputBuffer = &hudEnt;
            for (int i = 3; i < 5; ++i) {
                items[i].baseAddress = PlayerController;
                items[i].hopCount = 3;
                items[i].offsets[0] = oHud;
                items[i].offsets[1] = oMgr;
                items[i].offsets[2] = oEnt;
                items[i].finalOffset = static_cast<std::int64_t>(
                    i == 3 ? Off.HudEntityData : Off.HudEntityCount);
                items[i].finalLength = i == 3 ? sizeof(elData) : sizeof(elMax);
                items[i].outputBuffer = i == 3 ? static_cast<void*>(&elData)
                                               : static_cast<void*>(&elMax);
            }
            chainDone = atk_chain::ReadBatch(items, 5, results);
        }
        if (!chainDone) {
            MyHUD = mem::ReadEx<uintptr_t>(PlayerController + Off.MyHUD);
            hudMgr = MyHUD ? mem::ReadEx<uintptr_t>(MyHUD + Off.HudManager) : 0;
            hudEnt = hudMgr ? mem::ReadEx<uintptr_t>(hudMgr + Off.HudEntity) : 0;
        }
        static auto lastP = std::chrono::steady_clock::now();
        auto np = std::chrono::steady_clock::now();
        bool pnow = app_log::IsEnabled(app_log::Level::Trace) &&
            std::chrono::duration_cast<std::chrono::seconds>(np - lastP).count() >= 3;
        if (pnow) { lastP = np; LOG_TRACE("地图对象", "玩家控制器=0x%llX MyHUD偏移=0x%llX MyHUD=0x%llX HUD管理器=0x%llX HUD实体=0x%llX", (unsigned long long)PlayerController, (unsigned long long)Off.MyHUD, (unsigned long long)MyHUD, (unsigned long long)hudMgr, (unsigned long long)hudEnt); }
        if (hudEnt < 0x10000ULL || hudEnt > 0x7FFFFFFFFFFFULL) return false;
        if (!chainDone) {
            elData = mem::ReadEx<uintptr_t>(hudEnt + Off.HudEntityData);
            elMax = mem::ReadEx<int>(hudEnt + Off.HudEntityCount);
        }
        if (pnow) { LOG_TRACE("地图对象", "元素数据=0x%llX 元素数量=%d", (unsigned long long)elData, elMax); }
        if (elData < 0x10000ULL || elData > 0x7FFFFFFFFFFFULL || elMax <= 0 || elMax > 5000) return false;
        int dumped = 0;
        for (int i = 0; i < elMax; i++) {
            uintptr_t elem = elData + (uintptr_t)i * 0x18;
            uintptr_t ctrl = mem::ReadEx<uintptr_t>(elem + 8);
            std::string k = GetFname(mem::ReadEx<int>(elem));
            uintptr_t view = (ctrl > 0x10000ULL && ctrl < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<uintptr_t>(ctrl + Off.HudView) : 0;
            if (pnow && dumped < 40 && !k.empty()) {
                LOG_TRACE("地图对象", "第 %d 项：名称='%s' 控件=0x%llX 视图=0x%llX", i, k.c_str(), (unsigned long long)ctrl, (unsigned long long)view);
                ++dumped;
            }
            if (ctrl < 0x10000ULL || ctrl > 0x7FFFFFFFFFFFULL) continue;
            if (k == "MobileHUD_BigMap") {
                if (view > 0x10000ULL && view < 0x7FFFFFFFFFFFULL) MapObj = view;
            }
            else if (k == "MobileHUD_MiniMap") {
                if (view > 0x10000ULL && view < 0x7FFFFFFFFFFFULL) MiniMapObj = view;
            }
        }
        return (MapObj != 0 || MiniMapObj != 0);
    }

    // 大地图轴向翻转开关：从 exe 同目录 map_orient.txt 读取 "flipX flipY"(0/1)，免重编即可校正方向。
    inline void GetMapFlip(bool& fx, bool& fy) {
        static bool inited = false; static int sx = 0, sy = 0;
        if (!inited) {
            inited = true;
            FILE* f = nullptr;
            if (fopen_s(&f, "map_orient.txt", "r") == 0 && f) { if (fscanf_s(f, "%d %d", &sx, &sy) < 1) { sx = 0; sy = 0; } fclose(f); }
        }
        fx = (sx != 0); fy = (sy != 0);
    }

    // 大地图比例标定：从 exe 同目录 map_calib.txt 读取 "offX offY scaleX scaleY"
    // (全部为屏幕UV空间的量；每帧实时读取，改文件即时生效)。以可靠的自机相机坐标为参考点：
    //   敌屏UV.x = offX + (敌世界X - 自机世界X) * scaleX
    //   敌屏UV.y = offY + (敌世界Y - 自机世界Y) * scaleY
    inline void GetMapCalib(float& offX, float& offY, float& sx, float& sy) {
        offX = 0.5f; offY = 0.5f; sx = 1.0e-5f; sy = -1.0e-5f;
        FILE* f = nullptr;
        if (fopen_s(&f, "map_calib.txt", "r") == 0 && f) {
            float a=0, b=0, c=0, d=0;
            if (fscanf_s(f, "%f %f %f %f", &a, &b, &c, &d) >= 4) { offX=a; offY=b; sx=c; sy=d; }
            fclose(f);
        }
    }

    void GetMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction) {
        ScreenPos = { 0,0 };
        Direction = { 0,0 };
        std::shared_lock<std::shared_mutex> mapLk(MapLock);
        // Mapinfo(MapObj+MapinfoOffset) 仿射参数。
        // Pos 是 RootComponent+0x220 的相对坐标，MapX/MapY 是同一坐标系的世界原点；
        // 因此 MapX + Pos - Map.X 正好得到地图图上的像素坐标。
        if (Map.W <= 1.0f || Map.H <= 1.0f) return;
        if (Map.MapX == 330062) // 长弓溪谷（带旋转/缩放校正）
        {
            ImVec2 MapPos = { float(Map.MapX) * 1.00675f - Pos.Y - Map.X, float(Map.MapY) * 0.99805f + Pos.X - Map.Y };
            ScreenPos = { MapPos.x / Map.W * GameCamera.ScreenSize.X, MapPos.y / Map.H * GameCamera.ScreenSize.Y };
            Direction = FVector2D(ScreenPos.X + cos((Pitch + 90) * M_PI / 180) * 22, ScreenPos.Y + sin((Pitch + 90) * M_PI / 180) * 22);
        }
        else
        {
            ImVec2 MapPos = { float(Map.MapX) + Pos.X - Map.X, float(Map.MapY) + Pos.Y - Map.Y };
            ScreenPos = { MapPos.x / Map.W * GameCamera.ScreenSize.X, MapPos.y / Map.H * GameCamera.ScreenSize.Y };
            Direction = FVector2D(ScreenPos.X + cos(Pitch * M_PI / 180) * 22, ScreenPos.Y + sin(Pitch * M_PI / 180) * 22);
        }
    }

    void GetMiniMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction) {
        ScreenPos = { 0,0 };
        Direction = { 0,0 };
        std::shared_lock<std::shared_mutex> mapLk(MapLock);
        const float currentScale = CurrentScale;
        if (!std::isfinite(currentScale) || currentScale <= 0.0001f) return;
        FVector camLoc;
        (void)afg::runtime::snapshot_legacy_camera_location(camLoc);

        // 局部计算，避免在 MapLock 共享锁下改写全局状态。
        const FVector miniMapinfo = (GameCamera.ScreenSize.X == 2560 && GameCamera.ScreenSize.Y == 1440)
            ? FVector(220, 248, 508)
            : FVector(165, 184, 254);

        if (开关.当前地图 == u8"长弓溪谷")//长弓溪谷
        {
            FVector2D Screen = { GameCamera.ScreenSize.X  , GameCamera.ScreenSize.Y };//改分辨率
            FVector2D ScreenPX = { Screen.X / 2, Screen.Y / 2 };
            FVector2D RadarPos = { miniMapinfo.X - miniMapinfo.Z / 2,miniMapinfo.Y - miniMapinfo.Z / 2 };
            FVector2D Tmp = { (RadarPos.X + miniMapinfo.Z) / Screen.X ,(RadarPos.Y + miniMapinfo.Z) / Screen.Y };
            FVector2D RadarBoxSize = { miniMapinfo.Z / Screen.X,miniMapinfo.Z / Screen.Y };
            FVector2D RadarBox = { Tmp.X - RadarBoxSize.X,Tmp.Y - RadarBoxSize.Y };
            float RadarDis = 80.0f / (currentScale * 0.1);
            if (camLoc.Distance(Pos) * 0.01f < RadarDis)
            {
                FVector2D MapPos = { (Pos.X - camLoc.X) * 0.01f, (Pos.Y - camLoc.Y) * 0.01f };
                ScreenPos = {
                  RadarBox.X * ScreenPX.X * 2 + (1 + -MapPos.Y / RadarDis) * RadarBoxSize.X / 2 * ScreenPX.X * 2,
                  RadarBox.Y * ScreenPX.Y * 2 + (1 + MapPos.X / RadarDis) * RadarBoxSize.Y / 2 * ScreenPX.Y * 2
                };
                Direction = FVector2D(ScreenPos.X + cos((Pitch + 90) * M_PI / 180) * 22, ScreenPos.Y + sin((Pitch + 90) * M_PI / 180) * 22);
            }
        }
        else if (开关.当前地图 == u8"零号大坝" || 开关.当前地图 == u8"巴克什" || 开关.当前地图 == u8"航天基地" || 开关.当前地图 == u8"潮汐监狱")
        {
            FVector2D Screen = { GameCamera.ScreenSize.X  , GameCamera.ScreenSize.Y };//改分辨率
            FVector2D ScreenPX = { Screen.X / 2, Screen.Y / 2 };
            FVector2D RadarPos = { miniMapinfo.X - miniMapinfo.Z / 2,miniMapinfo.Y - miniMapinfo.Z / 2 };
            FVector2D Tmp = { (RadarPos.X + miniMapinfo.Z) / Screen.X ,(RadarPos.Y + miniMapinfo.Z) / Screen.Y };
            FVector2D RadarBoxSize = { miniMapinfo.Z / Screen.X,miniMapinfo.Z / Screen.Y };
            FVector2D RadarBox = { Tmp.X - RadarBoxSize.X,Tmp.Y - RadarBoxSize.Y };
            float RadarDis = 80.0f / (currentScale * 0.1);
            if (camLoc.Distance(Pos) * 0.01f < RadarDis)
            {
                FVector2D MapPos = { (Pos.X - camLoc.X) * 0.01f, (Pos.Y - camLoc.Y) * 0.01f };
                ScreenPos = {
                  RadarBox.X * ScreenPX.X * 2 + (1 + MapPos.X / RadarDis) * RadarBoxSize.X / 2 * ScreenPX.X * 2,
                  RadarBox.Y * ScreenPX.Y * 2 + (1 + MapPos.Y / RadarDis) * RadarBoxSize.Y / 2 * ScreenPX.Y * 2
                };
                Direction = FVector2D(ScreenPos.X + cos(Pitch * M_PI / 180) * 22, ScreenPos.Y + sin(Pitch * M_PI / 180) * 22);
            }
        }
    }

    // Per-match map state must not survive a Uworld change: actor/view
    // addresses are recycled, so stale MapObj/MiniMapObj would keep passing
    // IsValidPointer and block GetMapObject from re-resolving the new match.
    void ResetForWorld() {
        MapObj.store(0, std::memory_order_release);
        MiniMapObj.store(0, std::memory_order_release);
        DrawMap.store(0, std::memory_order_release);
        {
            std::unique_lock<std::shared_mutex> ml(MapLock);
            Map = Mapinfo{};
            CurrentScale = 0.f;
            s_WC = FVector{ 0,0,0 };
            s_WE = FVector{ 0,0,0 };
            s_BigScale = 1.0f;
            s_Zoom = 1.0f;
            s_MapRectReady = 0;
            s_PlayerUV = FVector2D{ 0,0 };
        }
        GamePositions::ResetWorldOrigin();
        BigMapResetPlayerCache();
    }
}

struct NetPrt {
    uint64_t Prt = 0;
    uint64_t tmp = 0;
};

namespace {
using StaticRefreshClock = std::chrono::steady_clock;
constexpr auto kStaticObjectRefreshInterval = std::chrono::milliseconds(200); // 5 Hz

template <typename T>
struct TimedStaticEntry {
    T value;
    StaticRefreshClock::time_point last{};
    uint64_t seenFrame = 0;
};

template <typename T, typename CreateFn, typename PositionFn>
T& GetOrRefreshTimedObject(
    std::unordered_map<uint64_t, TimedStaticEntry<T>>& cache,
    uint64_t key, StaticRefreshClock::time_point now, uint64_t frameNo,
    const FVector& viewer, float maxDistanceMeters,
    CreateFn&& create, PositionFn&& positionOf)
{
    auto it = cache.find(key);
    if (it == cache.end()) {
        auto inserted = cache.emplace(
            key, TimedStaticEntry<T>{ create(), now, frameNo });
        return inserted.first->second.value;
    }
    auto& entry = it->second;
    entry.seenFrame = frameNo;
    if ((now - entry.last) < kStaticObjectRefreshInterval) {
        return entry.value;
    }
    bool within = true;
    const FVector& p = positionOf(entry.value);
    const bool viewerValid =
        std::fabs(viewer.X) > 1.f || std::fabs(viewer.Y) > 1.f || std::fabs(viewer.Z) > 1.f;
    const bool posValid =
        std::fabs(p.X) > 1.f || std::fabs(p.Y) > 1.f || std::fabs(p.Z) > 1.f;
    if (viewerValid && posValid && maxDistanceMeters > 0.f) {
        const float dx = p.X - viewer.X;
        const float dy = p.Y - viewer.Y;
        const float dz = p.Z - viewer.Z;
        const float distMeters = std::sqrt(dx * dx + dy * dy + dz * dz) * 0.01f;
        within = distMeters <= maxDistanceMeters + 15.f;
    }
    if (within) {
        entry.value = create();
        entry.last = now;
    }
    return entry.value;
}

template <typename T>
void PruneTimedCache(std::unordered_map<uint64_t, TimedStaticEntry<T>>& cache,
                     uint64_t frameNo, uint64_t maxAgeFrames)
{
    for (auto it = cache.begin(); it != cache.end();) {
        if (it->second.seenFrame + maxAgeFrames < frameNo) it = cache.erase(it);
        else ++it;
    }
}

bool ZeroPosition(const FVector& p) {
    return p.X == 0.f && p.Y == 0.f && p.Z == 0.f;
}
} // namespace


// 周期枚举世界对象并建立角色、物资、容器和地图控件等索引；本线程只负责发现与分类，
// 不承担逐字段属性刷新。所得索引供 ScatterData、ScatterBoxData 和绘制层继续读取。
void GetData() {
    LOG_DEBUG("线程", "GetData 线程 ID=%lu", GetCurrentThreadId());
    // [限速] 世界枚举最高 30Hz
    auto _gdNext = std::chrono::steady_clock::now();
    static VMMDLL_SCATTER_HANDLE Cache = mem::scatterInit();
    auto lastResetTime = std::chrono::high_resolution_clock::now(); // 记录上次重置时间
    std::vector<uint64_t> actors;
    std::vector<int> valuesAt0x24Array;
    // Shared by both the CurrentBuild and legacy enumeration paths so known
    // actors never re-read Off.FName every 30 Hz frame.
    static std::unordered_map<std::uint64_t, int> s_fnameCache;

    // Shared across enumeration frames so static world objects (loot, boxes,
    // dead bodies, locks, exits) keep their last values between refreshes.
    std::unordered_map<uint64_t, TimedStaticEntry<Pickup>> pickupCache;
    std::unordered_map<uint64_t, TimedStaticEntry<Box>> boxCache;
    std::unordered_map<uint64_t, TimedStaticEntry<Box>> deadBoxCache;
    std::unordered_map<uint64_t, TimedStaticEntry<CodedLock>> codedLockCache;
    std::unordered_map<uint64_t, TimedStaticEntry<Exit>> exitCache;
    std::unordered_map<uint64_t, GActor> actorInfoCache;
    uint64_t getDataFrameNo = 0;

    while (!g_exitRequested.load(std::memory_order_relaxed)) {
        const auto staticNow = StaticRefreshClock::now();
        ++getDataFrameNo;
        FVector viewer{};
        (void)afg::runtime::snapshot_legacy_camera_location(viewer);
        const auto _gIo0 = mem::ThreadReadIoStats();
        const long long _gi0 = static_cast<long long>(_gIo0.batches);
        const long long _gc0 = static_cast<long long>(_gIo0.bytes);
        // 世界枚举每轮都做：降频会让角色发现/消失滞后于转身，画面出现名单抖动(闪烁)。
        // 读取吞吐已由坐标/骨骼 LOD + 快照控制，这块不再降频，保证列表每帧稳定。
        //auto start = std::chrono::high_resolution_clock::now();
        //开关.调试模式 = true;
        GameData Game;

        Game.UpdateData(mem::Baseaddr);
        const auto _gIo1 = mem::ThreadReadIoStats();
        const long long _gi1 = static_cast<long long>(_gIo1.batches);
        {
            std::unique_lock<std::shared_mutex> gl(GameLock);
            GData::Game = Game;
        }
        (void)afg::runtime::advance_observation_world(Game.Uworld);
        const auto stableScene = CurrentStableGameScene();
        const bool stableWorldCurrent =
            stableScene.world != 0 && stableScene.world == Game.Uworld;
        const bool stableMatchScene =
            stableWorldCurrent &&
            stableScene.scene == scene_classifier::Scene::Match;
        const bool stableSafehouseScene =
            stableWorldCurrent && stableScene.isSafehouse;
        if (GamePositions::CurrentBuild()) {
            static uint64_t previousWorld = 0;
            if (previousWorld != Game.Uworld) {
                AFPrt.clear(); ValidArrayAddrs.clear(); ValidArrayCounts.clear();
                ClearFnameCache();
                s_fnameCache.clear();
                pickupCache.clear();
                boxCache.clear();
                deadBoxCache.clear();
                codedLockCache.clear();
                exitCache.clear();
                actorInfoCache.clear();
                Map::ResetForWorld();
                {
                    std::unique_lock<std::shared_mutex> pl(PlayerLock);
                    GData::LPlayere.RelativeLocation = FVector{ 0, 0, 0 };
                }
                previousWorld = Game.Uworld;
            }
        }

        std::vector<Character> ACharacter;
        std::vector<Character> ADeadCharacter;
        std::vector<Pickup> APickup;
        std::vector<Pickup> ADbug;
        std::vector<uint64_t> pickupActorAddrs;
        std::vector<std::pair<uint64_t, std::string>> debugPickupCandidates;
        std::vector<uint64_t> extraPickupCandidates;
        std::vector<Box> ABox;
        std::vector<Box> ADBox;
        std::vector<CodedLock> ACodedLock;
        std::vector<Exit> AExit;
        std::vector<Character> ACharacterPending;   // [离散读] 待跨角色批读更新的角色

        size_t count = 0;
        uint64_t ArrayAddr = 0;

        

        if (GamePositions::CurrentBuild()) {
            // 与参考(解密1203)一致：只遍历 ULevels[0] 单关卡的 Actor 数组。
            // (Update.cpp 已把 Game.WorldArray/WorldArray_Count 算成 ULevels[0]->Actors)
            // 之前遍历全部 ULevelsCount(可多达数百)子关卡 → 数千污染 actor，scatter 批被打爆，
            // 角色分类全废 → draw=0。改回单关卡即与参考产出对齐。
            AFPrt.clear();
            actors.clear();
            if (mem::IsValidPointer(Game.WorldArray) && Game.WorldArray_Count > 0 && Game.WorldArray_Count <= 200000) {
                std::vector<uint64_t> levelActors(Game.WorldArray_Count);
                if (mem::Read(Game.WorldArray, levelActors.data(), levelActors.size() * sizeof(uint64_t))) {
                    std::unordered_set<uint64_t> seen;
                    for (const auto actor : levelActors) {
                        if (mem::IsValidPointer(actor) && seen.insert(actor).second) actors.push_back(actor);
                    }
                }
            }
            count = actors.size();
            valuesAt0x24Array.assign(count, 0);
            std::vector<int> needIdx;
            needIdx.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                auto it = actors[i] ? s_fnameCache.find(actors[i]) : s_fnameCache.end();
                if (it != s_fnameCache.end()) valuesAt0x24Array[i] = it->second;
                else needIdx.push_back(static_cast<int>(i));
            }
            for (int idx : needIdx) mem::scatterPrep(Cache, actors[idx] + Off.FName, sizeof(int));
            if (!needIdx.empty()) mem::scatterExec(Cache);
            DWORD nameBytesRead = 0;
            for (int idx : needIdx) {
                mem::scatterRead(Cache, actors[idx] + Off.FName, sizeof(int),
                    reinterpret_cast<PBYTE>(&valuesAt0x24Array[idx]), &nameBytesRead);
                if (nameBytesRead == sizeof(int)) s_fnameCache[actors[idx]] = valuesAt0x24Array[idx];
                else actors[idx] = 0;
            }
            mem::scatterClear(Cache);
            if (s_fnameCache.size() > 8192) s_fnameCache.clear();
            static auto lastReport = std::chrono::steady_clock::now() - std::chrono::seconds(5);
            const auto now = std::chrono::steady_clock::now();
            if (now - lastReport >= std::chrono::seconds(5)) {
                LOG_DEBUG("角色枚举", "世界=0x%llX 关卡数=%d 世界角色数=%d 本帧角色数=%zu", Game.Uworld, Game.ULevelsCount, Game.WorldArray_Count, count);
                lastReport = now;
            }
        } else {
        // 判断使用哪种数组
        if (stableSafehouseScene) {
            count = Game.WorldArray_Count;
            ArrayAddr = Game.WorldArray;
        }
        else {
            count = Game.NetDriverArray_Count * 2;
            ArrayAddr = Game.NetDriverArray;
        }

        if (开关.已加密)
        {
            count = Game.NetDriverArray_Count * 2;
            ArrayAddr = Game.NetDriverArray;
        }

       
        actors.resize(count);
        valuesAt0x24Array.resize(count);
        DWORD bytesRead = 0;

        if (ArrayAddr == Game.WorldArray && mem::IsValidPointer(ArrayAddr) && count > 0) {

            mem::ReadTArry(ArrayAddr, count, actors.data());

            // 只对"陌生"(未缓存FName)的 actor 分散读 FName；已知 actor 直接用缓存，省大量单读 IOCTL。
            std::vector<int> needIdx; needIdx.reserve(count);
            for (int i = 0; i < count; i++) {
                auto it = actors[i] ? s_fnameCache.find(actors[i]) : s_fnameCache.end();
                if (it != s_fnameCache.end()) valuesAt0x24Array[i] = it->second;
                else needIdx.push_back(i);
            }
            for (int idx : needIdx) mem::scatterPrep(Cache, actors[idx] + Off.FName, sizeof(int));
            mem::scatterExec(Cache);
            for (int idx : needIdx) {
                mem::scatterRead(Cache, actors[idx] + Off.FName, sizeof(int), (PBYTE)&valuesAt0x24Array[idx], &bytesRead);
                if (actors[idx]) s_fnameCache[actors[idx]] = valuesAt0x24Array[idx];
            }
            mem::scatterClear(Cache);
            // 缓存做有界清理：太久没出现的丢掉
            if (s_fnameCache.size() > 8192) s_fnameCache.clear();
        }
        else if (ArrayAddr == Game.NetDriverArray && mem::IsValidPointer(ArrayAddr) && count > 0) {

            if (mem::IsValidPointer(ArrayAddr))
            {
                std::vector<uint64_t> initialActors(count);
                std::vector<NetPrt> ANetPrt;

                mem::ReadTArry(ArrayAddr, count, initialActors.data());
                for (int i = 0; i < count; i += 2) {
                    ANetPrt.emplace_back(NetPrt{ initialActors[i], initialActors[i + 1] });
                }


                count = ANetPrt.size();

                actors.resize(count);
                valuesAt0x24Array.resize(count);

                for (int i = 0; i < count; i++)
                {
                    mem::scatterPrep(Cache, ANetPrt[i].Prt + 0x58, sizeof(uint64_t));
                }
                mem::scatterExec(Cache);

                for (int i = 0; i < count; i++)
                {
                    mem::scatterRead(Cache, ANetPrt[i].Prt + 0x58, sizeof(uint64_t), (PBYTE)&actors[i], &bytesRead);
                }
                mem::scatterClear(Cache);

                for (int i = 0; i < count; i++)
                {
                    mem::scatterPrep(Cache, actors[i] + Off.FName, sizeof(int));
                }
                mem::scatterExec(Cache);

                for (int i = 0; i < count; i++)
                {
                    mem::scatterRead(Cache, actors[i] + Off.FName, sizeof(int), (PBYTE)&valuesAt0x24Array[i], &bytesRead);
                }
                mem::scatterClear(Cache);

            }
        }

        } // legacy NetDriver/level selection

        std::unordered_set<uint64_t> seenActors;
        seenActors.reserve(static_cast<size_t>(count));
        for (int i = 0; i < count; i++)
        {
            const uint64_t objadr = actors[i];
            const int objadrID = valuesAt0x24Array[i];
            if (!mem::IsValidPointer(objadr)) continue;
            if (!seenActors.insert(objadr).second) continue;
            auto cached = actorInfoCache.find(objadr);
            if (cached != actorInfoCache.end() && cached->second.ID == objadrID) {
                if (cached->second.Type != 0) AFPrt.push_back(cached->second);
                continue;
            }
            GActor Actor(objadr, objadrID);
            Actor.ClassName = GetFname(objadrID);
            if (!Actor.IsAActor()) {
                actorInfoCache[objadr] = Actor;
                continue;
            }
            actorInfoCache[objadr] = Actor;
            AFPrt.push_back(std::move(Actor));
            if (actorInfoCache.size() > 8192) actorInfoCache.clear();
        }


        if (!GamePositions::CurrentBuild() && 开关.已加密)
        {
            // 融合
            if (!ValidArrayAddrs.empty()) {
                std::vector<std::pair<uint64_t, int>> scatterList;

                for (size_t i = 0; i < ValidArrayAddrs.size(); i++) {
                    uintptr_t arrayAddr = ValidArrayAddrs[i];
                    int count = ValidArrayCounts[i];

                    std::vector<uint64_t> actorList(count);
                    mem::ReadTArry(arrayAddr, count, actorList.data());

                    for (int j = 0; j < count; j++) {
                        uint64_t objaddr = actorList[j];
                        if (!mem::IsValidPointer(objaddr)) continue;

                        // 已存在
                        bool isDuplicate = false;
                        for (const auto& actor : AFPrt) {
                            if (objaddr == actor.Objaddr) {
                                isDuplicate = true;
                                break;
                            }
                        }
                        if (isDuplicate) continue;

                        scatterList.emplace_back(objaddr, 0);
                        mem::scatterPrep(Cache, objaddr + Off.FName, sizeof(int));
                    }
                }

                if (!scatterList.empty()) {
                    mem::scatterExec(Cache);

                    DWORD bytesRead = 0;
                    for (auto& pair : scatterList) {
                        mem::scatterRead(Cache, pair.first + Off.FName, sizeof(pair.second), (PBYTE)&pair.second, &bytesRead);
                    }

                    mem::scatterClear(Cache);

                    int addedCount = 0;
                    for (const auto& [objaddr, id] : scatterList) {
                        if (!mem::IsValidPointer(objaddr)) continue;

                        GActor actor(objaddr, id);
                        actor.ClassName = GetFname(id);
                        if (!actor.IsAActor()) continue;
                        AFPrt.push_back(actor);
                        addedCount++;
                    }

                    //printf("[AFPrt] ULevel融合: 本帧加入 %d 个对象 | 总数: %zu\n", addedCount, AFPrt.size());
                }
            }
        }
        const auto _gIo2 = mem::ThreadReadIoStats();
        const long long _gi2 = static_cast<long long>(_gIo2.batches);

        for (size_t i = 0; i < AFPrt.size(); i++) {
            const GActor& Actor = AFPrt[i];

            //是角色
            if (Actor.Type == 1)
            {
                //printf("Pawn = %llX\n", Actor.Objaddr);
                /*uintptr_t 相机地址 = mem::ReadEx<uintptr_t>(mem::ReadEx<uintptr_t>(Actor.Objaddr + Off.Controller) + Off.APlayerCameraManager);
                std::string F相机 = GetFname(mem::ReadEx<int>(相机地址 + Off.FName));
                if (F相机.find("CameraManager") != F相机.npos)
                {
                    GData::APawn = Actor.Objaddr;
                }*/


                ACharacterPending.push_back(Character(Actor.Objaddr, Actor.ClassName));
            }

            if (stableMatchScene)
            {
                //是物品
                if (Actor.Type == 2)
                {
                    pickupActorAddrs.push_back(Actor.Objaddr);
                }

                //是电脑 / 密码门
                if (Actor.Type == 3) {
                    const CodedLock& AACodedLock = GetOrRefreshTimedObject(
                        codedLockCache, Actor.Objaddr, staticNow, getDataFrameNo,
                        viewer, 45.f,
                        [&]() {
                            CodedLock lock(Actor.Objaddr);
                            if (!GamePositions::ReadActor(Actor.Objaddr, lock.RelativeLocation)) {
                                lock.Objaddr = 0;
                                return lock;
                            }
                            const bool _isCodedLock = Actor.ClassName.find("CodedLock") != Actor.ClassName.npos;
                            const bool _isPc = !_isCodedLock && (Actor.ClassName.find("BP_Interact_PC_") != Actor.ClassName.npos
                                || Actor.ClassName.find("BP_Interact_Computer") != Actor.ClassName.npos
                                || CheckClassName(Actor.ClassName, { 'B', '_','n','e','a', 't','C', 'm', 'u' }));

                            if (_isPc) {
                                // 电脑密码：优先从 OptExecuteComponents / BlueprintCreatedComponents 中找
                                // MorseCode 组件 Password(0x178) 或 GeneratePassword 组件 VerifyPassword(0x108)
                                auto _readCompPwd = [&](uintptr_t _arrOff) -> uint32_t {
                                    if (!Off.MorseCodePassword && !Off.GeneratePasswordVerify) return 0;
                                    uintptr_t _data = mem::ReadEx<uintptr_t>(Actor.Objaddr + _arrOff);
                                    int32_t _cnt = mem::ReadEx<int32_t>(Actor.Objaddr + _arrOff + 8);
                                    if (!mem::IsValidPointer(_data) || _cnt <= 0 || _cnt > 64) return 0;
                                    for (int _ci = 0; _ci < _cnt; ++_ci) {
                                        uintptr_t _comp = mem::ReadEx<uintptr_t>(_data + _ci * 8);
                                        if (!mem::IsValidPointer(_comp)) continue;
                                        std::string _ccn = GetFname(mem::ReadEx<int>(_comp + Off.FName));
                                        if (Off.MorseCodePassword && _ccn.find("MorseCode") != std::string::npos) {
                                            uint32_t _v = mem::ReadEx<uint32_t>(_comp + Off.MorseCodePassword);
                                            if (_v) return _v;
                                        }
                                        if (Off.GeneratePasswordVerify && _ccn.find("GeneratePassword") != std::string::npos) {
                                            uint32_t _v = mem::ReadEx<uint32_t>(_comp + Off.GeneratePasswordVerify);
                                            if (_v) return _v;
                                        }
                                    }
                                    return 0;
                                };
                                lock.PwdSum = _readCompPwd(Off.OptExecuteComponents);   // InteractorBaseProxy::OptExecuteComponents
                                if (!lock.PwdSum) lock.PwdSum = _readCompPwd(Off.BlueprintCreatedComponents); // Actor::BlueprintCreatedComponents
                                if (!lock.PwdSum) lock.PwdSum = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.Password); // Oscilloscope::Password
                            }
                            else {
                                // 密码门：Interactor_CodedLock::PwdSum (SDK1206 0x1200)
                                lock.PwdSum = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.PwdSum);
                            }

                            if (Off.PwdDigitsNum) {
                                uint32_t _digits = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.PwdDigitsNum);
                                if (_digits >= 1 && _digits <= 12) lock.Digits = _digits;
                            }

                            if (lock.PwdSum == 0 && lock.Digits == 0) lock.Objaddr = 0; // 无有效密码不绘制
                            return lock;
                        },
                        [](const CodedLock& l) -> const FVector& { return l.RelativeLocation; });
                    if (!AACodedLock.Objaddr) continue;
                    ACodedLock.push_back(AACodedLock);
                }

                //是容器
                if (Actor.Type == 4)// Todo ::前置条件的 IsDeadBox 需要加一个偏移，用来判断一下是否是容器 ，用||
                {
                    const float boxMaxDist = (std::max)(开关.容器显示距离, 开关.容器内显示距离);
                    const Box& AABox = GetOrRefreshTimedObject(
                        boxCache, Actor.Objaddr, staticNow, getDataFrameNo,
                        viewer, boxMaxDist,
                        [&]() {
                            Box box(Actor.Objaddr);
                            box.boxId = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.boxId);
                            // SDK1206: Interactor_SingleItemContainer::DustbinBoxID(0x1238) / SafeBoxId(0x127C) 兜底
                            if ((box.boxId < 50 || box.boxId >= 1000) && Off.DustbinBoxID) {
                                uint32_t _bid = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.DustbinBoxID);
                                if (_bid >= 50 && _bid < 1000) box.boxId = _bid;
                                else if (Off.SafeBoxId) {
                                    uint32_t _sid = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.SafeBoxId);
                                    if (_sid >= 50 && _sid < 1000) box.boxId = _sid;
                                }
                            }
                            if (box.boxId >= 50 && box.boxId < 1000) {
                                box.ID = Actor.ID;
                                auto pb = GetIsPBoxinfo(box.boxId);
                                box.Name = pb.Name;
                                box.Image = pb.Image;
                                box.Color = pb.Color;
                                if (box.Name != "None") {
                                    box.UpBoxData();
                                    if (!ZeroPosition(box.RelativeLocation)) return box;
                                }
                            }
                            box.Objaddr = 0;
                            return box;
                        },
                        [](const Box& b) -> const FVector& { return b.RelativeLocation; });
                    if (!AABox.Objaddr) continue;
                    ABox.push_back(AABox);
                }

                //死亡盒子：InventoryPickup_DeadBody 自身继承自 InventoryPickup_Container，
                //直接读该 Actor 的坐标/名称/开启状态，不再误按 Character 读 HealthComp -> LootingBox。
                if (Actor.Type == 5)
                {
                    const float deadMaxDist = (std::max)(开关.尸体显示距离, 开关.盒内显示距离);
                    const Box& AADBox = GetOrRefreshTimedObject(
                        deadBoxCache, Actor.Objaddr, staticNow, getDataFrameNo,
                        viewer, deadMaxDist,
                        [&]() {
                            Box box(Actor.Objaddr);
                            box.bHasOpened = false;
                            if (!GamePositions::ReadActor(Actor.Objaddr, box.RelativeLocation) ||
                                ZeroPosition(box.RelativeLocation)) {
                                box.Objaddr = 0;
                                return box;
                            }

                            const auto readFlag = [](uint64_t address) {
                                uint8_t value = 0;
                                const bool success = mem::Read(address, &value, sizeof(value));
                                return dead_body::ReadFlag(success, value);
                            };
                            dead_body::Evidence identity;
                            if (Off.DeadBodyIsAI)
                                identity.actorAI = readFlag(Actor.Objaddr + Off.DeadBodyIsAI);

                            std::string playerName;
                            if (Off.DeadBodyPlayerName)
                            {
                                const auto wideName = dead_body::ReadPlayerName(Actor.Objaddr + Off.DeadBodyPlayerName,
                                    [](uint64_t address, void* buffer, size_t size) {
                                        return mem::Read(address, buffer, size);
                                    }, [](uint64_t pointer) { return mem::IsValidPointer(pointer); });
                                if (!wideName.empty()) playerName = WstringToUTF8(wideName.c_str());
                            }
                            identity.hasPlayerName = !playerName.empty();

                            uint64_t ownerState = 0;
                            if (dead_body::HasIdentityLayout(Off.DeadBodyPlayerName, Off.DeadBodyIsAI))
                            {
                                // Victim identity is independent of the box's replicated bIsAI byte.
                                dead_body::VictimFlags flags{};
                                const bool gotFlags = mem::Read(Actor.Objaddr + dead_body::sdk1206::kKillInfo +
                                    dead_body::sdk1206::kTakerFlags, &flags, sizeof(flags));
                                identity.victim = dead_body::VictimKind(gotFlags, flags);

                                if (mem::Read(Actor.Objaddr + dead_body::sdk1206::kOwnerPlayerState,
                                    &ownerState, sizeof(ownerState)) && mem::IsValidPointer(ownerState))
                                {
                                    if (Off.bIsPlayerAI)
                                        identity.ownerPlayerStateAI = readFlag(ownerState + Off.bIsPlayerAI);
                                }
                            }

                            if (dead_body::Classify(identity) == dead_body::Kind::AI)
                            {
                                bool isBoss = false;
                                if (Off.DeadBodyOwner && Off.AICharacterTags)
                                {
                                    uint64_t owner = mem::ReadEx<uint64_t>(Actor.Objaddr + Off.DeadBodyOwner);
                                    if (!mem::IsValidPointer(owner))
                                    {
                                        const auto key = GamePositions::ProtectedPointerKey();
                                        owner = ((owner & 0xFFFFFFFFFFULL) ^ key) & 0xFFFFFFFFFFULL;
                                    }
                                    if (mem::IsValidPointer(owner))
                                    {
                                        const uint64_t tags = mem::ReadEx<uint64_t>(owner + Off.AICharacterTags);
                                        if (mem::IsValidPointer(tags))
                                            isBoss = mem::ReadEx<uint8_t>(tags) == 10;
                                    }
                                }
                                identity.ownerBoss = isBoss;
                            }
                            box.DeadBodyKind = dead_body::Classify(identity);
                            switch (box.DeadBodyKind)
                            {
                            case dead_body::Kind::Boss:
                                box.Name = u8"BOSS盒子";
                                break;
                            case dead_body::Kind::AI:
                                box.Name = u8"人机盒子";
                                break;
                            case dead_body::Kind::Player:
                                if (开关.尸体名称 && playerName.empty() && mem::IsValidPointer(ownerState) && Off.PlayerNamePrivate)
                                {
                                    const auto wideName = dead_body::ReadPlayerName(ownerState + Off.PlayerNamePrivate,
                                        [](uint64_t address, void* buffer, size_t size) {
                                            return mem::Read(address, buffer, size);
                                        }, [](uint64_t pointer) { return mem::IsValidPointer(pointer); });
                                    if (!wideName.empty()) playerName = WstringToUTF8(wideName.c_str());
                                }
                                if (开关.尸体名称 && !playerName.empty())
                                    box.Name = playerName + u8"的盒子";
                                else
                                    box.Name = u8"玩家盒子";
                                break;
                            default:
                                box.Name = u8"未知盒子";
                                break;
                            }
                            if (identity.actorAI == dead_body::Flag::Yes && box.DeadBodyKind == dead_body::Kind::Player)
                            {
                                static auto lastIdentityLog = std::chrono::steady_clock::time_point{};
                                const auto now = std::chrono::steady_clock::now();
                                if (now - lastIdentityLog >= std::chrono::seconds(5))
                                {
                                    LOG_DEBUG("死亡盒", "玩家证据覆盖 AI 标记：盒子=0x%llX 受害者=%d 所属玩家状态 AI=%d 含玩家名=%d",
                                        static_cast<unsigned long long>(Actor.Objaddr), static_cast<int>(identity.victim),
                                        static_cast<int>(identity.ownerPlayerStateAI), identity.hasPlayerName ? 1 : 0);
                                    lastIdentityLog = now;
                                }
                            }
                            box.Objaddr = Actor.Objaddr;
                            if (Off.bLooted)
                                box.bHasOpened = mem::ReadEx<uint8_t>(Actor.Objaddr + Off.bLooted) != 0;
                            return box;
                        },
                        [](const Box& b) -> const FVector& { return b.RelativeLocation; });
                    if (!AADBox.Objaddr) continue;
                    ADBox.push_back(AADBox);
                }
                //撤离点显示  拉闸点显示
                if (Actor.Type == 7)
                {
                    const bool isExit = 开关.撤离点显示 &&
                        (Actor.ClassName.find("PlayerExit") != Actor.ClassName.npos
                         || Actor.ClassName.find("EvacArea") != Actor.ClassName.npos);
                    const bool isTrigger = 开关.拉闸点显示 &&
                        Actor.ClassName.find("ExitTrigger") != Actor.ClassName.npos;
                    if (isExit || isTrigger) {
                        const Exit& AAExit = GetOrRefreshTimedObject(
                            exitCache, Actor.Objaddr, staticNow, getDataFrameNo,
                            viewer, 0.f,
                            [&]() {
                                Exit exitObj(Actor.Objaddr);
                                if (!GamePositions::ReadActor(Actor.Objaddr, exitObj.RelativeLocation) ||
                                    ZeroPosition(exitObj.RelativeLocation)) {
                                    exitObj.Objaddr = 0;
                                    return exitObj;
                                }
                                if (isExit) {
                                    // SDK1206: PlayerExitBase::bExitActive(0xC88) / bIsTriggerActive(0xBA8)
                                    if (Off.bExitActive) exitObj.bIsTriggerActive = mem::ReadEx<char>(Actor.Objaddr + Off.bExitActive) != 0;
                                    else if (Off.bIsTriggerActive) exitObj.bIsTriggerActive = mem::ReadEx<char>(Actor.Objaddr + Off.bIsTriggerActive) != 0;
                                    exitObj.Name = u8"撤离点";
                                } else {
                                    exitObj.Name = u8"拉闸点";
                                }
                                return exitObj;
                            },
                            [](const Exit& e) -> const FVector& { return e.RelativeLocation; });
                        if (AAExit.Objaddr) AExit.push_back(AAExit);
                    }
                }

                //调试模式
                if (Actor.Type == 6)
                {
                    debugPickupCandidates.emplace_back(Actor.Objaddr,
                                                       Actor.ClassName);
                }

            }
        }

        if (GamePositions::CurrentBuild() && stableMatchScene &&
            mem::IsValidPointer(Game.ADFMGameState)) {
            const uint64_t rawInteractSystem = mem::ReadEx<uint64_t>(
                Game.ADFMGameState + position_current::GameStateInteractSystemOffset);
            using GamePositions::PointerCheck;
            const uint64_t interactSystem = GamePositions::ResolveProtectedPointer(
                rawInteractSystem,
                [](uint64_t candidate) {
                    if (!mem::IsValidPointer(candidate) || (candidate & 7))
                        return PointerCheck::Invalid;
                    uint64_t data = 0;
                    int32_t count = 0;
                    if (!mem::Read(candidate + position_current::InteractSystemCachedPickupsOffset, &data, sizeof(data)) ||
                        !mem::Read(candidate + position_current::InteractSystemCachedPickupsOffset + sizeof(uint64_t), &count, sizeof(count)))
                        return PointerCheck::ReadFailed;
                    return count >= 0 && count <= 8192 &&
                        (count == 0 || (mem::IsValidPointer(data) && (data & 7ULL) == 0))
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                });
            if (interactSystem) {
                const uint64_t arrayOffset = position_current::InteractSystemCachedPickupsOffset;
                const uint64_t pickupData = mem::ReadEx<uint64_t>(interactSystem + arrayOffset);
                const int32_t pickupCount = mem::ReadEx<int32_t>(interactSystem + arrayOffset + sizeof(uint64_t));
                if (pickupCount > 0 && pickupCount <= 8192 && mem::IsValidPointer(pickupData)) {
                    std::vector<uint64_t> pickupActors(static_cast<size_t>(pickupCount));
                    if (mem::Read(pickupData, pickupActors.data(), pickupActors.size() * sizeof(uint64_t))) {
                        extraPickupCandidates.reserve(
                            extraPickupCandidates.size() +
                            pickupActors.size());
                        for (const uint64_t actor : pickupActors) {
                            if (!mem::IsValidPointer(actor)) continue;
                            extraPickupCandidates.push_back(actor);
                        }
                    }
                }
            }
        }

        // [离散读] 地面物资跨物资分波次刷新：row 指针、协作坐标解码、
        // 身份与校验元数据统一合并；刷新节流与距离门控保持原 5Hz 缓存语义。
        {
            std::vector<uint64_t> pickupCandidates;
            pickupCandidates.reserve(pickupActorAddrs.size() +
                                     debugPickupCandidates.size() +
                                     extraPickupCandidates.size());
            for (uint64_t addr : pickupActorAddrs)
                pickupCandidates.push_back(addr);
            for (const auto& debug : debugPickupCandidates)
                pickupCandidates.push_back(debug.first);
            for (uint64_t addr : extraPickupCandidates)
                pickupCandidates.push_back(addr);

            std::vector<uint64_t> refreshAddrs;
            std::unordered_set<uint64_t> seenCandidates;
            seenCandidates.reserve(pickupCandidates.size());
            for (uint64_t addr : pickupCandidates) {
                if (!seenCandidates.insert(addr).second) continue;
                auto it = pickupCache.find(addr);
                if (it == pickupCache.end()) {
                    refreshAddrs.push_back(addr);
                    continue;
                }
                auto& entry = it->second;
                entry.seenFrame = getDataFrameNo;
                if ((staticNow - entry.last) < kStaticObjectRefreshInterval)
                    continue;
                bool within = true;
                const FVector& p = entry.value.RelativeLocation;
                const bool viewerValid =
                    std::fabs(viewer.X) > 1.f || std::fabs(viewer.Y) > 1.f ||
                    std::fabs(viewer.Z) > 1.f;
                const bool posValid =
                    std::fabs(p.X) > 1.f || std::fabs(p.Y) > 1.f ||
                    std::fabs(p.Z) > 1.f;
                if (viewerValid && posValid && 开关.物品显示距离 > 0.f) {
                    const float dx = p.X - viewer.X;
                    const float dy = p.Y - viewer.Y;
                    const float dz = p.Z - viewer.Z;
                    const float distMeters =
                        std::sqrt(dx * dx + dy * dy + dz * dz) * 0.01f;
                    within = distMeters <= 开关.物品显示距离 + 15.f;
                }
                if (within) refreshAddrs.push_back(addr);
            }
            if (!refreshAddrs.empty()) {
                std::vector<Pickup> refreshed;
                ReadGroundPickupsBatched(refreshAddrs, refreshed);
                for (size_t i = 0; i < refreshAddrs.size(); ++i) {
                    const uint64_t addr = refreshAddrs[i];
                    auto it = pickupCache.find(addr);
                    if (it == pickupCache.end()) {
                        pickupCache.emplace(
                            addr, TimedStaticEntry<Pickup>{
                                      std::move(refreshed[i]), staticNow,
                                      getDataFrameNo});
                    } else {
                        it->second.value = std::move(refreshed[i]);
                        it->second.last = staticNow;
                        it->second.seenFrame = getDataFrameNo;
                    }
                }
            }

            const auto cachedPickup = [&](uint64_t addr) -> const Pickup* {
                auto it = pickupCache.find(addr);
                return it == pickupCache.end() ? nullptr : &it->second.value;
            };
            for (uint64_t addr : pickupActorAddrs) {
                const Pickup* p = cachedPickup(addr);
                if (!p || !p->Objaddr || !mem::IsValidPointer(p->Objaddr))
                    continue;
                if (ZeroPosition(p->RelativeLocation)) continue;
                APickup.push_back(*p);
            }
            for (const auto& debug : debugPickupCandidates) {
                const Pickup* p = cachedPickup(debug.first);
                if (!p || !p->Objaddr || ZeroPosition(p->RelativeLocation))
                    continue;
                Pickup dbg = *p;
                dbg.ClassName = debug.second;
                ADbug.push_back(std::move(dbg));
            }
            std::unordered_set<uint64_t> seenPickups;
            seenPickups.reserve(APickup.size() + extraPickupCandidates.size());
            for (const auto& item : APickup) seenPickups.insert(item.Objaddr);
            for (uint64_t addr : extraPickupCandidates) {
                if (!mem::IsValidPointer(addr) ||
                    !seenPickups.insert(addr).second)
                    continue;
                const Pickup* p = cachedPickup(addr);
                if (!p || !p->Objaddr || ZeroPosition(p->RelativeLocation))
                    continue;
                APickup.push_back(*p);
            }
        }

        // [离散读] 跨角色分批更新：所有角色 L0/L1/L2 各一条批读
        if (!ACharacterPending.empty()) {
            Character::UpdateBatch(ACharacterPending, &ADeadCharacter);
            for (auto& c : ACharacterPending) {
                if (c.Objaddr && c.Objaddr != GData::APawn) ACharacter.push_back(c);
            }
        }

        const auto _gIo3 = mem::ThreadReadIoStats();
        const long long _gi3 = static_cast<long long>(_gIo3.batches);
        //缓存数据给到交换区
        // 仅当本次枚举产出非空角色列表时才替换，避免偶发的空枚举帧把绘制清空 → 闪烁。
        {
            DataA.lock();
            if (!ACharacter.empty()) GData::ACharacter = ACharacter;
            // Keep death notifications until ScatterData consumes them: GetData
            // can run several cycles before ScatterData's snapshot, and a death
            // removed from ACharacter must not be overwritten by an empty list.
            for (const auto& d : ADeadCharacter) {
                if (!d.Objaddr) continue;
                bool known = false;
                for (const auto& existing : GData::ADeadCharacter) {
                    if (existing.Objaddr == d.Objaddr) { known = true; break; }
                }
                if (!known) GData::ADeadCharacter.push_back(d);
            }
            DataA.unlock();
        }

        DataB.lock();
        GData::ABox = ABox;//容器内物品丢给分散处理
        GData::ADBox = ADBox;
        DataB.unlock();

        DrawA.lock();
        GData::APickup = APickup;
        GData::ADbug = ADbug;
        GData::ACodedLock = ACodedLock;
        GData::AExit = AExit;
        DrawA.unlock();

        // [BIGMAP-FIX] 大地图对象未定位即限速重扫：小地图先就绪也不阻止大地图重扫，避免 MapObj 恒为 0
        if (!mem::IsValidPointer(Map::MapObj) && !开关.靶场) {
            static auto lastMapScan = std::chrono::steady_clock::now() - std::chrono::seconds(2);
            auto nmS = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(nmS - lastMapScan).count() >= 400) {
                lastMapScan = nmS;
                playerConditionTimer.clear();
                uintptr_t pcSnap = 0;
                { std::shared_lock<std::shared_mutex> pl(PlayerLock); pcSnap = GData::LPlayere.PlayerController; }
                Map::GetMapObject(pcSnap);
            }
        }

        if ((getDataFrameNo % 300u) == 0u) {
            PruneTimedCache(pickupCache, getDataFrameNo, 300);
            PruneTimedCache(boxCache, getDataFrameNo, 300);
            PruneTimedCache(deadBoxCache, getDataFrameNo, 300);
            PruneTimedCache(codedLockCache, getDataFrameNo, 300);
            PruneTimedCache(exitCache, getDataFrameNo, 300);
        }

        // 检查是否达到 20 秒重置时间
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsedTime = std::chrono::duration_cast<std::chrono::seconds>(now - lastResetTime).count();
        if (elapsedTime >= 20) {
            AFPrt.clear(); // 清空 AFPt
            lastResetTime = now; // 重置计时器
            //std::cout << "已重置 AFPt 和 uniqueObjAddresses" << std::endl;
        }
        const auto _gIo4 = mem::ThreadReadIoStats();
        const long long _gi4 = static_cast<long long>(_gIo4.batches);
        const long long _gc4 = static_cast<long long>(_gIo4.bytes);
        {
            static double _gU=0,_gL=0,_gC=0,_gP=0,_gCo=0; static int _gN=0;
            static auto _gLast = std::chrono::steady_clock::now();
            _gU += (double)(_gi1-_gi0); _gL += (double)(_gi2-_gi1); _gC += (double)(_gi3-_gi2); _gP += (double)(_gi4-_gi3); _gCo += (double)(_gc4-_gc0); _gN++;
            auto _gNow = std::chrono::steady_clock::now();
            if (_gNow - _gLast >= std::chrono::seconds(1)) {
                double _gw = std::chrono::duration<double, std::milli>(_gNow - _gLast).count();
                LOG_DEBUG("数据枚举性能", "周期/秒=%.1f 更新=%.0f 列表=%.0f 分类=%.0f 发布=%.0f 字节=%.0f（每周期批次/字节）",
                    _gN * 1000.0 / _gw, _gU / _gN, _gL / _gN, _gC / _gN, _gP / _gN, _gCo / _gN);
                _gLast = _gNow; _gU=_gL=_gC=_gP=_gCo=0; _gN=0;
            }
        }
        // [限速 30Hz] 33.3ms 周期
        _gdNext += std::chrono::microseconds(33333);
        auto _gdNow = std::chrono::steady_clock::now();
        if (_gdNext > _gdNow) {
            auto _gdUs = std::chrono::duration_cast<std::chrono::microseconds>(_gdNext - _gdNow).count();
            DWORD _gdMs = (DWORD)((_gdUs + 999) / 1000);
            if (_gdMs > 0) Sleep(_gdMs);
        } else {
            _gdNext = _gdNow;
        }
        SwitchToThread();

    }
}

// UWorld::OriginLocation 是当前世界相对坐标到关卡绝对坐标的完整三维原点。
// 比从大地图 HUD 的 Mapinfo 读取更可靠：大地图控件未创建/未打开时 HUD 路径拿不到 MapObj。
// +0x640 = OriginLocation(X,Y,Z)，+0x64C = RequestedOriginLocation(X,Y,Z)；
// 两者一致才写入，避免偏移失效时写入脏值。
static void UpdateWorldOriginFromWorld(uint64_t world) {
    if (!GamePositions::CurrentBuild()) return;
    constexpr uint64_t kOriginOffset = 0x640ULL;
    constexpr uint64_t kOriginBytes = 0x18ULL;
    if (world < 0x10000ULL || world > 0x7FFFFFFFFFFFULL - (kOriginOffset + kOriginBytes) || (world & 7ULL) != 0) return;
    int32_t origin[6]{};
    if (!mem::Read(world + kOriginOffset, origin, sizeof(origin))) return;
    if (origin[0] != origin[3] || origin[1] != origin[4] || origin[2] != origin[5]) return;
    for (int i = 0; i < 3; ++i) {
        if (origin[i] <= -10000000 || origin[i] >= 10000000) return;
    }
    if (origin[0] == 0 && origin[1] == 0 && origin[2] == 0) {
        GamePositions::ResetWorldOrigin();
        return;
    }
    GamePositions::SetWorldOrigin((float)origin[0], (float)origin[1], (float)origin[2]);
}

namespace {
std::atomic<float> g_position_collect_fps{ 0.0f };
}

float PositionCollectFps() {
    return g_position_collect_fps.load(std::memory_order_relaxed);
}

// 周期批量读取玩家属性和装备，解析后发布角色与坐标快照，并处理阵亡通知和世界切换。
// 坐标解析可能走捕获缓存或本地解密回退，采集频率统计包含这部分耗时。
void ScatterData() {
    LOG_DEBUG("线程", "ScatterData 线程 ID=%lu", GetCurrentThreadId());
    // [限速] 数据采集线程最高 120Hz
    auto _sdNext = std::chrono::steady_clock::now();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); // [DIAG] 读取线程提优先级，抵抗游戏占满 CPU 时的调度饥饿
    static VMMDLL_SCATTER_HANDLE data = mem::scatterInit(); //分散初始化
    static VMMDLL_SCATTER_HANDLE bone = mem::scatterInit();
    // Spatial / bone / snapshot caches, keyed by actor Objaddr. Declared here
    // so a world change invalidates all of them together.
    struct SpatialCacheEntry {
        FTransform actor{};
        float yaw = 0.f;
        // Auxiliary per-frame fields that are otherwise reset to defaults in
        // the fresh ACharacter copy on every frame (weapon / visibility).
        float lastRender = 0.f, lastSubmit = 0.f;
        std::uint64_t weaponID = 0, weaponGUID = 0;
        std::uint64_t currentWeapon = 0, currentWeaponDesc = 0, weaponPartNodes = 0;
        std::uint64_t lastSeenFrame = 0;
        std::uint64_t lastDecodeFrame = 0;
    };
    static std::unordered_map<std::uint64_t, SpatialCacheEntry> g_spatialCache;
    // Last known snapshot for AI characters, used to early-cull AI well
    // outside their UI display range before Scatter_Prepare. They stay in the
    // roster via this snapshot and are re-probed at a low rate so entering
    // range / radar markers still update without per-frame scatter cost.
    struct AiCacheEntry {
        FTransform actor{};
        float yaw = 0.f;
        FVector velocity{};
        float curHealth = 0.f;
        float deathHealth = 0.f;
        std::uint64_t boneArray = 0;
        bool hasPos = false;
        std::chrono::steady_clock::time_point lastProbe{};
        std::uint64_t lastSeenFrame = 0;
    };
    static std::unordered_map<std::uint64_t, AiCacheEntry> g_aiCache;
    static std::unordered_map<std::uint64_t, std::array<FVector, 19>> g_boneCache;
    static std::unordered_map<std::uint64_t, Character> g_lastGood;
    // Persistent per-match roster of dead players shown as 阵亡 in the F1
    // tactical panel. Kept out of overlay/map snapshots on purpose.
    static std::unordered_map<std::uint64_t, Character> g_deadRoster;
    struct TargetVelEntry {
        FVector lastPos{};
        FVector estVel{};
        std::chrono::steady_clock::time_point lastChange{};
        bool hasLast = false;
        bool hasEst = false;
    };
    static std::unordered_map<std::uint64_t, TargetVelEntry> g_targetVel;
    static std::uint64_t g_cacheWorld = 0;
    static std::uint64_t g_frameNo = 0;
    static std::uint64_t g_cursor = 0;//分散初始化
    constexpr size_t kDecodeBudget = 64;
    std::array<FTransform, bone_batch::kBoneCount> boneScratch{};
    std::array<std::uint8_t, 1024> weaponScratch{};

    while (!g_exitRequested.load(std::memory_order_relaxed))
    {
        auto _rd0 = std::chrono::steady_clock::now();
        FMinimalViewInfo camSnap{};
        camSnap = afg::runtime::snapshot_legacy_camera();
        const auto _io0 = mem::ThreadReadIoStats();
        //创建一个临时的数据，从交换区拿数据
        std::vector<Character> ACharacter;
        DWORD bytesRead = 0;

        if (true)
        {
            static int s_selfPosMiss = 0;
            const uint64_t pawn = GData::APawn.load(std::memory_order_acquire);
            // 本人地图/雷达位置必须用 Pawn 的 RootComponent+0x220，
            // 不能用摄像机位置（第一人称相机与胶囊体有约 3k 单位偏移）。
            FVector lpPos{};
            const bool haveLpPos =
                GamePositions::ReadActor(pawn, lpPos) &&
                std::isfinite(lpPos.X) && std::isfinite(lpPos.Y) &&
                (std::fabs(lpPos.X) >= 1.f || std::fabs(lpPos.Y) >= 1.f);

            // [缓存] 玩家指针链只在 Pawn 变化或 500ms 到期时重建；其余每圈只读快变量
            static struct LPlayerChain {
                uint64_t pawn = 0;
                uint64_t controller = 0, camMgr = 0, playerState = 0;
                uint64_t healthComp = 0, gpaHealth = 0, blackBoard = 0, currentWeapon = 0;
                uint64_t fireModeSet = 0, ammoSet = 0, currentWeaponDesc = 0;
                uint64_t weaponID = 0, weaponGUID = 0;
                uint64_t fireRecoil = 0;
                uint64_t lastOwnerUin = 0;
                float bulletSpeed = 80000.0f;
                DWORD32 teamId = 0, camp = 0;
                std::chrono::steady_clock::time_point last{};
            } s_chain;
            const auto _now = std::chrono::steady_clock::now();
            const bool _refresh = (s_chain.pawn != pawn) || (s_chain.last.time_since_epoch().count() == 0) ||
                (_now - s_chain.last >= std::chrono::milliseconds(500));
            if (_refresh && mem::IsValidPointer(pawn)) {
                uint64_t controller = 0, playerState = 0, healthComp = 0, blackBoard = 0, lastOwner = 0;
                mem::ReadSpec _a[5] = {
                    {pawn + Off.Controller, &controller, sizeof(controller)},
                    {pawn + Off.APlayerState, &playerState, sizeof(playerState)},
                    {pawn + Off.HealthComp, &healthComp, sizeof(healthComp)},
                    {pawn + Off.BlackBoard, &blackBoard, sizeof(blackBoard)},
                    {pawn + Off.LastOwnerUin, &lastOwner, sizeof(lastOwner)},
                };
                mem::ReadBatch(_a, 5);   // [离散读] 第1层 5 读 -> 1 IOCTL
                auto owned = [pawn](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    uint64_t outer = 0;
                    if (!mem::Read(c + 0x10, &outer, sizeof(outer)))
                        return PointerCheck::ReadFailed;
                    return (outer & 0xFFFFFFFFFFULL) == (pawn & 0xFFFFFFFFFFULL)
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                s_chain.controller = controller & 0xFFFFFFFFFFULL;
                if (controller != 0 && !mem::IsValidPointer(s_chain.controller)) {
                    const auto key = GamePositions::ProtectedPointerKey();
                    s_chain.controller = ((controller & 0xFFFFFFFFFFULL) ^ key) & 0xFFFFFFFFFFULL;
                }
                s_chain.playerState = playerState & 0xFFFFFFFFFFULL;
                s_chain.healthComp = GamePositions::ResolveProtectedPointer(healthComp, owned);
                s_chain.blackBoard = GamePositions::ResolveProtectedPointer(blackBoard, owned);
                s_chain.lastOwnerUin = lastOwner;

                uint64_t camMgr = 0, gpaHealth = 0, currentWeapon = 0; DWORD32 teamId = 0, camp = 0;
                mem::ReadSpec _b[5] = {
                    {s_chain.controller + Off.APlayerCameraManager, &camMgr, sizeof(camMgr)},
                    {s_chain.healthComp + Off.GPAttributeSetHealth, &gpaHealth, sizeof(gpaHealth)},
                    {s_chain.playerState + Off.TeamId, &teamId, sizeof(teamId)},
                    {s_chain.playerState + Off.camp, &camp, sizeof(camp)},
                    {s_chain.blackBoard + Off.CurrentWeapon, &currentWeapon, sizeof(currentWeapon)},
                };
                mem::ReadBatch(_b, 5);   // [离散读] 第2层 5 读 -> 1 IOCTL
                auto cam_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    uint8_t probe[16]{};
                    return mem::Read(c + Off.ViewTarget + 0x10, probe, sizeof(probe))
                        ? PointerCheck::Valid : PointerCheck::ReadFailed;
                };
                auto hs_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    float h = 0.f, mh = 0.f;
                    if (!mem::Read(c + Off.Health, &h, sizeof(h)) ||
                        !mem::Read(c + Off.MaxHealth, &mh, sizeof(mh)))
                        return PointerCheck::ReadFailed;
                    return std::isfinite(h) && std::isfinite(mh) &&
                           h >= 0.f && h <= 100000.f && mh > 0.f && mh <= 100000.f
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                auto weapon_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    uint64_t nodes = 0; uint32_t count = 0;
                    if (!mem::Read(c + Off.WeaponPartNodes, &nodes, sizeof(nodes)) ||
                        !mem::Read(c + Off.WeaponPartNodes + 8, &count, sizeof(count)))
                        return PointerCheck::ReadFailed;
                    if (count > 256u) return PointerCheck::Invalid;
                    if (count == 0) return PointerCheck::Valid;
                    if (!mem::IsValidPointer(nodes) || (nodes & 7))
                        return PointerCheck::Invalid;
                    uint64_t id = 0;
                    if (!mem::Read(nodes, &id, sizeof(id)))
                        return PointerCheck::ReadFailed;
                    return id >= 10000000000ULL && id <= 99999999999ULL
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                auto ammo_set_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    float ammo = 0.f;
                    if (!mem::Read(c + Off.WeaponAmmoCount, &ammo, sizeof(ammo)))
                        return PointerCheck::ReadFailed;
                    return std::isfinite(ammo) && ammo >= 0.f && ammo <= 1000000.f
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                auto fire_mode_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    float mode = 0.f;
                    if (!mem::Read(c + Off.FiringMode, &mode, sizeof(mode)))
                        return PointerCheck::ReadFailed;
                    return std::isfinite(mode) && mode >= 0.f && mode <= 1000.f
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                auto weapon_desc_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    uint64_t id = 0;
                    if (!mem::Read(c + Off.ModularWeaponDescPoorItemId, &id, sizeof(id)))
                        return PointerCheck::ReadFailed;
                    return id >= 10000000000ULL && id <= 99999999999ULL
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                auto weapon_nodes_valid = [](uint64_t c) {
                    using GamePositions::PointerCheck;
                    if (!mem::IsValidPointer(c) || (c & 7)) return PointerCheck::Invalid;
                    uint64_t id = 0;
                    if (!mem::Read(c, &id, sizeof(id)))
                        return PointerCheck::ReadFailed;
                    return id >= 10000000000ULL && id <= 99999999999ULL
                        ? PointerCheck::Valid : PointerCheck::Invalid;
                };
                s_chain.camMgr = GamePositions::ResolveProtectedPointer(camMgr, cam_valid);
                s_chain.gpaHealth = GamePositions::ResolveProtectedPointer(gpaHealth, hs_valid);
                s_chain.currentWeapon = GamePositions::ResolveProtectedPointer(currentWeapon, weapon_valid);
                s_chain.teamId = teamId; s_chain.camp = camp;

                uint64_t weaponID = s_chain.weaponID, weaponGUID = s_chain.weaponGUID;
                uint64_t fireModeSet = 0, ammoSet = 0, weaponDesc = 0, weaponPartNodes = 0;
                mem::ReadSpec _c[6] = {
                    {s_chain.currentWeapon + Off.WeaponID, &weaponID, sizeof(weaponID)},
                    {s_chain.currentWeapon + Off.WeaponGUID, &weaponGUID, sizeof(weaponGUID)},
                    {s_chain.currentWeapon + Off.CachedAttributeSetFireMode, &fireModeSet, sizeof(fireModeSet)},
                    {s_chain.currentWeapon + Off.CachedAttributeSetWeaponAmmo, &ammoSet, sizeof(ammoSet)},
                    {s_chain.currentWeapon + Off.CurrentModularWeaponDesc, &weaponDesc, sizeof(weaponDesc)},
                    {s_chain.currentWeapon + Off.WeaponPartNodes, &weaponPartNodes, sizeof(weaponPartNodes)},
                };
                mem::ReadBatch(_c, 6);   // [离散读] 第3层 6 读 -> 1 IOCTL
                // 12-25 ACE 更新后这些缓存指针也会以 40 位 XOR 保护形式返回；
                // 只截断低 40 位会得到未对齐地址，导致弹药/开火模式恒为 0。
                s_chain.fireModeSet = GamePositions::ResolveProtectedPointer(fireModeSet, fire_mode_valid);
                s_chain.ammoSet = GamePositions::ResolveProtectedPointer(ammoSet, ammo_set_valid);
                s_chain.currentWeaponDesc = GamePositions::ResolveProtectedPointer(weaponDesc, weapon_desc_valid);
                const uint64_t resolvedWeaponNodes =
                    GamePositions::ResolveProtectedPointer(weaponPartNodes, weapon_nodes_valid);
                {
                    uint64_t nodeWeaponId = 0;
                    uint64_t descWeaponId = 0;
                    bool nodeOk = false;
                    bool descOk = false;
                    const bool wantNode = resolvedWeaponNodes != 0;
                    const bool wantDesc =
                        !weaponID && s_chain.currentWeaponDesc != 0;
                    if (wantNode || wantDesc) {
                        mem::ReadSpec tail[2] = {};
                        int tailCount = 0;
                        const int nodeIndex = wantNode ? tailCount : -1;
                        if (wantNode) {
                            tail[tailCount++] = { resolvedWeaponNodes,
                                                  &nodeWeaponId,
                                                  sizeof(nodeWeaponId) };
                        }
                        const int descIndex = wantDesc ? tailCount : -1;
                        if (wantDesc) {
                            tail[tailCount++] = {
                                s_chain.currentWeaponDesc +
                                    Off.ModularWeaponDescPoorItemId,
                                &descWeaponId, sizeof(descWeaponId)
                            };
                        }
                        bool tailOk[2] = { false, false };
                        mem::ReadBatchChecked(
                            tail, static_cast<size_t>(tailCount), tailOk);
                        nodeOk = nodeIndex >= 0 && tailOk[nodeIndex];
                        descOk = descIndex >= 0 && tailOk[descIndex];
                    }
                    if (nodeOk && nodeWeaponId) weaponID = nodeWeaponId;
                    if (!weaponID && descOk) weaponID = descWeaponId;
                }
                s_chain.weaponID = weaponID;
                s_chain.weaponGUID = weaponGUID;
                {
                    // GetBulletSpeed 会写 FireRecoil；用局部对象求值，避免在锁内做 IO/写共享状态。
                    Character fireProbe;
                    fireProbe.CurrentWeapon = s_chain.currentWeapon;
                    fireProbe.FireRecoil = s_chain.fireRecoil;
                    const float probedSpeed = fireProbe.GetBulletSpeed();
                    if (std::isfinite(probedSpeed) && probedSpeed > 1.0f && probedSpeed < 1.0e7f) {
                        s_chain.bulletSpeed = probedSpeed;
                    } else if (!std::isfinite(s_chain.bulletSpeed) || s_chain.bulletSpeed <= 1.0f) {
                        s_chain.bulletSpeed = 80000.0f; // 读取失败时保守兜底（cm/s，约 800m/s）
                    }
                    s_chain.fireRecoil = fireProbe.FireRecoil;
                }
                s_chain.pawn = pawn;
                s_chain.last = _now;
            }

            // [离散读] 快变量每圈 5 读 -> 1 IOCTL（30Hz）
            float isAlive = 0, ammo = 0, firingMode = 0;
            char zoom = 0, firing = 0;
            const bool haveFastVars = mem::IsValidPointer(s_chain.blackBoard);
            if (haveFastVars) {
                mem::ReadSpec _d[5] = {
                    {s_chain.gpaHealth + Off.IsAlive, &isAlive, sizeof(isAlive)},
                    {s_chain.ammoSet + Off.WeaponAmmoCount, &ammo, sizeof(ammo)},
                    {s_chain.fireModeSet + Off.FiringMode, &firingMode, sizeof(firingMode)},
                    {s_chain.blackBoard + Off.bIsZooming, &zoom, sizeof(zoom)},
                    {s_chain.blackBoard + Off.bIsFiring, &firing, sizeof(firing)},
                };
                mem::ReadBatch(_d, 5);       // 1 IOCTL
            }

            // 所有 IO/解密完成后，只在提交快照时短暂持有 PlayerLock，
            // 避免阻塞 240Hz 渲染线程与 AimThread 的锁请求。
            {
                std::unique_lock<std::shared_mutex> playerLk(PlayerLock);
                GData::LPlayere.Objaddr = pawn;
                if (haveLpPos) {
                    GData::LPlayere.RelativeLocation = lpPos;
                    s_selfPosMiss = 0;
                } else if (pawn == 0 || ++s_selfPosMiss >= 30) {
                    // Self read failed persistently (or pawn gone): drop the stale
                    // position so Draw falls back to the camera instead of freezing.
                    GData::LPlayere.RelativeLocation = FVector{ 0, 0, 0 };
                }
                GData::LPlayere.LastOwnerUin = s_chain.lastOwnerUin;
                GData::LPlayere.PlayerController = s_chain.controller;
                GData::FCameraCacheEntry.store(s_chain.camMgr + Off.ViewTarget + 0x10, std::memory_order_release);
                GData::LPlayere.APlayerState = s_chain.playerState;
                GData::LPlayere.TeamId = 开关.大战场 ? s_chain.camp : s_chain.teamId;
                GData::LPlayere.HealthComp = s_chain.healthComp;
                GData::LPlayere.GPAttributeSetHealth = s_chain.gpaHealth;
                GData::LPlayere.BlackBoard = s_chain.blackBoard;
                GData::LPlayere.CurrentWeapon = s_chain.currentWeapon;
                GData::LPlayere.CachedAttributeSetFireMode = s_chain.fireModeSet;
                GData::LPlayere.CachedAttributeSetWeaponAmmo = s_chain.ammoSet;
                GData::LPlayere.WeaponID = s_chain.weaponID;
                GData::LPlayere.WeaponGUID = s_chain.weaponGUID;
                GData::LPlayere.FireRecoil = s_chain.fireRecoil;
                GData::LastWeaponGUID = s_chain.weaponGUID;
                GData::LastWeaponID = s_chain.weaponID;
                GData::LastBulletSpeed = s_chain.bulletSpeed;
                if (haveFastVars) {
                    GData::LPlayere.IsAlive = isAlive;
                    GData::LPlayere.WeaponAmmoCount = ammo;
                    GData::LPlayere.FiringMode = firingMode;
                    GData::LPlayere.bIsZooming = zoom;
                    GData::LPlayere.bIsFiring = firing;
                }
            }
        }

        std::vector<Character> deadFromGetData;
        DataA.lock();
        ACharacter = GData::ACharacter;
        deadFromGetData.swap(GData::ADeadCharacter);
        DataA.unlock();
        bool worldChangedThisCycle = false;

        // LOD selection must happen before Scatter_Prepare: skipped characters
        // only prepare the few fields their SkipDecode path reads.
        std::vector<char> hasSpatial(ACharacter.size(), 0);
        std::vector<char> scatterActive(ACharacter.size(), 1);
        {
            ++g_frameNo;
            std::uint64_t worldNow = 0;
            { std::shared_lock<std::shared_mutex> gl(GameLock); worldNow = GData::Game.Uworld; }
            if (worldNow != g_cacheWorld) {
                // Actor addresses are recycled across matches; never carry a
                // spatial/orientation snapshot into a new world.
                worldChangedThisCycle = true;
                g_cacheWorld = worldNow;
                g_spatialCache.clear();
                g_aiCache.clear();
                g_boneCache.clear();
                g_lastGood.clear();
                g_deadRoster.clear();
                g_targetVel.clear();
                g_cursor = 0;
                Map::ResetForWorld();
            }
            UpdateWorldOriginFromWorld(worldNow);
            const float camX = camSnap.Location.X, camY = camSnap.Location.Y, camZ = camSnap.Location.Z;
            const size_t n = ACharacter.size();
            std::vector<char> dec(n, 0);

            // 1) Restore complete cached spatial state (and cached weapon /
            //    visibility aux fields) before selection.
            for (size_t ci = 0; ci < n; ++ci) {
                auto& c = ACharacter[ci];
                if (!c.Objaddr) continue;
                auto it = g_spatialCache.find(c.Objaddr);
                if (it == g_spatialCache.end()) continue;
                c.FActor = it->second.actor;
                c.RelativeLocation = c.FActor.Translation;
                c.RotationYaw = it->second.yaw;
                c.PositionValid = std::isfinite(c.FActor.Translation.X) &&
                    std::isfinite(c.FActor.Translation.Y) && std::isfinite(c.FActor.Translation.Z) &&
                    (c.FActor.Translation.X != 0.f || c.FActor.Translation.Y != 0.f || c.FActor.Translation.Z != 0.f);
                if (!c.bIsAI) {
                    c.LastRenderTimeOnScreen = it->second.lastRender;
                    c.LastSubmitTime = it->second.lastSubmit;
                    c.WeaponID = it->second.weaponID;
                    c.WeaponGUID = it->second.weaponGUID;
                    c.CurrentWeapon = it->second.currentWeapon;
                    c.CurrentWeaponDesc = it->second.currentWeaponDesc;
                    c.WeaponPartNodes = it->second.weaponPartNodes;
                }
                hasSpatial[ci] = 1;
                it->second.lastSeenFrame = g_frameNo;
            }

            // 1b) Restore the last known AI snapshot so culled AI keep a stable
            //     position for the roster/snapshot and can be distance-tested.
            for (size_t ci = 0; ci < n; ++ci) {
                auto& c = ACharacter[ci];
                if (!c.bIsAI || !c.Objaddr) continue;
                auto it = g_aiCache.find(c.Objaddr);
                if (it == g_aiCache.end()) continue;
                auto& e = it->second;
                e.lastSeenFrame = g_frameNo;
                if (!e.hasPos) continue;
                c.FActor = e.actor;
                c.RelativeLocation = e.actor.Translation;
                c.RotationYaw = e.yaw;
                c.PositionValid = std::isfinite(c.FActor.Translation.X) &&
                    std::isfinite(c.FActor.Translation.Y) &&
                    std::isfinite(c.FActor.Translation.Z) &&
                    (c.FActor.Translation.X != 0.f || c.FActor.Translation.Y != 0.f ||
                     c.FActor.Translation.Z != 0.f);
                c.Velocity = e.velocity;
                c.CurHealth = e.curHealth;
                c.DeathHealth = e.deathHealth;
                c.BoneArray = e.boneArray;
            }

            // 2) Decode real players in real time every frame so positions
            //    (overlay, big map markers, teammate vitals) never freeze/skip.
            //    The 64-player cap is only a safety bound; normal matches have
            //    fewer than 20 real players and decode all of them.
            std::vector<std::pair<float, size_t>> players;
            players.reserve(n);
            for (size_t ci = 0; ci < n; ++ci) {
                const auto& c = ACharacter[ci];
                if (c.bIsAI || !c.Objaddr) continue;
                const float dx = c.FActor.Translation.X - camX;
                const float dy = c.FActor.Translation.Y - camY;
                const float dz = c.FActor.Translation.Z - camZ;
                const float distSq = (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz))
                    ? (dx * dx + dy * dy + dz * dz) : 1.0e30f;
                players.emplace_back(distSq, ci);
            }
            if (players.size() > kDecodeBudget) {
                std::partial_sort(players.begin(), players.begin() + kDecodeBudget, players.end(),
                    [](const std::pair<float, size_t>& a, const std::pair<float, size_t>& b) {
                        return a.first < b.first;
                    });
                players.resize(kDecodeBudget);
            }
            for (const auto& pl : players) dec[pl.second] = 1;

            // 3) Apply skip flags; aux fields are already restored above.
            for (size_t ci = 0; ci < n; ++ci) {
                auto& c = ACharacter[ci];
                c.SkipDecode = c.bIsAI || !dec[ci];
            }

            // 3b) Early-cull AI that are well outside their UI display radius
            //     before Scatter_Prepare, so range-external AI no longer
            //     occupy scatter items / Scatter_Read slots every frame.
            //     - Real players are never culled (they are not bIsAI).
            //     - AI unknown to the cache runs once to establish position.
            //     - Cold AI gets a bounded, low-rate range probe; AI near/inside
            //       the display distance (with a hysteresis margin) stays hot.
            {
                const auto probeNow = std::chrono::steady_clock::now();
                constexpr float kAiKeepMarginM = 15.0f;
                // When the AI radar/tactical list is enabled, out-of-range AI
                // still need periodic position updates; keep them at a higher
                // probe rate while remaining far cheaper than per-frame reads.
                const size_t aiProbeBudget = 开关.绘制人机雷达 ? 24u : 8u;
                const auto probeInterval = std::chrono::milliseconds(开关.绘制人机雷达 ? 100 : 250);
                std::vector<std::pair<std::chrono::steady_clock::time_point, size_t>> dueProbes;
                dueProbes.reserve(n);
                for (size_t ci = 0; ci < n; ++ci) {
                    auto& c = ACharacter[ci];
                    if (!c.bIsAI || !c.Objaddr) continue;
                    auto it = g_aiCache.find(c.Objaddr);
                    if (it == g_aiCache.end() || !it->second.hasPos) continue;
                    auto& e = it->second;
                    e.lastSeenFrame = g_frameNo;
                    const float dx = e.actor.Translation.X - camX;
                    const float dy = e.actor.Translation.Y - camY;
                    const float dz = e.actor.Translation.Z - camZ;
                    const float distSq = (std::isfinite(dx) && std::isfinite(dy) && std::isfinite(dz))
                        ? (dx * dx + dy * dy + dz * dz) : 1.0e30f;
                    const float distM = std::sqrt(distSq) * 0.01f;
                    const float maxDist = (c.PlayerNamePrivate == "Boss")
                        ? 开关.老大显示距离 : 开关.人机显示距离;
                    if (maxDist > 0.f && distM < maxDist + kAiKeepMarginM) continue;
                    scatterActive[ci] = 0;
                    if (probeNow - e.lastProbe >= probeInterval)
                        dueProbes.emplace_back(e.lastProbe, ci);
                }
                if (!dueProbes.empty()) {
                    std::sort(dueProbes.begin(), dueProbes.end(),
                        [](const std::pair<std::chrono::steady_clock::time_point, size_t>& a,
                           const std::pair<std::chrono::steady_clock::time_point, size_t>& b) {
                            return a.first < b.first;
                        });
                    const size_t take = (std::min)(dueProbes.size(), aiProbeBudget);
                    for (size_t k = 0; k < take; ++k)
                        scatterActive[dueProbes[k].second] = 1;
                }
                if ((g_frameNo % 300u) == 0u) {
                    const std::uint64_t cutoff = g_frameNo > 300u ? g_frameNo - 300u : 0u;
                    for (auto it = g_aiCache.begin(); it != g_aiCache.end();) {
                        if (it->second.lastSeenFrame < cutoff) it = g_aiCache.erase(it);
                        else ++it;
                    }
                    if (g_aiCache.size() > 4096) g_aiCache.clear();
                }
            }
        }

        //分散hp,坐标等等
        bool anyPrep = false;
        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            if (!scatterActive[i]) continue;
            ACharacter[i].Scatter_Prepare(data);
            anyPrep = true;
        }

        uint64_t fireRecoilAddr = 0;
        { std::shared_lock<std::shared_mutex> pl(PlayerLock); fireRecoilAddr = GData::LPlayere.FireRecoil; }
        const bool prepRecoil = mem::IsValidPointer(fireRecoilAddr);
        const uintptr_t fireRecoilTargetAddr = prepRecoil ? (fireRecoilAddr + Off.FireRecoilTargetRotation) : 0;
        if (prepRecoil) {
            mem::scatterPrep(data, fireRecoilTargetAddr, sizeof(FVector2D)); // 分散读取单发后坐力 TargetRotation {X=Yaw,Y=Pitch}
            anyPrep = true;
        }

        const uintptr_t mapObj = Map::MapObj.load(std::memory_order_acquire);
        const uintptr_t miniMapObj = Map::MiniMapObj.load(std::memory_order_acquire);
        const bool prepMap = mem::IsValidPointer(mapObj);
        if (prepMap) {
            mem::scatterPrep(data, mapObj + Off.preShouldDrawOffset, sizeof(char));   // 0x9CC 大地图是否需绘制
            mem::scatterPrep(data, mapObj + Off.MapWorldCenter, sizeof(FVector));     // WorldCenter
            mem::scatterPrep(data, mapObj + Off.MapWorldExtent, sizeof(FVector));     // WorldExtent(半幅)
            mem::scatterPrep(data, mapObj + Off.MapBigScale, sizeof(float));          // CurrentScale(大)
            mem::scatterPrep(data, mapObj + Off.MapPlayerUV, sizeof(FVector2D));      // 大地图自身玩家UV
            mem::scatterPrep(data, mapObj + Off.MapinfoOffset, sizeof(Mapinfo));     // 大地图 Mapinfo(24B)
            anyPrep = true;
        }

        const bool prepMiniMap = mem::IsValidPointer(miniMapObj);
        if (prepMiniMap) {
            mem::scatterPrep(data, miniMapObj + Off.CurrentScaleOffset, sizeof(float));
            mem::scatterPrep(data, miniMapObj + Off.MapPlayerUV, sizeof(FVector2D)); // 本人地图UV
            anyPrep = true;
        }

        auto _rdData0 = std::chrono::steady_clock::now();
        const auto _ioD0 = mem::ThreadReadIoStats();
        if (anyPrep)
            mem::scatterExec(data);
        auto _rdData1 = std::chrono::steady_clock::now();
        const auto _ioD1 = mem::ThreadReadIoStats();

        char DrawMap = false;
        FVector bigWC = { 0,0,0 };
        FVector bigWE = { 0,0,0 };
        float bigScale = 1.0f;
        float CurrentScale = 10;
        FVector2D playerUV = { 0,0 };
        FVector2D bigPlayerUV = { 0,0 };
        FRotator Recoil = { 0,0,0 };
        FVector2D recoilTarget = { 0,0 };
        Mapinfo bigMapInfo{};
        bool gotMapInfo = false;
        const auto mapInfoSane = [](const Mapinfo& mi) {
            return std::isfinite(mi.X) && std::isfinite(mi.Y) &&
                   std::isfinite(mi.W) && std::isfinite(mi.H) &&
                   mi.W > 1.0f && mi.H > 1.0f && mi.W < 1.0e6f && mi.H < 1.0e6f &&
                   std::fabs(mi.X) < 1.0e7f && std::fabs(mi.Y) < 1.0e7f &&
                   std::abs(mi.MapZ) < 10000000;
        };

        bool gotRecoil = false;
        if (prepRecoil) {
            DWORD got = 0;
            mem::scatterRead(data, fireRecoilTargetAddr, sizeof(FVector2D), (PBYTE)&recoilTarget, &got); // 分散读取单发后坐力
            gotRecoil = (got == sizeof(FVector2D));
        }

        bool gotMap = false;
        bool gotDrawMap = false;
        if (prepMap) {
            DWORD g0 = 0, g1 = 0, g2 = 0, g3 = 0, g4 = 0;
            char drawMapRead = 0;
            mem::scatterRead(data, mapObj + Off.preShouldDrawOffset, sizeof(char), (PBYTE)&drawMapRead, &g0);
            mem::scatterRead(data, mapObj + Off.MapWorldCenter, sizeof(FVector), (PBYTE)&bigWC, &g1);
            mem::scatterRead(data, mapObj + Off.MapWorldExtent, sizeof(FVector), (PBYTE)&bigWE, &g2);
            mem::scatterRead(data, mapObj + Off.MapBigScale, sizeof(float), (PBYTE)&bigScale, &g3);
            mem::scatterRead(data, mapObj + Off.MapPlayerUV, sizeof(FVector2D), (PBYTE)&bigPlayerUV, &g4);//大地图自身的本人UV
            DWORD g5 = 0;
            mem::scatterRead(data, mapObj + Off.MapinfoOffset, sizeof(Mapinfo), (PBYTE)&bigMapInfo, &g5);
            gotDrawMap = (g0 == sizeof(char));
            if (gotDrawMap) DrawMap = drawMapRead != 0;
            gotMap = (g1 == sizeof(FVector) && g2 == sizeof(FVector) && g3 == sizeof(float) && g4 == sizeof(FVector2D));
            gotMapInfo = (g5 == sizeof(Mapinfo));
        }

        bool gotMiniMap = false;
        if (prepMiniMap) {
            DWORD g0 = 0, g1 = 0;
            mem::scatterRead(data, miniMapObj + Off.CurrentScaleOffset, sizeof(float), (PBYTE)&CurrentScale, &g0);
            mem::scatterRead(data, miniMapObj + Off.MapPlayerUV, sizeof(FVector2D), (PBYTE)&playerUV, &g1);//本人地图UV
            gotMiniMap = (g0 == sizeof(float) && g1 == sizeof(FVector2D));
        }

        {
            std::unique_lock<std::shared_mutex> ml(MapLock);
            if (!prepMap) {
                Map::DrawMap = 0;
                Map::s_WC = bigWC;
                Map::s_WE = bigWE;
                Map::s_BigScale = bigScale;
                Map::s_MapRectReady = 0;
                Map::s_PlayerUV = (playerUV.X > 0.0001f || playerUV.Y > 0.0001f) ? playerUV : FVector2D{ 0, 0 };
            } else {
                if (gotDrawMap) Map::DrawMap = DrawMap ? 1 : 0;
                // Only overwrite the map viewport when the scatter read
                // succeeded and the rectangle is usable; a failed read must
                // not blank Map for a frame (markers vanish then reappear).
                if (gotMapInfo && mapInfoSane(bigMapInfo)) Map::Map = bigMapInfo;
                if (gotMap) {
                    Map::s_WC = bigWC;
                    Map::s_WE = bigWE;
                    Map::s_BigScale = bigScale;
                    if (bigScale > 0.01f && bigScale < 1000.0f) Map::s_Zoom = bigScale;
                    Map::s_MapRectReady = (bigWE.X > 1.0f && bigWE.Y > 1.0f);
                    // 大地图自身的本人UV优先（大地图正北朝上；小地图会随视角旋转，方向不一致）
                    if (bigPlayerUV.X > 0.0001f || bigPlayerUV.Y > 0.0001f) Map::s_PlayerUV = bigPlayerUV;
                    else if (gotMiniMap) Map::s_PlayerUV = playerUV;
                }
            }
            if (!prepMiniMap) Map::CurrentScale = CurrentScale;
            else if (gotMiniMap) Map::CurrentScale = CurrentScale;
        }
        if (prepMap && gotMapInfo && mapInfoSane(bigMapInfo))
            GamePositions::SetWorldOrigin((float)bigMapInfo.MapX, (float)bigMapInfo.MapY, (float)bigMapInfo.MapZ);
        {
            const bool recoilSane = gotRecoil &&
                std::isfinite(recoilTarget.X) && std::isfinite(recoilTarget.Y) &&
                std::fabs(recoilTarget.X) < 30.0f && std::fabs(recoilTarget.Y) < 30.0f;
            bool firingNow = false;
            { std::shared_lock<std::shared_mutex> pl(PlayerLock); firingNow = GData::LPlayere.bIsFiring != 0; }
            FRotator outRecoil{ 0, 0, 0 };
            if (recoilSane && firingNow) {
                // TargetRotation 是当前这一发的后坐力目标值（X=Yaw, Y=Pitch，约 0.2~0.4°），
                // 不是累计值；作为预告偏移用于弹道补偿，使下一发子弹抬升后仍落在准星上。
                outRecoil.Pitch = recoilTarget.Y;
                outRecoil.Yaw = recoilTarget.X;
                outRecoil.Roll = 0.0f;
            }
            std::unique_lock<std::shared_mutex> pl(PlayerLock);
            GData::LPlayere.Recoil = outRecoil;
        }
        // Mapinfo 已并入主 scatter 批每帧读取（24B 连续结构，见上）；这里只保留
        // ~0.25s 的直读兜底：scatter 批被数百角色读打爆导致 Mapinfo 读不回时，
        // 单条直读并校验 W/H 后才允许覆盖，避免偶发失败把整图参数清零。
        {
            static auto lastMapInfo = std::chrono::steady_clock::now() - std::chrono::seconds(9);
            auto nMapInfo = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(nMapInfo - lastMapInfo).count() >= 250) {
                lastMapInfo = nMapInfo;
                if (mem::IsValidPointer(mapObj)) {
                    if (!(prepMap && gotMapInfo && mapInfoSane(bigMapInfo))) {
                        Mapinfo fallback{};
                        if (mem::Read(mapObj + Off.MapinfoOffset, &fallback, sizeof(fallback)) &&
                            mapInfoSane(fallback)) {
                            {
                                std::unique_lock<std::shared_mutex> ml(MapLock);
                                Map::Map = fallback;
                            }
                            GamePositions::SetWorldOrigin((float)fallback.MapX, (float)fallback.MapY, (float)fallback.MapZ);
                        }
                    }
                    // 直读覆盖：scatter 批被数百角色读打爆时地图字段常读不回(返回0)，这里用单条直读兜底
                    float _sc = mem::ReadEx<float>(mapObj + Off.MapBigScale);
                    float _ux = mem::ReadEx<float>(mapObj + Off.MapPlayerUV);
                    float _uy = mem::ReadEx<float>(mapObj + Off.MapPlayerUV + 4);
                    bool havePlayerUV = std::isfinite(_ux) && std::isfinite(_uy) &&
                        (_ux > 0.0001f || _ux < -0.0001f || _uy > 0.0001f || _uy < -0.0001f);
                    float _mux = _ux, _muy = _uy;
                    if (!havePlayerUV && mem::IsValidPointer(miniMapObj)) {
                        float a = mem::ReadEx<float>(miniMapObj + Off.MapPlayerUV);
                        float b = mem::ReadEx<float>(miniMapObj + Off.MapPlayerUV + 4);
                        if (std::isfinite(a) && std::isfinite(b) &&
                            (a > 0.0001f || a < -0.0001f || b > 0.0001f || b < -0.0001f)) {
                            _mux = a; _muy = b; havePlayerUV = true;
                        }
                    }
                    std::unique_lock<std::shared_mutex> ml(MapLock);
                    if (std::isfinite(_sc) && _sc > 0.01f && _sc < 1000.0f) Map::s_Zoom = _sc;
                    // 锚点：大地图自身玩家屏幕UV优先（游戏算好的本人位置）；
                    // 直读失败时保留上一帧有效值，不能清零导致整图标记跳动。
                    if (havePlayerUV) Map::s_PlayerUV = FVector2D{ _mux, _muy };
                }
            }
        }

        //printf("X->%.1f|Y->%.1f|W->%.1f|H->%.1f|MapX->%.1f|MapY->%.1f\n", Map::Map.X, Map::Map.Y, Map::Map.W, Map::Map.H, Map::Map.MapX, Map::Map.MapY);

        // Real-time decode: no wall-clock cutoff may turn a player into
        // SkipDecode after Scatter_Prepare (that made map markers vanish).
        auto _rdS0 = std::chrono::steady_clock::now();
        const auto _ioS0 = mem::ThreadReadIoStats();
        {
            // Prepare each real player's position task from the already
            // executed scatter results, then decode independent players on the
            // cooperative single-thread batch scheduler. All Character writes
            // and cache updates stay on this thread after the batch completes.
            std::vector<CharacterDecodeTask> positionTasks(ACharacter.size());
            std::vector<CharacterDecodeResult> positionResults(ACharacter.size());
            bool anyPositionDecode = false;
            for (size_t ci = 0; ci < ACharacter.size(); ++ci) {
                positionTasks[ci] = ACharacter[ci].PreparePositionDecode(data);
                anyPositionDecode = anyPositionDecode || positionTasks[ci].needDecode;
            }
            if (anyPositionDecode) {
                DecodeCharacterPositions(positionTasks, positionResults);
            }
            for (size_t ci = 0; ci < ACharacter.size(); ++ci) {
                auto& c = ACharacter[ci];
                if (!scatterActive[ci]) continue;
                c.Scatter_Read(data, !c.SkipDecode && hasSpatial[ci] != 0,
                               &positionResults[ci]);
            }

            // Persist the latest AI snapshot and refresh stamp for the early
            // culling pass on subsequent frames.
            {
                const auto probeDone = std::chrono::steady_clock::now();
                for (size_t ci = 0; ci < ACharacter.size(); ++ci) {
                    auto& c = ACharacter[ci];
                    if (!c.bIsAI || !c.Objaddr || !scatterActive[ci]) continue;
                    auto& e = g_aiCache[c.Objaddr];
                    e.lastSeenFrame = g_frameNo;
                    e.lastProbe = probeDone;
                    if (c.PositionValid) {
                        e.actor = c.FActor;
                        e.yaw = c.RotationYaw;
                        e.velocity = c.Velocity;
                        e.curHealth = c.CurHealth;
                        e.deathHealth = c.DeathHealth;
                        e.boneArray = c.BoneArray;
                        e.hasPos = true;
                    }
                }
            }

            // [移动靶速度兜底] 靶场轨道靶/脚本位移目标的 CharacterMovement.Velocity 恒为 0，
            // 用角色世界位置历史估算速度写回 Velocity；真实玩家引擎速度有效时保留原值。
            {
                const auto velNow = std::chrono::steady_clock::now();
                constexpr float kMinMove = 0.05f;
                constexpr float kMaxMove = 3000.0f;
                constexpr float kAlpha = 0.5f;
                for (size_t ci = 0; ci < ACharacter.size(); ++ci) {
                    if (!scatterActive[ci]) continue;
                    auto& c = ACharacter[ci];
                    if (!c.Objaddr || !c.PositionValid || c.BisMyTeam) continue;
                    const FVector p = c.RelativeLocation;
                    if (!std::isfinite(p.X) || !std::isfinite(p.Y) || !std::isfinite(p.Z)) continue;
                    auto& e = g_targetVel[c.Objaddr];
                    if (!e.hasLast) {
                        e.lastPos = p;
                        e.lastChange = velNow;
                        e.hasLast = true;
                    } else {
                        const float dx = p.X - e.lastPos.X;
                        const float dy = p.Y - e.lastPos.Y;
                        const float dz = p.Z - e.lastPos.Z;
                        const float distSq = dx * dx + dy * dy + dz * dz;
                        if (distSq > kMinMove * kMinMove) {
                            const float dt = std::chrono::duration<float>(velNow - e.lastChange).count();
                            if (dt >= 0.004f && dt <= 0.25f && distSq < kMaxMove * kMaxMove) {
                                const FVector inst{ dx / dt, dy / dt, dz / dt };
                                if (e.hasEst) {
                                    e.estVel = e.estVel * (1.0f - kAlpha) + inst * kAlpha;
                                } else {
                                    e.estVel = inst;
                                    e.hasEst = true;
                                }
                            } else {
                                e.hasEst = false;
                                e.estVel = FVector{};
                            }
                            e.lastPos = p;
                            e.lastChange = velNow;
                        } else {
                            const float idle = std::chrono::duration<float>(velNow - e.lastChange).count();
                            if (idle > 0.15f) {
                                e.hasEst = false;
                                e.estVel = FVector{};
                            }
                        }
                    }
                    const float engSq = c.Velocity.X * c.Velocity.X + c.Velocity.Y * c.Velocity.Y + c.Velocity.Z * c.Velocity.Z;
                    const bool engineUsable = std::isfinite(engSq) && engSq > 1.0f;
                    if (!engineUsable && e.hasEst) {
                        c.Velocity = e.estVel;
                    }
                }
            }

            // 6) Store complete valid spatial state for decoded characters.
            for (size_t ci = 0; ci < ACharacter.size(); ++ci) {
                auto& c = ACharacter[ci];
                if (!c.SkipDecode && c.PositionValid && c.Objaddr) {
                    auto& e = g_spatialCache[c.Objaddr];
                    e.actor = c.FActor;
                    e.yaw = c.RotationYaw;
                    e.lastSeenFrame = g_frameNo;
                    e.lastDecodeFrame = g_frameNo;
                }
            }
            // 7) Periodic stale-entry sweep; world change clears immediately.
            if ((g_frameNo % 30) == 0) {
                const std::uint64_t cutoff = g_frameNo > 120 ? g_frameNo - 120 : 0;
                for (auto it = g_spatialCache.begin(); it != g_spatialCache.end();) {
                    if (it->second.lastSeenFrame < cutoff) it = g_spatialCache.erase(it);
                    else ++it;
                }
            }
        }
        auto _rdS1 = std::chrono::steady_clock::now();
        const auto _ioS1 = mem::ThreadReadIoStats();
        // 不再在这里删除 PositionValid=false 的角色：保留到快照阶段，用"上次有效快照"补位，
        // 否则单帧解密失败会让角色从绘制列表里消失 → 闪烁。有效判定在快照阶段处理。

        //拿基础信息的同时分散骨骼信息
        std::vector<char> bonePrepMask(ACharacter.size(), 0);
        bool anyBonePrep = false;
        bool atkBoneHandled = false;
        {
            const float bcx = camSnap.Location.X;
            const float bcy = camSnap.Location.Y;
            const float bcz = camSnap.Location.Z;
            // Bone refresh is distance/UI-filtered for both real players and AI:
            // only characters inside the relevant UI display distance are read,
            // and at most the nearest kVisibleBoneBudget characters per frame.
            // The bone cache below covers skipped frames without flicker.
            constexpr size_t kBoneBudget = 32;
            const size_t bn = ACharacter.size();
            std::vector<std::pair<float, size_t>> cand;
            cand.reserve(bn);
            for (size_t i = 0; i < bn; i++) {
                auto& c = ACharacter[i];
                if (!c.PositionValid || c.BisMyTeam) continue;
                if (c.FActor.Translation.X == 0 && c.FActor.Translation.Y == 0 && c.FActor.Translation.Z == 0) continue;
                if (c.IsAlive == 3) c.CurHealth = c.DeathHealth;
                c.bIsVisual = !(c.LastRenderTimeOnScreen - c.LastSubmitTime >= 0.028);
                if (c.IsAlive == 2.0f) continue;
                const float dx = c.FActor.Translation.X - bcx;
                const float dy = c.FActor.Translation.Y - bcy;
                const float dz = c.FActor.Translation.Z - bcz;
                if (!std::isfinite(dx) || !std::isfinite(dy) || !std::isfinite(dz)) continue;
                const float distSq = dx * dx + dy * dy + dz * dz;
                const float distM = std::sqrt(distSq) * 0.01f;
                float maxDist = 0.f;
                if (!c.bIsAI) maxDist = 开关.玩家显示距离;
                else if (c.PlayerNamePrivate == "Boss") maxDist = 开关.老大显示距离;
                else maxDist = 开关.人机显示距离;
                if (!(maxDist > 0.f) || distM >= maxDist) continue;
                cand.emplace_back(distSq, i);
            }
            std::sort(cand.begin(), cand.end(),
                [](const std::pair<float, size_t>& a, const std::pair<float, size_t>& b) {
                    return a.first < b.first;
                });
            const size_t take = (std::min)(cand.size(), kBoneBudget);
            std::vector<size_t> selected;
            selected.reserve(take);
            for (size_t k = 0; k < take; ++k) {
                selected.push_back(cand[k].second);
            }
            if (!mem::isCr3 && !selected.empty() && atk_chain::Available()) {
                atkBoneHandled = ReadCharacterBonesAtk(ACharacter, selected, &bonePrepMask);
            }
            if (!atkBoneHandled) {
                for (const size_t idx : selected) {
                    const bool prepared = ACharacter[idx].Bone_Prepare(bone);
                    bonePrepMask[idx] = prepared ? 1 : 0;
                    anyBonePrep = anyBonePrep || prepared;
                }
            }
        }

        auto _rdBone0 = std::chrono::steady_clock::now();
        const auto _ioB0 = mem::ThreadReadIoStats();
        if (!atkBoneHandled && anyBonePrep)
            mem::scatterExec(bone);
        auto _rdBone1 = std::chrono::steady_clock::now();
        const auto _ioB1 = mem::ThreadReadIoStats();

        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            if (!atkBoneHandled && bonePrepMask[i])
                ACharacter[i].Bone_Read(bone, boneScratch.data(),
                                       weaponScratch.data(), weaponScratch.size());
            // Save auxiliary snapshot fields after Bone_Read filled weapon data.
            auto& c = ACharacter[i];
            if (!c.SkipDecode && c.PositionValid && c.Objaddr) {
                auto it = g_spatialCache.find(c.Objaddr);
                if (it != g_spatialCache.end()) {
                    it->second.lastRender = c.LastRenderTimeOnScreen;
                    it->second.lastSubmit = c.LastSubmitTime;
                    it->second.weaponID = c.WeaponID;
                    it->second.weaponGUID = c.WeaponGUID;
                    it->second.currentWeapon = c.CurrentWeapon;
                    it->second.currentWeaponDesc = c.CurrentWeaponDesc;
                    it->second.weaponPartNodes = c.WeaponPartNodes;
                }
            }
        }

        // === 骨骼持久缓存：消除"骨骼按预算轮转导致骨架闪烁" ===
        // 骨骼读取有每帧预算(kBoneBudget)，未被本轮选中的角色若直接用本帧 ACharacter 的
        // BonePos(来自 GData::ACharacter，通常是 0/陈旧)，骨架就会在"有/无"之间跳变=闪烁。
        // 这里按 Objaddr 持久化最近一次有效骨骼，未读骨骼的角色沿用上次有效值，保证骨架稳定。
        {
            for (size_t i = 0; i < ACharacter.size(); i++) {
                auto& c = ACharacter[i];
                if (!c.Objaddr) continue;
                // 本帧骨骼是否"真正有效": 读了 + 骨骼头点非世界原点。旧版用 (bonePrepMask && PositionValid)
                // 决定更新缓存，PositionValid 逐帧抖动时该角色既"不更新缓存"又"不补回"→ BonePos 停在(0,0,0)
                // → 骨骼塌到屏幕原点再恢复 = 闪烁。改为: 读了且有效才更新缓存，否则一律用缓存补回。
                bool _readBone = (bonePrepMask[i] != 0);
                bool _boneSane = _readBone && (fabsf(c.BonePos[0].X) > 1.f || fabsf(c.BonePos[0].Y) > 1.f || fabsf(c.BonePos[0].Z) > 1.f);
                if (_boneSane) {
                    // 本帧读了骨骼且有效 → 更新缓存
                    std::array<FVector, 19> bones;
                    for (int b = 0; b < 19; b++) bones[b] = c.BonePos[b];
                    g_boneCache[c.Objaddr] = bones;
                } else {
                    // 本帧没读骨骼 或 骨骼无效(塌到原点) → 一律从缓存补回上次有效骨骼
                    auto it = g_boneCache.find(c.Objaddr);
                    if (it != g_boneCache.end()) {
                        for (int b = 0; b < 19; b++) c.BonePos[b] = it->second[b];
                    }
                }
            }
            // 清理长期不出现的骨骼缓存
            static std::uint64_t g_boneSweep = 0;
            if (++g_boneSweep > 300) {
                g_boneSweep = 0;
                std::unordered_map<std::uint64_t, std::array<FVector, 19>> keep;
                for (auto& c : ACharacter) if (c.Objaddr) { auto j = g_boneCache.find(c.Objaddr); if (j != g_boneCache.end()) keep[c.Objaddr] = j->second; }
                g_boneCache.swap(keep);
            }
        }

        //所有信息都拿完,清除分散数据，准备为绘制做数据交换
        mem::scatterClear(data);
        mem::scatterClear(bone);

        // === 读线程 -> 绘制缓存：持久合并快照，消除闪烁 ===
        // 读取线程维护一份按 Objaddr 持久化的"最后有效"角色快照；本帧解密/骨骼成功则更新，
        // 失败(偶发解密失败/LOD未命中)则沿用上次有效快照，绝不因单帧失败把角色从列表里删掉。
        // 绘制线程只读这份稳定快照(双缓冲)，因此不会出现框/骨骼忽隐忽现的闪烁。
        {
            // 用本帧结果更新持久表
            const bool canUpdateRoster = !worldChangedThisCycle;
            if (canUpdateRoster) {
                for (auto& c : ACharacter) {
                    if (c.Objaddr && c.IsAlive != 2.0f) g_deadRoster.erase(c.Objaddr);
                }
            }
            for (auto& c : ACharacter) {
                if (c.Objaddr && c.PositionValid && c.IsAlive != 2.0f)
                    g_lastGood[c.Objaddr] = c;
            }
            if (canUpdateRoster) {
                // GetData reported these as dead (already removed from the live
                // list). Build the 阵亡 card from the last full live snapshot.
                for (auto& d : deadFromGetData) {
                    if (!d.Objaddr || d.IsAlive != 2.0f) continue;
                    if (g_deadRoster.find(d.Objaddr) != g_deadRoster.end()) continue;
                    auto live = g_lastGood.find(d.Objaddr);
                    if (live == g_lastGood.end()) continue; // stale previous-world entry
                    Character dead = live->second;
                    dead.IsAlive = 2.0f;
                    dead.CurHealth = 0.0f;
                    if (d.HeroID) dead.HeroID = d.HeroID;
                    if (d.TeamId) dead.TeamId = d.TeamId;
                    if (dead.PlayerNamePrivate.empty() && !d.PlayerNamePrivate.empty())
                        dead.PlayerNamePrivate = d.PlayerNamePrivate;
                    g_deadRoster[d.Objaddr] = std::move(dead);
                }
                // Deaths observed by Scatter_Read after GetData's pass: the
                // current Character is still complete, so store it directly.
                for (auto& c : ACharacter) {
                    if (!c.Objaddr || c.IsAlive != 2.0f) continue;
                    if (g_deadRoster.find(c.Objaddr) != g_deadRoster.end()) continue;
                    Character dead = c;
                    dead.CurHealth = 0.0f;
                    g_deadRoster[c.Objaddr] = std::move(dead);
                }
            }
            // 构造稳定快照：本帧出现的角色取"本帧成功->本帧 / 失败->上次有效"
            std::vector<Character> snapshot;
            snapshot.reserve(ACharacter.size());
            for (auto& c : ACharacter) {
                if (!c.Objaddr || c.IsAlive == 2.0f) continue;
                if (c.PositionValid) {
                    snapshot.push_back(c);
                } else {
                    auto it = g_lastGood.find(c.Objaddr);
                    if (it != g_lastGood.end()) snapshot.push_back(it->second); // 沿用上次有效，避免消失
                }
            }
            std::vector<Character> deadSnapshot;
            deadSnapshot.reserve(g_deadRoster.size());
            for (const auto& kv : g_deadRoster) deadSnapshot.push_back(kv.second);
            // 清理长期不出现的：快照里没有的 key 逐步淘汰（每 300 帧清一次，避免误删短暂遮挡）
            static std::uint64_t g_snapSweep = 0;
            if (++g_snapSweep > 300) {
                g_snapSweep = 0;
                std::unordered_map<std::uint64_t, Character> keep;
                for (auto& c : snapshot) keep[c.Objaddr] = c;
                g_lastGood.swap(keep);
                static int _hf=0; static long _hbad=0,_htot=0;
                _hf++;
                int _pv=0; for(auto&_c:ACharacter) if(_c.PositionValid)_pv++;
            }
            DrawB.lock();
            GData::DrawACharacter = std::move(snapshot);
            GData::DrawTacticalDead = std::move(deadSnapshot);
            DrawB.unlock();
        }

        // DEBUG emits a summary; TRACE adds samples and per-entity details.
        if (app_log::IsEnabled(app_log::Level::Debug)) {
            static auto lastStat = std::chrono::steady_clock::now();
            const auto nowStat = std::chrono::steady_clock::now();
            if (nowStat - lastStat >= std::chrono::seconds(5)) {
                int aliveN = 0, dummyN = 0, aiHotN = 0, aiColdN = 0;
                for (size_t i = 0; i < ACharacter.size(); ++i) {
                    const auto& c = ACharacter[i];
                    if (c.IsAlive == 0 || c.IsAlive == 1) ++aliveN;
                    if (c.ClassName == "BP_RangeTargetCharacter_C") ++dummyN;
                    if (c.bIsAI) {
                        if (i < scatterActive.size() && scatterActive[i]) ++aiHotN;
                        else ++aiColdN;
                    }
                }
                LOG_DEBUG("绘制统计", "待绘制=%zu 存活=%d 假人=%d 人机热=%d 人机冷=%d 场景=%d 相机=(%.0f,%.0f,%.0f) 视野=%.1f", ACharacter.size(), aliveN, dummyN, aiHotN, aiColdN, 开关.场景, camSnap.Location.X, camSnap.Location.Y, camSnap.Location.Z, camSnap.FOV);
                if (app_log::IsEnabled(app_log::Level::Trace) && !ACharacter.empty()) {
                    app_log::Message details;
                    const auto& c = ACharacter[0];
                    details.Append("样本=%s 生命值=%.0f 存活=%.0f 坐标=(%.0f,%.0f,%.0f)",
                        c.ClassName.c_str(), c.CurHealth, c.IsAlive,
                        c.FActor.Translation.X, c.FActor.Translation.Y, c.FActor.Translation.Z);
                    // 骨骼自检：首个有效骨数组角色的头/裆高度与间距
                    for (const auto& b : ACharacter) {
                        if (b.BoneArray && b.USkeletalMeshComponent) {
                            FVector h = b.BonePos[0], p4 = b.BonePos[4];
                            details.Append(" 骨骼(头部高度=%.0f 骨盆高度=%.0f 头盆间距=%.0f)", h.Z, p4.Z,
                                std::sqrt((h.X-p4.X)*(h.X-p4.X)+(h.Y-p4.Y)*(h.Y-p4.Y)+(h.Z-p4.Z)*(h.Z-p4.Z)));
                            break;
                        }
                    }
                    int zeroN = 0, nearN = 0;
                    { float sx=0, sy=0; int n=0; for (const auto& c : ACharacter){ float ax=fabsf(c.FActor.Translation.X), ay=fabsf(c.FActor.Translation.Y); if(ax<1.f&&ay<1.f) zeroN++; sx+=c.FActor.Translation.X; sy+=c.FActor.Translation.Y; n++; } if(n){ sx/=n; sy/=n; for(const auto& c:ACharacter){ float dx=c.FActor.Translation.X-sx,dy=c.FActor.Translation.Y-sy; if(dx*dx+dy*dy<4.f) nearN++; } } }
                    details.Append(" 二维零值=%d 靠近中心=%d | 列表：", zeroN, nearN);

                    for (size_t li = 0; li < ACharacter.size() && li < 40; li++) {
                        details.Append(" %zu:%s(%.0f,%.0f)", li, ACharacter[li].ClassName.c_str(),
                            ACharacter[li].FActor.Translation.X, ACharacter[li].FActor.Translation.Y);
                    }
                    app_log::Write(app_log::Level::Trace, "绘制明细", details.Text());
                }
                lastStat = nowStat;
            }
        }

        {
            auto _rd1 = std::chrono::steady_clock::now();
            const auto _io1 = mem::ThreadReadIoStats();
            const auto _allIo = mem::GlobalReadIoStats();
            static auto _rdLast = std::chrono::steady_clock::now();
            static double _s1 = 0, _s2 = 0, _s3 = 0, _s4 = 0, _s5 = 0, _sS = 0; static int _rdN = 0;
            static double _iO1=0,_iO2=0,_iO3=0,_iO4=0,_iO5=0,_iOS=0;
            const auto batchDelta = [](const mem::ReadIoStats& left,
                                       const mem::ReadIoStats& right) {
                return static_cast<double>(right.batches - left.batches);
            };
            _iO1 += batchDelta(_io0, _ioD0);
            _iO2 += batchDelta(_ioD0, _ioD1);
            _iO3 += batchDelta(_ioD1, _ioB0);
            _iO4 += batchDelta(_ioB0, _ioB1);
            _iO5 += batchDelta(_ioB1, _io1);
            _iOS += batchDelta(_ioS0, _ioS1);
            _s1 += std::chrono::duration<double, std::milli>(_rdData0 - _rd0).count();
            _s2 += std::chrono::duration<double, std::milli>(_rdData1 - _rdData0).count();
            _s3 += std::chrono::duration<double, std::milli>(_rdBone0 - _rdData1).count();
            _s4 += std::chrono::duration<double, std::milli>(_rdBone1 - _rdBone0).count();
            _s5 += std::chrono::duration<double, std::milli>(_rd1 - _rdBone1).count();
            _sS += std::chrono::duration<double, std::milli>(_rdS1 - _rdS0).count();
            _rdN++;
            static long long _lastIoctl = -1;
            static long long _lastBytes = -1;
            static long long _lastItems = -1;
            if (_rd1 - _rdLast >= std::chrono::seconds(1)) {
                double _wall = std::chrono::duration<double, std::milli>(_rd1 - _rdLast).count();
                const long long _cur = static_cast<long long>(_allIo.batches);
                const long long _curB = static_cast<long long>(_allIo.bytes);
                const long long _curItems = static_cast<long long>(_allIo.items);
                if (_lastIoctl < 0) {
                    _lastIoctl = _cur;
                    _lastBytes = _curB;
                    _lastItems = _curItems;
                }
                double _ioPerCycle = (double)(_cur - _lastIoctl) / (_rdN ? _rdN : 1);
                double _ioPerSec = (double)(_cur - _lastIoctl) * 1000.0 / _wall;
                double _bytesPerCycle = (double)(_curB - _lastBytes) / (_rdN ? _rdN : 1);
                double _kbps = (double)(_curB - _lastBytes) / 1024.0 * 1000.0 / _wall;
                const double _itemsPerSec =
                    (double)(_curItems - _lastItems) * 1000.0 / _wall;
                _lastBytes = _curB;
                _lastIoctl = _cur;
                _lastItems = _curItems;
                const double _hz = _rdN * 1000.0 / _wall;
                g_position_collect_fps.store(static_cast<float>(_hz), std::memory_order_relaxed);
                LOG_DEBUG("读取性能",
                    "频率=%.1fHz 阶段1准备=%.1fms 阶段2执行数据=%.1fms "
                    "阶段3中间=%.1fms 读取=%.1fms 阶段4执行骨骼=%.1fms "
                    "阶段5收尾=%.1fms 批次/周期=%.0f 批次/秒=%.0f "
                    "字节/周期=%.0f KB/秒=%.0f 数据项/秒=%.0f",
                    _hz, _s1 / _rdN, _s2 / _rdN, _s3 / _rdN, _sS / _rdN, _s4 / _rdN, _s5 / _rdN, _ioPerCycle, _ioPerSec, _bytesPerCycle, _kbps,
                    _itemsPerSec);
                LOG_DEBUG("批次统计",
                    "准备=%.0f 执行数据=%.0f 中间=%.0f 读取=%.0f "
                    "执行骨骼=%.0f 收尾=%.0f（批次/周期）",
                    _iO1 / _rdN, _iO2 / _rdN, _iO3 / _rdN, _iOS / _rdN, _iO4 / _rdN, _iO5 / _rdN);
                if (atk_chain::DirectVmExitEnabled()) {
                    static atk_chain::DirectStats _dsLast{};
                    const atk_chain::DirectStats _ds = atk_chain::GetDirectStats();
                    LOG_DEBUG("VMCALL直调",
                        "READ_CHAIN 请求=+%llu 成功=+%llu 失败=+%llu 项=+%llu 字节=+%llu "
                        "READ_PHYS 请求=+%llu 失败=+%llu DTB查询累计=%llu（每秒增量）",
                        static_cast<unsigned long long>(_ds.chain_requests - _dsLast.chain_requests),
                        static_cast<unsigned long long>(_ds.chain_successes - _dsLast.chain_successes),
                        static_cast<unsigned long long>(_ds.chain_failures - _dsLast.chain_failures),
                        static_cast<unsigned long long>(_ds.chain_items - _dsLast.chain_items),
                        static_cast<unsigned long long>(_ds.chain_bytes - _dsLast.chain_bytes),
                        static_cast<unsigned long long>(_ds.physical_requests - _dsLast.physical_requests),
                        static_cast<unsigned long long>(_ds.physical_failures - _dsLast.physical_failures),
                        static_cast<unsigned long long>(_ds.dtb_queries));
                    _dsLast = _ds;
                }
                _rdLast = _rd1; _s1 = _s2 = _s3 = _s4 = _s5 = _sS = 0; _rdN = 0; _iO1=_iO2=_iO3=_iO4=_iO5=_iOS=0;
            }
        }
        // [限速 60Hz] 16.67ms 周期（降低 vt_hook IOCTL 压力，坐标仍实时）
        _sdNext += std::chrono::microseconds(16667);
        auto _sdNow = std::chrono::steady_clock::now();
        if (_sdNext > _sdNow) {
            auto _sdUs = std::chrono::duration_cast<std::chrono::microseconds>(_sdNext - _sdNow).count();
            DWORD _sdMs = (DWORD)((_sdUs + 999) / 1000);
            if (_sdMs > 0) Sleep(_sdMs);
        } else {
            _sdNext = _sdNow;
        }
        SwitchToThread();
    }
}

uint64_t PxScene;
namespace {

// 执行一波跨盒 ReadSpec 批读。mem::ReadBatchChecked 内部已按后端接入 ATK
// 链式直读，并在 isCr3/VMM 场景走 scatter；这里只负责清零 ok 并透传。
// 调用方必须先判 ok 才能消费缓冲区，避免把清零缓冲当成有效数据。
std::unique_ptr<bool[]> ExecuteBoxBatch(std::vector<mem::ReadSpec>& specs) {
    const size_t count = specs.size();
    std::unique_ptr<bool[]> ok(new bool[count ? count : 1]);
    for (size_t i = 0; i < count; ++i) ok[i] = false;
    if (count == 0) return ok;
    mem::ReadBatchChecked(specs.data(), count, ok.get());
    return ok;
}

// 普通容器与死亡盒共用的分层批读：先收集盒头，再按依赖依次批读
// 掠夺者数组 / 物品行指针与身份字段 / 物品行校验元数据。
// 所有波次跨盒合并为少量 IOCTL，且只消费逐项读取成功的缓冲区。
void ScatterBoxesBatched(const std::vector<Box>& srcContainers,
                         const std::vector<Box>& srcDeadBoxes,
                         std::vector<Box>& outContainers,
                         std::vector<Box>& outDeadBoxes,
                         const FMinimalViewInfo& camSnap,
                         uint64_t lastOwnerUin) {
    const bool currentBuild = GamePositions::CurrentBuild();
    const uint64_t itemStride = currentBuild
        ? position_current::ContainerItemStride : Off.FInventoryItemInfo;
    const uint64_t itemRowOffset = currentBuild
        ? position_current::InventoryItemRowOffset : Off.FFDFMCommonItemRow;
    const uint64_t repItemArrayOffset = Off.RepItemArray + Off.Items;

    enum class BoxKind : uint8_t { Container, DeadBody };
    struct RowProbe {
        bool tried = false;
        uint64_t candidate = 0;
        uint8_t span[box_batch::kRowSpanLength]{};
        std::int32_t quality = 0;
        std::int32_t price = 0;
        int spanIdx = -1;
        int qualityIdx = -1;
        int priceIdx = -1;
    };
    struct ItemWork {
        uint64_t itemBase = 0;
        uint64_t rawRow = 0;
        uint8_t metaBytes[box_batch::kMetaSpanLength]{};
        uint64_t metaIdFallback = 0;
        uint32_t metaCountFallback = 0;
        uint32_t legacyCount = 0;
        std::string itemId;
        uint32_t itemCount = 0;
        bool identityValid = false;
        bool gidCheck = false;
        uint64_t inventoryGid = 0;
        uint64_t itemGid = 0;
        RowProbe low;
        RowProbe decoded;
        RowProbe decodedExtra;
        box_batch::RowCandidateResult lowResult;
        box_batch::RowCandidateResult decodedResult;
        box_batch::RowCandidateResult extraResult;
        int rowIdx = -1;
        int metaIdx = -1;
        int countIdx = -1;
        int invGidIdx = -1;
        int itemGidIdx = -1;
        int metaIdFallbackIdx = -1;
        int metaCountFallbackIdx = -1;
        int legacyFnameIdx = -1;
        int legacyPriceIdx = -1;
        int legacyQualityIdx = -1;
        std::int32_t legacyFname = 0;
        std::uint32_t legacyPrice = 0;
        std::uint32_t legacyQuality = 0;
    };
    struct BoxWork {
        Box out;
        uint64_t addr = 0;
        BoxKind kind = BoxKind::Container;
        bool itemGate = false;
        bool deadEligible = false;
        uint8_t hasOpenedRaw = 0;
        uint8_t isEmptyRaw = 0;
        uint8_t finishedRaw = 0;
        uint8_t repBytes[box_batch::kRepSpanLength]{};
        uint8_t lootBytes[box_batch::kLootSpanLength]{};
        uint64_t repPtrFallback = 0;
        std::int32_t repCountFallback = 0;
        uint64_t lootPtrFallback = 0;
        std::int32_t lootCountFallback = 0;
        uint64_t repArrayPtr = 0;
        uint64_t lootPtr = 0;
        std::int32_t lootCount = 0;
        std::array<uint64_t, box_batch::kMaxLootingPlayers> lootElems{};
        std::int32_t lootElemCount = 0;
        int hasOpenedIdx = -1;
        int isEmptyIdx = -1;
        int finishedIdx = -1;
        int repIdx = -1;
        int lootIdx = -1;
        int lootElemsIdx = -1;
        int repPtrFallbackIdx = -1;
        int repCountFallbackIdx = -1;
        int lootPtrFallbackIdx = -1;
        int lootCountFallbackIdx = -1;
        int lootElemFallbackStart = -1;
        std::vector<ItemWork> items;
    };

    static thread_local std::vector<BoxWork> works;
    works.clear();
    works.reserve(srcContainers.size() + srcDeadBoxes.size());

    for (size_t i = 0; i < srcContainers.size(); i++) {
        BoxWork w;
        w.kind = BoxKind::Container;
        w.addr = srcContainers[i].Objaddr;
        w.out = Box(w.addr);
        w.out.RelativeLocation = srcContainers[i].RelativeLocation;
        w.out.Image = srcContainers[i].Image;
        w.out.Name = srcContainers[i].Name;
        w.out.Color = srcContainers[i].Color;
        w.out.ID = srcContainers[i].ID;
        const int dis = GetDis(camSnap.Location, w.out.RelativeLocation);
        w.itemGate = dis <= (开关.容器内显示距离 + 15) && 开关.容器内物品;
        works.push_back(std::move(w));
    }
    for (size_t i = 0; i < srcDeadBoxes.size(); i++) {
        BoxWork w;
        w.kind = BoxKind::DeadBody;
        w.addr = srcDeadBoxes[i].Objaddr;
        w.out = Box(w.addr);
        w.out.RelativeLocation = srcDeadBoxes[i].RelativeLocation;
        w.out.Name = srcDeadBoxes[i].Name;
        w.out.DeadBodyKind = srcDeadBoxes[i].DeadBodyKind;
        w.out.bHasOpened = srcDeadBoxes[i].bHasOpened;
        const int dis = GetDis(camSnap.Location, w.out.RelativeLocation);
        w.deadEligible = dis <= (开关.盒内显示距离 + 15) && 开关.盒内物品;
        works.push_back(std::move(w));
    }

    static thread_local std::vector<mem::ReadSpec> specs;

    // 第 1 波：盒头。开启标志 / RepItemArray 指针+数量 / 掠夺者数组指针+数量。
    // 容器无条件读取盒头（与旧逻辑一致）；死亡盒仅在显示距离与开关门控内读取。
    specs.clear();
    for (auto& w : works) {
        if (w.kind == BoxKind::Container) {
            w.hasOpenedIdx = static_cast<int>(specs.size());
            specs.push_back({w.addr + Off.bHasOpened, &w.hasOpenedRaw, 1});
            if (Off.bIsEmpty) {
                w.isEmptyIdx = static_cast<int>(specs.size());
                specs.push_back({w.addr + Off.bIsEmpty, &w.isEmptyRaw, 1});
            }
            if (Off.bFinished) {
                w.finishedIdx = static_cast<int>(specs.size());
                specs.push_back({w.addr + Off.bFinished, &w.finishedRaw, 1});
            }
        } else if (!w.deadEligible) {
            continue;
        }
        w.repIdx = static_cast<int>(specs.size());
        specs.push_back({w.addr + repItemArrayOffset, w.repBytes,
                         box_batch::kRepSpanLength});
        if (lastOwnerUin != 0) {
            w.lootIdx = static_cast<int>(specs.size());
            specs.push_back({w.addr + Off.CurrentLootingPlayers,
                             w.lootBytes, box_batch::kLootSpanLength});
        }
    }
    {
        std::unique_ptr<bool[]> ok = ExecuteBoxBatch(specs);

        // 第 1 波失败项回退：Rep 12B / Loot 16B 整块读失败时按字段窄读并
        // 跨盒合并成一批；稳态全部成功时不触发，不增加 IOCTL。
        bool anyHeaderFallback = false;
        for (auto& w : works) {
            if (w.repIdx >= 0 && !ok[w.repIdx]) anyHeaderFallback = true;
            if (w.lootIdx >= 0 && !ok[w.lootIdx]) anyHeaderFallback = true;
        }
        std::unique_ptr<bool[]> fallbackOk;
        if (anyHeaderFallback) {
            specs.clear();
            for (auto& w : works) {
                if (w.repIdx >= 0 && !ok[w.repIdx]) {
                    w.repPtrFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {w.addr + repItemArrayOffset, &w.repPtrFallback,
                         sizeof(w.repPtrFallback)});
                    w.repCountFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {w.addr + repItemArrayOffset + 8u, &w.repCountFallback,
                         sizeof(w.repCountFallback)});
                }
                if (w.lootIdx >= 0 && !ok[w.lootIdx]) {
                    w.lootPtrFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {w.addr + Off.CurrentLootingPlayers,
                         &w.lootPtrFallback, sizeof(w.lootPtrFallback)});
                    w.lootCountFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {w.addr + Off.CurrentLootingPlayers + 8u,
                         &w.lootCountFallback, sizeof(w.lootCountFallback)});
                }
            }
            fallbackOk = ExecuteBoxBatch(specs);
        }

        for (auto& w : works) {
            if (w.kind == BoxKind::Container) {
                const bool hasOpenedOk = w.hasOpenedIdx >= 0 && ok[w.hasOpenedIdx];
                const bool isEmptyOk = w.isEmptyIdx >= 0 && ok[w.isEmptyIdx];
                const bool finishedOk = w.finishedIdx >= 0 && ok[w.finishedIdx];
                w.out.bHasOpened = box_batch::ResolveHasOpened(
                    hasOpenedOk ? w.hasOpenedRaw : 0,
                    isEmptyOk, w.isEmptyRaw,
                    finishedOk, w.finishedRaw);
            }
            const box_batch::RepArraySpan rep = box_batch::ResolveRepArraySpan(
                w.repIdx >= 0 && ok[w.repIdx], w.repBytes,
                w.repPtrFallbackIdx >= 0 && fallbackOk &&
                    fallbackOk[w.repPtrFallbackIdx],
                w.repPtrFallback,
                w.repCountFallbackIdx >= 0 && fallbackOk &&
                    fallbackOk[w.repCountFallbackIdx],
                w.repCountFallback);
            w.repArrayPtr = w.repIdx >= 0 ? rep.data : 0;
            w.out.RepItemCount = w.repIdx >= 0 ? rep.count : 0;
            if (w.kind == BoxKind::Container)
                w.out.RepItemArray = w.repArrayPtr;

            const box_batch::RepArraySpan loot = box_batch::ResolveLootingSpan(
                w.lootIdx >= 0 && ok[w.lootIdx], w.lootBytes,
                w.lootPtrFallbackIdx >= 0 && fallbackOk &&
                    fallbackOk[w.lootPtrFallbackIdx],
                w.lootPtrFallback,
                w.lootCountFallbackIdx >= 0 && fallbackOk &&
                    fallbackOk[w.lootCountFallbackIdx],
                w.lootCountFallback);
            w.lootPtr = w.lootIdx >= 0 ? loot.data : 0;
            w.lootCount = w.lootIdx >= 0 ? loot.count : 0;
        }
    }

    // 第 2 波：掠夺者数组整段 + 到达物品门控的盒的 row 指针与身份字段。
    specs.clear();
    for (auto& w : works) {
        if (box_batch::ValidLootingCount(w.lootCount) &&
            mem::IsValidPointer(w.lootPtr)) {
            w.lootElemCount = w.lootCount;
            w.lootElemsIdx = static_cast<int>(specs.size());
            specs.push_back(
                {w.lootPtr, w.lootElems.data(),
                 static_cast<uint32_t>(w.lootCount) * 8u});
        }
        const bool wantItems =
            w.kind == BoxKind::Container
                ? (w.itemGate && w.out.bHasOpened)
                : w.deadEligible;
        if (!wantItems) continue;
        if (!box_batch::ValidItemCount(w.out.RepItemCount)) continue;
        if (!mem::IsValidPointer(w.repArrayPtr)) continue;
        w.items.resize(static_cast<size_t>(w.out.RepItemCount));
        for (int d = 0; d < w.out.RepItemCount; ++d) {
            ItemWork& it = w.items[static_cast<size_t>(d)];
            it.itemBase =
                w.repArrayPtr + itemStride * static_cast<uint64_t>(d);
            it.rowIdx = static_cast<int>(specs.size());
            specs.push_back({it.itemBase + itemRowOffset, &it.rawRow,
                             sizeof(it.rawRow)});
            if (currentBuild) {
                it.metaIdx = static_cast<int>(specs.size());
                specs.push_back(
                    {it.itemBase + box_batch::kMetaSpanOffset,
                     it.metaBytes, box_batch::kMetaSpanLength});
            } else {
                it.countIdx = static_cast<int>(specs.size());
                specs.push_back({it.itemBase + 0x38u, &it.legacyCount,
                                 sizeof(it.legacyCount)});
            }
        }
    }
    std::unique_ptr<bool[]> ok2 = ExecuteBoxBatch(specs);

    // 第 2 波失败项回退（一）：掠夺者元素整段读失败时逐元素批读，
    // 失败元素按旧 ReadEx 语义归零后再匹配。
    bool anyLootSegmentFail = false;
    for (auto& w : works) {
        if (w.lootElemsIdx >= 0 && !ok2[w.lootElemsIdx])
            anyLootSegmentFail = true;
    }
    std::unique_ptr<bool[]> lootElemFallbackOk;
    if (anyLootSegmentFail) {
        specs.clear();
        for (auto& w : works) {
            if (w.lootElemsIdx < 0 || ok2[w.lootElemsIdx]) continue;
            w.lootElemFallbackStart = static_cast<int>(specs.size());
            for (int j = 0; j < w.lootElemCount; ++j) {
                specs.push_back(
                    {w.lootPtr + static_cast<uint64_t>(j) * 8u,
                     &w.lootElems[static_cast<size_t>(j)], sizeof(uint64_t)});
            }
        }
        lootElemFallbackOk = ExecuteBoxBatch(specs);
    }
    for (auto& w : works) {
        if (w.lootElemsIdx < 0) continue;
        const bool segmentOk = ok2[w.lootElemsIdx];
        if (!segmentOk && !lootElemFallbackOk) continue;
        w.out.CurrentLootingPlayers =
            box_batch::MatchLootingPlayerWithFallback(
                w.lootElems.data(), w.lootElemCount, segmentOk,
                lootElemFallbackOk ? lootElemFallbackOk.get() : nullptr,
                w.lootElemFallbackStart, lastOwnerUin);
    }

    // 第 2 波失败项回退（二）：当前构建身份跨度 44B 整块失败时，
    // idRaw(8B) 与 count(4B) 分开跨盒批读；count 失败按旧语义归一化为 1。
    std::unique_ptr<bool[]> metaFallbackOk;
    if (currentBuild) {
        bool anyMetaFail = false;
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (it.metaIdx >= 0 && !ok2[it.metaIdx]) anyMetaFail = true;
            }
        }
        if (anyMetaFail) {
            specs.clear();
            for (auto& w : works) {
                for (auto& it : w.items) {
                    if (it.metaIdx < 0 || ok2[it.metaIdx]) continue;
                    it.metaIdFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.itemBase + box_batch::kMetaSpanOffset,
                         &it.metaIdFallback, sizeof(it.metaIdFallback)});
                    it.metaCountFallbackIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.itemBase + box_batch::kMetaSpanOffset +
                             box_batch::kMetaCountOffset,
                         &it.metaCountFallback, sizeof(it.metaCountFallback)});
                }
            }
            metaFallbackOk = ExecuteBoxBatch(specs);
        }
    }

    if (currentBuild) {
        bool anyNeedKey = false;
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (it.metaIdx < 0 || it.rowIdx < 0) continue;
                if (!ok2[it.rowIdx]) continue;
                bool decoded = false;
                if (ok2[it.metaIdx]) {
                    decoded = box_batch::DecodeItemIdentity(
                        it.metaBytes, &it.itemId, &it.itemCount);
                } else if (metaFallbackOk) {
                    const bool idOk = it.metaIdFallbackIdx >= 0 &&
                                      metaFallbackOk[it.metaIdFallbackIdx];
                    const bool countOk = it.metaCountFallbackIdx >= 0 &&
                                         metaFallbackOk[it.metaCountFallbackIdx];
                    decoded = box_batch::DecodeItemIdentityParts(
                        idOk, it.metaIdFallback, countOk,
                        it.metaCountFallback, &it.itemId, &it.itemCount);
                }
                if (!decoded) continue;
                it.gidCheck =
                    box_batch::NeedsGidValidation(it.rawRow, it.itemBase);
                it.identityValid = true;
                if (it.rawRow != 0 &&
                    !box_batch::TryPlaintextRowCandidate(it.rawRow))
                    anyNeedKey = true;
            }
        }
        uint64_t key = 0;
        bool haveKey = false;
        if (anyNeedKey) {
            key = GamePositions::ProtectedPointerKey();
            haveKey = true;
        }

        // 第 3 波：row 校验元数据（quality/price）。明文候选优先；已知需要
        // XOR 解码时同一波携带解码候选，与 ResolveProtectedPointer 顺序一致。
        specs.clear();
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (!it.identityValid) continue;
                if (it.gidCheck) {
                    it.invGidIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.rawRow + position_current::PickupInventoryGidOffset,
                         &it.inventoryGid, sizeof(it.inventoryGid)});
                    it.itemGidIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.itemBase + position_current::InventoryItemGidOffset,
                         &it.itemGid, sizeof(it.itemGid)});
                }
                if (it.rawRow == 0) continue;
                if (box_batch::TryPlaintextRowCandidate(it.rawRow)) {
                    it.low.tried = true;
                    it.low.candidate =
                        pickup_batch::PlaintextPointer(it.rawRow);
                    it.low.spanIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.low.candidate + box_batch::kRowSpanOffset,
                         it.low.span, box_batch::kRowSpanLength});
                }
                if (haveKey &&
                    box_batch::TryDecodedRowCandidate(
                        it.rawRow, key, &it.decoded.candidate)) {
                    it.decoded.tried = true;
                    it.decoded.spanIdx = static_cast<int>(specs.size());
                    specs.push_back(
                        {it.decoded.candidate + box_batch::kRowSpanOffset,
                         it.decoded.span, box_batch::kRowSpanLength});
                }
            }
        }
        std::unique_ptr<bool[]> rowOk = ExecuteBoxBatch(specs);

        // 第 3 波失败项回退：120B 校验跨度读失败时 quality(4B)/price(4B)
        // 分开跨盒批读；仅整块失败项触发，稳态不增加 IOCTL。
        bool anyRowParts = false;
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (!it.identityValid) continue;
                if (it.low.tried && it.low.spanIdx >= 0 &&
                    !rowOk[it.low.spanIdx])
                    anyRowParts = true;
                if (it.decoded.tried && it.decoded.spanIdx >= 0 &&
                    !rowOk[it.decoded.spanIdx])
                    anyRowParts = true;
            }
        }
        std::unique_ptr<bool[]> rowPartsOk;
        if (anyRowParts) {
            specs.clear();
            for (auto& w : works) {
                for (auto& it : w.items) {
                    if (!it.identityValid) continue;
                    if (it.low.tried && it.low.spanIdx >= 0 &&
                        !rowOk[it.low.spanIdx]) {
                        it.low.qualityIdx = static_cast<int>(specs.size());
                        specs.push_back(
                            {it.low.candidate +
                                 position_current::ItemRowQualityOffset,
                             &it.low.quality, sizeof(it.low.quality)});
                        it.low.priceIdx = static_cast<int>(specs.size());
                        specs.push_back(
                            {it.low.candidate +
                                 position_current::
                                     ItemRowInitialGuidePriceOffset,
                             &it.low.price, sizeof(it.low.price)});
                    }
                    if (it.decoded.tried && it.decoded.spanIdx >= 0 &&
                        !rowOk[it.decoded.spanIdx]) {
                        it.decoded.qualityIdx = static_cast<int>(specs.size());
                        specs.push_back(
                            {it.decoded.candidate +
                                 position_current::ItemRowQualityOffset,
                             &it.decoded.quality,
                             sizeof(it.decoded.quality)});
                        it.decoded.priceIdx = static_cast<int>(specs.size());
                        specs.push_back(
                            {it.decoded.candidate +
                                 position_current::
                                     ItemRowInitialGuidePriceOffset,
                             &it.decoded.price, sizeof(it.decoded.price)});
                    }
                }
            }
            rowPartsOk = ExecuteBoxBatch(specs);
        }

        // 评估第 3 波候选：整块成功用整块，整块失败用窄读回退；
        // 两者都没有成功项时该候选无效。
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (!it.identityValid) continue;
                const bool lowSpanOk =
                    it.low.spanIdx >= 0 && rowOk[it.low.spanIdx];
                const bool lowQOk =
                    it.low.qualityIdx >= 0 && rowPartsOk &&
                    rowPartsOk[it.low.qualityIdx];
                const bool lowPOk =
                    it.low.priceIdx >= 0 && rowPartsOk &&
                    rowPartsOk[it.low.priceIdx];
                it.lowResult = box_batch::EvaluateRowCandidate(
                    it.low.tried, it.low.candidate, lowSpanOk,
                    it.low.span, lowQOk, lowPOk,
                    it.low.quality, it.low.price);

                const bool decSpanOk =
                    it.decoded.spanIdx >= 0 && rowOk[it.decoded.spanIdx];
                const bool decQOk =
                    it.decoded.qualityIdx >= 0 && rowPartsOk &&
                    rowPartsOk[it.decoded.qualityIdx];
                const bool decPOk =
                    it.decoded.priceIdx >= 0 && rowPartsOk &&
                    rowPartsOk[it.decoded.priceIdx];
                it.decodedResult = box_batch::EvaluateRowCandidate(
                    it.decoded.tried, it.decoded.candidate, decSpanOk,
                    it.decoded.span, decQOk, decPOk,
                    it.decoded.quality, it.decoded.price);
            }
        }

        // 明文候选未通过且此前未取密钥时，按原语义补一波 XOR 解码候选
        // （同样带整块失败后的 quality/price 窄读回退）。
        if (!haveKey) {
            bool needKeyNow = false;
            for (auto& w : works) {
                for (auto& it : w.items) {
                    if (!it.identityValid || it.rawRow == 0) continue;
                    if (!it.lowResult.valid) needKeyNow = true;
                }
            }
            if (needKeyNow) {
                key = GamePositions::ProtectedPointerKey();
                haveKey = true;
                specs.clear();
                for (auto& w : works) {
                    for (auto& it : w.items) {
                        if (!it.identityValid || it.rawRow == 0) continue;
                        if (it.lowResult.valid) continue;
                        if (box_batch::TryDecodedRowCandidate(
                                it.rawRow, key,
                                &it.decodedExtra.candidate)) {
                            it.decodedExtra.tried = true;
                            it.decodedExtra.spanIdx =
                                static_cast<int>(specs.size());
                            specs.push_back(
                                {it.decodedExtra.candidate +
                                     box_batch::kRowSpanOffset,
                                 it.decodedExtra.span,
                                 box_batch::kRowSpanLength});
                        }
                    }
                }
                std::unique_ptr<bool[]> extraOk = ExecuteBoxBatch(specs);

                bool anyExtraParts = false;
                for (auto& w : works) {
                    for (auto& it : w.items) {
                        if (it.decodedExtra.tried &&
                            it.decodedExtra.spanIdx >= 0 &&
                            !extraOk[it.decodedExtra.spanIdx])
                            anyExtraParts = true;
                    }
                }
                std::unique_ptr<bool[]> extraPartsOk;
                if (anyExtraParts) {
                    specs.clear();
                    for (auto& w : works) {
                        for (auto& it : w.items) {
                            if (it.decodedExtra.spanIdx < 0 ||
                                extraOk[it.decodedExtra.spanIdx])
                                continue;
                            it.decodedExtra.qualityIdx =
                                static_cast<int>(specs.size());
                            specs.push_back(
                                {it.decodedExtra.candidate +
                                     position_current::ItemRowQualityOffset,
                                 &it.decodedExtra.quality,
                                 sizeof(it.decodedExtra.quality)});
                            it.decodedExtra.priceIdx =
                                static_cast<int>(specs.size());
                            specs.push_back(
                                {it.decodedExtra.candidate +
                                     position_current::
                                         ItemRowInitialGuidePriceOffset,
                                 &it.decodedExtra.price,
                                 sizeof(it.decodedExtra.price)});
                        }
                    }
                    extraPartsOk = ExecuteBoxBatch(specs);
                }
                for (auto& w : works) {
                    for (auto& it : w.items) {
                        if (!it.decodedExtra.tried) continue;
                        const bool spanOk =
                            it.decodedExtra.spanIdx >= 0 &&
                            extraOk[it.decodedExtra.spanIdx];
                        const bool qOk =
                            it.decodedExtra.qualityIdx >= 0 && extraPartsOk &&
                            extraPartsOk[it.decodedExtra.qualityIdx];
                        const bool pOk =
                            it.decodedExtra.priceIdx >= 0 && extraPartsOk &&
                            extraPartsOk[it.decodedExtra.priceIdx];
                        it.extraResult = box_batch::EvaluateRowCandidate(
                            true, it.decodedExtra.candidate, spanOk,
                            it.decodedExtra.span, qOk, pOk,
                            it.decodedExtra.quality,
                            it.decodedExtra.price);
                    }
                }
            }
        }

        // 用批读结果重建 Pickup：保持与 Pickup::UpItemRow 相同的过滤、
        // 归一化与价值倍乘语义，不再逐项发起同步读取。
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (!it.identityValid) continue;
                if (it.rawRow == 0) continue;
                if (it.gidCheck) {
                    const uint64_t inventoryGid =
                        (it.invGidIdx >= 0 && rowOk[it.invGidIdx])
                            ? it.inventoryGid : 0u;
                    const uint64_t itemGid =
                        (it.itemGidIdx >= 0 && rowOk[it.itemGidIdx])
                            ? it.itemGid : 0u;
                    if (!pickup_batch::IsValidGidPair(
                            true, inventoryGid, itemGid))
                        continue;
                }
                const box_batch::RowCandidateResult chosen =
                    box_batch::SelectRowCandidate(
                        it.lowResult, it.decodedResult, it.extraResult);
                Pickup built = Pickup(it.rawRow);
                built.ItemID = it.itemId;
                built.ItemCount = it.itemCount;
                built.FDFMCommonItemRow = chosen.resolvedRow;
                const struct Item itemData =
                    GetItemData(built.ItemID, ItemMap);
                built.Name = itemData.ItemName;
                built.Image = itemData.ItemImage;
                built.Quality = itemData.Quality;
                built.InitialGuidePrice = itemData.InitialGuidePrice;
                if (built.Name == u8"未录入") built.Name += built.ItemID;
                if (chosen.valid) {
                    built.Quality = chosen.metadata.quality;
                    built.InitialGuidePrice = chosen.metadata.price;
                }
                built.InitialGuidePrice =
                    built.InitialGuidePrice * built.ItemCount;
                if (built.Objaddr) w.out.Items.push_back(std::move(built));
            }
        }
    } else {
        // 旧构建布局：row 指针与 ItemCount 已在上面的波次读取；这里把
        // row+0x10 名称索引、初始指导价与品质再合并成一批，替代逐项
        // UpItemRow 的同步 ReadEx 回退。
        specs.clear();
        for (auto& w : works) {
            for (auto& it : w.items) {
                if (it.rowIdx < 0 || !ok2[it.rowIdx]) continue;
                const uint64_t row = it.rawRow;
                if (!row || !mem::IsValidPointer(row)) continue;
                it.legacyFnameIdx = static_cast<int>(specs.size());
                specs.push_back({row + 0x10u, &it.legacyFname,
                                 sizeof(it.legacyFname)});
                it.legacyPriceIdx = static_cast<int>(specs.size());
                specs.push_back({row + Off.InitialGuidePrice,
                                 &it.legacyPrice, sizeof(it.legacyPrice)});
                it.legacyQualityIdx = static_cast<int>(specs.size());
                specs.push_back({row + Off.Quality,
                                 &it.legacyQuality, sizeof(it.legacyQuality)});
            }
        }
        std::unique_ptr<bool[]> legacyRowOk;
        if (!specs.empty()) {
            legacyRowOk.reset(new bool[specs.size()]());
            mem::ReadBatchChecked(specs.data(), specs.size(),
                                  legacyRowOk.get());
        }
        for (auto& w : works) {
            for (auto& it : w.items) {
                const uint64_t row =
                    (it.rowIdx >= 0 && ok2[it.rowIdx]) ? it.rawRow : 0u;
                Pickup built = Pickup(row);
                built.FDFMCommonItemRow = row;
                const bool fnameOk = it.legacyFnameIdx >= 0 && legacyRowOk &&
                                     legacyRowOk[it.legacyFnameIdx];
                built.ItemID = GetFname(fnameOk ? it.legacyFname : 0);
                if (built.ItemID != "None" &&
                    built.ItemID.length() <= 15) {
                    const Item itemData =
                        GetItemData(built.ItemID, ItemMap);
                    built.Quality = itemData.Quality;
                    built.Image = itemData.ItemImage;
                    built.Name = itemData.ItemName;
                    const bool priceOk = it.legacyPriceIdx >= 0 &&
                                         legacyRowOk &&
                                         legacyRowOk[it.legacyPriceIdx];
                    built.InitialGuidePrice = static_cast<int32_t>(
                        priceOk ? it.legacyPrice : 0u);
                    if (built.Name == u8"未录入") {
                        const bool qualityOk = it.legacyQualityIdx >= 0 &&
                                               legacyRowOk &&
                                               legacyRowOk[it.legacyQualityIdx];
                        built.Quality = static_cast<int32_t>(
                            qualityOk ? it.legacyQuality : 0u);
                        built.Name += built.ItemID;
                    }
                } else {
                    built.Objaddr = 0;
                }
                built.ItemCount =
                    (it.countIdx >= 0 && ok2[it.countIdx])
                        ? it.legacyCount : 0u;
                built.InitialGuidePrice =
                    built.InitialGuidePrice * built.ItemCount;
                if (built.Objaddr) w.out.Items.push_back(std::move(built));
            }
        }
    }

    for (auto& w : works) {
        if (w.kind == BoxKind::Container)
            outContainers.push_back(std::move(w.out));
        else
            outDeadBoxes.push_back(std::move(w.out));
    }
}

}  // namespace

// 周期读取容器与死亡盒内容，更新物资快照供本地绘制和雷达映射使用。
void ScatterBoxData() {
    LOG_DEBUG("线程", "ScatterBoxData 线程 ID=%lu", GetCurrentThreadId());
    while (!g_exitRequested.load(std::memory_order_relaxed))
    {
        FMinimalViewInfo camSnap{};
        camSnap = afg::runtime::snapshot_legacy_camera();
        uint64_t lastOwnerUin = 0;
        { std::shared_lock<std::shared_mutex> pl(PlayerLock); lastOwnerUin = GData::LPlayere.LastOwnerUin; }
        std::vector<Box> ABox;
        std::vector<Box> ADBox;
        std::vector<Box> ABox2;
        std::vector<Box> ADBox2;
        DataB.lock();
        ABox = GData::ABox;
        ADBox = GData::ADBox;
        DataB.unlock();

        if (开关.模拟压枪)
        {
            CheckAndUpdateWeaponConfig();
        }

        const auto stableScene = CurrentStableGameScene();
        uint64_t currentWorld = 0;
        {
            std::shared_lock<std::shared_mutex> lock(GameLock);
            currentWorld = GData::Game.Uworld;
        }
        if (stableScene.scene == scene_classifier::Scene::Match &&
            stableScene.world != 0 &&
            stableScene.world == currentWorld)
        {
            ScatterBoxesBatched(ABox, ADBox, ABox2, ADBox2, camSnap, lastOwnerUin);
        }
        //数据转移至交互区
        DrawC.lock();
        GData::DrawABox = ABox2;
        GData::DrawADBox = ADBox2;
        DrawC.unlock();
        mem::RefreshConfigSet();
        Sleep(33); // [限速 30Hz] 指针链缓存 + 分层批读，整圈约 2-4 个 IOCTL
        SwitchToThread();
    }
}

// 根据当前地图维护 RTModel 模型：在线模式同步运行时场景，离线模式按地图切换并加载碰撞模型。
void UpMode() {
    std::string failedMap;
    auto lastLoadFailure = std::chrono::steady_clock::time_point{};
    const auto loaderForTarget = [](std::string_view target) -> void (*)() {
        if (target == u8"靶场") return RTModel::bachang;
        if (target == u8"零号大坝") return RTModel::linghaodaba;
        if (target == u8"长弓溪谷") return RTModel::changgongxigu;
        if (target == u8"巴克什") return RTModel::bakeshen;
        if (target == u8"航天基地") return RTModel::hangtianjidi;
        if (target == u8"潮汐监狱") return RTModel::chaoxijianyu;
        return nullptr;
    };

    while (!g_exitRequested.load(std::memory_order_relaxed))
    {
        const auto scene = CurrentStableGameScene();
        uint64_t currentWorld = 0;
        {
            std::shared_lock<std::shared_mutex> lock(GameLock);
            currentWorld = GData::Game.Uworld;
        }
        const bool stableWorldCurrent =
            scene.world != 0 && scene.world == currentWorld;
        if (开关.在线模型)
        {
            if (scene.scene == scene_classifier::Scene::Match &&
                stableWorldCurrent)
            {
                uint32_t sceneTime = 0;
                const uint64_t resolvedScene =
                    RTModel::ResolvePxScene(&sceneTime);
                if (resolvedScene != 0 && sceneTime != 0)
                {
                    PxScene = resolvedScene;
                    Time = sceneTime;
                    RTModel::OfflineUpdate3(PxScene, sceneTime, scene.world);
                }
                // 单次解析失败只保留上次场景时间与模型，不触发卸载。
            }
            else if (scene.scene != scene_classifier::Scene::Unknown &&
                     scene.scene != scene_classifier::Scene::Match &&
                     stableWorldCurrent &&
                     (PxScene != 0 || Time != 0 ||
                      已有模型加载.load(std::memory_order_acquire)))
            {
                if (RTModel::ClearOnlineModel())
                {
                    PxScene = 0;
                    Time = 0;
                }
            }
        }
        else
        {
            if (PxScene != 0 || Time != 0)
            {
                if (RTModel::ClearOnlineModel())
                {
                    PxScene = 0;
                    Time = 0;
                }
            }

            // 世界刚切换时稳定快照仍指向上一局；在确认新世界场景前保持
            // 当前模型，避免按旧地图执行一次无意义的卸载/加载。
            if (stableWorldCurrent &&
                PxScene == 0 && Time == 0 &&
                开关.离线模型 && 模型文件存在 &&
                开关.离线模型自动加载 && !RTModel::IsOfflineLoading())
            {
                const std::string currentModel = RTModel::CurrentModelName();
                const bool hasLoaded =
                    已有模型加载.load(std::memory_order_acquire) ||
                    !currentModel.empty() ||
                    模型可卸载.load(std::memory_order_acquire);
                const auto action =
                    scene_classifier::DecideModelAction(scene, currentModel);
                if (action == scene_classifier::ModelAction::Unload)
                {
                    if (hasLoaded)
                    {
                        RTModel::DelModel();
                    }
                    failedMap.clear();
                }
                else if (action == scene_classifier::ModelAction::Load)
                {
                    const std::string target(
                        scene_classifier::ModelTargetName(scene));
                    void (*loader)() = loaderForTarget(target);
                    const auto now = std::chrono::steady_clock::now();
                    const bool retryAllowed =
                        target != failedMap ||
                        now - lastLoadFailure >= std::chrono::seconds(3);
                    if (loader && retryAllowed)
                    {
                        loader();
                        if (RTModel::CurrentModelName() == target &&
                            已有模型加载.load(std::memory_order_acquire))
                        {
                            failedMap.clear();
                        }
                        else
                        {
                            failedMap = target;
                            lastLoadFailure =
                                std::chrono::steady_clock::now();
                        }
                    }
                }
            }
        }

        Sleep(100);
    }
}

// 过渡桥接线程：从旧的 GData 快照中复制数据，整理成 Radar DTO 后交给发送层。
// 它不产生新的观测事实；目标是迁移到独立的 RadarLink，由统一观测数据面提供只读视图。
void 雷达线程() {
    while (!g_exitRequested.load(std::memory_order_relaxed))
    {
        Sleep(10 + 开关.雷达传输延迟);

        if (!Radar::IsEnabled())
            continue;

        std::vector<Pickup> 物品信息;
        std::vector<Character> 玩家信息;
        std::vector<Box> 死亡盒子信息;


        DrawA.lock_shared();
        物品信息 = GData::APickup;
        DrawA.unlock_shared();

        DrawB.lock_shared();
        玩家信息 = GData::DrawACharacter;
        DrawB.unlock_shared();

        DrawC.lock_shared();
        死亡盒子信息 = GData::DrawADBox;
        DrawC.unlock_shared();

        std::vector<Radar::Player> Players;
        std::vector<Radar::DeadBox> ADeadBox;
        std::vector<Radar::Item> AItem;

        for (size_t i = 0; i < 玩家信息.size(); i++)
        {
            Radar::Player 临时;
            Character tmpCharacter = 玩家信息[i];

            临时.AngleX = (int)tmpCharacter.RotationYaw;
            临时.AngleY = 0.0;//无用
            // Character 内部约定：元素0=头、元素1=甲（与 Draw.cpp 一致）
            临时.ArmorHealth = tmpCharacter.ArmorHP[1];
            临时.ArmorLevel = tmpCharacter.EquipTarryLevel[1];
            临时.HeadHealth = tmpCharacter.ArmorHP[0];
            临时.HeadLevel = tmpCharacter.EquipTarryLevel[0];
            临时.Health = tmpCharacter.CurHealth;
            临时.HeroName = GetHeroName(tmpCharacter.HeroID);
            临时.IsAi = tmpCharacter.bIsAI;

            临时.IsBoss = false;
            if (tmpCharacter.PlayerNamePrivate == u8"Boss")
                临时.IsBoss = true;

            临时.IsDown = false;
            if (tmpCharacter.IsAlive == 3)
                临时.IsDown = true;

            临时.IsTeam = tmpCharacter.BisMyTeam;//是自己一队
            临时.Local = tmpCharacter.bisMy;//是自己

            临时.LocationX = (int)tmpCharacter.FActor.Translation.X;
            临时.LocationY = (int)tmpCharacter.FActor.Translation.Y;

            临时.Name = tmpCharacter.PlayerNamePrivate;
            临时.Name += std::to_string(i);

            临时.TeamId = tmpCharacter.TeamId;
            临时.Type = 0;//无用
            临时.WeaponName = GetWeaponName(tmpCharacter.WeaponID);

            Players.push_back(临时);
        }

        for (size_t i = 0; i < 死亡盒子信息.size(); i++)
        {
            Radar::DeadBox 临时;
            Box tmpBox = 死亡盒子信息[i];

            if (tmpBox.DeadBodyKind == dead_body::Kind::Player)
            {
                临时.IsAi = false;
                临时.LocationX = (int)tmpBox.RelativeLocation.X;
                临时.LocationY = (int)tmpBox.RelativeLocation.Y;
                ADeadBox.push_back(临时);
            }
        }


        for (size_t i = 0; i < 物品信息.size(); i++)
        {
            Radar::Item 临时;
            Pickup tmpItem = 物品信息[i];

            if (tmpItem.Quality > 3)
            {
                临时.IdName = tmpItem.ItemID;//物品的id，用于匹配图片
                临时.ItemName = tmpItem.Name;//物品的名字
                临时.LocationX = (int)tmpItem.RelativeLocation.X;
                临时.LocationY = (int)tmpItem.RelativeLocation.Y;
                临时.Quality = tmpItem.Quality;//等级
                临时.Type = 0;//类型
                临时.price = tmpItem.InitialGuidePrice;//价值

                AItem.push_back(临时);
            }
        }



        std::string MapName = "null";

        if (开关.当前地图 == u8"零号大坝")
        {
            MapName = "map_db";
        }

        if (开关.当前地图 == u8"长弓溪谷")
        {
            MapName = "map_yc";
        }

        if (开关.当前地图 == u8"巴克什")
        {
            MapName = "map_bks";
        }

        if (开关.当前地图 == u8"航天基地")
        {
            MapName = "map_htjd";
        }

        if (开关.当前地图 == u8"潮汐监狱")
        {
            MapName = "map_cxjy";
        }

        if (Radar::IsEnabled()) {
            Radar::Updata(Players, AItem, ADeadBox, MapName);
        }

    }
}

static void SleepExitAware(DWORD totalMs)
{
    while (totalMs > 0 && !g_exitRequested.load(std::memory_order_relaxed))
    {
        const DWORD step = totalMs > 50 ? 50 : totalMs;
        Sleep(step);
        totalMs -= step;
    }
}

// 监测 PML4/CR3 的有效性；页表状态变化或恢复时刷新 TLB，帮助读取会话恢复稳定。
void CR3线程()
{
    if (mem::IsLocal()) return;
    uint64_t last_pml4 = 0;
    while (!g_exitRequested.load(std::memory_order_relaxed))
    {

        if (!mem::isCr3) {
            Sleep(10);
            return;
        }

        VMMDLL_PROCESS_INFORMATION info = {};
        info.magic = VMMDLL_PROCESS_INFORMATION_MAGIC;
        info.wVersion = VMMDLL_PROCESS_INFORMATION_VERSION;

        SIZE_T cbInfo = sizeof(info);
        VMMDLL_ProcessGetInformation(DmaData::vHandle, DmaData::PID, &info, &cbInfo);

        uint64_t dtb = 0;
        uint64_t pml4 = 0;
        mem::ReadVirtualForPid(
            4, info.win.vaEPROCESS + 0x28, &dtb, sizeof(dtb));
        mem::ReadPhysical(dtb, &pml4, sizeof(pml4));

        uint64_t Base = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, "DeltaForceClient-Win64-Shipping.exe");
        //printf("dtb:%llX | pml4:%llX | last_pml4:%llX | Modulea:%llX | GameState:%llX | Ulevels:%llX | ULevelsCount:%d\n", dtb, pml4, last_pml4, Base, GData::Game.ADFMGameState, GData::Game.ULevels, GData::Game.ULevelsCount);

        if (!mem::NewisCr3) //正常cr3
        {
            if (pml4 != last_pml4 && last_pml4 == 0x8888888888888888)
            {
                VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
                //std::cout << "已刷新TLB (pml4变化且上次无效)" << std::endl;
            }
            // 更新 last_pml4
            last_pml4 = pml4;

            SleepExitAware(5000);
        }
        else
        {
            if (pml4 != 0x8888888888888888)
            {
                VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
                SleepExitAware(5000);
                //std::cout << "已刷新TLB (pml4恢复正常)" << std::endl;
            }

            Sleep(50);
        }
        //VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
    }
}





