#include"Read.h"
#include "../Memory/Mem.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
#include "../Draw/Draw.h"
#include "../RTModel/RTModel.h"
#include "../Radar/Radar.h"
#include "Coordinates.h"
#include "CoordinateReader.hpp"
#include "../Memory/SjzCoordClient.h"
#include <atomic>
#include <unordered_map>
#include <cmath>
#include <array>
namespace intel_local { extern std::atomic<long long> g_localReadIoctls; extern std::atomic<long long> g_localReadBytes; extern std::atomic<int> g_batchState; struct IoThreadSnapshot { unsigned long tid; long long io; long long bytes; }; int SnapshotIoThreads(IoThreadSnapshot* out, int maxCount); long long ThreadIoCount(); }

namespace Map {
    uintptr_t MapObj;
    uintptr_t MiniMapObj;
    char DrawMap;
    Mapinfo Map;
    float CurrentScale;
    FVector MiniMapinfo;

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
        uintptr_t MyHUD = mem::ReadEx<uintptr_t>(PlayerController + Off.MyHUD);
        uintptr_t hudMgr = MyHUD ? mem::ReadEx<uintptr_t>(MyHUD + 0x4A8) : 0;
        uintptr_t hudEnt = hudMgr ? mem::ReadEx<uintptr_t>(hudMgr + 0x130) : 0;
        static auto lastP = std::chrono::steady_clock::now();
        auto np = std::chrono::steady_clock::now();
        bool pnow = std::chrono::duration_cast<std::chrono::seconds>(np - lastP).count() >= 3;
        if (pnow) { lastP = np; printf("[MAPOBJ] PC=0x%llX MyHUDoff=0x%llX MyHUD=0x%llX hudMgr=0x%llX hudEnt=0x%llX\n", (unsigned long long)PlayerController, (unsigned long long)Off.MyHUD, (unsigned long long)MyHUD, (unsigned long long)hudMgr, (unsigned long long)hudEnt); fflush(stdout); }
        if (hudEnt < 0x10000ULL || hudEnt > 0x7FFFFFFFFFFFULL) return false;
        uintptr_t elData = mem::ReadEx<uintptr_t>(hudEnt + 0x28);
        int elMax = mem::ReadEx<int>(hudEnt + 0x30);
        if (pnow) { printf("[MAPOBJ] elData=0x%llX elMax=%d\n", (unsigned long long)elData, elMax); fflush(stdout); }
        if (elData < 0x10000ULL || elData > 0x7FFFFFFFFFFFULL || elMax <= 0 || elMax > 5000) return false;
        int dumped = 0;
        for (int i = 0; i < elMax; i++) {
            uintptr_t elem = elData + (uintptr_t)i * 0x18;
            uintptr_t ctrl = mem::ReadEx<uintptr_t>(elem + 8);
            std::string k = GetFname(mem::ReadEx<int>(elem));
            uintptr_t view = (ctrl > 0x10000ULL && ctrl < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<uintptr_t>(ctrl + 0x228) : 0;
            if (pnow && dumped < 40 && !k.empty()) {
                printf("[MAPOBJ]  [%d] key='%s' ctrl=0x%llX view=0x%llX\n", i, k.c_str(), (unsigned long long)ctrl, (unsigned long long)view);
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
        if (pnow) fflush(stdout);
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
        // 原版：用 Mapinfo(MapObj+MapinfoOffset) 里的每图仿射参数直接投影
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

        MiniMapinfo = FVector(165, 184, 254);

        if (GameCamera.ScreenSize.X == 1920 && GameCamera.ScreenSize.Y == 1080)
        {
            MiniMapinfo = FVector(165, 184, 254);
        }
        else if (GameCamera.ScreenSize.X == 2560 && GameCamera.ScreenSize.Y == 1440)
        {
            MiniMapinfo = FVector(220, 248, 508);
        }

        if (开关.当前地图 == u8"长弓溪谷")//长弓溪谷
        {
            FVector2D Screen = { GameCamera.ScreenSize.X  , GameCamera.ScreenSize.Y };//改分辨率
            FVector2D ScreenPX = { Screen.X / 2, Screen.Y / 2 };
            FVector2D RadarPos = { MiniMapinfo.X - MiniMapinfo.Z / 2,MiniMapinfo.Y - MiniMapinfo.Z / 2 };
            FVector2D Tmp = { (RadarPos.X + MiniMapinfo.Z) / Screen.X ,(RadarPos.Y + MiniMapinfo.Z) / Screen.Y };
            FVector2D RadarBoxSize = { MiniMapinfo.Z / Screen.X,MiniMapinfo.Z / Screen.Y };
            FVector2D RadarBox = { Tmp.X - RadarBoxSize.X,Tmp.Y - RadarBoxSize.Y };
            float RadarDis = 80.0f / (CurrentScale * 0.1);
            if (GData::ACamera.Location.Distance(Pos) * 0.01f < RadarDis)
            {
                FVector2D MapPos = { (Pos.X - GData::ACamera.Location.X) * 0.01f, (Pos.Y - GData::ACamera.Location.Y) * 0.01f };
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
            FVector2D RadarPos = { MiniMapinfo.X - MiniMapinfo.Z / 2,MiniMapinfo.Y - MiniMapinfo.Z / 2 };
            FVector2D Tmp = { (RadarPos.X + MiniMapinfo.Z) / Screen.X ,(RadarPos.Y + MiniMapinfo.Z) / Screen.Y };
            FVector2D RadarBoxSize = { MiniMapinfo.Z / Screen.X,MiniMapinfo.Z / Screen.Y };
            FVector2D RadarBox = { Tmp.X - RadarBoxSize.X,Tmp.Y - RadarBoxSize.Y };
            float RadarDis = 80.0f / (CurrentScale * 0.1);
            if (GData::ACamera.Location.Distance(Pos) * 0.01f < RadarDis)
            {
                FVector2D MapPos = { (Pos.X - GData::ACamera.Location.X) * 0.01f, (Pos.Y - GData::ACamera.Location.Y) * 0.01f };
                ScreenPos = {
                  RadarBox.X * ScreenPX.X * 2 + (1 + MapPos.X / RadarDis) * RadarBoxSize.X / 2 * ScreenPX.X * 2,
                  RadarBox.Y * ScreenPX.Y * 2 + (1 + MapPos.Y / RadarDis) * RadarBoxSize.Y / 2 * ScreenPX.Y * 2
                };
                Direction = FVector2D(ScreenPos.X + cos(Pitch * M_PI / 180) * 22, ScreenPos.Y + sin(Pitch * M_PI / 180) * 22);
            }
        }
    }
}

struct NetPrt {
    uint64_t Prt = 0;
    uint64_t tmp = 0;
};


void GetData() {
    printf("[TID] GetData=%lu\n", GetCurrentThreadId());
    // [限速] 世界枚举最高 30Hz
    auto _gdNext = std::chrono::steady_clock::now();
    static VMMDLL_SCATTER_HANDLE Cache = mem::scatterInit();
    auto lastResetTime = std::chrono::high_resolution_clock::now(); // 记录上次重置时间
    std::vector<uint64_t> actors;
    std::vector<int> valuesAt0x24Array;

    while (true) {
        const long long _gi0 = intel_local::ThreadIoCount();
        const long long _gc0 = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
        // 世界枚举每轮都做：降频会让角色发现/消失滞后于转身，画面出现名单抖动(闪烁)。
        // 读取吞吐已由坐标/骨骼 LOD + 快照控制，这块不再降频，保证列表每帧稳定。
        //auto start = std::chrono::high_resolution_clock::now();
        //开关.调试模式 = true;
        GameData Game;

        Game.UpdateData(mem::Baseaddr);
        const long long _gi1 = intel_local::ThreadIoCount();
        const long long _gc1 = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
        GData::Game = Game;
        if (GameCoordinates::CurrentBuild()) {
            static uint64_t previousWorld = 0;
            if (previousWorld != Game.Uworld) {
                AFPrt.clear(); ValidArrayAddrs.clear(); ValidArrayCounts.clear();
                ClearFnameCache();
                previousWorld = Game.Uworld;
            }
        }

        std::vector<GActor> AActor;
        std::vector<Character> ACharacter;
        std::vector<Pickup> APickup;
        std::vector<Pickup> ADbug;
        std::vector<Box> ABox;
        std::vector<Box> ADBox;
        std::vector<CodedLock> ACodedLock;
        std::vector<Exit> AExit;
        std::vector<Character> ACharacterPending;   // [离散读] 待跨角色批读更新的角色

        size_t count = 0;
        uint64_t ArrayAddr = 0;

        

        if (GameCoordinates::CurrentBuild()) {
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
            for (const auto actor : actors) mem::scatterPrep(Cache, actor + Off.FName, sizeof(int));
            if (count) mem::scatterExec(Cache);
            DWORD nameBytesRead = 0;
            for (size_t i = 0; i < count; ++i) {
                mem::scatterRead(Cache, actors[i] + Off.FName, sizeof(int),
                    reinterpret_cast<PBYTE>(&valuesAt0x24Array[i]), &nameBytesRead);
                if (nameBytesRead != sizeof(int)) actors[i] = 0;
            }
            mem::scatterClear(Cache);
            static auto lastReport = std::chrono::steady_clock::now() - std::chrono::seconds(5);
            const auto now = std::chrono::steady_clock::now();
            if (now - lastReport >= std::chrono::seconds(5)) {
                printf("[Coord1203] world=0x%llX levels=%d worldActors=%d actors=%zu\n", Game.Uworld, Game.ULevelsCount, Game.WorldArray_Count, count);
                lastReport = now;
            }
        } else {
        // 判断使用哪种数组
        if (开关.靶场) {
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
            static std::unordered_map<std::uint64_t, int> s_fnameCache;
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
            if (s_fnameCache.size() > 4096) s_fnameCache.clear();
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

        for (int i = 0; i < count; i++)
        {
            uint64_t objadr = actors[i];
            int objadrID = valuesAt0x24Array[i];
            bool isDuplicate = false;

            for (int j = 0; j < AFPrt.size(); j++)
            {
                if (objadr == AFPrt[j].Objaddr)
                {
                    isDuplicate = true;
                    break;
                }
            }

            if (!isDuplicate) {
                if (!mem::IsValidPointer(objadr))continue;
                GActor Actor = GActor(objadr, objadrID);
                Actor.ClassName = GetFname(objadrID);
                if (!Actor.IsAActor()) continue;
                AFPrt.push_back(Actor);
            }
        }


        if (!GameCoordinates::CurrentBuild() && 开关.已加密)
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
        const long long _gi2 = intel_local::ThreadIoCount();
        const long long _gc2 = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
        AActor = AFPrt;

        for (size_t i = 0; i < AActor.size(); i++) {
            GActor Actor = AActor[i];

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

            if (!开关.靶场 || !开关.大战场)
            {
                //是物品
                if (Actor.Type == 2)
                {

                    Pickup AAPickup = Pickup(Actor.Objaddr);

                    AAPickup.UpPickupData();
                    if (AAPickup.RelativeLocation.X == 0 && AAPickup.RelativeLocation.Y == 0 && AAPickup.RelativeLocation.Z == 0)continue;
                    AAPickup.UpItemRow(AAPickup.FDFMCommonItemRow);

                    if (AAPickup.Objaddr)//上面更新的过滤会将Objaddr=0
                        APickup.push_back(AAPickup);
                }

                //是电脑
                if (Actor.Type == 3) {
                    CodedLock AACodedLock = CodedLock(Actor.Objaddr);
                    if (!GameCoordinates::ReadActor(Actor.Objaddr, AACodedLock.RelativeLocation)) continue;
                    AACodedLock.PwdSum = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.PwdSum);//int32_t PwdSum; // 0xca0(0x04)
                    if (Actor.ClassName.find("BP_Interact_PC_") != Actor.ClassName.npos
                        || Actor.ClassName.find("BP_Interact_Computer") != Actor.ClassName.npos
                        || CheckClassName(Actor.ClassName, { 'B', '_','n','e','a', 't','C', 'm', 'u' }))
                    {
                        if (mem::ReadEx<char>(Actor.Objaddr + Off.Password + 0x4) == 1)continue;
                        AACodedLock.PwdSum = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.Password);//int32_t Password; // 0xca0(0x04)
                    }

                    ACodedLock.push_back(AACodedLock);
                }

                //是容器
                if (Actor.Type == 4)// Todo ::前置条件的 IsDeadBox 需要加一个偏移，用来判断一下是否是容器 ，用||
                {
                    Box AABox = Box(Actor.Objaddr);
                    AABox.boxId = mem::ReadEx<uint32_t>(Actor.Objaddr + Off.boxId);
                    if (AABox.boxId >= 50 && AABox.boxId < 1000)
                    {
                        AABox.ID = Actor.ID;
                        auto pb = GetIsPBoxinfo(AABox.boxId);
                        AABox.Name = pb.Name;
                        AABox.Image = pb.Image;
                        AABox.Color = pb.Color;

                        if (AABox.Name != "None")
                        {
                            AABox.UpBoxData();
                            if (AABox.RelativeLocation.X == 0 && AABox.RelativeLocation.Y == 0 && AABox.RelativeLocation.Z == 0)continue;
                            ABox.push_back(AABox);
                        }
                    }
                }

                //死亡盒子
                if (Actor.Type == 5)
                {

                    uint64_t HealthComp = mem::ReadEx<uintptr_t>(Actor.Objaddr + Off.HealthComp);
                    uint64_t Objaddr = mem::ReadEx<uintptr_t>(HealthComp + Off.LootingBox);
                    Box AADBox = Box(Actor.Objaddr);
                    if (mem::IsValidPointer(Actor.Objaddr))
                    {
                        if (!GameCoordinates::ReadActor(Objaddr, AADBox.RelativeLocation, -0x1C)) continue;
                        if (AADBox.RelativeLocation.X == 0 && AADBox.RelativeLocation.Y == 0 && AADBox.RelativeLocation.Z == 0)continue;

                        uint64_t APlayerState = mem::ReadEx<uintptr_t>(Actor.Objaddr + Off.APlayerState);
                        if (APlayerState)
                        {
                            if (开关.尸体名称)
                            {
                                wchar_t Name[18] = { '\0' };
                                uintptr_t addr = mem::ReadEx<uintptr_t>(APlayerState + Off.PlayerNamePrivate);
                                mem::Read(addr, &Name, sizeof(Name));
                                AADBox.Name = WstringToUTF8(Name);
                                AADBox.Name += u8"的盒子";
                            }
                            else
                            {
                                AADBox.Name = u8"玩家盒子";
                            }
                        }
                        else {

                            uint64_t AICharacterTags = mem::ReadEx<uint64_t>(Actor.Objaddr + Off.AICharacterTags);
                            uint8_t AITags = mem::ReadEx<uint8_t>(AICharacterTags);
                            if (AITags == 10)
                            {
                                AADBox.Name = u8"BOSS盒子";
                            }
                            else {
                                AADBox.Name = u8"人机盒子";
                            }
                        }
                        AADBox.Objaddr = Objaddr;
                        ADBox.push_back(AADBox);
                    }
                }

                //撤离点显示  拉闸点显示
                if (Actor.Type == 7)
                {
                    if (开关.撤离点显示 && Actor.ClassName.find("BP_PlayerExit") != Actor.ClassName.npos)
                    {
                        Exit AAExit = Exit(Actor.Objaddr);
                        if (!GameCoordinates::ReadActor(Actor.Objaddr, AAExit.RelativeLocation)) continue;
                        if (AAExit.RelativeLocation.X == 0 && AAExit.RelativeLocation.Y == 0 && AAExit.RelativeLocation.Z == 0)continue;

                        AAExit.Name = u8"撤离点";
                        AExit.push_back(AAExit);
                    }

                    if (开关.拉闸点显示 && Actor.ClassName.find("ExitTrigger") != Actor.ClassName.npos)
                    {
                        Exit AAExit = Exit(Actor.Objaddr);
                        if (!GameCoordinates::ReadActor(Actor.Objaddr, AAExit.RelativeLocation)) continue;
                        if (AAExit.RelativeLocation.X == 0 && AAExit.RelativeLocation.Y == 0 && AAExit.RelativeLocation.Z == 0)continue;
                        AAExit.Name = u8"拉闸点";
                        AExit.push_back(AAExit);
                    }
                }

                //调试模式
                if (Actor.Type == 6)
                {
                    Pickup AAPickup = Pickup(Actor.Objaddr);
                    AAPickup.UpPickupData();
                    if (AAPickup.RelativeLocation.X == 0 && AAPickup.RelativeLocation.Y == 0 && AAPickup.RelativeLocation.Z == 0)continue;

                    AAPickup.ClassName = Actor.ClassName;
                    if (AAPickup.Objaddr)//上面更新的过滤会将Objaddr=0
                        ADbug.push_back(AAPickup);
                }

            }
        }

        // [离散读] 跨角色分批更新：所有角色 L0/L1/L2 各一条批读
        if (!ACharacterPending.empty()) {
            Character::UpdateBatch(ACharacterPending);
            for (auto& c : ACharacterPending) {
                if (c.Objaddr && c.Objaddr != GData::APawn) ACharacter.push_back(c);
            }
        }

        const long long _gi3 = intel_local::ThreadIoCount();
        const long long _gc3 = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
        //缓存数据给到交换区
        // 仅当本次枚举产出非空角色列表时才替换，避免偶发的空枚举帧把绘制清空 → 闪烁。
        if (!ACharacter.empty()) {
            DataA.lock();
            GData::ACharacter = ACharacter;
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
                Map::GetMapObject(GData::LPlayere.PlayerController);
            }
        }

        // 检查是否达到 20 秒重置时间
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsedTime = std::chrono::duration_cast<std::chrono::seconds>(now - lastResetTime).count();
        if (elapsedTime >= 20) {
            AFPrt.clear(); // 清空 AFPt
            lastResetTime = now; // 重置计时器
            //std::cout << "已重置 AFPt 和 uniqueObjAddresses" << std::endl;
        }
        const long long _gi4 = intel_local::ThreadIoCount();
        const long long _gc4 = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
        {
            static double _gU=0,_gL=0,_gC=0,_gP=0,_gCo=0; static int _gN=0;
            static auto _gLast = std::chrono::steady_clock::now();
            _gU += (double)(_gi1-_gi0); _gL += (double)(_gi2-_gi1); _gC += (double)(_gi3-_gi2); _gP += (double)(_gi4-_gi3); _gCo += (double)(_gc4-_gc0); _gN++;
            auto _gNow = std::chrono::steady_clock::now();
            if (_gNow - _gLast >= std::chrono::seconds(1)) {
                double _gw = std::chrono::duration<double, std::milli>(_gNow - _gLast).count();
                printf("[GETDATA-IO] cyc/s=%.1f upd=%.0f list=%.0f cls=%.0f pub=%.0f coord=%.0f (IOCTL/周期)\n",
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

void ScatterData() {
    printf("[TID] ScatterData=%lu\n", GetCurrentThreadId());
    // [限速] ESP 数据线程最高 120Hz
    auto _sdNext = std::chrono::steady_clock::now();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); // [DIAG] 读取线程提优先级，抵抗游戏占满 CPU 时的调度饥饿
    static VMMDLL_SCATTER_HANDLE data = mem::scatterInit(); //分散初始化
    static VMMDLL_SCATTER_HANDLE bone = mem::scatterInit();//分散初始化

    while (true)
    {
        auto _rd0 = std::chrono::steady_clock::now();
        const long long _io0 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
        //创建一个临时的数据，从交换区拿数据
        std::vector<Character> ACharacter;
        DWORD bytesRead = 0;

        DataA.lock();
        ACharacter = GData::ACharacter;
        DataA.unlock();

        //分散hp,坐标等等
        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            ACharacter[i].Scatter_Prepare(data);
        }

        if (mem::IsValidPointer(GData::LPlayere.FireRecoil)) {
            mem::scatterPrep(data, GData::LPlayere.FireRecoil, sizeof(FRotator));//分散后坐力
        }

        if (mem::IsValidPointer(Map::MapObj)) {
            mem::scatterPrep(data, Map::MapObj + Off.preShouldDrawOffset, sizeof(char));   // 0x9CC 大地图是否需绘制
            mem::scatterPrep(data, Map::MapObj + 0x524, sizeof(FVector));                  // WorldCenter
            mem::scatterPrep(data, Map::MapObj + 0x530, sizeof(FVector));                  // WorldExtent(半幅)
            mem::scatterPrep(data, Map::MapObj + 0x5B0, sizeof(float));                    // CurrentScale(大)
        }

        if (mem::IsValidPointer(Map::MiniMapObj)) {
            mem::scatterPrep(data, Map::MiniMapObj + Off.CurrentScaleOffset, sizeof(float));
            mem::scatterPrep(data, Map::MiniMapObj + 0x5B4, sizeof(FVector2D)); // 本人地图UV
        }

        auto _rdData0 = std::chrono::steady_clock::now();
        const long long _ioD0 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
        if (ACharacter.size())
            mem::scatterExec(data);
        auto _rdData1 = std::chrono::steady_clock::now();
        const long long _ioD1 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());

        char DrawMap = false;
        FVector bigWC = { 0,0,0 };
        FVector bigWE = { 0,0,0 };
        float bigScale = 1.0f;
        float CurrentScale = 10;
        FVector2D playerUV = { 0,0 };
        FVector2D bigPlayerUV = { 0,0 };
        FRotator Recoil = { 0,0,0 };

        if (mem::IsValidPointer(GData::LPlayere.FireRecoil)) {
            mem::scatterRead(data, GData::LPlayere.FireRecoil, sizeof(FRotator), (PBYTE)&Recoil, &bytesRead);//分散后坐力
        }

        if (mem::IsValidPointer(Map::MapObj)) {
            mem::scatterRead(data, Map::MapObj + Off.preShouldDrawOffset, sizeof(char), (PBYTE)&DrawMap, &bytesRead);
            mem::scatterRead(data, Map::MapObj + 0x524, sizeof(FVector), (PBYTE)&bigWC, &bytesRead);
            mem::scatterRead(data, Map::MapObj + 0x530, sizeof(FVector), (PBYTE)&bigWE, &bytesRead);
            mem::scatterRead(data, Map::MapObj + 0x5B0, sizeof(float), (PBYTE)&bigScale, &bytesRead);
            mem::scatterRead(data, Map::MapObj + 0x5B4, sizeof(FVector2D), (PBYTE)&bigPlayerUV, &bytesRead);//大地图自身的本人UV
        }

        if (mem::IsValidPointer(Map::MiniMapObj)) {
            mem::scatterRead(data, Map::MiniMapObj + Off.CurrentScaleOffset, sizeof(float), (PBYTE)&CurrentScale, &bytesRead);//分散后坐力
            mem::scatterRead(data, Map::MiniMapObj + 0x5B4, sizeof(FVector2D), (PBYTE)&playerUV, &bytesRead);//本人地图UV
        }

        Map::DrawMap = DrawMap;
        Map::s_WC = bigWC;
        Map::s_WE = bigWE;
        Map::s_BigScale = bigScale;
        Map::s_MapRectReady = (bigWE.X > 1.0f && bigWE.Y > 1.0f);
        // 大地图自身的本人UV优先（大地图正北朝上；小地图会随视角旋转，方向不一致）
        Map::s_PlayerUV = (bigPlayerUV.X > 0.0001f || bigPlayerUV.Y > 0.0001f) ? bigPlayerUV : playerUV;
        Map::CurrentScale = CurrentScale;
        GData::LPlayere.Recoil = Recoil;

        // 读取原版 Mapinfo + 地图锚点：这些字段几乎不变，改成 ~0.25s 一次，避免每帧多条单读 IOCTL。
        {
            static auto lastMapInfo = std::chrono::steady_clock::now() - std::chrono::seconds(9);
            auto nMapInfo = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(nMapInfo - lastMapInfo).count() >= 250) {
                lastMapInfo = nMapInfo;
                if (mem::IsValidPointer(Map::MapObj)) {
                    uintptr_t mo = Map::MapObj + Off.MapinfoOffset;
                    Map::Map.X    = mem::ReadEx<float>(mo + 0x00);
                    Map::Map.Y    = mem::ReadEx<float>(mo + 0x04);
                    Map::Map.W    = mem::ReadEx<float>(mo + 0x08);
                    Map::Map.H    = mem::ReadEx<float>(mo + 0x0C);
                    Map::Map.MapX = mem::ReadEx<int>(mo + 0x10);
                    Map::Map.MapY = mem::ReadEx<int>(mo + 0x14);
                }
                // 直读覆盖：scatter 批被数百角色读打爆时地图字段常读不回(返回0)，这里用单条直读兜底
                if (mem::IsValidPointer(Map::MapObj)) {
                    float _sc = mem::ReadEx<float>(Map::MapObj + 0x5B0);
                    float _ux = mem::ReadEx<float>(Map::MapObj + 0x5B4);
                    float _uy = mem::ReadEx<float>(Map::MapObj + 0x5B8);
                    if (_sc > 0.01f && _sc < 1000.0f) Map::s_Zoom = _sc;
                    float _mux = _ux, _muy = _uy;
                    if (!(_ux > 0.0001f || _ux < -0.0001f || _uy > 0.0001f || _uy < -0.0001f)) {
                        if (mem::IsValidPointer(Map::MiniMapObj)) {
                            float a = mem::ReadEx<float>(Map::MiniMapObj + 0x5B4);
                            float b = mem::ReadEx<float>(Map::MiniMapObj + 0x5B8);
                            if (a > 0.0001f || b > 0.0001f) { _mux = a; _muy = b; }
                        }
                    }
                    // 锚点：大地图自身玩家屏幕UV(0x5B4)优先（游戏算好的本人位置）
                    Map::s_PlayerUV = FVector2D{ _mux, _muy };
                }
            }
        }

        {
            static auto lastMP = std::chrono::steady_clock::now();
            auto nMP = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(nMP - lastMP).count() >= 3 && mem::IsValidPointer(Map::MapObj)) {
                lastMP = nMP;
                auto rdV = [](uintptr_t a, float& x, float& y, float& z){ x=mem::ReadEx<float>(a); y=mem::ReadEx<float>(a+4); z=mem::ReadEx<float>(a+8); };
                float bx=0,by=0,bz=0,wx=0,wy=0,wz=0; rdV(Map::MapObj+0x524,bx,by,bz); rdV(Map::MiniMapObj+0x524,wx,wy,wz);
                float bwex=mem::ReadEx<float>(Map::MapObj+0x530), bwey=mem::ReadEx<float>(Map::MapObj+0x534);
                float wwex=mem::ReadEx<float>(Map::MiniMapObj+0x530), wwey=mem::ReadEx<float>(Map::MiniMapObj+0x534);
                float bsc=mem::ReadEx<float>(Map::MapObj+0x5B0), wsc=mem::ReadEx<float>(Map::MiniMapObj+0x5B0);
                float bux=mem::ReadEx<float>(Map::MapObj+0x5B4), buy=mem::ReadEx<float>(Map::MapObj+0x5B8);
                float wux=mem::ReadEx<float>(Map::MiniMapObj+0x5B4), wuy=mem::ReadEx<float>(Map::MiniMapObj+0x5B8);
                printf("[MAPVIEW] self=(%.0f,%.0f) | BIG wc=(%.1f,%.1f) we=(%.1f,%.1f) sc=%.3f uv=(%.4f,%.4f) | MINI wc=(%.1f,%.1f) we=(%.1f,%.1f) sc=%.3f uv=(%.4f,%.4f)\n",
                    GData::ACamera.Location.X, GData::ACamera.Location.Y,
                    bx,by,bwex,bwey,bsc,bux,buy, wx,wy,wwex,wwey,wsc,wux,wuy);
                printf("[MAPINFO] X=%.2f Y=%.2f W=%.2f H=%.2f MapX=%d MapY=%d off=0x%X\n", Map::Map.X, Map::Map.Y, Map::Map.W, Map::Map.H, Map::Map.MapX, Map::Map.MapY, Off.MapinfoOffset);
                fflush(stdout);
            }
        }

        {
            static auto lastWS = std::chrono::steady_clock::now();
            auto nWS = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(nWS - lastWS).count() >= 3) {
                lastWS = nWS;
                uintptr_t pc = GData::LPlayere.PlayerController;
                uintptr_t mhud = pc ? mem::ReadEx<uintptr_t>(pc + Off.MyHUD) : 0;
                uintptr_t hudMgr = mhud ? mem::ReadEx<uintptr_t>(mhud + 0x4A8) : 0;
                uintptr_t hudEnt = hudMgr ? mem::ReadEx<uintptr_t>(hudMgr + 0x130) : 0;
                uintptr_t elData = hudEnt ? mem::ReadEx<uintptr_t>(hudEnt + 0x28) : 0;
                int elMax = hudEnt ? mem::ReadEx<int>(hudEnt + 0x30) : 0;
                float px = GData::ACamera.Location.X, py = GData::ACamera.Location.Y;
                if (elData > 0x10000ULL && elData < 0x7FFFFFFFFFFFULL && elMax > 0 && elMax < 5000) {
                    printf("[WIDGETSCAN] entries=%d player=(%.0f,%.0f)\n", elMax, px, py);
                    for (int i = 0; i < elMax; i++) {
                        uintptr_t elem = elData + (uintptr_t)i * 0x18;
                        std::string k = GetFname(mem::ReadEx<int>(elem));
                        if (k.find("Map") == std::string::npos && k.find("map") == std::string::npos) continue;
                        uintptr_t ctrl = mem::ReadEx<uintptr_t>(elem + 8);
                        uintptr_t view = (ctrl > 0x10000ULL && ctrl < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<uintptr_t>(ctrl + 0x228) : 0;
                        float cx=0,cy=0,ex=0,ey=0;
                        if (view > 0x10000ULL && view < 0x7FFFFFFFFFFFULL) { cx=mem::ReadEx<float>(view+0x524); cy=mem::ReadEx<float>(view+0x528); ex=mem::ReadEx<float>(view+0x530); ey=mem::ReadEx<float>(view+0x534); }
                        bool inside = (ex>1.0f && ey>1.0f) && (px>cx-ex && px<cx+ex && py>cy-ey && py<cy+ey);
                        printf("[WIDGETSCAN] '%s' ctrl=0x%llX view=0x%llX c=(%.0f,%.0f) e=(%.0f,%.0f) inside=%d\n",
                            k.c_str(), (unsigned long long)ctrl, (unsigned long long)view, cx, cy, ex, ey, (int)inside);
                    }
                    fflush(stdout);
                }
            }
        }

        {
            static auto lastMD = std::chrono::steady_clock::now();
            auto nMD = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(nMD - lastMD).count() >= 3 && mem::IsValidPointer(Map::MapObj)) {
                lastMD = nMD;
                printf("[MAPDUMP] --- MapObj=0x%llX 0x5A0..0xA00 f=float i=int ---\n", (unsigned long long)Map::MapObj);
                for (int o=0x5A0; o<=0xA00; o+=0x8) {
                    float f1 = mem::ReadEx<float>(Map::MapObj+o), f2 = mem::ReadEx<float>(Map::MapObj+o+4);
                    int   i1 = mem::ReadEx<int>(Map::MapObj+o),   i2 = mem::ReadEx<int>(Map::MapObj+o+4);
                    printf("[MAPDUMP] 0x%X: f[%.2f,%.2f] i[%d,%d]\n", o, f1, f2, i1, i2);
                }
                fflush(stdout);
            }
        }

        {
            static auto lastMap = std::chrono::steady_clock::now();
            auto nMap = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(nMap - lastMap).count() >= 3) {
                lastMap = nMap;
                uintptr_t pc = GData::LPlayere.PlayerController;
                uintptr_t mhud = pc ? mem::ReadEx<uintptr_t>(pc + Off.MyHUD) : 0;
                int hcnt = mhud ? mem::ReadEx<int>(mhud + Off.HUDarray + 8) : -1;
                float _minX = Map::s_WC.X - Map::s_WE.X;
                float _minY = Map::s_WC.Y - Map::s_WE.Y;
                float camNX = (Map::s_WE.X > 1.0f) ? (GData::ACamera.Location.X - _minX) / (2.0f * Map::s_WE.X) : -999.0f;
                float camNY = (Map::s_WE.Y > 1.0f) ? (GData::ACamera.Location.Y - _minY) / (2.0f * Map::s_WE.Y) : -999.0f;
                printf("[MAP-STAT] Map=%s MapObj=%llu Mini=%llu DrawMap=%d RectReady=%d WC=(%.1f,%.1f) WE=(%.1f,%.1f) BigScale=%.3f MiniScale=%.3f CAM=(%.1f,%.1f) camNX=%.3f camNY=%.3f Hall=%d Enc=%d DR=%d BMR=%d SS=%d Battle=%d Scene=%d",
                    开关.当前地图.c_str(), (unsigned long long)Map::MapObj, (unsigned long long)Map::MiniMapObj, (int)Map::DrawMap, (int)Map::s_MapRectReady,
                    Map::s_WC.X, Map::s_WC.Y, Map::s_WE.X, Map::s_WE.Y, Map::s_BigScale, Map::CurrentScale,
                    GData::ACamera.Location.X, GData::ACamera.Location.Y, camNX, camNY,
                    (int)(开关.当前地图 == u8"大厅"), GameCoordinates::CoordEncryptionState(), (int)开关.绘制雷达, (int)开关.绘制大地图雷达, (int)开关.显示自己, (int)开关.大战场, (int)开关.场景);
                fflush(stdout);
                {
                    uintptr_t hm = mhud ? mem::ReadEx<uintptr_t>(mhud + 0x4A8) : 0;
                    uintptr_t he = hm ? mem::ReadEx<uintptr_t>(hm + 0x130) : 0;
                    uintptr_t ed = (he > 0x10000ULL && he < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<uintptr_t>(he + 0x28) : 0;
                    int em = (he > 0x10000ULL && he < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<int>(he + 0x30) : 0;
                    printf("[HUDCHAIN] pc=0x%llX mhud=0x%llX hcnt=%d hudmgr=0x%llX hudent=0x%llX eldata=0x%llX elmax=%d\n", (unsigned long long)pc, (unsigned long long)mhud, hcnt, (unsigned long long)hm, (unsigned long long)he, (unsigned long long)ed, em);
                    {
                        static bool didRaw = false;
                        if (!didRaw && hm > 0x10000ULL && he > 0x10000ULL) {
                            didRaw = true;
                            printf("[HUDRW] hudmgr=0x%llX\n", (unsigned long long)hm);
                            for (int o = 0; o < 0x150; o += 8) { unsigned long long v = mem::ReadEx<unsigned long long>(hm + o); if (v) printf("[HUDRW]  m+%03X=%llX\n", o, v); }
                            printf("[HUDRW] hudEnt=0x%llX\n", (unsigned long long)he);
                            for (int o = 0; o < 0x120; o += 8) { unsigned long long v = mem::ReadEx<unsigned long long>(he + o); if (v) printf("[HUDRW]  e+%03X=%llX\n", o, v); }
                            fflush(stdout);
                        }
                    }
                    if (ed > 0x10000ULL && ed < 0x7FFFFFFFFFFFULL && em > 0 && em < 5000) {
                        int shown = 0;
                        for (int i = 0; i < em; i++) {
                            uintptr_t el = ed + (uintptr_t)i * 0x18; std::string k = GetFname(mem::ReadEx<int>(el));
                            uintptr_t c = mem::ReadEx<uintptr_t>(el + 8);
                            uintptr_t v = (c > 0x10000ULL && c < 0x7FFFFFFFFFFFULL) ? mem::ReadEx<uintptr_t>(c + 0x228) : 0;
                            if (k.find("Map") != std::string::npos || k.find("Hud") != std::string::npos || k.find("HUD") != std::string::npos || k.find("map") != std::string::npos) { printf("[HUDCHAIN]  [%d] '%s' c=0x%llX v=0x%llX\n", i, k.c_str(), (unsigned long long)c, (unsigned long long)v); shown++; }
                        }
                        if (shown == 0) { int ss = 0; for (int i = 0; i < em && ss < 25; i++) { uintptr_t el = ed + (uintptr_t)i * 0x18; std::string k = GetFname(mem::ReadEx<int>(el)); if (!k.empty()) { printf("[HUDCHAIN]  raw[%d]='%s'\n", i, k.c_str()); ss++; } } }
                    }
                    fflush(stdout);
                }
                if (bigWE.X > 1.0f && bigWE.Y > 1.0f) {
                    float mnx = bigWC.X - bigWE.X, mny = bigWC.Y - bigWE.Y;
                    float offX = (mnx + playerUV.X * 2.f * bigWE.X) - GData::ACamera.Location.X;
                    float offY = (mny + playerUV.Y * 2.f * bigWE.Y) - GData::ACamera.Location.Y;
                    printf("[MAP-PROJ] pUV=(%.4f,%.4f) off=(%.1f,%.1f) cam=(%.1f,%.1f) nEnemy=%zu", playerUV.X, playerUV.Y, offX, offY, GData::ACamera.Location.X, GData::ACamera.Location.Y, ACharacter.size());
                    for (size_t ei = 0; ei < ACharacter.size() && ei < 4; ei++) {
                        float ux = ((ACharacter[ei].FActor.Translation.X + offX) - mnx) / (2.f * bigWE.X);
                        float uy = ((ACharacter[ei].FActor.Translation.Y + offY) - mny) / (2.f * bigWE.Y);
                        printf("  e%zu uv=(%.3f,%.3f) w=(%.0f,%.0f)", ei, ux, uy, ACharacter[ei].FActor.Translation.X, ACharacter[ei].FActor.Translation.Y);
                    }
                    fflush(stdout);
                }
                fflush(stdout);
            }
        }

        //printf("X->%.1f|Y->%.1f|W->%.1f|H->%.1f|MapX->%.1f|MapY->%.1f\n", Map::Map.X, Map::Map.Y, Map::Map.W, Map::Map.H, Map::Map.MapX, Map::Map.MapY);

        // Reject a failed encrypted position before preparing bones or
        // publishing the entity. Ciphertext can otherwise look like finite XYZ.
        // === LOD 降采样(严格预算版)：每帧最多解码 kDecodeBudget 个角色(轮转保证公平刷新)，其余沿用缓存；
        //     永远额外解码"离准心最近的 1 个敌人"以保瞄准；首次出现的角色也必解。IOCTL 有硬上限，单位再多帧率也稳。 ===
        auto _rdS0 = std::chrono::steady_clock::now();
        const long long _ioS0 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
        {
            static std::uint64_t g_frameNo = 0;
            static std::uint64_t g_cursor = 0;
            static std::unordered_map<std::uint64_t, FVector> g_posCache;
            ++g_frameNo;
            constexpr size_t kDecodeBudget = 6;   // 每帧解码预算：单次解码实测约 250-350 次 IOCTL(见 DECCOST)，必须严格限流，否则打爆驱动吞吐
            const float camX = GData::ACamera.Location.X, camY = GData::ACamera.Location.Y;
            const size_t n = ACharacter.size();
            std::vector<char> dec(n, 0);
            // 1) 首次出现(无缓存)必须解码
            for (size_t ci = 0; ci < n; ++ci) {
                auto& c = ACharacter[ci];
                if (c.bIsAI) continue;   // [只解玩家] AI 坐标是明文 C2W，无需解密
                if (c.Objaddr && g_posCache.find(c.Objaddr) == g_posCache.end()) dec[ci] = 1;
            }
            // 2) 轮转预算：从游标开始挑还未解码的
            size_t picked = 0;
            for (size_t step = 0; step < n && picked < kDecodeBudget; ++step) {
                size_t ci = (g_cursor + step) % n;
                if (ACharacter[ci].bIsAI) continue;   // [只解玩家]
                if (!dec[ci]) { dec[ci] = 1; ++picked; }
            }
            g_cursor = (g_cursor + kDecodeBudget) % (n ? n : 1);
            // 3) 保瞄准：额外解码离相机最近的敌人(若有)
            if (n) {
                size_t best = (size_t)-1; float bestD = 1e30f;
                for (size_t ci = 0; ci < n; ++ci) {
                    if (ACharacter[ci].bIsAI) continue;
                    float dx = ACharacter[ci].FActor.Translation.X - camX, dy = ACharacter[ci].FActor.Translation.Y - camY;
                    float d = dx*dx + dy*dy; if (d < bestD) { bestD = d; best = ci; }
                }
                if (best != (size_t)-1) dec[best] = 1;
            }
            // 应用：未解码者沿用缓存
            for (size_t ci = 0; ci < n; ++ci) {
                auto& c = ACharacter[ci];
                c.SkipDecode = c.bIsAI || !dec[ci];   // [只解玩家] AI 恒走缓存/明文 C2W
                if (c.SkipDecode) {
                    auto it = c.Objaddr ? g_posCache.find(c.Objaddr) : g_posCache.end();
                    if (it != g_posCache.end()) c.FActor.Translation = it->second;
                }
            }
            for (auto& character : ACharacter) character.Scatter_Read(data);
            // 写回缓存(本帧解码且有效的)
            for (auto& character : ACharacter) {
                if (!character.SkipDecode && character.PositionValid && character.Objaddr)
                    g_posCache[character.Objaddr] = character.FActor.Translation;
            }
            // 清理长期不出现的缓存
            static std::uint64_t g_lastSweep = 0;
            if (g_frameNo - g_lastSweep > 600) {
                g_lastSweep = g_frameNo;
                std::unordered_map<std::uint64_t, FVector> keep;
                for (auto& character : ACharacter) if (character.Objaddr) { auto j = g_posCache.find(character.Objaddr); if (j != g_posCache.end()) keep[character.Objaddr] = j->second; }
                g_posCache.swap(keep);
            }
        }
        auto _rdS1 = std::chrono::steady_clock::now();
        const long long _ioS1 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
        // 不再在这里删除 PositionValid=false 的角色：保留到快照阶段，用"上次有效快照"补位，
        // 否则单帧解密失败会让角色从绘制列表里消失 → 闪烁。有效判定在快照阶段处理。

        {
            static auto lastProj = std::chrono::steady_clock::now();
            auto np = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::seconds>(np - lastProj).count() >= 3 && Map::s_MapRectReady && Map::s_WE.X > 1.0f) {
                lastProj = np;
                float mnx = Map::s_WC.X - Map::s_WE.X, mny = Map::s_WC.Y - Map::s_WE.Y;
                float offX = (mnx + Map::s_PlayerUV.X * 2.f * Map::s_WE.X) - GData::ACamera.Location.X;
                float offY = (mny + Map::s_PlayerUV.Y * 2.f * Map::s_WE.Y) - GData::ACamera.Location.Y;
                printf("[MAP-PROJ2] pUV[big]=(%.4f,%.4f) pUV[mini]=(%.4f,%.4f) off=(%.1f,%.1f) n=%zu", bigPlayerUV.X, bigPlayerUV.Y, playerUV.X, playerUV.Y, offX, offY, ACharacter.size());
                {
                    float cwX = GData::ACamera.Location.X, cwY = GData::ACamera.Location.Y;
                    float csx = (cwX - mnx) / (2.f * Map::s_WE.X), csy = (cwY - mny) / (2.f * Map::s_WE.Y);
                    float ctx = (cwX + offX - mnx) / (2.f * Map::s_WE.X), cty = (cwY + offY - mny) / (2.f * Map::s_WE.Y);
                    printf("  SELF w=(%.0f,%.0f) uvs=(%.3f,%.3f) uvt=(%.3f,%.3f)", cwX, cwY, csx, csy, ctx, cty);
                }
                for (size_t ei = 0; ei < ACharacter.size() && ei < 5; ei++) {
                    float wx = ACharacter[ei].FActor.Translation.X, wy = ACharacter[ei].FActor.Translation.Y;
                    float sux = (wx - mnx) / (2.f * Map::s_WE.X), suy = (wy - mny) / (2.f * Map::s_WE.Y);
                    float tux = (wx + offX - mnx) / (2.f * Map::s_WE.X), tuy = (wy + offY - mny) / (2.f * Map::s_WE.Y);
                    printf("  e%zu uvs=(%.3f,%.3f) uvt=(%.3f,%.3f) w=(%.0f,%.0f)", ei, sux, suy, tux, tuy, wx, wy);
                }
                printf("\n"); fflush(stdout);
            }
        }

        //拿基础信息的同时分散骨骼信息
        static std::uint64_t g_boneFrame = 0;
        static std::uint64_t g_boneCursor = 0;
        ++g_boneFrame;
        std::vector<char> bonePrepMask(ACharacter.size(), 0);
        {
            const float bcx = GData::ACamera.Location.X, bcy = GData::ACamera.Location.Y;
            // 骨骼预算提高，覆盖全部可见角色：之前 budget=8 时 16 个角色只有 8 个读到骨骼，
            // 另外 8 个永远缺骨架；且"最近 8 个"随相机/角色移动而变化，导致某角色在
            // "有骨架/无骨架"之间逐帧切换 = 骨骼闪烁。现在 40 足够覆盖常规可见目标数，
            // 只有极端人多时才会轮转(下面用游标真正轮转)，并另有骨骼缓存补位兜底。
            constexpr size_t kBoneBudget = 40;
            const size_t bn = ACharacter.size();
            // 收集候选(可见且有坐标)
            std::vector<size_t> cand;
            for (size_t i = 0; i < bn; i++) {
                if (!ACharacter[i].PositionValid) continue; // 本帧解密失败的角色不读骨骼(坐标不权威)
                if (ACharacter[i].FActor.Translation.X == 0 && ACharacter[i].FActor.Translation.Y == 0 && ACharacter[i].FActor.Translation.Z == 0) continue;
                if (ACharacter[i].IsAlive == 3) ACharacter[i].CurHealth = ACharacter[i].DeathHealth;
                ACharacter[i].bIsVisual = !(ACharacter[i].LastRenderTimeOnScreen - ACharacter[i].LastSubmitTime >= 0.028);
                // 不再用 bIsVisual 过滤骨骼读取：bIsVisual=!(LastRenderTime-LastSubmit>=0.028) 逐帧抖动，
                // 会让角色在"读骨骼/不读"间切换→骨骼时有时无=闪烁。budget(40)足够，全部候选都读。
                cand.push_back(i);
            }
            // 按到相机距离升序(近的优先拿预算)
            std::sort(cand.begin(), cand.end(), [&](size_t a, size_t b) {
                float ax = ACharacter[a].FActor.Translation.X - bcx, ay = ACharacter[a].FActor.Translation.Y - bcy;
                float bx = ACharacter[b].FActor.Translation.X - bcx, by = ACharacter[b].FActor.Translation.Y - bcy;
                return (ax*ax+ay*ay) < (bx*bx+by*by);
            });
            // 取最近的 kBoneBudget 个；若候选多于预算，用游标轮转覆盖远处，
            // 使每个角色最终都能周期性地拿到骨骼(配合骨骼缓存 → 不再闪烁)。
            const size_t total = cand.size();
            const size_t take = (total <= kBoneBudget) ? total : kBoneBudget;
            size_t start = 0;
            if (total > kBoneBudget) { start = g_boneCursor % total; g_boneCursor = (g_boneCursor + kBoneBudget) % total; }
            for (size_t k = 0; k < take; ++k) {
                size_t idx = cand[(start + k) % total];
                bonePrepMask[idx] = ACharacter[idx].Bone_Prepare(bone) ? 1 : 0;
            }
        }

        auto _rdBone0 = std::chrono::steady_clock::now();
        const long long _ioB0 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
        if (ACharacter.size())
            mem::scatterExec(bone);
        auto _rdBone1 = std::chrono::steady_clock::now();
        const long long _ioB1 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());

        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            if (bonePrepMask[i])
                ACharacter[i].Bone_Read(bone);
        }

        // === 骨骼持久缓存：消除"骨骼按预算轮转导致骨架闪烁" ===
        // 骨骼读取有每帧预算(kBoneBudget)，未被本轮选中的角色若直接用本帧 ACharacter 的
        // BonePos(来自 GData::ACharacter，通常是 0/陈旧)，骨架就会在"有/无"之间跳变=闪烁。
        // 这里按 Objaddr 持久化最近一次有效骨骼，未读骨骼的角色沿用上次有效值，保证骨架稳定。
        {
            static std::unordered_map<std::uint64_t, std::array<FVector, 19>> g_boneCache;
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
            static std::unordered_map<std::uint64_t, Character> g_lastGood;
            // 用本帧结果更新持久表
            for (auto& c : ACharacter) {
                if (c.Objaddr && c.PositionValid) g_lastGood[c.Objaddr] = c;
            }
            // 构造稳定快照：本帧出现的角色取"本帧成功->本帧 / 失败->上次有效"
            std::vector<Character> snapshot;
            snapshot.reserve(ACharacter.size());
            for (auto& c : ACharacter) {
                if (!c.Objaddr) continue;
                if (c.PositionValid) {
                    snapshot.push_back(c);
                } else {
                    auto it = g_lastGood.find(c.Objaddr);
                    if (it != g_lastGood.end()) snapshot.push_back(it->second); // 沿用上次有效，避免消失
                }
            }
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
            DrawB.unlock();
        }

        // [ESP-STAT] periodic proof the read pipeline produces live entities
        {
            static auto lastStat = std::chrono::steady_clock::now();
            const auto nowStat = std::chrono::steady_clock::now();
            if (nowStat - lastStat >= std::chrono::seconds(5)) {
                int aliveN = 0, dummyN = 0;
                for (const auto& c : ACharacter) {
                    if (c.IsAlive == 0 || c.IsAlive == 1) ++aliveN;
                    if (c.ClassName == "BP_RangeTargetCharacter_C") ++dummyN;
                }
                printf("[ESP-STAT] draw=%zu alive=%d 假人=%d 场景=%d cam=(%.0f,%.0f,%.0f) fov=%.1f", ACharacter.size(), aliveN, dummyN, 开关.场景, GData::ACamera.Location.X, GData::ACamera.Location.Y, GData::ACamera.Location.Z, GData::ACamera.FOV);
                if (!ACharacter.empty()) {
                    const auto& c = ACharacter[0];
                    printf(" sample=%s hp=%.0f alive=%.0f pos=(%.0f,%.0f,%.0f)",
                        c.ClassName.c_str(), c.CurHealth, c.IsAlive,
                        c.FActor.Translation.X, c.FActor.Translation.Y, c.FActor.Translation.Z);
                    // 骨骼自检：首个有效骨数组角色的头/裆高度与间距
                    for (const auto& b : ACharacter) {
                        if (b.BoneArray && b.USkeletalMeshComponent) {
                            FVector h = b.BonePos[0], p4 = b.BonePos[4];
                            printf(" bone(headz=%.0f pelz=%.0f hp=%.0f)", h.Z, p4.Z,
                                std::sqrt((h.X-p4.X)*(h.X-p4.X)+(h.Y-p4.Y)*(h.Y-p4.Y)+(h.Z-p4.Z)*(h.Z-p4.Z)));
                            break;
                        }
                    }
                    int zeroN = 0, nearN = 0;
                    { float sx=0, sy=0; int n=0; for (const auto& c : ACharacter){ float ax=fabsf(c.FActor.Translation.X), ay=fabsf(c.FActor.Translation.Y); if(ax<1.f&&ay<1.f) zeroN++; sx+=c.FActor.Translation.X; sy+=c.FActor.Translation.Y; n++; } if(n){ sx/=n; sy/=n; for(const auto& c:ACharacter){ float dx=c.FActor.Translation.X-sx,dy=c.FActor.Translation.Y-sy; if(dx*dx+dy*dy<4.f) nearN++; } } }
                    printf(" zero2D=%d nearCentroid=%d | list:", zeroN, nearN);

                    for (size_t li = 0; li < ACharacter.size() && li < 40; li++) {
                        printf(" %zu:%s(%.0f,%.0f)", li, ACharacter[li].ClassName.c_str(),
                            ACharacter[li].FActor.Translation.X, ACharacter[li].FActor.Translation.Y);
                    }
                }
                printf("\n"); fflush(stdout);
                lastStat = nowStat;
            }
        }

        {
            auto _rd1 = std::chrono::steady_clock::now();
        const long long _io1 = (sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::ThreadIoCount());
            static auto _rdLast = std::chrono::steady_clock::now();
            static double _s1 = 0, _s2 = 0, _s3 = 0, _s4 = 0, _s5 = 0, _sS = 0; static int _rdN = 0;
            static double _iO1=0,_iO2=0,_iO3=0,_iO4=0,_iO5=0,_iOS=0;
            _iO1 += (double)(_ioD0-_io0); _iO2 += (double)(_ioD1-_ioD0); _iO3 += (double)(_ioB0-_ioD1); _iO4 += (double)(_ioB1-_ioB0); _iO5 += (double)(_io1-_ioB1); _iOS += (double)(_ioS1-_ioS0);
            _s1 += std::chrono::duration<double, std::milli>(_rdData0 - _rd0).count();
            _s2 += std::chrono::duration<double, std::milli>(_rdData1 - _rdData0).count();
            _s3 += std::chrono::duration<double, std::milli>(_rdBone0 - _rdData1).count();
            _s4 += std::chrono::duration<double, std::milli>(_rdBone1 - _rdBone0).count();
            _s5 += std::chrono::duration<double, std::milli>(_rd1 - _rdBone1).count();
            _sS += std::chrono::duration<double, std::milli>(_rdS1 - _rdS0).count();
            _rdN++;
            static long long _lastIoctl = 0;
            static long long _lastBytes = 0;
            if (_rd1 - _rdLast >= std::chrono::seconds(1)) {
                double _wall = std::chrono::duration<double, std::milli>(_rd1 - _rdLast).count();
                long long _cur = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed) + intel_local::g_localReadIoctls.load(std::memory_order_relaxed);
                double _ioPerCycle = (double)(_cur - _lastIoctl) / (_rdN ? _rdN : 1);
                double _ioPerSec = (double)(_cur - _lastIoctl) * 1000.0 / _wall;
                long long _curB = intel_local::g_localReadBytes.load(std::memory_order_relaxed);
                double _bytesPerCycle = (double)(_curB - _lastBytes) / (_rdN ? _rdN : 1);
                double _kbps = (double)(_curB - _lastBytes) / 1024.0 * 1000.0 / _wall;
                _lastBytes = _curB;
                _lastIoctl = _cur;
                printf("[READ-FPS] Hz=%.1f S1prep=%.1f S2execD=%.1f S3mid=%.1f Sread=%.1f S4execB=%.1f S5tail=%.1f IOCTL/cyc=%.0f IOCTL/s=%.0f BYTES/cyc=%.0f KB/s=%.0f BATCH=%d\n",
                    _rdN * 1000.0 / _wall, _s1 / _rdN, _s2 / _rdN, _s3 / _rdN, _sS / _rdN, _s4 / _rdN, _s5 / _rdN, _ioPerCycle, _ioPerSec, _bytesPerCycle, _kbps, intel_local::g_batchState.load(std::memory_order_relaxed));
                printf("[SIO] prep=%.0f execD=%.0f mid=%.0f read=%.0f execB=%.0f tail=%.0f (IOCTL/周期)\n",
                    _iO1 / _rdN, _iO2 / _rdN, _iO3 / _rdN, _iOS / _rdN, _iO4 / _rdN, _iO5 / _rdN);
                {
                    intel_local::IoThreadSnapshot _ts[32]; int _tn = intel_local::SnapshotIoThreads(_ts, 32);
                    static long long _pIo[32]{}; static unsigned long _pTid[32]{}; static int _pN = 0;
                    static long long _pCoord = 0;
                    long long _cCur = sjz_coord::g_coordReadIoctls.load(std::memory_order_relaxed);
                    printf("[IO-THREAD]");
                    for (int _i = 0; _i < _tn; ++_i) {
                        double _rate = 0;
                        for (int _j = 0; _j < _pN; ++_j) if (_pTid[_j] == _ts[_i].tid) { _rate = (_ts[_i].io - _pIo[_j]) * 1000.0 / _wall; break; }
                        printf(" %lu:%.0f", _ts[_i].tid, _rate);
                    }
                    printf(" | coord:%.0f | local:%.0f\n", (_cCur - _pCoord) * 1000.0 / _wall, _ioPerSec - (_cCur - _pCoord) * 1000.0 / _wall);
                    _pCoord = _cCur; _pN = _tn;
                    for (int _i = 0; _i < _tn; ++_i) { _pTid[_i] = _ts[_i].tid; _pIo[_i] = _ts[_i].io; }
                }
                _rdLast = _rd1; _s1 = _s2 = _s3 = _s4 = _s5 = _sS = 0; _rdN = 0; _iO1=_iO2=_iO3=_iO4=_iO5=_iOS=0;
            }
        }
        // [限速 120Hz] 8.33ms 周期
        _sdNext += std::chrono::microseconds(8333);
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
void ScatterBoxData() {
    printf("[TID] ScatterBoxData=%lu\n", GetCurrentThreadId());
    uint64_t PhysX3 = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, "PhysX3_x64.dll");
    while (true)
    {
        std::vector<Box> ABox;
        std::vector<Box> ADBox;
        std::vector<Box> ABox2;
        std::vector<Box> ADBox2;
        DataB.lock();
        ABox = GData::ABox;
        ADBox = GData::ADBox;
        DataB.unlock();

        if (开关.在线模型)
        {
            uint64_t FPhysScene = mem::Read<uintptr_t>(PhysX3 + 0x1F5878);
            uint64_t ApexPhysScene = mem::Read<uintptr_t>(FPhysScene + 0x8);
            PxScene = mem::Read<uintptr_t>(ApexPhysScene + 0x0);
            Time = mem::Read<uint32_t>(PxScene + 0X247C);

            if (Time == 0)
            {
                //printf("触发模型卸载\n");
                RTModel::DelModel();
            }
        }

        if (开关.模拟压枪)
        {
            CheckAndUpdateWeaponConfig();
        }

        if (true)
        {
            GData::LPlayere.Objaddr = GData::APawn;

            // [缓存] 玩家指针链只在 Pawn 变化或 500ms 到期时重建；其余每圈只读快变量
            static struct LPlayerChain {
                uint64_t pawn = 0;
                uint64_t controller = 0, camMgr = 0, playerState = 0;
                uint64_t healthComp = 0, gpaHealth = 0, blackBoard = 0, currentWeapon = 0;
                uint64_t fireModeSet = 0, ammoSet = 0, currentWeaponDesc = 0;
                DWORD32 teamId = 0, camp = 0;
                std::chrono::steady_clock::time_point last{};
            } s_chain;
            const auto _now = std::chrono::steady_clock::now();
            const bool _refresh = (s_chain.pawn != GData::APawn) || (s_chain.last.time_since_epoch().count() == 0) ||
                (_now - s_chain.last >= std::chrono::milliseconds(500));
            if (_refresh && mem::IsValidPointer(GData::APawn)) {
                uint64_t controller = 0, playerState = 0, healthComp = 0, blackBoard = 0, lastOwner = 0;
                mem::ReadSpec _a[5] = {
                    {GData::APawn + Off.Controller, &controller, sizeof(controller)},
                    {GData::APawn + Off.APlayerState, &playerState, sizeof(playerState)},
                    {GData::APawn + Off.HealthComp, &healthComp, sizeof(healthComp)},
                    {GData::APawn + Off.BlackBoard, &blackBoard, sizeof(blackBoard)},
                    {GData::APawn + Off.LastOwnerUin, &lastOwner, sizeof(lastOwner)},
                };
                mem::ReadBatch(_a, 5);   // [离散读] 第1层 5 读 -> 1 IOCTL
                s_chain.controller = controller & 0xFFFFFFFFFFULL;
                s_chain.playerState = playerState & 0xFFFFFFFFFFULL;
                s_chain.healthComp = healthComp & 0xFFFFFFFFFFULL;
                s_chain.blackBoard = blackBoard & 0xFFFFFFFFFFULL;
                GData::LPlayere.LastOwnerUin = lastOwner;

                uint64_t camMgr = 0, gpaHealth = 0, currentWeapon = 0; DWORD32 teamId = 0, camp = 0;
                mem::ReadSpec _b[5] = {
                    {s_chain.controller + Off.APlayerCameraManager, &camMgr, sizeof(camMgr)},
                    {s_chain.healthComp + Off.GPAttributeSetHealth, &gpaHealth, sizeof(gpaHealth)},
                    {s_chain.playerState + Off.TeamId, &teamId, sizeof(teamId)},
                    {s_chain.playerState + Off.camp, &camp, sizeof(camp)},
                    {s_chain.blackBoard + Off.CurrentWeapon, &currentWeapon, sizeof(currentWeapon)},
                };
                mem::ReadBatch(_b, 5);   // [离散读] 第2层 5 读 -> 1 IOCTL
                s_chain.camMgr = camMgr & 0xFFFFFFFFFFULL;
                s_chain.gpaHealth = gpaHealth & 0xFFFFFFFFFFULL;
                s_chain.currentWeapon = currentWeapon & 0xFFFFFFFFFFULL;
                s_chain.teamId = teamId; s_chain.camp = camp;

                uint64_t fireModeSet = 0, ammoSet = 0, weaponDesc = 0, weaponPartNodes = 0;
                mem::ReadSpec _c[6] = {
                    {s_chain.currentWeapon + Off.WeaponID, &GData::LPlayere.WeaponID, sizeof(uint64_t)},
                    {s_chain.currentWeapon + Off.WeaponGUID, &GData::LPlayere.WeaponGUID, sizeof(uint64_t)},
                    {s_chain.currentWeapon + Off.CachedAttributeSetFireMode, &fireModeSet, sizeof(fireModeSet)},
                    {s_chain.currentWeapon + Off.CachedAttributeSetWeaponAmmo, &ammoSet, sizeof(ammoSet)},
                    {s_chain.currentWeapon + Off.CurrentModularWeaponDesc, &weaponDesc, sizeof(weaponDesc)},
                    {s_chain.currentWeapon + Off.WeaponPartNodes, &weaponPartNodes, sizeof(weaponPartNodes)},
                };
                mem::ReadBatch(_c, 6);   // [离散读] 第3层 6 读 -> 1 IOCTL
                s_chain.fireModeSet = fireModeSet & 0xFFFFFFFFFFULL;
                s_chain.ammoSet = ammoSet & 0xFFFFFFFFFFULL;
                s_chain.currentWeaponDesc = weaponDesc & 0xFFFFFFFFFFULL;
                weaponPartNodes &= 0xFFFFFFFFFFULL;
                if (weaponPartNodes) {
                    uint64_t nodeWeaponId = mem::ReadEx<uint64_t>(weaponPartNodes);
                    if (nodeWeaponId) GData::LPlayere.WeaponID = nodeWeaponId;
                }
                if (!GData::LPlayere.WeaponID && s_chain.currentWeaponDesc)
                    GData::LPlayere.WeaponID = mem::ReadEx<uint64_t>(s_chain.currentWeaponDesc + Off.ModularWeaponDescPoorItemId);
                s_chain.pawn = GData::APawn;
                s_chain.last = _now;

                GData::LastWeaponGUID = GData::LPlayere.WeaponGUID;
                GData::LastWeaponID = GData::LPlayere.WeaponID;
                GData::LastBulletSpeed = GData::LPlayere.GetBulletSpeed();
            }

            GData::LPlayere.PlayerController = s_chain.controller;
            GData::FCameraCacheEntry = s_chain.camMgr + Off.ViewTarget + 0x10;
            GData::LPlayere.APlayerState = s_chain.playerState;
            GData::LPlayere.TeamId = 开关.大战场 ? s_chain.camp : s_chain.teamId;
            GData::LPlayere.HealthComp = s_chain.healthComp;
            GData::LPlayere.GPAttributeSetHealth = s_chain.gpaHealth;
            GData::LPlayere.BlackBoard = s_chain.blackBoard;
            GData::LPlayere.CurrentWeapon = s_chain.currentWeapon;
            GData::LPlayere.CachedAttributeSetFireMode = s_chain.fireModeSet;
            GData::LPlayere.CachedAttributeSetWeaponAmmo = s_chain.ammoSet;

            // [离散读] 快变量每圈 5 读 -> 1 IOCTL（30Hz）
            if (mem::IsValidPointer(s_chain.blackBoard)) {
                float isAlive = 0, ammo = 0, firingMode = 0;
                char zoom = 0, firing = 0;
                mem::ReadSpec _d[5] = {
                    {s_chain.gpaHealth + Off.IsAlive, &isAlive, sizeof(isAlive)},
                    {s_chain.ammoSet + Off.WeaponAmmoCount, &ammo, sizeof(ammo)},
                    {s_chain.fireModeSet + Off.FiringMode, &firingMode, sizeof(firingMode)},
                    {s_chain.blackBoard + Off.bIsZooming, &zoom, sizeof(zoom)},
                    {s_chain.blackBoard + Off.bIsFiring, &firing, sizeof(firing)},
                };
                mem::ReadBatch(_d, 5);       // 1 IOCTL
                GData::LPlayere.IsAlive = isAlive;
                GData::LPlayere.WeaponAmmoCount = ammo;
                GData::LPlayere.FiringMode = firingMode;
                GData::LPlayere.bIsZooming = zoom;
                GData::LPlayere.bIsFiring = firing;
            }
        }

        if (!开关.靶场 || !开关.大战场)
        {
            for (size_t i = 0; i < ABox.size(); i++)
            {
                Box AABox = Box(ABox[i].Objaddr);
                AABox.RelativeLocation = ABox[i].RelativeLocation;
                AABox.Image = ABox[i].Image;
                AABox.Name = ABox[i].Name;
                AABox.Color = ABox[i].Color; 
                AABox.ID = ABox[i].ID;
                int uincount = mem::ReadEx<int>(ABox[i].Objaddr + Off.CurrentLootingPlayers + 0x8);

                if (uincount > 0 && uincount < 100)
                {
                    for (int j = 0; j < uincount; j++)
                    {
                        uint64_t temp = mem::ReadEx<uintptr_t>(mem::ReadEx<uintptr_t>(ABox[i].Objaddr + Off.CurrentLootingPlayers) + 0x8 * j);
                        if (temp == GData::LPlayere.LastOwnerUin)
                        {
                            AABox.CurrentLootingPlayers = temp;
                        }
                    }
                }

                AABox.bHasOpened = mem::ReadEx<char>(AABox.Objaddr + Off.bHasOpened);
                AABox.RepItemArray = mem::ReadEx<uintptr_t>(AABox.Objaddr + Off.RepItemArray + Off.Items);
                AABox.RepItemCount = mem::ReadEx<int>(AABox.Objaddr + Off.RepItemArray + Off.Items + 0x8);

                int Dis = GetDis(GData::ACamera.Location, AABox.RelativeLocation);
                if (Dis <= (开关.容器内显示距离 + 15)) {

                    if (开关.容器内物品 && AABox.bHasOpened == 1)
                    {
                        if (AABox.RepItemCount > 0 && AABox.RepItemCount < 100)
                        {
                            for (size_t d = 0; d < AABox.RepItemCount; d++)
                            {
                                Pickup Item = Pickup(mem::ReadEx<uintptr_t>(AABox.RepItemArray + Off.FFDFMCommonItemRow + (Off.FInventoryItemInfo * d)));//uint64_t BindPlayerId; - > char pad_4C0[0x78];
                                Item.UpItemRow(Item.Objaddr);
                                Item.ItemCount = mem::ReadEx<uint32_t>(AABox.RepItemArray + (Off.FInventoryItemInfo * d) + 0x38);
                                Item.InitialGuidePrice = Item.InitialGuidePrice * Item.ItemCount;
                                //这里制定过滤规则
                                if (Item.Objaddr)//上面更新的过滤会将Objaddr=0
                                    AABox.Items.push_back(Item);
                            }
                        }
                    }

                }
                ABox2.push_back(AABox);
            }

            for (size_t i = 0; i < ADBox.size(); i++)
            {
                Box AADBox = Box(ADBox[i].Objaddr);
                AADBox.RelativeLocation = ADBox[i].RelativeLocation;
                AADBox.Name = ADBox[i].Name;
                int Dis = GetDis(GData::ACamera.Location, AADBox.RelativeLocation);
                //printf("dis %d\n", Dis);
                if (Dis <= (开关.盒内显示距离 + 15)) {
                    if (开关.盒内物品)
                    {
                        int uincount = mem::ReadEx<int>(AADBox.Objaddr + Off.CurrentLootingPlayers + 0x8);

                        if (uincount > 0 && uincount < 100)
                        {
                            for (int j = 0; j < uincount; j++)
                            {
                                uint64_t temp = mem::ReadEx<uintptr_t>(mem::ReadEx<uintptr_t>(AADBox.Objaddr + Off.CurrentLootingPlayers) + 0x8 * j);
                                if (temp == GData::LPlayere.LastOwnerUin)
                                {
                                    AADBox.CurrentLootingPlayers = temp;
                                }
                            }
                        }

                        uint64_t RepItemArray = mem::ReadEx<uintptr_t>(AADBox.Objaddr + Off.RepItemArray + Off.Items);
                        AADBox.RepItemCount = mem::ReadEx<int>(AADBox.Objaddr + Off.RepItemArray + Off.Items + 0x8);
                        if (AADBox.RepItemCount > 0 && AADBox.RepItemCount < 100)
                        {
                            for (size_t d = 0; d < AADBox.RepItemCount; d++)
                            {
                                Pickup Item = Pickup(mem::ReadEx<uintptr_t>(RepItemArray + Off.FFDFMCommonItemRow + (Off.FInventoryItemInfo * d)));//uint64_t BindPlayerId; - > char pad_4C0[0x78];
                                Item.UpItemRow(Item.Objaddr);
                                Item.ItemCount = mem::ReadEx<uint32_t>(RepItemArray + (Off.FInventoryItemInfo * d) + 0x38);
                                Item.InitialGuidePrice = Item.InitialGuidePrice * Item.ItemCount;
                                //这里制定过滤规则
                                if (Item.Objaddr)//上面更新的过滤会将Objaddr=0
                                    AADBox.Items.push_back(Item);
                            }
                        }
                    }
                }

                ADBox2.push_back(AADBox);
            }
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

void UpMode() {
    while (true)
    {
        if (开关.在线模型)
        {
            RTModel::OfflineUpdate3(PxScene);
        }

        if (开关.离线模型 && 模型文件存在 && 开关.离线模型自动加载)
        {
            if (已有模型加载 == true && 开关.当前模型 == u8"靶场" && 开关.当前地图 != u8"大厅")
            {
                RTModel::DelModel();
            }
            if (已有模型加载 == true && 开关.当前模型 == u8"零号大坝" && 开关.当前地图 != u8"零号大坝")
            {
                RTModel::DelModel();
            }
            if (已有模型加载 == true && 开关.当前模型 == u8"长弓溪谷" && 开关.当前地图 != u8"长弓溪谷")
            {
                RTModel::DelModel();
            }
            if (已有模型加载 == true && 开关.当前模型 == u8"巴克什" && 开关.当前地图 != u8"巴克什")
            {
                RTModel::DelModel();
            }
            if (已有模型加载 == true && 开关.当前模型 == u8"航天基地" && 开关.当前地图 != u8"航天基地")
            {
                RTModel::DelModel();
            }
            if (已有模型加载 == true && 开关.当前模型 == u8"潮汐监狱" && 开关.当前地图 != u8"潮汐监狱")
            {
                RTModel::DelModel();
            }

            if (开关.当前地图 == u8"大厅" && 已有模型加载 == false)
            {
                RTModel::bachang();
            }

            if (开关.当前地图 == u8"零号大坝" && 已有模型加载 == false)
            {
                RTModel::linghaodaba();
            }

            if (开关.当前地图 == u8"长弓溪谷" && 已有模型加载 == false)
            {
                RTModel::changgongxigu();
            }

            if (开关.当前地图 == u8"巴克什" && 已有模型加载 == false)
            {
                RTModel::bakeshen();
            }

            if (开关.当前地图 == u8"航天基地" && 已有模型加载 == false)
            {
                RTModel::hangtianjidi();
            }

            if (开关.当前地图 == u8"潮汐监狱" && 已有模型加载 == false)
            {
                RTModel::chaoxijianyu();
            }
        }

        Sleep(100);
    }
}


void 雷达线程() {
    while (true)
    {
        Sleep(10 + 开关.雷达传输延迟);

        if (!开关.网页雷达)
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

            if (tmpBox.Name != u8"人机盒子")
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

        if (开关.网页雷达) {
            Radar::Updata(Players, AItem, ADeadBox, MapName);
        }

    }
}

void ScatterCamera() {
    printf("[TID] ScatterCamera=%lu\n", GetCurrentThreadId());
    FMinimalViewInfo tmpCamera;
    FMatrix tmpMatrix;

    // 相机/矩阵"最后有效"缓存：读取偶发失败(受保护页/指针瞬间失效)会返回 0/NaN，
    // 若直接发布会让该帧 FOV=0 → tanf(0)=0 → 屏幕坐标爆成 inf → 框瞬间消失再出现 = 闪烁。
    // 因此只发布"有限且合理"的相机快照，否则沿用上次有效值。
    FMinimalViewInfo lastGoodCam{};
    FMatrix lastGoodMatrix{};
    bool haveGoodCam = false;

    auto camSane = [](const FMinimalViewInfo& c) {
        return std::isfinite(c.Location.X) && std::isfinite(c.Location.Y) && std::isfinite(c.Location.Z) &&
               std::isfinite(c.Rotation.Pitch) && std::isfinite(c.Rotation.Yaw) && std::isfinite(c.Rotation.Roll) &&
               std::isfinite(c.FOV) && c.FOV > 1.0f && c.FOV < 179.0f &&
               !(c.Location.X == 0.0f && c.Location.Y == 0.0f && c.Location.Z == 0.0f);
    };

    // [限速] 相机线程最高 240Hz
    auto _camNext = std::chrono::steady_clock::now();
    while (true)
    {
        bool got = false;
        FMatrix m{}; FMinimalViewInfo c{};
        if (开关.已加密)
        {
            if (mem::IsValidPointer(GData::FCameraCacheEntry))
            {
                uintptr_t pov = GData::FCameraCacheEntry;
                // [离散读] 7 个 float 打包成 1 条批读
                mem::ReadSpec _cam[7] = {
                    {pov + 0x00, &c.Location.X, sizeof(float)},
                    {pov + 0x04, &c.Location.Y, sizeof(float)},
                    {pov + 0x08, &c.Location.Z, sizeof(float)},
                    {pov + 0x10, &c.Rotation.Pitch, sizeof(float)},
                    {pov + 0x14, &c.Rotation.Yaw, sizeof(float)},
                    {pov + 0x18, &c.Rotation.Roll, sizeof(float)},
                    {pov + 0x1C, &c.FOV, sizeof(float)},
                };
                mem::ReadBatch(_cam, 7);
                if (camSane(c)) { tmpCamera = c; got = true; }
            }
            else
            {
                Sleep(200);
            }
        }
        else
        {
            // [离散读] 矩阵 + 相机结构一次批读
            mem::ReadSpec _cam[2] = {
                {GData::MatrixPrt, &m, sizeof(FMatrix)},
                {GData::FCameraCacheEntry, &c, sizeof(FMinimalViewInfo)},
            };
            mem::ReadBatch(_cam, 2);
            if (camSane(c)) { tmpCamera = c; tmpMatrix = m; got = true; }
        }

        // [缓存] 读取失败/异常沿用上次有效相机，避免 FOV=0 闪烁
        if (got) {
            lastGoodCam = tmpCamera;
            lastGoodMatrix = tmpMatrix;
            haveGoodCam = true;
        }
        if (haveGoodCam) {
            CamLock.lock();
            GData::ACamera = lastGoodCam;
            GData::AMatrix = lastGoodMatrix;
            CamLock.unlock();
        }

        // [限速 240Hz] 4ms 周期
        _camNext += std::chrono::microseconds(4167);
        auto _camNow = std::chrono::steady_clock::now();
        if (_camNext > _camNow) {
            auto _us = std::chrono::duration_cast<std::chrono::microseconds>(_camNext - _camNow).count();
            DWORD _ms = (DWORD)((_us + 999) / 1000);
            if (_ms > 0) Sleep(_ms);
        } else {
            _camNext = _camNow;
        }
        SwitchToThread();
    }
}


void CR3线程()
{
    if (mem::IsLocal()) return;
    uint64_t last_pml4 = 0;
    while (true)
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
        VMMDLL_MemReadEx(DmaData::vHandle, 4, info.win.vaEPROCESS + 0x28, (PBYTE)&dtb, 8, 0, VMMDLL_FLAG_NOCACHE);
        VMMDLL_MemReadEx(DmaData::vHandle, -1, dtb, (PBYTE)&pml4, 8, 0, VMMDLL_FLAG_NOCACHE);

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

            Sleep(5000);
        }
        else
        {
            if (pml4 != 0x8888888888888888)
            {
                VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
                Sleep(5000);
                //std::cout << "已刷新TLB (pml4恢复正常)" << std::endl;
            }

            Sleep(50);
        }
        //VMMDLL_ConfigSet(DmaData::vHandle, VMMDLL_OPT_REFRESH_FREQ_TLB_PARTIAL, 1);
    }
}
