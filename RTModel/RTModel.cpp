#include "RTModel.h"
#include "../Function/Logger.h"
#include "../App/LegacyCameraAccess.h"
#include "../Update/Update.h"
#include "../Read/Positions.h"
#include <atomic>
std::atomic<bool> 已有模型加载{ false };
std::atomic<bool> 模型可卸载{ false };
#include <future>   // 使用 std::future
#include <array>
#include <thread>
#include <atomic>
#include <chrono>
#include <mutex>
#include <shared_mutex>
#include <filesystem>
#include <fstream>
#include <unordered_set>
#include <algorithm>
#include <cstring>

// RTModel 将“世界几何”与“业务读取”解耦：输入是网格或在线关卡 Actor，
// 输出是射线可见性查询。加载、射线与共享缓存之间的锁只保护 PhysX 与快照生命周期。

namespace {
std::mutex g_modelLoadMutex;
std::atomic<bool> g_offlineLoading{ false };
enum class LoadedModelSource : std::uint8_t {
    None = 0,
    Online,
    Offline,
};
LoadedModelSource g_loadedModelSource = LoadedModelSource::None;
struct OnlineSceneKey {
    std::uint64_t readerIdentity = 0u;
    std::uint64_t gameBase = 0u;
    std::uint64_t world = 0u;
    std::uint64_t pxScene = 0u;
    std::uint32_t pid = 0u;
    std::uint32_t sceneTime = 0u;

    bool operator==(const OnlineSceneKey& other) const noexcept {
        return readerIdentity == other.readerIdentity &&
               gameBase == other.gameBase &&
               world == other.world &&
               pxScene == other.pxScene &&
               pid == other.pid &&
               sceneTime == other.sceneTime;
    }
};
OnlineSceneKey g_onlineSceneKey;
std::mutex g_currentModelMutex;
std::string g_currentModelName;

constexpr size_t kMaxCapturedVertices = 4000000;
constexpr size_t kMaxCapturedTriangles = 4000000;
constexpr size_t kMaxLoadedVerVertices = 10000000;
constexpr size_t kMaxLoadedVerIndices = 30000000;
constexpr size_t kMaxLoadedModels = 5000000;
static_assert(sizeof(FVector) == 12, "FVector layout");
static_assert(sizeof(FQuat) == 16, "FQuat layout");

// 全量内容指纹（128-bit），用于采集/合并阶段的去重。
struct ModelFingerprint {
    uint64_t a = 0;
    uint64_t b = 0;
    bool operator==(const ModelFingerprint& o) const { return a == o.a && b == o.b; }
};
struct ModelFingerprintHash {
    size_t operator()(const ModelFingerprint& k) const {
        return static_cast<size_t>(k.a ^ (k.b + 0x9e3779b97f4a7c15ULL + (k.a << 6) + (k.a >> 2)));
    }
};

ModelFingerprint FingerprintVer(const Ver& model) {
    uint64_t a = 1469598103934665603ULL;
    uint64_t b = 0x9e3779b97f4a7c15ULL;
    auto feed = [&](const void* data, size_t len) {
        if (!data || len == 0) return;
        const uint8_t* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < len; ++i) {
            a ^= p[i]; a *= 1099511628211ULL;
            b ^= p[i]; b *= 0xC2B2AE3D27D4EB4FULL;
        }
    };
    feed(&model.MmodelLocation, sizeof(FVector));
    feed(&model.Verticesscale, sizeof(FVector));
    feed(&model.VerticesQ, sizeof(FQuat));
    feed(&model.VerticesCount, sizeof(model.VerticesCount));
    const uint64_t vSize = model.Vertices.size();
    feed(&vSize, sizeof(vSize));
    if (!model.Vertices.empty()) feed(model.Vertices.data(), model.Vertices.size() * sizeof(FVector));
    feed(&model.IndicesCount, sizeof(model.IndicesCount));
    const uint64_t iSize = model.Indices.size();
    feed(&iSize, sizeof(iSize));
    if (!model.Indices.empty()) feed(model.Indices.data(), model.Indices.size() * sizeof(uint16_t));
    return {a, b};
}

// 保护 vccc / g_vcccKeys（采集线程写、DelModel 保存读）。
std::mutex g_modelCacheMutex;
std::unordered_set<ModelFingerprint, ModelFingerprintHash> g_vcccKeys;


// PhysX 场景定位：FPhysScene 全局偏移随游戏版本变化，优先尝试已知偏移，
// 失效时扫描 PhysX3_x64.dll 模块数据，按 PxScene 指针链特征自动定位。
int g_physX3Pid = 0;
uint64_t g_physX3Base = 0;
uint64_t g_physX3ReaderIdentity = 0;
uint64_t g_physX3GameBase = 0;
uintptr_t g_fPhysSceneOffset = 0;
constexpr uintptr_t kKnownFPhysSceneOffsets[] = { 0x211B78, 0x1F5878 };

bool ReadPxSceneChain(uint64_t physX3, uintptr_t offset, uint64_t& outScene, uint32_t* outTime) {
    if (!physX3 || !offset) return false;
    const uint64_t fPhysScene = mem::Read<uintptr_t>(physX3 + offset);
    if (!mem::IsValidPointer(fPhysScene)) return false;
    const uint64_t apexPhysScene = mem::Read<uintptr_t>(fPhysScene + 0x8);
    if (!mem::IsValidPointer(apexPhysScene)) return false;
    const uint64_t pxScene = mem::Read<uintptr_t>(apexPhysScene + 0x0);
    if (!mem::IsValidPointer(pxScene)) return false;
    outScene = pxScene;
    if (outTime) *outTime = mem::Read<uint32_t>(pxScene + 0x247C);
    return true;
}

uintptr_t ScanFPhysSceneOffset(uint64_t physX3) {
    const uint32_t e_lfanew = mem::Read<uint32_t>(physX3 + 0x3C);
    if (e_lfanew == 0 || e_lfanew > 0x1000) return 0;
    const uint32_t sizeOfImage = mem::Read<uint32_t>(physX3 + e_lfanew + 0x50);
    if (sizeOfImage < 0x1000 || sizeOfImage > 0x8000000) return 0;

    constexpr size_t kChunkSize = 0x10000;
    std::vector<uint8_t> chunk(kChunkSize);
    for (uint64_t chunkOff = 0; chunkOff + 8 <= sizeOfImage; chunkOff += kChunkSize) {
        const size_t toRead = static_cast<size_t>(
            (std::min<uint64_t>)(kChunkSize, static_cast<uint64_t>(sizeOfImage) - chunkOff));
        if (!mem::ReadCompat(physX3 + chunkOff, chunk.data(), toRead, VMMDLL_FLAG_ZEROPAD_ON_FAIL))
            continue;
        for (size_t off = 0; off + 8 <= toRead; off += 8) {
            uint64_t fPhysScene = 0;
            std::memcpy(&fPhysScene, chunk.data() + off, sizeof(fPhysScene));
            if (!mem::IsValidPointer(fPhysScene)) continue;
            const uint64_t apex = mem::Read<uintptr_t>(fPhysScene + 0x8);
            if (!mem::IsValidPointer(apex)) continue;
            const uint64_t px = mem::Read<uintptr_t>(apex);
            if (!mem::IsValidPointer(px)) continue;
            const uint32_t sceneTime = mem::Read<uint32_t>(px + 0x247C);
            if (sceneTime == 0) continue;
            const uint64_t actorsData = mem::Read<uintptr_t>(px + 0x2618);
            const uint32_t actorsCount = mem::Read<uint32_t>(px + 0x2620);
            const uint32_t actorsMax = mem::Read<uint32_t>(px + 0x2624);
            if (actorsCount == 0 || actorsCount > 2000000 ||
                actorsMax < actorsCount || actorsMax > 4000000 ||
                !mem::IsValidPointer(actorsData))
                continue;
            return static_cast<uintptr_t>(chunkOff + off);
        }
    }
    return 0;
}

uint64_t ResolvePxSceneInternal(uint32_t* outTime) {
    if (outTime) *outTime = 0;
    const std::uint64_t readerIdentity = mem::ReaderIdentity();
    const std::uint64_t gameBase = mem::Baseaddr;
    if (g_physX3Base == 0 || g_physX3Pid != DmaData::PID ||
        g_physX3ReaderIdentity != readerIdentity ||
        g_physX3GameBase != gameBase) {
        g_physX3Pid = DmaData::PID;
        g_physX3ReaderIdentity = readerIdentity;
        g_physX3GameBase = gameBase;
        g_physX3Base = mem::Get_Moduleaddr(DmaData::vHandle, DmaData::PID, "PhysX3_x64.dll");
        g_fPhysSceneOffset = 0;
    }
    if (g_physX3Base == 0) return 0;

    auto tryOffset = [&](uintptr_t offset) -> uint64_t {
        uint64_t pxScene = 0;
        if (!ReadPxSceneChain(g_physX3Base, offset, pxScene, outTime)) return 0;
        g_fPhysSceneOffset = offset;
        return pxScene;
    };

    if (g_fPhysSceneOffset) {
        const uint64_t pxScene = tryOffset(g_fPhysSceneOffset);
        if (pxScene) return pxScene;
        g_fPhysSceneOffset = 0;
    }
    for (uintptr_t offset : kKnownFPhysSceneOffsets) {
        const uint64_t pxScene = tryOffset(offset);
        if (pxScene) return pxScene;
    }
    const uintptr_t discovered = ScanFPhysSceneOffset(g_physX3Base);
    if (discovered) {
        const uint64_t pxScene = tryOffset(discovered);
        if (pxScene) {
            LOG_DEBUG("物理", "自动定位 FPhysScene 偏移：0x%llX", static_cast<unsigned long long>(discovered));
            return pxScene;
        }
    }
    return 0;
}


} // namespace

struct Model
{
    bool IsDynamic;
    physx::PxVec3 Location;
    std::vector<void*> FreeList;
    physx::PxRigidStatic* Actor;
};

class PhysXErrorCallbackFilter final : public physx::PxErrorCallback
{
public:
    void reportError(physx::PxErrorCode::Enum code, const char* message,
                     const char* file, int line) override
    {
        if (code == physx::PxErrorCode::eDEBUG_WARNING && message &&
            std::strstr(message, "triangles are too big") != nullptr)
        {
            static std::atomic<bool> reported{ false };
            if (!reported.exchange(true, std::memory_order_relaxed))
                LOG_DEBUG("模型", "部分碰撞网格三角形尺寸偏大，已忽略后续重复提示。");
            return;
        }
        static physx::PxDefaultErrorCallback defaultCallback;
        defaultCallback.reportError(code, message, file, line);
    }
};

static physx::PxDefaultAllocator gAllocator;
static PhysXErrorCallbackFilter gErrorCallback;
static physx::PxFoundation* gFoundation = nullptr;
static physx::PxPhysics* gPhysics = nullptr;
static physx::PxScene* gScene = nullptr;
static physx::PxMaterial* gMaterial = nullptr;
static physx::PxCooking* gCooking = nullptr;
static physx::PxDefaultCpuDispatcher* gDispatcher = nullptr;

struct PtrTable
{
    unsigned __int64 mList;
    unsigned __int16 mCount;
    bool	mOwnsMemory;
    bool	mBufferUsed;
};

template <int Size>
class Buffer
{
    char mBuffer[Size];
public:
    Buffer()
    {
        memset(mBuffer, 0, Size);
    }
    void* GetBuffer()
    {
        return mBuffer;
    }

    template<class T>
    T Read(unsigned __int32 Offset)
    {
        return *(T*)(mBuffer + Offset);
    }
};

class PxActor : public Buffer<0x200>
{
public:
    unsigned __int16 getType()
    {
        return Read<unsigned __int16>(0x8);
    }

    PtrTable getShapes()
    {
        return Read<PtrTable>(0x28);
    }

    unsigned __int32 getNbShapes()
    {
        PtrTable mShapes = getShapes();
        return mShapes.mCount;
    }


};

class PxRigidDynamic : public PxActor
{
public:
    physx::PxTransform getGlobalPos()
    {
        physx::PxTransform body2World = Read<physx::PxTransform>(0x140);
        physx::PxTransform body2Actor = Read<physx::PxTransform>(0xB0);
        return body2World * body2Actor;
    }
};

class PxRigidStatic : public PxActor
{
public:
    physx::PxTransform getGlobalPos()
    {
        return Read<physx::PxTransform>(0x90);
    }
};

struct PxSphereGeometry : public Buffer<0x8>
{
    physx::PxReal getRadius()
    {
        return Read<physx::PxReal>(0x4);
    }
};

struct PxBoxGeometry : public Buffer<0x10>
{
    physx::PxVec3 getHalfExtents()
    {
        return Read<physx::PxVec3>(0x4);
    }
};

struct PxCapsuleGeometry : public Buffer<0x10>
{
    physx::PxReal getRadius()
    {
        return Read<physx::PxReal>(0x4);
    }
    physx::PxReal getHalfHeight()
    {
        return Read<physx::PxReal>(0x8);
    }
};

struct PxTriangleMeshGeometry : public Buffer<0x30>
{
    physx::PxMeshScale getScale()
    {
        return Read<physx::PxMeshScale>(0x4);
    }

    unsigned __int8 getMeshFlags()
    {
        return Read<unsigned __int8>(0x20);
    }

    unsigned __int64 getTriangleMesh()
    {
        return Read<unsigned __int64>(0x28);
    }
};

struct PxTriangleMesh : public Buffer<0x64>
{

    unsigned __int32 getNbVertices()
    {
        return Read<unsigned __int32>(0x20);
    }

    unsigned __int32 getNbTriangles()
    {
        return Read<unsigned __int32>(0x24);
    }
    unsigned __int64 getVertices()
    {
        return Read<unsigned __int64>(0x28);
    }
    unsigned __int64 getTriangles()
    {
        return Read<unsigned __int64>(0x30);
    }
    unsigned __int8 getTriangleMeshFlags()
    {
        return Read<unsigned __int8>(0x5C);
    }
};

struct PxHeightFieldGeometry : public Buffer<0x30>
{
    unsigned __int64 getHeightField()
    {
        return Read<unsigned __int64>(0x8);
    }
    physx::PxReal getHeightScale()
    {
        return Read<physx::PxReal>(0x10);
    }

    physx::PxReal getRowScale()
    {
        return Read<physx::PxReal>(0x14);
    }

    physx::PxReal getColumnScale()
    {
        return Read<physx::PxReal>(0x18);
    }
};

struct PxShape : public Buffer<0x100>
{
    physx::PxTransform getLocalPos()
    {
        return Read<physx::PxTransform>(0x70);
    }

    physx::PxGeometryType::Enum GetGeometryType()
    {
        return Read<physx::PxGeometryType::Enum>(0x98);
    }

    PxSphereGeometry getSphereGeometry()
    {
        return Read<PxSphereGeometry>(0x98);
    }

    PxBoxGeometry getBoxGeometry()
    {
        return Read<PxBoxGeometry>(0x98);
    }

    PxCapsuleGeometry getCapsuleGeometry()
    {
        return Read<PxCapsuleGeometry>(0x98);
    }

    PxTriangleMeshGeometry getTriangleMeshGeometry()
    {
        return Read<PxTriangleMeshGeometry>(0x98);
    }

    PxHeightFieldGeometry getHeightFieldGeometry()
    {
        return Read<PxHeightFieldGeometry>(0x98);
    }
};

// 碰撞模型使用关卡绝对世界坐标；相机/角色坐标以 Mapinfo.MapX/MapY/MapZ 为原点。
// 查询碰撞场景前统一加回世界原点，避免不同地图因原点偏移导致射线全部落空。
physx::PxVec3 ToScenePoint(float x, float y, float z) {
    float ox = 0.0f, oy = 0.0f, oz = 0.0f;
    if (GamePositions::WorldOrigin(ox, oy, oz)) {
        x += ox;
        y += oy;
        z += oz;
    }
    return physx::PxVec3(x, y, z);
}

std::mutex gPhysXMutex;
bool IsVisible(const physx::PxVec3& start, const physx::PxVec3& end) {
    std::lock_guard<std::mutex> lock(gPhysXMutex); // 加锁

    if (!gScene) return false;

    if (!start.isFinite() || !end.isFinite()) return true;

    const physx::PxVec3 sceneStart = ToScenePoint(start.x, start.y, start.z);
    const physx::PxVec3 sceneEnd = ToScenePoint(end.x, end.y, end.z);
    physx::PxVec3 direction = sceneEnd - sceneStart;
    physx::PxReal distance = direction.magnitude();
    if (distance < 1e-6f) return true; // 避免零长度射线

    direction.normalize();
    physx::PxRaycastBuffer hit;
    gScene->lockRead();
    bool isBlocked = gScene->raycast(sceneStart, direction, distance, hit);
    gScene->unlockRead();
    return !isBlocked || !hit.hasBlock;
}

// ===== 独立射线线程：把逐骨骼可见性算在后台线程，渲染线程只查表 =====
namespace {
    std::mutex g_boneVisMtx;
    std::unordered_map<uint64_t, std::array<unsigned char, 20>> g_boneVis;
    std::thread g_rayThread;
}

bool RTModel::GetBoneVis(uint64_t objaddr, int idx)
{
    if (objaddr == 0 || idx < 0 || idx >= 20) return false;
    std::lock_guard<std::mutex> lk(g_boneVisMtx);
    auto it = g_boneVis.find(objaddr);
    if (it == g_boneVis.end()) return false;
    return it->second[idx] != 0;
}

static void RayVisLoop()
{
    while (!g_exitRequested.load(std::memory_order_relaxed))
    {
        std::vector<Character> snap;
        {
            std::shared_lock<std::shared_mutex> lk(DrawB);
            snap = GData::DrawACharacter;
        }
        FVector cam;
        (void)afg::runtime::snapshot_legacy_camera_location(cam);
        std::unordered_map<uint64_t, std::array<unsigned char, 20>> local;
        bool sceneReady = false;
        {
            std::lock_guard<std::mutex> plock(gPhysXMutex); // 与模型加载/卸载互斥，保证 gScene 生命周期安全
            float ox = 0.0f, oy = 0.0f, oz = 0.0f;
            const bool hasOrigin = GamePositions::WorldOrigin(ox, oy, oz);
            const float originX = hasOrigin ? ox : 0.0f;
            const float originY = hasOrigin ? oy : 0.0f;
            const float originZ = hasOrigin ? oz : 0.0f;

            if (gScene)
            {
                sceneReady = true;
                const physx::PxVec3 s(cam.X + originX, cam.Y + originY, cam.Z + originZ);
                gScene->lockRead();
                for (auto& p : snap)
                {
                    if (p.Objaddr == 0) continue;        // 全量角色入表，供绘制与目标跟踪共用同一份可见性
                    std::array<unsigned char, 20> vis{};
                    for (int k = 0; k < 19; k++)
                    {
                        const FVector& e = p.BonePos[k];
                        bool v = false;
                        if (s.isFinite() && physx::PxVec3(e.X, e.Y, e.Z).isFinite())
                        {
                            physx::PxVec3 en(e.X + originX, e.Y + originY, e.Z + originZ);
                            physx::PxVec3 dir = en - s;
                            physx::PxReal d = dir.magnitude();
                            if (d < 1e-6f) { v = true; }
                            else {
                                dir.normalize();
                                physx::PxRaycastBuffer hit;
                                bool blocked = gScene->raycast(s, dir, d, hit);
                                v = !(blocked && hit.hasBlock);
                            }
                        }
                        else v = true;
                        vis[k] = v ? 1 : 0;
                    }
                    local[p.Objaddr] = vis;
                }
                gScene->unlockRead();
            }
        }
        // 仅在场景就绪且本次确实产出了可见性数据时才整体替换；
        // 否则(模型加载中/切图，gScene=null)保留上一份可见性表，
        // 避免把 g_boneVis 清空导致骨骼颜色在"可视色/普通色"之间逐帧跳变(闪烁)。
        if (sceneReady && !local.empty())
        {
            std::lock_guard<std::mutex> lk(g_boneVisMtx);
            g_boneVis.swap(local);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

void RTModel::StartRayThread()
{
    if (g_rayThread.joinable()) return;
    g_rayThread = std::thread(RayVisLoop);
}

void RTModel::StopRayThread()
{
    if (g_rayThread.joinable()) g_rayThread.join();
}

// 模型管理器
class ModelManager {
private:
    std::vector<Ver> models;
public:

    void addModel(const std::string& name, const Ver& model) {
        models.push_back(model);
    }

    void delModel() {
        models.clear();
    }

    // 将所有模型保存到二进制文件
    void saveAllToBinary(std::string& filename) {
        // 打开文件进行读取（读取现有内容）
        std::ifstream inFile(filename, std::ios::binary);
        size_t existingModelCount = 0;
        std::vector<Ver> existingModels; // 用于保存现有的模型数据

        if (inFile) {
            // 读取现有模型数量
            inFile.read(reinterpret_cast<char*>(&existingModelCount), sizeof(existingModelCount));

            // 读取现有模型数据
            for (size_t i = 0; i < existingModelCount; ++i) {
                Ver model;
                model.read(inFile);  // 读取模型数据
                existingModels.push_back(model);
            }
            inFile.close();
        }

        // 打印调试信息
        LOG_DEBUG("模型", "保存前已有模型数量：%zu", existingModelCount);

        // 打开文件进行写入（覆盖模式）
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            throw std::runtime_error("无法打开模型文件进行写入。");
        }

        // 计算新的模型数量
        size_t modelCount = models.size() + existingModelCount;
        LOG_DEBUG("模型", "合并新模型后的总数量：%zu", modelCount);

        // 将总模型数量写入文件
        outFile.write(reinterpret_cast<char*>(&modelCount), sizeof(modelCount));

        // 将现有的模型数据写入文件
        for (auto& model : existingModels) {
            model.write(outFile);
        }

        // 将新的模型数据追加到文件
        for (auto& model : models) {
            model.write(outFile);
        }

        outFile.close();
    }

    void deleteDuplicateModelsFromFile(std::string& filename) {
        // 打开文件进行读取
        std::ifstream inFile(filename, std::ios::binary);
        if (!inFile) {
            LOG_ERROR("模型", "无法打开文件进行读取：%s", filename.c_str());
            return;
        }

        // 读取模型数量
        size_t modelCount;
        inFile.read(reinterpret_cast<char*>(&modelCount), sizeof(modelCount));
        std::vector<Ver> modelsToKeep; // 存储所有需要保留的模型
        size_t nameLength;

        // 遍历并读取所有模型数据
        for (size_t i = 0; i < modelCount; ++i) {
            Ver model;
            model.read(inFile);
            bool isDuplicate = false;
            for (int j = 0; j < modelsToKeep.size(); j++)
            {
                if (
                    model.MmodelLocation == modelsToKeep[j].MmodelLocation
                    //&& model.VerticesQ == modelsToKeep[j].VerticesQ
                    && model.VerticesCount == modelsToKeep[j].VerticesCount
                    && model.IndicesCount == modelsToKeep[j].IndicesCount
                    && model.Vertices[0] == modelsToKeep[j].Vertices[0]
                    && model.Vertices[1] == modelsToKeep[j].Vertices[1]
                    && model.Vertices[2] == modelsToKeep[j].Vertices[2]
                    ) {
                    isDuplicate = true;
                    break; // 找到重复模型，跳出内层循环
                }
            }

            if (!isDuplicate) {
                modelsToKeep.push_back(model);  // 保留不重复的模型
            }
        }
        inFile.close();

        // 打印调试信息
        LOG_DEBUG("模型", "删除模型后剩余数量：%zu", modelsToKeep.size());

        // 打开文件进行写入，覆盖原文件
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            LOG_ERROR("模型", "无法打开文件进行写入：%s", filename.c_str());
            return;
        }

        // 写入去重后的模型数据
        size_t modelCountAfterDelete = modelsToKeep.size();
        outFile.write(reinterpret_cast<char*>(&modelCountAfterDelete), sizeof(modelCountAfterDelete));

        // 将去重后的模型数据写入文件
        for (Ver& model : modelsToKeep) {
            model.write(outFile); // 使用保存模型到二进制文件的函数
        }

        outFile.close();
    }

    //删除指定模型
    void deleteModelByPositionInFile(std::string& filename, Ver pzmode) {
        // 打开文件进行读取
        std::ifstream inFile(filename, std::ios::binary);
        if (!inFile) {
            LOG_ERROR("模型", "无法打开文件进行读取：%s", filename.c_str());
            return;
        }
        // 读取模型数量
        size_t modelCount;
        inFile.read(reinterpret_cast<char*>(&modelCount), sizeof(modelCount));

        std::vector<Ver> modelsToKeep; // 存储所有需要保留的模型
        size_t nameLength;

        // 遍历并读取所有模型数据
        for (size_t i = 0; i < modelCount; ++i) {
            Ver model;
            model.read(inFile);

            // 检查当前模型是否与pzmode匹配
            bool isMatch = (
                pzmode.MmodelLocation == model.MmodelLocation &&
                //pzmode.VerticesQ == model.VerticesQ &&
                pzmode.VerticesCount == model.VerticesCount &&
                pzmode.IndicesCount == model.IndicesCount
                );
            // 如果不匹配，则保留当前模型
            if (!isMatch) {
                modelsToKeep.push_back(model);
            }

        }
        inFile.close();

        // 打印调试信息
        LOG_DEBUG("模型", "删除模型后剩余数量：%zu", modelsToKeep.size());

        // 重新打开文件进行写入（覆盖模式）
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            LOG_ERROR("模型", "无法打开文件进行写入：%s", filename.c_str());
            return;
        }

        // 更新模型数量
        size_t newModelCount = modelsToKeep.size();
        outFile.write(reinterpret_cast<char*>(&newModelCount), sizeof(newModelCount));

        // 将剩余的模型数据写入文件
        for (auto& model : modelsToKeep) {
            model.write(outFile);
        }

        outFile.close();
        LOG_INFO("模型", "更新后的模型数据已保存：%s", filename.c_str());
    }

    // 从二进制文件加载所有模型
    bool loadAllFromBinary(const std::string& filename) {
        std::ifstream inFile(filename, std::ios::binary);
        if (!inFile) {
            LOG_ERROR("模型", "地图模型加载失败：%s；请确认模型文件位于程序运行目录。", filename.c_str());
            return false;
        }
        else
        {
            // 读取文件中存储的模型数量
            size_t modelCount;
            inFile.read(reinterpret_cast<char*>(&modelCount), sizeof(modelCount));
            if (modelCount > kMaxLoadedModels) {
                inFile.close();
                return false;
            }
            models.reserve(models.size() + static_cast<size_t>(modelCount));

            // 根据模型数量读取所有模型
            for (size_t i = 0; i < modelCount; ++i) {
                Ver model;
                model.read(inFile);  // 从文件读取模型数据
                models.push_back(model);  // 将模型存入 vector
            }
            inFile.close();
            return true;
        }

    }

    // Getter for models
    const std::vector<Ver>& getModels() const {
        return models;
    }
};

std::vector<Ver> vccc = {};
ModelManager manager;

struct CookedMeshData {
    bool valid = false;
    std::vector<uint8_t> buffer;    // 烹饪后的二进制数据
    Ver temp;                       // 原始模型数据（或关键参数）
};

// 注：如果 Ver 数据较大，可仅保存必要字段（如坐标、旋转、缩放等）。






CookedMeshData CookModelMesh(const Ver& temp) {
    // PhysX 烹饪会生成可序列化的三角网格二进制块；工作线程只计算各自的块，
    // 创建场景资源仍由 OfflineUpdate 在主线程统一执行。
    CookedMeshData result;

    physx::PxTriangleMeshDesc meshDesc;
    meshDesc.points.count = temp.VerticesCount;
    meshDesc.points.stride = sizeof(physx::PxVec3);
    meshDesc.points.data = temp.Vertices.data();
    meshDesc.triangles.count = temp.IndicesCount;
    meshDesc.triangles.stride = 3 * sizeof(physx::PxU16);
    meshDesc.triangles.data = temp.Indices.data();
    meshDesc.flags = physx::PxMeshFlag::e16_BIT_INDICES;

    if (!meshDesc.isValid()) {
       // printf("模型 %d 的网格描述无效\n");
        return result;
    }

    // 使用全局的 Cooking 实例
    if (!gCooking) {
        //printf("Cooking 模块未初始化\n");
        return result;
    }

    physx::PxDefaultMemoryOutputStream writeBuffer;
    physx::PxTriangleMeshCookingResult::Enum resultCode;

    bool success = gCooking->cookTriangleMesh(meshDesc, writeBuffer, &resultCode);
    if (!success) {
       // printf("的网格烹饪失败，错误码：%d\n", static_cast<int>(resultCode));
        return result;
    }

    result.valid = true;
    result.buffer.resize(writeBuffer.getSize());
    memcpy(result.buffer.data(), writeBuffer.getData(), writeBuffer.getSize());
    result.temp = temp;

    return result;
}
Ver pzmode = {};
FVector HitPos;
void PrintCollisionInfo(const physx::PxRaycastHit& hit) {
    const physx::PxRigidActor* actor = hit.actor;
    const physx::PxShape* shape = hit.shape;
    physx::PxGeometryHolder geomHolder = shape->getGeometry();
    physx::PxTriangleMeshGeometry triGeom = geomHolder.triangleMesh();
    const physx::PxTriangleMesh* triangleMesh = shape->getGeometry().triangleMesh().triangleMesh;
    physx::PxU32 vertexCount = triangleMesh->getNbVertices();
    physx::PxU32 triangleCount = triangleMesh->getNbTriangles();
    pzmode.MmodelLocation = FVector(actor->getGlobalPose().p.x, actor->getGlobalPose().p.y, actor->getGlobalPose().p.z);
    pzmode.Verticesscale = FVector(triGeom.scale.scale.x, triGeom.scale.scale.y, triGeom.scale.scale.z);
    pzmode.VerticesQ = FQuat(actor->getGlobalPose().q.x, actor->getGlobalPose().q.y, actor->getGlobalPose().q.z, actor->getGlobalPose().q.w);
    pzmode.VerticesCount = vertexCount;
    pzmode.IndicesCount = triangleCount;

    const physx::PxVec3* vertices = triangleMesh->getVertices();
    pzmode.Vertices.clear();
    for (int i = 0; i < vertexCount; ++i) {
        pzmode.Vertices.push_back(FVector{ vertices[i].x ,vertices[i].y,vertices[i].z });
    }

    const void* indices = triangleMesh->getTriangles();
    const physx::PxU16* tris = static_cast<const physx::PxU16*>(indices);
    pzmode.Indices.clear();
    for (int i = 0; i < triangleCount; ++i) {
        pzmode.Indices.push_back(tris[3 * i]);
        pzmode.Indices.push_back(tris[3 * i + 1]);
        pzmode.Indices.push_back(tris[3 * i + 2]);
    }

    /*HitPos = FVector(hit.position.x, hit.position.y, hit.position.z);

    std::string a = "";
    a += std::to_string(hit.position.x);
    a += ",";
    a += std::to_string(hit.position.y);
    a += ",";
    a += std::to_string(hit.position.z);
    printf("%s\n", a.c_str());*/


    //====== 基础坐标信息 ======
    //std::cout << "\n==== 碰撞信息 ===="
    //	<< "\n碰撞点坐标: ("
    //	<< hit.position.x << ", "
    //	<< hit.position.y << ", "
    //	<< hit.position.z << ")"
    //	<< "\n碰撞法线: ("
    //	<< hit.normal.x << ", "
    //	<< hit.normal.y << ", "
    //	<< hit.normal.z << ")\n";

    //====== Actor信息 ======
    //if (actor) {
    //	 模型世界坐标和旋转
    //	physx::PxTransform globalPose = actor->getGlobalPose();
    //	std::cout << "\n==== 世界变换 ===="
    //		<< "\n位移: (" << globalPose.p.x << ", "
    //		<< globalPose.p.y << ", " << globalPose.p.z << ")"
    //		<< "\n四元数旋转: ("
    //		<< globalPose.q.x << ", "
    //		<< globalPose.q.y << ", "
    //		<< globalPose.q.z << ", "
    //		<< globalPose.q.w << ")";
    //}
    //else {
    //	std::cout << "无有效Actor信息" << std::endl;
    //}
}
uint32_t Time;
namespace RTModel
{

    void Init()
    {
        // 这是本地查询场景，不参与游戏物理模拟；只需要 Foundation、Physics、
        // Cooking、材质和一个单场景容器来承载离线/在线提取出的静态网格。
        gFoundation = PxCreateFoundation(PX_PHYSICS_VERSION, gAllocator, gErrorCallback);
        gPhysics = PxCreatePhysics(PX_PHYSICS_VERSION, *gFoundation, physx::PxTolerancesScale(), true);

        physx::PxCookingParams params(gPhysics->getTolerancesScale());
        params.suppressTriangleMeshRemapTable = true;
        gCooking = PxCreateCooking(PX_PHYSICS_VERSION, *gFoundation, params);

        gDispatcher = physx::PxDefaultCpuDispatcherCreate(2);
        physx::PxSceneDesc sceneDesc(gPhysics->getTolerancesScale());
        sceneDesc.gravity = physx::PxVec3(0.0f, -9.81f, 0.0f);
        sceneDesc.cpuDispatcher = gDispatcher;
        sceneDesc.filterShader = physx::PxDefaultSimulationFilterShader;
        gScene = gPhysics->createScene(sceneDesc);
        gMaterial = gPhysics->createMaterial(0.5f, 0.5f, 0.5f);
    }


    bool DelModelUnlocked() {
        // 整个销毁与重建过程都持有物理锁，避免射线线程观察到半初始化的
        // gScene/gPhysics。调用方负责持有 g_modelLoadMutex。
        {
            std::lock_guard<std::mutex> lock(gPhysXMutex);

            if (gScene) {
                gScene->release();
                gScene = nullptr;
            }
            if (gDispatcher) {
                gDispatcher->release();
                gDispatcher = nullptr;
            }
            if (gMaterial) {
                gMaterial->release();
                gMaterial = nullptr;
            }
            if (gCooking) {
                gCooking->release();
                gCooking = nullptr;
            }
            if (gPhysics) {
                gPhysics->release();
                gPhysics = nullptr;
            }
            if (gFoundation) {
                gFoundation->release();
                gFoundation = nullptr;
            }
            Init();
        }
        {
            std::lock_guard<std::mutex> cacheLock(g_modelCacheMutex);
            vccc.clear();
            g_vcccKeys.clear();
        }
        manager.delModel();
        g_loadedModelSource = LoadedModelSource::None;
        g_onlineSceneKey = OnlineSceneKey{};
        模型可卸载.store(false, std::memory_order_release);
        已有模型加载.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(g_currentModelMutex);
            g_currentModelName.clear();
            开关.当前模型.clear();
        }
        return true;
    }

    bool DelModel() {
        std::lock_guard<std::mutex> opLock(g_modelLoadMutex);
        return DelModelUnlocked();
    }

    bool ClearOnlineModel() {
        std::lock_guard<std::mutex> opLock(g_modelLoadMutex);
        if (g_offlineLoading.load(std::memory_order_acquire)) return false;
        if (g_loadedModelSource == LoadedModelSource::Online) {
            return DelModelUnlocked();
        }
        return true;
    }

    bool IsOfflineLoading() {
        return g_offlineLoading.load(std::memory_order_acquire);
    }

    std::string CurrentModelName() {
        std::lock_guard<std::mutex> lk(g_currentModelMutex);
        return g_currentModelName;
    }

    bool OfflineUpdate(std::string Name) {
        // 每次加载都从干净的管理器状态开始，避免失败重试或重复加载时叠加模型。
        // 网格读取后并行烹饪，最终只在主线程一次性写入场景，缩短写锁持有时长。
        manager.delModel();
        if (!manager.loadAllFromBinary(Name)) {
            manager.delModel();
            return false;
        }
        if (!gPhysics || !gCooking || !gScene) {
            manager.delModel();
            return false;
        }

        const auto& models = manager.getModels();
        const size_t modelCount = models.size();
        //printf("%zu\n", modelCount);

        // 1. 异步处理所有模型的烹饪
        std::vector<CookedMeshData> cookedResults(modelCount);


        // 手动实现线程池分发
        const unsigned int hw = std::thread::hardware_concurrency();
        const size_t maxWorkers = std::min<size_t>(16, hw ? hw : 4);
        const size_t workerCount = modelCount > 0 ? std::min<size_t>(maxWorkers, modelCount) : 0;
        std::atomic<size_t> nextModel{0};
        std::vector<std::thread> workers;
        workers.reserve(workerCount);
        for (size_t w = 0; w < workerCount; ++w) {
            workers.emplace_back([&]() {
                for (;;) {
                    const size_t idx = nextModel.fetch_add(1, std::memory_order_relaxed);
                    if (idx >= modelCount) break;
                    cookedResults[idx] = CookModelMesh(models[idx]);
                }
            });
        }
        for (auto& worker : workers) worker.join();


        // 2. 主线程统一处理有效结果
        std::lock_guard<std::mutex> sceneLock(gPhysXMutex);
        gScene->lockWrite();
        for (const auto& result : cookedResults) {
            if (!result.valid) {
                continue;
            }

            // 修正为：
            physx::PxDefaultMemoryInputData readBuffer(
                const_cast<physx::PxU8*>(result.buffer.data()), // 移除 const
                static_cast<physx::PxU32>(result.buffer.size())
            );

            // 创建 TriangleMesh
            physx::PxTriangleMesh* triangleMesh = gPhysics->createTriangleMesh(readBuffer);
            if (!triangleMesh) {
                continue;
            }

            // 创建 Actor 和 Shape
            physx::PxTransform actorTransform;
            actorTransform.q = physx::PxQuat{
                result.temp.VerticesQ.X,
                result.temp.VerticesQ.Y,
                result.temp.VerticesQ.Z,
                result.temp.VerticesQ.W
            };
            actorTransform.p = physx::PxVec3{
                result.temp.MmodelLocation.X,
                result.temp.MmodelLocation.Y,
                result.temp.MmodelLocation.Z
            };

            Model model;
            model.Location = actorTransform.p;
            model.Actor = gPhysics->createRigidStatic(actorTransform);

            physx::PxTriangleMeshGeometry geometry(
                triangleMesh,
                physx::PxVec3{
                    result.temp.Verticesscale.X,
                    result.temp.Verticesscale.Y,
                    result.temp.Verticesscale.Z
                }
            );

            physx::PxShape* shape = gPhysics->createShape(geometry, *gMaterial);
            model.Actor->attachShape(*shape);
            shape->release();
            triangleMesh->release();

            gScene->addActor(*model.Actor);
        }
        gScene->unlockWrite();

        LOG_INFO("模型", "%s 模型加载成功。", Name.c_str());
        return true;
    }

   /* bool OfflineUpdate(std::string Name) {
        printf("%s 模型加载中\n", Name.c_str());
        if (manager.loadAllFromBinary(Name))
        {
            printf("%d\n", manager.getModels().size());
            for (int i = 0; i < manager.getModels().size(); i++)
            {
                Ver temp = manager.getModels()[i];
                physx::PxTransform ActorTransform;
                ActorTransform.q = physx::PxQuat{ temp.VerticesQ.X,temp.VerticesQ.Y, temp.VerticesQ.Z, temp.VerticesQ.W };
                ActorTransform.p = physx::PxVec3{ temp.MmodelLocation.X,temp.MmodelLocation.Y, temp.MmodelLocation.Z };

                Model model;
                model.Location = ActorTransform.p;
                model.Actor = gPhysics->createRigidStatic(ActorTransform);

                physx::PxTriangleMeshDesc meshDesc;
                meshDesc.points.count = temp.VerticesCount;
                meshDesc.points.stride = sizeof(physx::PxVec3);
                meshDesc.points.data = temp.Vertices.data();

                meshDesc.triangles.count = temp.IndicesCount;
                meshDesc.triangles.stride = 3 * sizeof(physx::PxU16);
                meshDesc.triangles.data = temp.Indices.data();
                meshDesc.flags = physx::PxMeshFlag::e16_BIT_INDICES;

                if (meshDesc.isValid() == false)
                    continue;

                physx::PxDefaultMemoryOutputStream writeBuffer;
                physx::PxTriangleMeshCookingResult::Enum result;

                if (gCooking->cookTriangleMesh(meshDesc, writeBuffer, &result) == false)
                    continue;

                physx::PxDefaultMemoryInputData readBuffer(writeBuffer.getData(), writeBuffer.getSize());
                physx::PxTriangleMesh* triangleMesh = gPhysics->createTriangleMesh(readBuffer);

                if (triangleMesh == nullptr)
                    continue;

                physx::PxTriangleMeshGeometry geometry(triangleMesh, physx::PxVec3{ temp.Verticesscale.X ,temp.Verticesscale.Y ,temp.Verticesscale.Z });
                physx::PxShape* shape = gPhysics->createShape(geometry, *gMaterial);
                model.Actor->attachShape(*shape);
                shape->release();
                triangleMesh->release();
                gScene->addActor(*model.Actor);
            }

            printf("%s 模型加载成功\n", Name.c_str());
            return true;
        }
        else
        {
            return false;
        }
    }*/

    bool Update(const std::vector<Ver>& tempa, std::uint32_t sceneTime)
    {
        if (sceneTime == 0)
            return false;

        // 1. 异步处理所有模型的烹饪
        std::vector<CookedMeshData> cookedResults(tempa.size());

        // 手动实现线程池分发
        std::vector<std::future<CookedMeshData>> futures;
        for (int i = 0; i < tempa.size(); i++) {
            const Ver& temp = tempa[i];
            futures.push_back(std::async(std::launch::async, CookModelMesh, temp));
        }


        for (size_t i = 0; i < futures.size(); i++) {
            cookedResults[i] = futures[i].get();
        }


        // 2. 主线程统一处理有效结果
        std::lock_guard<std::mutex> sceneLock(gPhysXMutex);
        gScene->lockWrite();
        bool addedAny = false;
        for (const auto& result : cookedResults) {
            if (!result.valid) {
                continue;
            }

            // 修正为：
            physx::PxDefaultMemoryInputData readBuffer(
                const_cast<physx::PxU8*>(result.buffer.data()), // 移除 const
                static_cast<physx::PxU32>(result.buffer.size())
            );

            // 创建 TriangleMesh
            physx::PxTriangleMesh* triangleMesh = gPhysics->createTriangleMesh(readBuffer);
            if (!triangleMesh) {
                continue;
            }

            // 创建 Actor 和 Shape
            physx::PxTransform actorTransform;
            actorTransform.q = physx::PxQuat{
                result.temp.VerticesQ.X,
                result.temp.VerticesQ.Y,
                result.temp.VerticesQ.Z,
                result.temp.VerticesQ.W
            };
            actorTransform.p = physx::PxVec3{
                result.temp.MmodelLocation.X,
                result.temp.MmodelLocation.Y,
                result.temp.MmodelLocation.Z
            };

            Model model;
            model.Location = actorTransform.p;
            model.Actor = gPhysics->createRigidStatic(actorTransform);
            if (!model.Actor) {
                triangleMesh->release();
                continue;
            }

            physx::PxTriangleMeshGeometry geometry(
                triangleMesh,
                physx::PxVec3{
                    result.temp.Verticesscale.X,
                    result.temp.Verticesscale.Y,
                    result.temp.Verticesscale.Z
                }
            );

            physx::PxShape* shape = gPhysics->createShape(geometry, *gMaterial);
            if (!shape) {
                triangleMesh->release();
                model.Actor->release();
                continue;
            }
            model.Actor->attachShape(*shape);
            shape->release();
            triangleMesh->release();

            gScene->addActor(*model.Actor);
            addedAny = true;
            {
                const ModelFingerprint fp = FingerprintVer(result.temp);
                std::lock_guard<std::mutex> cacheLock(g_modelCacheMutex);
                if (g_vcccKeys.insert(fp).second) {
                    vccc.push_back(result.temp);
                }
            }
        }
        gScene->unlockWrite();


        /*for (int i = 0; i < tempa.size(); i++)
        {
            Ver& temp = tempa[i];

            physx::PxTransform ActorTransform;
            ActorTransform.q = physx::PxQuat{ temp.VerticesQ.X,temp.VerticesQ.Y, temp.VerticesQ.Z, temp.VerticesQ.W };
            ActorTransform.p = physx::PxVec3{ temp.MmodelLocation.X,temp.MmodelLocation.Y, temp.MmodelLocation.Z };

            Model model;
            model.Location = ActorTransform.p;
            model.Actor = gPhysics->createRigidStatic(ActorTransform);

            physx::PxTriangleMeshDesc meshDesc;
            meshDesc.points.count = temp.VerticesCount;
            meshDesc.points.stride = sizeof(physx::PxVec3);
            meshDesc.points.data = temp.Vertices.data();

            meshDesc.triangles.count = temp.IndicesCount;
            meshDesc.triangles.stride = 3 * sizeof(physx::PxU16);
            meshDesc.triangles.data = temp.Indices.data();
            meshDesc.flags = physx::PxMeshFlag::e16_BIT_INDICES;

            if (meshDesc.isValid() == false)
                return false;

            physx::PxDefaultMemoryOutputStream writeBuffer;
            physx::PxTriangleMeshCookingResult::Enum result;

            if (gCooking->cookTriangleMesh(meshDesc, writeBuffer, &result) == false)
                return false;

            physx::PxDefaultMemoryInputData readBuffer(writeBuffer.getData(), writeBuffer.getSize());
            physx::PxTriangleMesh* triangleMesh = gPhysics->createTriangleMesh(readBuffer);

            if (triangleMesh == nullptr)
                return false;

            physx::PxTriangleMeshGeometry geometry(triangleMesh, physx::PxVec3{ temp.Verticesscale.X ,temp.Verticesscale.Y ,temp.Verticesscale.Z });
            physx::PxShape* shape = gPhysics->createShape(geometry, *gMaterial);
            model.Actor->attachShape(*shape);
            shape->release();
            triangleMesh->release();
            gScene->lockWrite();
            gScene->addActor(*model.Actor);
            gScene->unlockWrite();
        }*/
        return addedAny;
    }

    void OfflineUpdate3(uint64_t PxScene, std::uint32_t sceneTime,
                        std::uint64_t world)
    {
        // 在线路径按会话、世界、PxScene 和时间戳去重：任一身份变化都必须
        // 重新枚举 Actor，避免进程复用或切图地址复用时误命中旧缓存。
        // 大网格会拆成 uint16 子网格，逐块烹饪后更新本地 PhysX 场景。
        std::lock_guard<std::mutex> opLock(g_modelLoadMutex);
        auto start = std::chrono::high_resolution_clock::now();
        if (sceneTime == 0 || PxScene == 0 || world == 0) {
            return;
        }
        const OnlineSceneKey key{
            mem::ReaderIdentity(),
            mem::Baseaddr,
            world,
            PxScene,
            static_cast<std::uint32_t>(DmaData::PID),
            sceneTime,
        };
        if (g_onlineSceneKey == key) return;

        const bool sceneChanged =
            g_onlineSceneKey.pxScene != 0u &&
            (g_onlineSceneKey.pxScene != PxScene ||
             g_onlineSceneKey.world != world ||
             g_onlineSceneKey.readerIdentity != key.readerIdentity ||
             g_onlineSceneKey.gameBase != key.gameBase ||
             g_onlineSceneKey.pid != key.pid);

        TArray<uint64_t> Actors = mem::Read<TArray<uint64_t>>(PxScene + 0x2618);
        if (Actors.Count == 0 || Actors.Count > 2000000) return;

        std::vector<uint64_t> actors;
        try { actors.resize(Actors.Count); } catch (...) { return; }
        if (!mem::ReadCompat((uint64_t)Actors.Data, (PBYTE)actors.data(),
                             Actors.Count * sizeof(uint64_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL))
            return;

        std::vector<Ver> tempvccc;
        std::unordered_set<ModelFingerprint, ModelFingerprintHash> pendingKeys;
        bool scanComplete = true;

        auto addModel = [&](Ver&& model) -> bool {
            const ModelFingerprint fp = FingerprintVer(model);
            if (!pendingKeys.insert(fp).second) return false;
            if (!sceneChanged) {
                std::lock_guard<std::mutex> cacheLock(g_modelCacheMutex);
                if (g_vcccKeys.find(fp) != g_vcccKeys.end()) return false;
            }
            tempvccc.push_back(std::move(model));
            return true;
        };

        for (size_t i = 0; i < Actors.Count; i++)
        {
            const uint64_t PxActors = actors[i];
            if (!mem::IsValidPointer(PxActors))
                continue;

            PxActor mActor;
            if (!mem::ReadCompat(PxActors, (PBYTE)&mActor, sizeof(mActor), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                scanComplete = false;
                continue;
            }

            // 只采集静态刚体（type == 7 = PxRigidStatic）
            if (mActor.getType() != 7)
                continue;

            physx::PxTransform body2World;
            PxRigidStatic* StaticActor = (PxRigidStatic*)&mActor;
            body2World = StaticActor->getGlobalPos();

            const PtrTable mShapes = mActor.getShapes();
            if (mShapes.mCount == 0 || mShapes.mCount > 4096)
                continue;

            std::vector<uint64_t> Shapes(mShapes.mCount);
            if (mShapes.mCount == 1) {
                Shapes[0] = mShapes.mList;
            } else if (!mem::ReadCompat(mShapes.mList, (PBYTE)Shapes.data(),
                                        mShapes.mCount * sizeof(uint64_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                scanComplete = false;
                continue;
            }

            for (uint16_t d = 0; d < mShapes.mCount; ++d)
            {
                if (!mem::IsValidPointer(Shapes[d]))
                    continue;

                PxShape Shape;
                if (!mem::ReadCompat(Shapes[d], (PBYTE)&Shape, sizeof(PxShape), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                    scanComplete = false;
                    continue;
                }

                if (Shape.GetGeometryType() != physx::PxGeometryType::eTRIANGLEMESH)
                    continue;

                const physx::PxTransform Shape2Actor = Shape.getLocalPos();
                const physx::PxTransform Shape2World = body2World * Shape2Actor;

                PxTriangleMeshGeometry TriangleMeshGeometry = Shape.getTriangleMeshGeometry();
                const uint64_t meshAddr = TriangleMeshGeometry.getTriangleMesh();
                if (!mem::IsValidPointer(meshAddr))
                    continue;

                PxTriangleMesh TriangleMesh;
                if (!mem::ReadCompat(meshAddr, (PBYTE)&TriangleMesh, sizeof(TriangleMesh), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                    scanComplete = false;
                    continue;
                }

                const uint32_t nbVertices = TriangleMesh.getNbVertices();
                const uint32_t nbTriangles = TriangleMesh.getNbTriangles();
                if (nbVertices < 3 || nbVertices > kMaxCapturedVertices ||
                    nbTriangles == 0 || nbTriangles > kMaxCapturedTriangles)
                    continue;
                if (!mem::IsValidPointer(TriangleMesh.getVertices()) || !mem::IsValidPointer(TriangleMesh.getTriangles()))
                    continue;

                std::vector<physx::PxVec3> rawVertices;
                try { rawVertices.resize(nbVertices); } catch (...) { continue; }
                if (!mem::ReadCompat(TriangleMesh.getVertices(), (PBYTE)rawVertices.data(),
                                     (size_t)nbVertices * sizeof(physx::PxVec3), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                    scanComplete = false;
                    continue;
                }

                // PhysX 3.4/4.1: PxTriangleMesh::mFlags 位于 +0x5C，e16_BIT_INDICES = (1<<1)。
                // 未设置该位时索引为 32-bit，需要按 uint32 读取并拆分成 <=65536 顶点的块。
                const bool use16Bit = (TriangleMesh.getTriangleMeshFlags() &
                    static_cast<unsigned __int8>(physx::PxTriangleMeshFlag::e16_BIT_INDICES)) != 0;

                std::vector<uint32_t> indices;
                bool indicesOk = false;
                try {
                    indices.resize((size_t)nbTriangles * 3);
                    if (use16Bit) {
                        std::vector<uint16_t> raw16((size_t)nbTriangles * 3);
                        if (mem::ReadCompat(TriangleMesh.getTriangles(), (PBYTE)raw16.data(),
                                            raw16.size() * sizeof(uint16_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                            indicesOk = true;
                            for (size_t k = 0; k < raw16.size(); ++k) {
                                if (raw16[k] >= nbVertices) { indicesOk = false; break; }
                                indices[k] = raw16[k];
                            }
                        } else {
                            scanComplete = false;
                        }
                    } else {
                        if (mem::ReadCompat(TriangleMesh.getTriangles(), (PBYTE)indices.data(),
                                            indices.size() * sizeof(uint32_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL)) {
                            indicesOk = true;
                            for (uint32_t v : indices) {
                                if (v >= nbVertices) { indicesOk = false; break; }
                            }
                        } else {
                            scanComplete = false;
                        }
                    }
                } catch (...) { indicesOk = false; }
                if (!indicesOk)
                    continue;

                const physx::PxMeshScale MeshScale = TriangleMeshGeometry.getScale();
                const FVector worldLoc{ Shape2World.p.x, Shape2World.p.y, Shape2World.p.z };
                const FQuat worldRot{ Shape2World.q.x, Shape2World.q.y, Shape2World.q.z, Shape2World.q.w };
                const FVector meshScale{ MeshScale.scale.x, MeshScale.scale.y, MeshScale.scale.z };

                auto makeModel = [&](std::vector<FVector>&& verts, std::vector<uint16_t>&& outIndices) -> Ver {
                    Ver v;
                    v.MmodelLocation = worldLoc;
                    v.Verticesscale = meshScale;
                    v.VerticesQ = worldRot;
                    v.Vertices = std::move(verts);
                    v.VerticesCount = static_cast<int>(v.Vertices.size());
                    v.Indices = std::move(outIndices);
                    v.IndicesCount = static_cast<int>(v.Indices.size() / 3);
                    return v;
                };

                uint32_t maxIndex = 0;
                for (uint32_t v : indices) maxIndex = (std::max)(maxIndex, v);

                if (maxIndex <= 65535) {
                    // 单块即可放入 16-bit 索引格式（兼容现有 models.bin 读取端）。
                    size_t keepVertices = nbVertices <= 65536 ? nbVertices : (size_t)maxIndex + 1;
                    std::vector<FVector> outVertices;
                    std::vector<uint16_t> outIndices;
                    try {
                        outVertices.reserve(keepVertices);
                        outIndices.reserve(indices.size());
                    } catch (...) { continue; }
                    for (size_t c = 0; c < keepVertices; ++c) {
                        outVertices.push_back(FVector{ rawVertices[c].x, rawVertices[c].y, rawVertices[c].z });
                    }
                    for (uint32_t v : indices) outIndices.push_back(static_cast<uint16_t>(v));
                    addModel(makeModel(std::move(outVertices), std::move(outIndices)));
                } else {
                    // 32-bit 索引大网格：按三角形贪心分块，每块压缩为独立 uint16 子网格。
                    std::vector<int32_t> remap;
                    try { remap.assign(nbVertices, -1); } catch (...) { continue; }

                    size_t tri = 0;
                    while (tri < nbTriangles) {
                        std::vector<FVector> chunkVertices;
                        std::vector<uint16_t> chunkIndices;
                        std::vector<uint32_t> touched;
                        try { chunkVertices.reserve(1024); chunkIndices.reserve(3072); } catch (...) {}
                        while (tri < nbTriangles) {
                            const uint32_t g[3] = {
                                indices[tri * 3], indices[tri * 3 + 1], indices[tri * 3 + 2]
                            };
                            uint32_t uniq[3];
                            int uniqCount = 0;
                            int newCount = 0;
                            for (int k = 0; k < 3; ++k) {
                                bool duplicate = false;
                                for (int u = 0; u < uniqCount; ++u) {
                                    if (uniq[u] == g[k]) { duplicate = true; break; }
                                }
                                if (duplicate) continue;
                                uniq[uniqCount++] = g[k];
                                if (remap[g[k]] < 0) ++newCount;
                            }
                            if (chunkVertices.size() + (size_t)newCount > 65536) break;

                            uint16_t local[3];
                            for (int k = 0; k < 3; ++k) {
                                int32_t& slot = remap[g[k]];
                                if (slot < 0) {
                                    slot = static_cast<int32_t>(chunkVertices.size());
                                    const physx::PxVec3& p = rawVertices[g[k]];
                                    chunkVertices.push_back(FVector{ p.x, p.y, p.z });
                                    touched.push_back(g[k]);
                                }
                                local[k] = static_cast<uint16_t>(slot);
                            }
                            chunkIndices.push_back(local[0]);
                            chunkIndices.push_back(local[1]);
                            chunkIndices.push_back(local[2]);
                            ++tri;
                        }
                        if (!chunkIndices.empty())
                            addModel(makeModel(std::move(chunkVertices), std::move(chunkIndices)));
                        for (uint32_t gi : touched) remap[gi] = -1;
                    }
                }
            }
        }

        bool sceneUpdated = false;
        if (!tempvccc.empty()) {
            if (g_loadedModelSource == LoadedModelSource::Offline ||
                (g_loadedModelSource == LoadedModelSource::Online &&
                 sceneChanged)) {
                DelModelUnlocked();
            }
            sceneUpdated = Update(tempvccc, sceneTime);
            if (sceneUpdated) {
                g_loadedModelSource = LoadedModelSource::Online;
                g_onlineSceneKey = key;
                已有模型加载.store(true, std::memory_order_release);
                模型可卸载.store(true, std::memory_order_release);
            }
            auto end = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double> duration = end - start;
            LOG_DEBUG("模型", "更新模型耗时：%.3fs", duration.count());
            return;
        }

        if (scanComplete) {
            if (sceneChanged &&
                g_loadedModelSource == LoadedModelSource::Online) {
                DelModelUnlocked();
            }
            g_onlineSceneKey = key;
        }
    }

    uint64_t ResolvePxScene(uint32_t* outSceneTime) {
        // 对外只暴露解析结果，内部会缓存目标进程、模块基址和偏移扫描结果。
        return ResolvePxSceneInternal(outSceneTime);
    }

    bool IsVisible(FVector Start, FVector End)
    {
        // 用户关闭障碍判断时直接视为可见，避免无意义的射线查询。
        if (开关.武器.忽略障碍)
            return true;

        return ::IsVisible(physx::PxVec3(Start.X, Start.Y, Start.Z), physx::PxVec3(End.X, End.Y, End.Z));
    }

    bool DeBugIsVisible(FVector Start, FVector End) {
        // 无效坐标按可见处理，异常时不能把整帧目标全部过滤掉。
        std::lock_guard<std::mutex> sceneLock(gPhysXMutex);
        if (!gScene) return false;

        physx::PxVec3 start1 = ToScenePoint(Start.X, Start.Y, Start.Z);
        physx::PxVec3 end1 = ToScenePoint(End.X, End.Y, End.Z);

        if (start1.isFinite() == false) return true;
        if (end1.isFinite() == false) return true;

        physx::PxVec3 direction = end1 - start1;
        physx::PxReal distance = direction.magnitude();
        direction.normalize();

        physx::PxRaycastBuffer hit;
        gScene->lockRead();
        bool isBlocked = gScene->raycast(start1, direction, distance, hit);
        gScene->unlockRead();

        if (isBlocked && hit.hasBlock) {
            PrintCollisionInfo(hit.block);
            return false;
        }
        return true;
    }

    void addmodels() {
        // 采集产物先追加到 models.bin，再去重并清空内存管理器，避免长期占用。


        for (int i = 0; i < vccc.size(); i++)
        {
            manager.addModel(std::to_string(i), vccc[i]);
        }

        // 保存所有模型到文件
        std::string filename = "models.bin";
        manager.saveAllToBinary(filename);
        manager.deleteDuplicateModelsFromFile(filename);
        manager.delModel();
    }

    namespace {
    struct OfflineLoadingScope {
        bool acquired = false;
        OfflineLoadingScope() {
            bool expected = false;
            acquired = g_offlineLoading.compare_exchange_strong(
                expected, true, std::memory_order_acq_rel);
        }
        ~OfflineLoadingScope() {
            if (acquired) g_offlineLoading.store(false, std::memory_order_release);
        }
        OfflineLoadingScope(const OfflineLoadingScope&) = delete;
        OfflineLoadingScope& operator=(const OfflineLoadingScope&) = delete;
    };

    bool LoadOfflineMap(const char* path, const char* displayName) {
        // OfflineLoadingScope 保证同一时刻只有一个地图后台加载者；
        // 成功后同时更新模型名、可卸载标志和界面显示的当前地图。
        OfflineLoadingScope guard;
        if (!guard.acquired) return false;

        std::lock_guard<std::mutex> opLock(g_modelLoadMutex);
        模型可卸载.store(false, std::memory_order_release);
        // 每次加载都从空场景开始，避免在线增量网格残留到离线模型中。
        DelModelUnlocked();
        if (!OfflineUpdate(path)) {
            return false;
        }
        {
            std::lock_guard<std::mutex> lk(g_currentModelMutex);
            g_currentModelName = displayName;
            开关.当前模型 = displayName;
        }
        g_loadedModelSource = LoadedModelSource::Offline;
        已有模型加载.store(true, std::memory_order_release);
        模型可卸载.store(true, std::memory_order_release);
        return true;
    }
    } // namespace

    void bachang() {
        // 地图快捷入口只封装固定资源路径，实际加载与状态切换统一交给 LoadOfflineMap。
        LoadOfflineMap("LModes/bachang", u8"靶场");
    }
    void linghaodaba() {
        LoadOfflineMap("LModes/linghaodaba", u8"零号大坝");
    }
    void changgongxigu() {
        LoadOfflineMap("LModes/changgongxigu", u8"长弓溪谷");
    }
    void bakeshen() {
        LoadOfflineMap("LModes/bakeshen", u8"巴克什");
    }
    void hangtianjidi() {
        LoadOfflineMap("LModes/hangtianjidi", u8"航天基地");
    }
    void chaoxijianyu() {
        LoadOfflineMap("LModes/chaoxijianyu", u8"潮汐监狱");
    }
}
