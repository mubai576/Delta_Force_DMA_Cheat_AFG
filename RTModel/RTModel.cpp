#include "RTModel.h"
#include "../Update/Update.h"
bool 已有模型加载 = false;
bool 模型可卸载 = false;
#include <future>   // 使用 std::future
#include <array>
#include <thread>
#include <chrono>
#include <mutex>
#include <shared_mutex>

struct Model
{
    bool IsDynamic;
    physx::PxVec3 Location;
    std::vector<void*> FreeList;
    physx::PxRigidStatic* Actor;
};

static physx::PxDefaultAllocator gAllocator;
static physx::PxDefaultErrorCallback gErrorCallback;
static physx::PxFoundation* gFoundation = nullptr;
static physx::PxPhysics* gPhysics = nullptr;
static physx::PxScene* gScene = nullptr;
static physx::PxMaterial* gMaterial = nullptr;
static physx::PxCooking* gCooking = nullptr;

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
    unsigned __int16 getTriangleMeshFlags()
    {
        return Read<unsigned __int16>(0x5C);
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

std::mutex gPhysXMutex;
bool IsVisible(const physx::PxVec3& start, const physx::PxVec3& end) {
    std::lock_guard<std::mutex> lock(gPhysXMutex); // 加锁

    if (!gScene) return false;

    if (!start.isFinite() || !end.isFinite()) return true;

    physx::PxVec3 direction = end - start;
    physx::PxReal distance = direction.magnitude();
    if (distance < 1e-6f) return true; // 避免零长度射线

    direction.normalize();
    physx::PxRaycastBuffer hit;
    gScene->lockRead();
    bool isBlocked = gScene->raycast(start, direction, distance, hit);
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
        { std::shared_lock<std::shared_mutex> cl(CamLock); cam = GData::ACamera.Location; }
        std::unordered_map<uint64_t, std::array<unsigned char, 20>> local;
        bool sceneReady = false;
        {
            std::lock_guard<std::mutex> plock(gPhysXMutex); // 与模型加载/卸载互斥，保证 gScene 生命周期安全
            if (gScene)
            {
                sceneReady = true;
                physx::PxVec3 s(cam.X, cam.Y, cam.Z);
                gScene->lockRead();
                for (auto& p : snap)
                {
                    if (p.Objaddr == 0) continue;        // 全量角色入表，供绘制/自瞄共用同一份可见性
                    std::array<unsigned char, 20> vis{};
                    for (int k = 0; k < 19; k++)
                    {
                        const FVector& e = p.BonePos[k];
                        bool v = false;
                        if (s.isFinite() && physx::PxVec3(e.X, e.Y, e.Z).isFinite())
                        {
                            physx::PxVec3 en(e.X, e.Y, e.Z);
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
        printf("Existing model count before saving: %zu\n", existingModelCount);

        // 打开文件进行写入（覆盖模式）
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            throw std::runtime_error("Failed to open file for writing.");
        }

        // 计算新的模型数量
        size_t modelCount = models.size() + existingModelCount;
        printf("Total model count after adding new models: %zu\n", modelCount);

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
            std::cerr << "无法打开文件进行读取!" << std::endl;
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
        std::cout << "删除模型后剩余模型数量: " << modelsToKeep.size() << std::endl;

        // 打开文件进行写入，覆盖原文件
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            std::cerr << "无法打开文件进行写入!" << std::endl;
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
    void deleteModelByCoordinatesInFile(std::string& filename, Ver pzmode) {
        // 打开文件进行读取
        std::ifstream inFile(filename, std::ios::binary);
        if (!inFile) {
            std::cerr << "无法打开文件进行读取!" << std::endl;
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
        std::cout << "删除模型后剩余模型数量: " << modelsToKeep.size() << std::endl;

        // 重新打开文件进行写入（覆盖模式）
        std::ofstream outFile(filename, std::ios::binary);
        if (!outFile) {
            std::cerr << "无法打开文件进行写入!" << std::endl;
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
        std::cout << "更新后的模型数据已成功保存到文件!" << std::endl;
    }

    // 从二进制文件加载所有模型
    bool loadAllFromBinary(const std::string& filename) {
        std::ifstream inFile(filename, std::ios::binary);
        if (!inFile) {
            printf("地图模型: %s 加载失败，请确保模型文件已存在软件运行目录下\n", filename);
            return false;
        }
        else
        {
            // 读取文件中存储的模型数量
            size_t modelCount;
            inFile.read(reinterpret_cast<char*>(&modelCount), sizeof(modelCount));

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
        gFoundation = PxCreateFoundation(PX_PHYSICS_VERSION, gAllocator, gErrorCallback);
        gPhysics = PxCreatePhysics(PX_PHYSICS_VERSION, *gFoundation, physx::PxTolerancesScale(), true);

        physx::PxCookingParams params(gPhysics->getTolerancesScale());
        params.suppressTriangleMeshRemapTable = true;
        gCooking = PxCreateCooking(PX_PHYSICS_VERSION, *gFoundation, params);

        physx::PxDefaultCpuDispatcher* dispatcher = physx::PxDefaultCpuDispatcherCreate(2);
        physx::PxSceneDesc sceneDesc(gPhysics->getTolerancesScale());
        sceneDesc.gravity = physx::PxVec3(0.0f, -9.81f, 0.0f);
        sceneDesc.cpuDispatcher = dispatcher;
        sceneDesc.filterShader = physx::PxDefaultSimulationFilterShader;
        gScene = gPhysics->createScene(sceneDesc);
        gMaterial = gPhysics->createMaterial(0.5f, 0.5f, 0.5f);
    }


    bool DelModel() {
        {
            std::lock_guard<std::mutex> lock(gPhysXMutex); // 加锁，阻塞IsVisible执行

            // 销毁场景及相关资源
            if (gScene) {
                gScene->release();
                gScene = nullptr;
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
        } // 自动释放锁

        // 重新初始化和清理（锁外执行，允许其他线程访问新资源）
        Init();
        vccc.clear();
        manager.delModel();
        已有模型加载 = false;
        return true;
    }

    bool OfflineUpdate(std::string Name) {
        //printf("%s 模型加载中\n", Name.c_str());
        if (!manager.loadAllFromBinary(Name)) {
            return false;
        }

        const auto& models = manager.getModels();
        const size_t modelCount = models.size();
        //printf("%zu\n", modelCount);

        // 1. 异步处理所有模型的烹饪
        std::vector<CookedMeshData> cookedResults(modelCount);


        // 手动实现线程池分发
        std::vector<std::future<CookedMeshData>> futures;
        for (int i = 0; i < models.size(); i++) {
            const Ver& temp = models[i];
            futures.push_back(std::async(std::launch::async, CookModelMesh, temp));
        }


        for (size_t i = 0; i < futures.size(); i++) {
            cookedResults[i] = futures[i].get();
        }


        // 2. 主线程统一处理有效结果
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

        printf("%s 模型加载成功\n", Name.c_str());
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

    bool Update(std::vector<Ver> tempa)
    {
        if (Time == 0)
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
        gScene->lockWrite();
        for (const auto& result : cookedResults) {

            if (Time == 0)
                return false;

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
        return true;
    }

    uint32_t s_Time = 0;
    void OfflineUpdate3(uint64_t PxScene)
    {
        //模型可卸载 = false;
        auto start = std::chrono::high_resolution_clock::now();

        if (s_Time == Time && Time!=0)
        {
            //printf("场景未更新无须读取\n");
            return;
        }
       /* else
        {
            printf("场景需要更新\n");
        }*/


        TArray<uint64_t> Actors = mem::Read<TArray<uint64_t>>(PxScene + 0x2618);

        if (mem::IsLocal() && (Actors.Count<=0 || Actors.Count>2000000)) return;
        uint64_t* actors = new uint64_t[Actors.Count];
        const bool actorsRead=mem::ReadCompat((uint64_t)Actors.Data, (PBYTE)actors, Actors.Count * sizeof(uint64_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
        if (mem::IsLocal() && !actorsRead) {delete[] actors;return;}
        int temp = 0;
        std::vector<Ver> tempvccc;
        for (size_t i = 0; i < Actors.Count; i++)
        {
            if (Time == 0)
                continue;

            uint64_t PxActors = actors[i];
            if (!mem::IsValidPointer(PxActors))
                continue;

            PxActor mActor;
            if (mem::ReadCompat(PxActors, (PBYTE)&mActor, sizeof(mActor), VMMDLL_FLAG_ZEROPAD_ON_FAIL) == false)
                continue;

            physx::PxTransform body2World;

            // mActor.getType() != 6 &&
            if (mActor.getType() != 7)
                continue;

            if (mActor.getType() == 6)//动态
            {
                PxRigidDynamic* DynamicActor = (PxRigidDynamic*)&mActor;
                body2World = DynamicActor->getGlobalPos();
            }
            else if (mActor.getType() == 7)//静态
            {
                PxRigidStatic* StaticActor = (PxRigidStatic*)&mActor;
                body2World = StaticActor->getGlobalPos();
            }

            PtrTable mShapes = mActor.getShapes();
            if (mem::IsLocal() && mShapes.mCount>4096) continue;
            if (mShapes.mCount)
            {
                uint64_t* Shapes = new uint64_t[mShapes.mCount];

                if (mShapes.mCount == 1)
                    Shapes[0] = mShapes.mList;
                else {
                    const bool shapesRead=mem::ReadCompat(mShapes.mList, (PBYTE)Shapes, mShapes.mCount * sizeof(uint64_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
                    if (mem::IsLocal() && !shapesRead) {delete[] Shapes;continue;}
                }

                bool isDuplicate = false;
                for (int d = 0; d < mShapes.mCount; ++d)
                {
                    if (Time == 0)
                        continue;

                    if (!mem::IsValidPointer(Shapes[d]))
                        continue;

                    PxShape Shape;
                    const bool shapeRead=mem::ReadCompat(Shapes[d], (PBYTE)&Shape, sizeof(PxShape), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
                    if (mem::IsLocal() && !shapeRead) continue;

                    physx::PxTransform Shape2Actor = Shape.getLocalPos();
                    physx::PxTransform Shape2World = body2World * Shape2Actor;

                    if (Shape.GetGeometryType() == physx::PxGeometryType::eTRIANGLEMESH)
                    {
                        temp++;
                        PxTriangleMeshGeometry TriangleMeshGeometry = Shape.getTriangleMeshGeometry();

                        PxTriangleMesh TriangleMesh;
                        const bool meshRead=mem::ReadCompat(TriangleMeshGeometry.getTriangleMesh(), (PBYTE)&TriangleMesh, sizeof(TriangleMesh), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
                        if (mem::IsLocal() && (!meshRead || TriangleMesh.getNbVertices()<3 ||
                            TriangleMesh.getNbVertices()>4000000 || !TriangleMesh.getNbTriangles() ||
                            TriangleMesh.getNbTriangles()>4000000)) continue;

                        physx::PxVec3* Vertices = (physx::PxVec3*)malloc(TriangleMesh.getNbVertices() * sizeof(physx::PxVec3));
                        uint16_t* Indices = (uint16_t*)malloc(TriangleMesh.getNbTriangles() * 3 * sizeof(uint16_t));

                        if (mem::IsLocal() && (!Vertices || !Indices)) {free(Vertices);free(Indices);continue;}
                        const bool verticesRead=mem::ReadCompat(TriangleMesh.getVertices(), (PBYTE)Vertices, TriangleMesh.getNbVertices() * sizeof(physx::PxVec3), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
                        const bool indicesRead=mem::ReadCompat(TriangleMesh.getTriangles(), (PBYTE)Indices, TriangleMesh.getNbTriangles() * 3 * sizeof(uint16_t), VMMDLL_FLAG_ZEROPAD_ON_FAIL);
                        if (mem::IsLocal() && (!verticesRead || !indicesRead)) {free(Vertices);free(Indices);continue;}

                        for (int j = 0; j < vccc.size(); j++)
                        {
                            if (
                                body2World.p == physx::PxVec3{ vccc[j].MmodelLocation.X,vccc[j].MmodelLocation.Y,vccc[j].MmodelLocation.Z }
                                && body2World.q == physx::PxQuat{ vccc[j].VerticesQ.X,vccc[j].VerticesQ.Y,vccc[j].VerticesQ.Z,vccc[j].VerticesQ.W }
                                && TriangleMesh.getNbVertices() == vccc[j].VerticesCount
                                && TriangleMesh.getNbTriangles() == vccc[j].IndicesCount
                                && Vertices[0] == physx::PxVec3{ vccc[j].Vertices[0].X,vccc[j].Vertices[0].Y,vccc[j].Vertices[0].Z }
                                && Vertices[1] == physx::PxVec3{ vccc[j].Vertices[1].X,vccc[j].Vertices[1].Y,vccc[j].Vertices[1].Z }
                                && Vertices[2] == physx::PxVec3{ vccc[j].Vertices[2].X,vccc[j].Vertices[2].Y,vccc[j].Vertices[2].Z }
                                ) {
                                isDuplicate = true;
                                break; // 找到重复模型，跳出内层循环
                            }
                        }

                        physx::PxMeshScale MeshScale = TriangleMeshGeometry.getScale();
                        uint32_t mNbVertices = TriangleMesh.getNbVertices();
                        uint32_t NbTriangle = TriangleMesh.getNbTriangles();

                        Ver tempVer;
                        //tempVer.Vertaddr = mActor.Getindex();
                        tempVer.MmodelLocation = { Shape2World.p.x,Shape2World.p.y ,Shape2World.p.z };
                        tempVer.VerticesCount = TriangleMesh.getNbVertices();
                        tempVer.IndicesCount = TriangleMesh.getNbTriangles();
                        tempVer.Verticesscale = FVector{ TriangleMeshGeometry.getScale().scale.x ,TriangleMeshGeometry.getScale().scale.y ,TriangleMeshGeometry.getScale().scale.z };
                        tempVer.VerticesQ = FQuat{ body2World.q.x,body2World.q.y,body2World.q.z,body2World.q.w };

                        for (int c = 0; c < tempVer.VerticesCount; c++)
                        {
                            tempVer.Vertices.push_back(FVector{ Vertices[c].x ,Vertices[c].y,Vertices[c].z });

                        }

                        for (int c = 0; c < tempVer.IndicesCount * 3; c++)
                        {
                            tempVer.Indices.push_back(Indices[c]);
                        }


                        if (!isDuplicate) {

                            tempvccc.push_back(tempVer);
                            vccc.push_back(tempVer);
                        }

                        delete[] Vertices;
                        delete[] Indices;
                    }

                }

                delete[]Shapes;
            }
        }

        delete[] actors;

        if (tempvccc.size())
        {
            Update(tempvccc);
            // 获取结束时间
            auto end = std::chrono::high_resolution_clock::now();
            // 计算时间差，并转换为毫秒单位
            std::chrono::duration<double> duration = end - start;
            // 输出运行时间（单位：秒）
            //printf("当前新增模型数量%d\n", tempvccc.size());
            std::cout << "更新模型耗时:" << duration.count() << "s" << std::endl;
            
            //printf("当前缓存模型大小%d\n", vccc.size());
            //模型可卸载 = true;
        }
        s_Time = Time;
    }

    bool IsVisible(FVector Start, FVector End)
    {
        if (开关.武器.忽略障碍)
            return true;

        return ::IsVisible(physx::PxVec3(Start.X, Start.Y, Start.Z), physx::PxVec3(End.X, End.Y, End.Z));
    }

    bool DeBugIsVisible(FVector Start, FVector End) {
        if (!gScene) return false;

        physx::PxVec3 start1 = physx::PxVec3{ Start.X,Start.Y,Start.Z };
        physx::PxVec3 end1 = physx::PxVec3{ End.X,End.Y,End.Z };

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

    void bachang() {
        if (RTModel::OfflineUpdate("LModes/bachang"))
        {
            开关.当前模型 = u8"靶场";
            已有模型加载 = true;
            模型可卸载 = true;
        }
    }
    void linghaodaba() {
        if (RTModel::OfflineUpdate("LModes/linghaodaba"))
        {
            开关.当前模型 = u8"零号大坝";
            已有模型加载 = true;
            模型可卸载 = true;
        } 
    }
    void changgongxigu() {
        if (RTModel::OfflineUpdate("LModes/changgongxigu"))
        {
            开关.当前模型 = u8"长弓溪谷";
            已有模型加载 = true;
            模型可卸载 = true;
        }
    }
    void bakeshen() {
        if (RTModel::OfflineUpdate("LModes/bakeshen"))
        {
            开关.当前模型 = u8"巴克什";
            已有模型加载 = true;
            模型可卸载 = true;
        }   
    }
    void hangtianjidi() {
        if (RTModel::OfflineUpdate("LModes/hangtianjidi"))
        {
            开关.当前模型 = u8"航天基地";
            已有模型加载 = true;
            模型可卸载 = true;
        }
    }

    void chaoxijianyu() {
        if (RTModel::OfflineUpdate("LModes/chaoxijianyu"))
        {
            开关.当前模型 = u8"潮汐监狱";
            已有模型加载 = true;
            模型可卸载 = true;
        }
    }
}
