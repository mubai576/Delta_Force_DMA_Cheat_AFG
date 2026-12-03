#include"Read.h"
#include "../Memory/Mem.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
#include "../Draw/Draw.h"
#include "../RTModel/RTModel.h"
#include "../Radar/Radar.h"
#include "Coordinates.h"
#include "CoordinateReader.hpp"

namespace Map {
    uintptr_t MapObj;
    uintptr_t MiniMapObj;
    char DrawMap;
    Mapinfo Map;
    float CurrentScale;
    FVector MiniMapinfo;

    bool GetMapObject(uintptr_t PlayerController) {

        uintptr_t MyHUD = mem::ReadEx<uintptr_t>(PlayerController + Off.MyHUD);
        uintptr_t HUDarray = mem::ReadEx<uintptr_t>(MyHUD + Off.HUDarray);//struct ALuaHUD : AHUD { char pad_468[0x90]; // 0x468(0x90) +8
        DWORD32 Count = mem::ReadEx<DWORD32>(MyHUD + Off.HUDarray + 8);
        //printf("%p %p %d\n", MyHUD, HUDarray, Count);
        if (Count > 0 && Count < 300)
        {
            for (size_t i = 0; i < Count; i++)
            {
                uintptr_t Obj = mem::ReadEx<uintptr_t>(HUDarray + 8 * i);
                if (!Obj) continue;
                uintptr_t ChildControllersArray = mem::ReadEx<uintptr_t>(Obj + Off.ChildControllers);
                DWORD32 TCount = mem::ReadEx<DWORD32>(Obj + Off.ChildControllers + 8);
                if (TCount > 0 && TCount < 300) {
                    for (size_t j = 0; j < TCount; j++)
                    {
                        uintptr_t UBaseUIController = mem::ReadEx<uintptr_t>(ChildControllersArray + 8 * j);
                        if (!UBaseUIController) continue;
                        uintptr_t View = mem::ReadEx<uintptr_t>(UBaseUIController + Off.View);
                        if (!View) continue;
                        std::string MapFname = GetFname(mem::ReadEx<int>(View + Off.FName));
                        if (MapFname.find("WBP_MiniMap_Mobile_C") != MapFname.npos) {
                            MiniMapObj = View;
                        }

                        if (MapFname.find("WBP_Map_Main_PC_C") != MapFname.npos) {
                            MapObj = View;
                        }
                    }
                }
            }
        }
        return false;
    }

    void GetMapScreenPos(FVector Pos, float Pitch, FVector2D& ScreenPos, FVector2D& Direction) {
        if (Map.MapX == 330062)//长弓溪谷
        {
            ImVec2 MapPos = { float(Map.MapX) * 1.00675f - Pos.Y - Map.X  ,float(Map.MapY) * 0.99805f + Pos.X - Map.Y };
            ScreenPos = { MapPos.x / Map.W * GameCamera.ScreenSize.X,MapPos.y / Map.H * GameCamera.ScreenSize.Y };//记得改分辨率
            Direction = FVector2D(ScreenPos.X + cos((Pitch + 90) * M_PI / 180) * 22, ScreenPos.Y + sin((Pitch + 90) * M_PI / 180) * 22);
        }
        else
        {
            //printf("%f %f %f %f %d %d\n", Map.X, Map.Y, Map.W, Map.H, Map.MapX, Map.MapY);
            ImVec2 MapPos = { float(Map.MapX) + Pos.X - Map.X ,float(Map.MapY) + Pos.Y - Map.Y };
            ScreenPos = { MapPos.x / Map.W * GameCamera.ScreenSize.X,MapPos.y / Map.H * GameCamera.ScreenSize.Y };//记得改分辨率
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
    static VMMDLL_SCATTER_HANDLE Cache = mem::scatterInit();
    auto lastResetTime = std::chrono::high_resolution_clock::now(); // 记录上次重置时间
    std::vector<uint64_t> actors;
    std::vector<int> valuesAt0x24Array;

    while (true) {
        //auto start = std::chrono::high_resolution_clock::now();
        //开关.调试模式 = true;
        GameData Game;

        Game.UpdateData(mem::Baseaddr);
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

        size_t count = 0;
        uint64_t ArrayAddr = 0;

        

        if (GameCoordinates::CurrentBuild()) {
            // Read the current Levels actor arrays directly. This path does
            // not depend on old NetDriver entries or a successful map-name read.
            AFPrt.clear();
            actors.clear();
            std::unordered_set<uint64_t> seen;
            for (int levelIndex = 0; levelIndex < Game.ULevelsCount; ++levelIndex) {
                uint64_t level = 0, array = 0;
                uint32_t actorCount = 0;
                if (!mem::Read(Game.ULevels + 8ULL * levelIndex, &level, sizeof(level)) ||
                    !mem::IsValidPointer(level) ||
                    !mem::Read(level + Off.WorldArray, &array, sizeof(array)) ||
                    !mem::IsValidPointer(array) ||
                    !mem::Read(level + Off.WorldArray_Count, &actorCount, sizeof(actorCount)) ||
                    actorCount == 0 || actorCount > 200000) continue;
                std::vector<uint64_t> levelActors(actorCount);
                if (!mem::Read(array, levelActors.data(), levelActors.size() * sizeof(uint64_t))) continue;
                for (const auto actor : levelActors) {
                    if (mem::IsValidPointer(actor) && seen.insert(actor).second) actors.push_back(actor);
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
                printf("[Coord1203] world=0x%llX levels=%d actors=%zu\n", Game.Uworld, Game.ULevelsCount, count);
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


                Character AACharacter = Character(Actor.Objaddr, Actor.ClassName);
                AACharacter.Update();
                if (AACharacter.Objaddr)
                    ACharacter.push_back(AACharacter);

                if (AACharacter.IsAlive == 2)
                    Actor.Type = 5;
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

        //缓存数据给到交换区
        DataA.lock();
        GData::ACharacter = ACharacter;
        DataA.unlock();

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

        if (!mem::IsValidPointer(Map::MapObj) && !mem::IsValidPointer(Map::MiniMapObj) && !开关.靶场 && !开关.大战场) {
            playerConditionTimer.clear();
            Map::GetMapObject(GData::LPlayere.PlayerController);
        }

        // 检查是否达到 20 秒重置时间
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsedTime = std::chrono::duration_cast<std::chrono::seconds>(now - lastResetTime).count();
        if (elapsedTime >= 20) {
            AFPrt.clear(); // 清空 AFPt
            lastResetTime = now; // 重置计时器
            //std::cout << "已重置 AFPt 和 uniqueObjAddresses" << std::endl;
        }
        Sleep(1);

    }
}

void ScatterData() {
    static VMMDLL_SCATTER_HANDLE data = mem::scatterInit(); //分散初始化
    static VMMDLL_SCATTER_HANDLE bone = mem::scatterInit();//分散初始化

    while (true)
    {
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
            mem::scatterPrep(data, Map::MapObj + Off.preShouldDrawOffset, sizeof(char));
            mem::scatterPrep(data, Map::MapObj + Off.MapinfoOffset, sizeof(Mapinfo));
        }

        if (mem::IsValidPointer(Map::MiniMapObj)) {
            mem::scatterPrep(data, Map::MiniMapObj + Off.CurrentScaleOffset, sizeof(float));
        }

        if (ACharacter.size())
            mem::scatterExec(data);

        char DrawMap = false;
        Mapinfo Map;
        float CurrentScale = 10;
        FRotator Recoil = { 0,0,0 };

        if (mem::IsValidPointer(GData::LPlayere.FireRecoil)) {
            mem::scatterRead(data, GData::LPlayere.FireRecoil, sizeof(FRotator), (PBYTE)&Recoil, &bytesRead);//分散后坐力
        }

        if (mem::IsValidPointer(Map::MapObj)) {
            mem::scatterRead(data, Map::MapObj + Off.preShouldDrawOffset, sizeof(char), (PBYTE)&DrawMap, &bytesRead);//分散后坐力
            mem::scatterRead(data, Map::MapObj + Off.MapinfoOffset, sizeof(Mapinfo), (PBYTE)&Map, &bytesRead);//分散后坐力
        }

        if (mem::IsValidPointer(Map::MiniMapObj)) {
            mem::scatterRead(data, Map::MiniMapObj + Off.CurrentScaleOffset, sizeof(float), (PBYTE)&CurrentScale, &bytesRead);//分散后坐力
        }

        Map::DrawMap = DrawMap;
        Map::Map = Map;
        Map::CurrentScale = CurrentScale;
        GData::LPlayere.Recoil = Recoil;

        //printf("X->%.1f|Y->%.1f|W->%.1f|H->%.1f|MapX->%.1f|MapY->%.1f\n", Map::Map.X, Map::Map.Y, Map::Map.W, Map::Map.H, Map::Map.MapX, Map::Map.MapY);

        // Reject a failed encrypted position before preparing bones or
        // publishing the entity. Ciphertext can otherwise look like finite XYZ.
        for (auto& character : ACharacter) character.Scatter_Read(data);
        ACharacter.erase(std::remove_if(ACharacter.begin(), ACharacter.end(),
            [](const Character& character) { return !character.PositionValid; }), ACharacter.end());

        //拿基础信息的同时分散骨骼信息
        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            if (ACharacter[i].FActor.Translation.X == 0 && ACharacter[i].FActor.Translation.Y == 0 && ACharacter[i].FActor.Translation.Z == 0)continue;

            if (ACharacter[i].IsAlive == 3)//倒地切换濒死血量
                ACharacter[i].CurHealth = ACharacter[i].DeathHealth;

            ACharacter[i].bIsVisual = !(ACharacter[i].LastRenderTimeOnScreen - ACharacter[i].LastSubmitTime >= 0.028);//可视判断
            ACharacter[i].Bone_Prepare(bone);
        }

        if (ACharacter.size())
            mem::scatterExec(bone);

        for (size_t i = 0; i < ACharacter.size(); i++)
        {
            ACharacter[i].Bone_Read(bone);
        }

        //所有信息都拿完,清除分散数据，准备为绘制做数据交换
        mem::scatterClear(data);
        mem::scatterClear(bone);

        DrawB.lock();
        GData::DrawACharacter = ACharacter;
        DrawB.unlock();

        Sleep(1);
    }
}

uint64_t PxScene;
void ScatterBoxData() {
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
            GData::LPlayere.PlayerController = mem::ReadEx<uintptr_t>(GData::LPlayere.Objaddr + Off.Controller);
            GData::FCameraCacheEntry = mem::ReadEx<uintptr_t>(GData::LPlayere.PlayerController + Off.APlayerCameraManager) + Off.ViewTarget;
            GData::LPlayere.APlayerState = mem::ReadEx<uint64_t>(GData::LPlayere.Objaddr + Off.APlayerState);
            DWORD32 TeamId = mem::ReadEx<DWORD32>(GData::LPlayere.APlayerState + Off.TeamId);
            DWORD32 camp = mem::ReadEx<DWORD32>(GData::LPlayere.APlayerState + Off.camp);

            if (开关.大战场)
            {
                GData::LPlayere.TeamId = camp;
            }
            else
            {
                GData::LPlayere.TeamId = TeamId;
            }

            GData::LPlayere.HealthComp = mem::ReadEx<uintptr_t>(GData::LPlayere.Objaddr + Off.HealthComp);
            GData::LPlayere.GPAttributeSetHealth = mem::ReadEx<uintptr_t>(GData::LPlayere.HealthComp + Off.GPAttributeSetHealth);
            GData::LPlayere.IsAlive = mem::ReadEx<float>(GData::LPlayere.GPAttributeSetHealth + Off.IsAlive);

            GData::LPlayere.BlackBoard = mem::ReadEx<uintptr_t>(GData::LPlayere.Objaddr + Off.BlackBoard);
            GData::LPlayere.CurrentWeapon = mem::ReadEx<uintptr_t>(GData::LPlayere.BlackBoard + Off.CurrentWeapon);
            GData::LPlayere.WeaponID = mem::ReadEx<uintptr_t>(GData::LPlayere.CurrentWeapon + Off.WeaponID);
            GData::LPlayere.WeaponGUID = mem::ReadEx<uintptr_t>(GData::LPlayere.CurrentWeapon + Off.WeaponGUID);
            GData::LPlayere.CachedAttributeSetFireMode = mem::ReadEx<uintptr_t>(GData::LPlayere.CurrentWeapon + Off.CachedAttributeSetFireMode);
            GData::LPlayere.CachedAttributeSetWeaponAmmo = mem::ReadEx<uintptr_t>(GData::LPlayere.CurrentWeapon + Off.CachedAttributeSetWeaponAmmo);
            GData::LPlayere.WeaponAmmoCount = mem::ReadEx<float>(GData::LPlayere.CachedAttributeSetWeaponAmmo + Off.WeaponAmmoCount);//子弹数量
            GData::LPlayere.FiringMode = mem::ReadEx<float>(GData::LPlayere.CachedAttributeSetFireMode + Off.FiringMode);//开火模式 2爆发 1单发 0全自动

            GData::LPlayere.bIsZooming = mem::ReadEx<char>(GData::LPlayere.BlackBoard + Off.bIsZooming);//是否开镜
            GData::LPlayere.bIsFiring = mem::ReadEx<char>(GData::LPlayere.BlackBoard + Off.bIsFiring);//是否开火
            GData::LPlayere.LastOwnerUin = mem::ReadEx<uintptr_t>(GData::LPlayere.Objaddr + Off.LastOwnerUin);
            if (GData::LastWeaponGUID == 0 || GData::LastWeaponGUID != GData::LPlayere.WeaponGUID)
            {
                GData::LastWeaponGUID = GData::LPlayere.WeaponGUID;
                GData::LastWeaponID = GData::LPlayere.WeaponID;
                GData::LastBulletSpeed = GData::LPlayere.GetBulletSpeed();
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
                                Item.ItemCount = mem::ReadEx<uint32_t>(AABox.RepItemArray + (Off.FInventoryItemInfo * d) + 0x30);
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
                                Item.ItemCount = mem::ReadEx<uint32_t>(RepItemArray + (Off.FInventoryItemInfo * d) + 0x30);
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
        Sleep(1);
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
            临时.ArmorHealth = tmpCharacter.ArmorHP[0];
            临时.ArmorLevel = tmpCharacter.EquipTarryLevel[0];
            临时.HeadHealth = tmpCharacter.ArmorHP[1];
            临时.HeadLevel = tmpCharacter.EquipTarryLevel[1];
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
    FMinimalViewInfo tmpCamera;
    FMatrix tmpMatrix;

    while (true)
    {
        if (开关.已加密)
        {
            if (mem::IsValidPointer(GData::FCameraCacheEntry))
            {
                tmpCamera = mem::Read<FMinimalViewInfo>(GData::FCameraCacheEntry);
                GData::ACamera = tmpCamera;
            }
            else
            {
                Sleep(2000);
            }
        }
        else
        {
            tmpMatrix = mem::Read<FMatrix>(GData::MatrixPrt);
            tmpCamera = mem::Read<FMinimalViewInfo>(GData::FCameraCacheEntry);

            GData::AMatrix = tmpMatrix;
            GData::ACamera = tmpCamera;
        }
    }
}


void CR3线程()
{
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
