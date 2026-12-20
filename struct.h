#pragma once
#include "UE4Math/matrix.h"
#include "UE4Math/quat.h"
#include "UE4Math/rotator.h"
#include "UE4Math/transform.h"
#include "UE4Math/ue4math.h"
#include "UE4Math/vector.h"
#include <string>
#include <mutex>
#include <shared_mutex>
#include "ImguiBase/imguibase.h"
#include <fstream>


struct KeyRoom {
    std::string Name;
    int Keylevel;
    FVector Location;
};

struct FMinimalViewInfo {
public:
    FVector Location;
    FRotator Rotation;
    float FOV;
};

struct World {
    uint64_t Uworld = 0;
    uint64_t Ulevel = 0;
    uint64_t UNetDriver = 0;
    uint64_t OwningGameInstance = 0;
    uint64_t Arrayaddr = 0;
    int ArrayCount = 0;
    uint64_t PlayerArrayaddr = 0;
    int PlayerArrayCount = 0;
    uint64_t GameState = 0;
    uint64_t GameState_PlayerArray = 0;
    int GameState_PlayerCount = 0;
};
struct Item {
    std::string ItemName;
    ID3D11ShaderResourceView* ItemImage = NULL;
    int Quality;
    int InitialGuidePrice;
};

struct WeaponConfig {
    int WeaponID;
    float FOV;
    float XAxisStrength;
    float YAxisStrength;
    float SecondStageDelay;
    float SecondStageXAxisStrength;
    float SecondStageYAxisStrength;
};

struct Mapinfo
{
    float X = 0;
    float Y = 0;
    float W = 0;
    float H = 0;
    int MapX = 0;
    int MapY = 0;
    int MapZ = 0;
};

struct PBox {
    std::string Name;
    ID3D11ShaderResourceView* Image = NULL;
    ImColor Color;
};

struct Camera {
    // 屏幕大小，初始化为宽度和高度都为0的二维向量
    FVector2D ScreenSize = FVector2D(0, 0);
    uint64_t MatrixPtr;

    // 初始化函数，用于设置屏幕中心点
    void Initialize() {
        // 根据屏幕尺寸更新屏幕中心点坐标
        ScreenSize.X = GetSystemMetrics(SM_CXSCREEN);
        ScreenSize.Y = GetSystemMetrics(SM_CYSCREEN);
    }
};

template<class T>
struct TArray
{
    TArray() {
        Data = NULL;
        Count = 0;
        Max = 0;
    };

    T* Data;
    uint32_t Count;
    uint32_t Max;
};

// 函数：从文件中读取 FVector 数据（以二进制形式）
inline void readFVector(std::ifstream& in, FVector& vector) {
    in.read(reinterpret_cast<char*>(&vector.X), sizeof(vector.X));
    in.read(reinterpret_cast<char*>(&vector.Y), sizeof(vector.Y));
    in.read(reinterpret_cast<char*>(&vector.Z), sizeof(vector.Z));
}

// 函数：从文件中读取 FQuat 数据（以二进制形式）
inline void readFQuat(std::ifstream& in, FQuat& quat) {
    in.read(reinterpret_cast<char*>(&quat.X), sizeof(quat.X));
    in.read(reinterpret_cast<char*>(&quat.Y), sizeof(quat.Y));
    in.read(reinterpret_cast<char*>(&quat.Z), sizeof(quat.Z));
    in.read(reinterpret_cast<char*>(&quat.W), sizeof(quat.W));
}

// 函数：将 FVector 数据写入文件（以二进制形式）
inline void writeFVector(std::ofstream& out,const FVector& vector) {
    out.write(reinterpret_cast<const char*>(&vector.X), sizeof(vector.X));
    out.write(reinterpret_cast<const char*>(&vector.Y), sizeof(vector.Y));
    out.write(reinterpret_cast<const char*>(&vector.Z), sizeof(vector.Z));
}


// 函数：将 FQuat 数据写入文件（以二进制形式）
inline void writeFQuat(std::ofstream& out,const FQuat& quat) {
    out.write(reinterpret_cast<const char*>(&quat.X), sizeof(quat.X));
    out.write(reinterpret_cast<const char*>(&quat.Y), sizeof(quat.Y));
    out.write(reinterpret_cast<const char*>(&quat.Z), sizeof(quat.Z));
    out.write(reinterpret_cast<const char*>(&quat.W), sizeof(quat.W));
}

struct Ver {
    //uint64_t Vertaddr;
    FVector MmodelLocation;//模型世界坐标
    FVector Verticesscale;//缩放比例
    FQuat VerticesQ;//模型朝向
    std::vector<FVector> Vertices;//模型网格坐标
    int VerticesCount;//模型网格数量
    std::vector<uint16_t> Indices; //模型连线三角
    int IndicesCount;//模型三角数量

    // 将 Ver 数据写入文件（以二进制形式）
    void write(std::ofstream& out) const {
        // 写入 MmodelLocation
        writeFVector(out, MmodelLocation);

        // 写入 Verticesscale
        writeFVector(out, Verticesscale);

        // 写入 VerticesQ
        writeFQuat(out, VerticesQ);

        // 写入 Vertices 向量大小
        size_t vecSize = Vertices.size();
        out.write(reinterpret_cast<const char*>(&vecSize), sizeof(vecSize));

        // 写入 Vertices 向量内容
        for (const auto& vertex : Vertices) {
            writeFVector(out, vertex);
        }

        // 写入 VerticesCount
        out.write(reinterpret_cast<const char*>(&VerticesCount), sizeof(VerticesCount));

        // 写入 Indices 向量大小
        size_t indicesSize = Indices.size();
        out.write(reinterpret_cast<const char*>(&indicesSize), sizeof(indicesSize));

        // 写入 Indices 向量内容
        for (const auto& index : Indices) {
            out.write(reinterpret_cast<const char*>(&index), sizeof(index));
        }

        // 写入 IndicesCount
        out.write(reinterpret_cast<const char*>(&IndicesCount), sizeof(IndicesCount));
    }

    // 从文件中读取 Ver 数据（以二进制形式）
    void read(std::ifstream& in) {
        // 读取 MmodelLocation
        readFVector(in, MmodelLocation);

        // 读取 Verticesscale
        readFVector(in, Verticesscale);

        // 读取 VerticesQ
        readFQuat(in, VerticesQ);

        // 读取 Vertices 向量大小
        size_t vecSize;
        in.read(reinterpret_cast<char*>(&vecSize), sizeof(vecSize));

        // 读取 Vertices 向量内容
        Vertices.resize(vecSize);
        for (auto& vertex : Vertices) {
            readFVector(in, vertex);
        }

        // 读取 VerticesCount
        in.read(reinterpret_cast<char*>(&VerticesCount), sizeof(VerticesCount));

        // 读取 Indices 向量大小
        size_t indicesSize;
        in.read(reinterpret_cast<char*>(&indicesSize), sizeof(indicesSize));

        // 读取 Indices 向量内容
        Indices.resize(indicesSize);
        for (auto& index : Indices) {
            in.read(reinterpret_cast<char*>(&index), sizeof(index));
        }

        // 读取 IndicesCount
        in.read(reinterpret_cast<char*>(&IndicesCount), sizeof(IndicesCount));
    }
};

struct AActor {
    uint64_t BasePointer;
    int GNameID;
    std::string GName;
    uint64_t RootComponent;
    uint64_t PlayerController;
    uint64_t MyAPlayerState;
    FVector RelativeLocation;
    FRotator ControlRotation;
    FRotator ControlRotationtmp;
    uint64_t WeaponID;
    int WeaponType = 7;
    float FOV;
    float CrouchedEyeHeight;
    int MyTeamId;
    int MyCamp;
    float IsAlive;
};

struct 武器配置 {

    int 自瞄按键1 = 1;
    int 自瞄按键2 = 2;
    int 切换部位按键 = 4;
    int 锁头按键 = 70;

    bool 判断子弹 = true;
    bool 判断开镜 = false;
    bool 算法压枪 = true;
    float 算法压枪强度 = 1.0f;
    float 压枪保持时间 = 300.0f; // 目标丢失后继续算法压枪的时长(ms)

    bool 启用自瞄 = true;
    bool 显示范围 = true;
    bool 自瞄动态范围 = true;
    bool 自瞄射线 = false;
    bool 启用预判 = true;
    float 预判强度 = 1.15f;
    float 额外预判时间 = 0.0f;
    bool 忽略障碍 = false;
    bool 忽略人机 = false;
    bool 忽略倒地 = true;
    bool 持续锁定 = false;


    float 切换目标延迟 = 0;
    float 自瞄范围 = 50;
    float 自瞄平滑X = 70;
    float 自瞄平滑Y = 50;
    float 自瞄强度 = 20;
    float 自瞄距离 = 400;

    bool hitbox[19] = { 1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1 };
    bool hitbox2[19] = { 1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1 };
    int 命中框逻辑 = 0;

    bool 开启优先部位;
    int 自瞄部位 = 0;

    //扳机
    int 扳机按键1 = 1;
    int 扳机按键2 = 2;
    int 扳机切换部位按键 = 4;
    int 扳机锁头按键 = 70;

    bool 扳机判断子弹 = true;
    bool 扳机判断开镜 = true;
    bool 扳机算法压枪 = true;
    float 扳机算法压枪强度 = 1.0f;

    bool 启用扳机 = false;
    bool 磁性扳机 = false;
    bool 扳机显示范围 = true;
    bool 扳机动态范围 = true;
    bool 扳机启用预判 = true;
    bool 扳机忽略人机 = false;
    bool 扳机忽略倒地 = true;
    bool 扳机持续锁定 = false;

    float 扳机切换目标延迟 = 0;
    float 扳机范围 = 50;
    float 扳机平滑X = 70;
    float 扳机平滑Y = 50;
    float 扳机强度 = 20;
    float 扳机距离 = 400;
    float 持续按住时间 = 100;

    bool 扳机hitbox[19] = { 1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1 };
    bool 扳机hitbox2[19] = { 1,1,1,1,1,1,1,0,1,1,1,0,1,1,1,1,1,1,1 };
    int 扳机命中框逻辑 = 0;

    bool 扳机开启优先部位;
    int 扳机部位 = 0;
};

// Thread-safe string for fields written by the reader thread and read by the
// render/menu/aim threads (notably 当前地图). Copies are made under the lock so
// no caller ever holds a reference into a reassigned std::string buffer.
class SafeString {
public:
    SafeString() = default;
    SafeString(const char* s) : value_(s ? s : "") {}
    SafeString(const std::string& s) : value_(s) {}
    SafeString(const SafeString& other) : value_(other.get()) {}
    SafeString& operator=(const SafeString& other) {
        if (this != &other) {
            const std::string copy = other.get();
            std::unique_lock<std::shared_mutex> lk(mtx_);
            value_ = copy;
        }
        return *this;
    }
    SafeString& operator=(const char* s) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        value_ = s ? s : "";
        return *this;
    }
    SafeString& operator=(const std::string& s) {
        std::unique_lock<std::shared_mutex> lk(mtx_);
        value_ = s;
        return *this;
    }
    std::string get() const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return value_;
    }
    bool operator==(const char* s) const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return value_ == (s ? s : "");
    }
    bool operator!=(const char* s) const { return !(*this == s); }
    bool operator==(const std::string& s) const {
        std::shared_lock<std::shared_mutex> lk(mtx_);
        return value_ == s;
    }
    bool operator!=(const std::string& s) const { return !(*this == s); }
private:
    mutable std::shared_mutex mtx_;
    std::string value_;
};

struct 菜单开关 {

    bool 玩家方框 = true;
    bool 玩家射线 = true;
    bool 玩家骨骼 = true;
    bool 玩家头部 = true;
    bool 玩家视线 = true;
    bool 玩家距离 = true;
    bool 玩家名称 = true;
    bool 玩家团队 = true;
    bool 玩家英雄 = true;
    bool 玩家头甲 = true;
    bool 玩家头甲耐久 = true; // Legacy config compatibility only; armor display now always includes durability.
    bool 玩家手持 = true;
    bool 玩家健康 = true;
    bool 被瞄射线 = true;

    bool 玩家预警 = true;
    bool 绘制预警距离 = true;
    float 玩家预警大小 = 150;
    float 玩家预警距离 = 300;

    float 玩家显示距离 = 600;
    float 玩家文本大小 = 14;
    float 玩家方框粗细 = 2;
    float 玩家骨骼粗细 = 2;

    float 玩家可视颜色[4] = { 255,0,255,255 };
    float 玩家方框颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家射线颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家骨骼颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家头部颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家视线颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家距离颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家名称颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家手持颜色[4] = { 0.844965,1,0.248677,255 };
    float 玩家健康颜色[4] = { 255,0,0,255 };
    float 被瞄射线颜色[4] = { 1,0,0,255 };
    float 玩家预警颜色[4] = { 0.844965,1,0.248677,255 };

    int 玩家方框类型 = 0;
    int 玩家健康类型 = 0;
    int 血条位置 = 2;
    bool 自定义样式 = false;

    bool 顶部启用合并 = false;
    bool 底部启用合并 = false;
    int 顶部合并数量 = 2;
    int 底部合并数量 = 2;

    bool 老大方框;
    bool 老大射线;
    bool 老大骨骼 = true;
    bool 老大头部;
    bool 老大距离 = true;
    bool 老大名称;
    bool 老大健康;
    bool 老大头甲;

    float 老大方框颜色[4] = { 255,0,0,255 };
    float 老大射线颜色[4] = { 255,0,0,255 };
    float 老大骨骼颜色[4] = { 255,0,0,255 };
    float 老大头部颜色[4] = { 255,0,0,255 };
    float 老大距离颜色[4] = { 255,0,0,255 };
    float 老大名称颜色[4] = { 255,0,0,255 };
    float 老大健康颜色[4] = { 255,0,0,255 };

    float 老大显示距离 = 300;
    float 老大文本大小 = 14;

    bool 人机方框;
    bool 人机射线;
    bool 人机骨骼 = true;
    bool 人机头部;
    bool 人机距离 = true;
    bool 人机名称;
    bool 人机健康;
    bool 人机头甲;

    float 人机方框颜色[4] = { 255,255,255,255 };
    float 人机射线颜色[4] = { 255,255,255,255 };
    float 人机骨骼颜色[4] = { 255,255,255,255 };
    float 人机头部颜色[4] = { 255,255,255,255 };
    float 人机距离颜色[4] = { 255,255,255,255 };
    float 人机名称颜色[4] = { 255,255,255,255 };
    float 人机健康颜色[4] = { 255,255,255,255 };

    float 人机显示距离 = 200;
    float 人机文本大小 = 14;
    bool 人机智能过滤 = false;

    //物品
    bool 物品名称 = true;
    bool 物品图片;
    bool 物品距离 = true;
    bool 物品价值 = true;
    bool 一级物品 = true;
    bool 二级物品 = true;
    bool 三级物品 = true;
    bool 四级物品 = true;
    bool 五级物品 = true;
    bool 六级物品 = true;
    float 物品价格过滤 = 0;
    float 物品显示距离 = 100;
    float 物品文本大小 = 14;
    float 图片大小比例 = 1.0f;
    float 一级物品颜色[4] = { 255,255,255,255 };
    float 二级物品颜色[4] = { 0,255,0,255 };
    float 三级物品颜色[4] = { 0,100,255,255 };
    float 四级物品颜色[4] = { 226,0,255,255 };
    float 五级物品颜色[4] = { 255,215,0,255 };
    float 六级物品颜色[4] = { 255,0,0,255 };

    bool 高价值物资表 = true;
    float 大小比例 = 1.0f;
    float 列表左边 = 1730;
    float 列表顶边 = 160;
    float 高价值物资表价格过滤 = 2;
    int 高价值物资表数量过滤 = 5;
    //尸体
    bool 玩家尸体 = true;
    bool 人机尸体 = true;
    bool 老大尸体 = true;
    bool 尸体名称 = true;
    bool 尸体距离 = true;
    float 尸体显示距离 = 100;
    float 尸体文本大小 = 14;

    bool 盒内物品 = true;
    bool 盒内列表式呈现 = true;
    bool 盒内绘制式呈现;
    float 盒内过滤价格 = 0;
    float 盒内显示距离 = 30;
    float 盒内列表大小比例 = 1;
    float 盒内列表左边 = 1100;
    float 盒内列表顶边 = 100;

    float 玩家尸体颜色[4] = { 0.844965,1,0.248677,255 };
    float 人机尸体颜色[4] = { 255,255,255,255 };
    float 老大尸体颜色[4] = { 255,0,0,255 };

    //容器
    bool 快递箱;
    bool 医疗包;
    bool 收纳盒;
    bool 电脑机箱;
    bool 垃圾箱;
    bool 抽屉柜;
    bool 一件衣服;
    bool 保险箱;
    bool 大武器箱;
    bool 旅行包;
    bool 鸟窝;
    bool 弹药箱;
    bool 高级旅行箱;
    bool 工具柜;
    bool 服务器;
    bool 手提箱;
    bool 医疗物资堆;
    bool 航空储物箱;
    bool 藏匿物;
    bool 野外物资箱;
    bool 小保险箱;
    bool 登山包;
    bool 高级储物箱;

    //容器
    float  快递箱颜色[4] = { 1,0.847,0.359,255 };
    float  医疗包颜色[4] = { 1,0.847,0.359,255 };
    float  收纳盒颜色[4] = { 1,0.847,0.359,255 };
    float  电脑机箱颜色[4] = { 1,0.847,0.359,255 };
    float  垃圾箱颜色[4] = { 1,0.847,0.359,255 };
    float  抽屉柜颜色[4] = { 1,0.847,0.359,255 };
    float  一件衣服颜色[4] = { 1,0.847,0.359,255 };
    float  保险箱颜色[4] = { 1,0.847,0.359,255 };
    float  大武器箱颜色[4] = { 1,0.847,0.359,255 };
    float  旅行包颜色[4] = { 1,0.847,0.359,255 };
    float  鸟窝颜色[4] = { 1,0.847,0.359,255 };
    float  弹药箱颜色[4] = { 1,0.847,0.359,255 };
    float  高级旅行箱颜色[4] = { 1,0.847,0.359,255 };
    float  工具柜颜色[4] = { 1,0.847,0.359,255 };
    float  服务器颜色[4] = { 1,0.847,0.359,255 };
    float  手提箱颜色[4] = { 1,0.847,0.359,255 };
    float  医疗物资堆颜色[4] = { 1,0.847,0.359,255 };
    float  航空储物箱颜色[4] = { 1,0.847,0.359,255 };
    float  藏匿物颜色[4] = { 1,0.847,0.359,255 };
    float  野外物资箱颜色[4] = { 1,0.847,0.359,255 };
    float  小保险箱颜色[4] = { 1,0.847,0.359,255 };
    float  登山包颜色[4] = { 1,0.847,0.359,255 };
    float  高级储物箱颜色[4] = { 1,0.847,0.359,255 };

    bool 容器全选 = true;


    bool 容器图片 = true;
    bool 容器名称 = true;
    bool 容器距离 = true;
    bool 容器忽略开启;
    bool 容器内物品 = true;
    bool 容器内列表式呈现 = true;
    bool 容器内绘制式呈现 = false;

    float 容器内价格过滤 = 0;
    float 容器内显示距离 = 30;
    float 容器显示距离 = 50;
    float 容器文本大小 = 14;
    float 容器内列表大小比例 = 1.0f;
    float 容器内列表左边 = 1100;
    float 容器内列表顶边 = 100;

    float 已开容器颜色[4] = { 1,1,0.359,255 };

    bool 绘制雷达 = true;
    bool 绘制人机雷达;
    bool 绘制老大雷达 = true;
    float 雷达左边 = 800;
    float 雷达顶边 = 800;

    bool 绘制大地图雷达 = true;
    bool 绘制大地图人机雷达; // 保留配置兼容；大地图固定不绘制人机
    bool 绘制大地图老大雷达 = true;
    bool 大地图雷达屏蔽绘制 = true;
    bool 显示自己 = true;
    bool 大地图显示迷雾玩家 = true; // 超距/无实时坐标的玩家保留最后已知位置并叠加 "?"；关闭则隐藏
    float 大地图雷达字体大小 = 16;
    float 大地图雷达圆点大小 = 10;

    bool 密码显示 = true;
    bool 撤离点显示;
    bool 拉闸点显示;

    float 密码锁颜色[4] = { 1,0.847,0.359,255 };
    float 拉闸点颜色[4] = { 0.17102,0.78836,0.367001,255 };
    float 撤离点颜色[4] = { 0.17102,0.78836,0.367001,255 };

    bool 屏蔽距离;
    bool 屏蔽队伍;
    bool 屏蔽英雄 = true;
    bool 屏蔽名称 = true;
    bool 屏蔽头甲;
    bool 屏蔽手持;
    bool 屏蔽人机;
    bool 屏蔽老大;
    bool 屏蔽高价值物资表;
    
    float 完整信息距离 = 100;

    char IP[24] = "192.168.2.188"; // Kmbox的IP地址
    char Port[10] = "88888"; // Kmbox的端口号
    char UUID[32] = "888888"; // Kmbox的UUID
    char 波特率[32] = "115200";
    bool 自动连接Net;
    bool 自动连接bpro;
    float Bpro延迟 = 1;

    bool 在线模型;
    bool 离线模型;
    bool 离线模型自动加载;
    bool 离线模型手动加载;
    bool 模拟压枪;
    bool 调试计时;

    bool 武器配置一 = true;

    float 压枪X轴力度 = 0;
    float 压枪Y轴力度 = 0;

    float 第二阶段延迟 = 50;
    float 第二阶段X轴力度 = 0;
    float 第二阶段Y轴力度 = 0;

    int 菜单按键 = 36;
    int 退出按键 = 35;
    int 战斗按键 = 192;


    bool 国际服;
    bool 台服;
    bool 融合器模式;
    bool 垂直同步 = true;

    float 信息显示左边 = -1; // 小于0：自动贴右上角
    float 信息显示顶边 = 60;
    float 信息字体大小 = 14;

    float 字体描边粗细 = 1;
    float 字体描边颜色[4] = { 0.078,0.078,0.078,1 };
    bool 自定义字体;
    int 字体序号 = 0;

    bool 调试模式;
    bool 大战场 = false;
    bool 靶场 = false;
    bool 已加密;

    bool 显示准星;

    float 准星x;
    float 准星y;

    bool 白色主题 = false;
    bool 显示菜单 = true;
    bool 战斗模式 = true;
    bool 是否对局 = false;
    int 场景 = 0; // 0未知 1大厅 2靶场 3对局 (依本地 Pawn 类名)
    SafeString 当前地图;
    std::string 当前模型 = "";

    int 剩余真人 = 0;

    武器配置 武器;

    bool 网页雷达;
    float 雷达传输延迟 = 30;
    int COM = 0;
    char 网页雷达IP[24] = "171.115.220.52"; // Kmbox的IP地址
    char 网页雷达端口[10] = "9000"; // Kmbox的端口号
};


struct Offset {
    uint64_t Uworld = 0;//48 8b 1d ?? ?? ?? ?? eb 2f
    uint64_t Matrix = 0;
    uint64_t GFName = 0;////48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 C6
    uint64_t XorKey = 0;////48 8D 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 48 8B F0 C6

    uint64_t GameInstance = 0;// OwningGameInstance;
    uint64_t LocalPlayers = 0;//struct TArray<struct ULocalPlayer*> LocalPlayers;
    uint64_t UPlayer = 0;
    uint64_t PlayerController = 0;//struct APlayerController* PlayerController;
    uint64_t APlayerCameraManager = 0;//struct APlayerCameraManager* PlayerCameraManager;
    uint64_t CameraCachePrivate = 0;
    uint64_t ViewTarget = 0;
    uint64_t APawn = 0;//struct APawn* AcknowledgedPawn;
    uint64_t ULevelArray = 0;
    uint64_t ULevelArray_Count = 0;
    uint64_t ULevel = 0;//struct ULevel* PersistentLevel;
    uint64_t GameState = 0;//AGameStateBase* GameState;
    uint64_t GameState2 = 0;
    uint64_t MapConfig = 0;//struct FMapConfig MapConfig;
    uint64_t PlayerCount = 0;//struct TArray<struct APlayerState*> PlayerArray; // 0x3a0(0x10)

    uint64_t WorldArray = 0;
    uint64_t WorldArray_Count = 0;
    uint64_t NetDriver = 0;//struct UNetDriver* NetDriver; // 0x40(0x08)
    uint64_t NetDriverArray = 0;
    uint64_t NetDriverArray_Count = 0;
    uint64_t NetDriverArray2 = 0;
    uint64_t NetDriverArray2_Count = 0;
    uint64_t FName = 0;
    uint64_t RootComponent = 0;//RootComponent
    uint64_t RelativeLocation = 0;//RelativeLocation
    uint64_t RelativeRotation = 0;//RelativeRotation
    uint64_t BlackBoard = 0;//struct UGPBlackboardComponent* BlackBoard;
    uint64_t bIsZooming = 0;
    uint64_t bIsFiring = 0;

    uint64_t CurrentWeapon = 0;//struct AWeaponBase* CurrentWeapon;
    uint64_t CurrentModularWeaponDesc = 0;//WeaponBase -> CurrentModularWeaponDesc
    uint64_t ModularWeaponDescPoorItemId = 0;//GPModularWeaponDesc -> ModularWeaponInfo.PoorItemId
    uint64_t WeaponPartNodes = 0;//WeaponBase -> ModularReplicateInfo.WeaponPartNodes (TArray data)
    uint64_t CachedAttributeSetFireMode = 0;
    uint64_t FiringMode = 0;
    uint64_t CachedAttributeSetWeaponAmmo = 0;
    uint64_t WeaponAmmoCount = 0;
    uint64_t WeaponID = 0;//uint64_t WeaponID;
    uint64_t WeaponGUID = 0;
    uint64_t UWeaponDataComponentFiring = 0;////struct ADFMWeapon : AWeaponBase 最后一个+0x20
    uint64_t UGPWeaponFireRecoilBase = 0;
    uint64_t UGPWeaponFuncComponentFiring = 0;
    uint64_t UGPWeaponFireModeBase = 0;
    uint64_t UGPWeaponFireModeParamsBase = 0;
    uint64_t BulletBaseParam = 0;//InitSpeed =0x24; //InitSpeed
    uint64_t LastOwnerUin = 0;
    uint64_t Controller = 0;//struct AController* Controller;
    uint64_t ServerConnection = 0;
    uint64_t ComponentVelocity = 0;//struct FVector ComponentVelocity;
    uint64_t CharacterEquip = 0;//struct UCharacterEquipComponent* CharacterEquipComponentCache;
    uint64_t EquipedArmorInfoArray = 0;//struct TArray<struct FArmorInfo> EquipedArmorInfoArray;
    uint64_t EquipedArmorInfoArray_Count = 0;
    uint64_t ArmorHP = 0; //float ArmorHP;
    uint64_t ArmorLevel = 0;//int32_t ArmorLevel;
    uint64_t APlayerState = 0;//struct APlayerState* PlayerState;
    uint64_t bFinishGame = 0;
    uint64_t bIsPlayerAI = 0; // GPPlayerState -> bIsPlayerAI (0x520); 0 = not available
    uint64_t camp = 0;
    uint64_t TeamId = 0;
    uint64_t PlayerNamePrivate = 0;
    uint64_t HeroID = 0;//int64_t HeroID;

    uint64_t HealthComp = 0;//struct UGPHealthDataComponent* HealthComp;
    uint64_t GPAttributeSetHealth = 0;//struct UGPAttributeSetHealth* HealthSet;
    uint64_t Health = 0;//struct FGPGameplayAttributeData Health; float BaseValue;
    uint64_t MaxHealth = 0;//struct FGPGameplayAttributeData MaxHealth; float BaseValue;

    uint64_t LootingBox = 0;//struct AInventoryPickup_DeadBody* LootingBox;
    uint64_t RepItemArray = 0;//struct FItemArray RepItemArray;
    uint64_t Items = 0;// struct TArray<struct FInventoryItemInfo> Items;

    uint64_t ImpendingDeathHealth = 0;//struct FGPGameplayAttributeData ImpendingDeathHealth; float BaseValue;
    uint64_t IsAlive = 0;//struct FGPGameplayAttributeData IsAlive;

    uint64_t USkeletalMeshComponent = 0;//struct USkeletalMeshComponent* Mesh;
    uint64_t CharacterMovement = 0;//class UCharacterMovementComponent*       CharacterMovement;
    uint64_t Velocity = 0;
    uint64_t BoneArray = 0;
    uint64_t FActor = 0;
    uint64_t LastRenderTimeOnScreen = 0;
    uint64_t LastSubmitTime = 0;

    uint64_t AICharacterTags = 0;//CharacterTags
    uint64_t FDFMCommonItemRow = 0;//struct AInventoryPickup : APickupBase  char pad_CF*[0x10];
    uint64_t Name = 0;
    uint64_t GameItemType = 0;//int32_t GameItemType;
    uint64_t Quality = 0;//int32_t Quality;
    uint64_t Length = 0;//int32_t Length;
    uint64_t Width = 0;//int32_t Width;
    uint64_t InitialGuidePrice = 0;//int32_t InitialGuidePrice;
    uint64_t bHasOpened = 0;//char bHasOpened : 0;
    uint64_t CurrentLootingPlayers = 0;// TArray<uint64_t>                         CurrentLootingPlayers; 
    uint64_t boxId = 0;//uint32_t boxId;

    uint64_t PwdSum = 0;             // Interactor_CodedLock -> PwdSum (SDK1206: 0x1200)
    uint64_t Password = 0;           // Interactor_Oscilloscope -> Password (SDK1206: 0x12EC，电脑密码)

    // --- SDK1206 容器/盒子/撤离点/密码门/电脑密码 扩展偏移 ---
    uint64_t PwdDigitsNum = 0;       // Interactor_CodedLock -> PwdDigitsNum (0x11C0)
    uint64_t PassWordCorrectType = 0;// Interactor_CodedLock -> PassWordCorrectType (0x1450)
    uint64_t bIsEmpty = 0;           // InventoryPickup_Container -> bIsEmpty (0x2628)
    uint64_t bLooted = 0;            // InventoryPickup_DeadBody -> bLooted (0x2A28)
    uint64_t PlayerExitId = 0;       // PlayerExitBase -> PlayerExitId (0x978)
    uint64_t bIsTriggerActive = 0;   // PlayerExitBase -> bIsTriggerActive (0xBA8)
    uint64_t bExitActive = 0;        // PlayerExitBase -> bExitActive (0xC88)
    uint64_t ExitTriggerType = 0;    // Interactor_ExitTrigger -> TriggerType (0x10A0)
    uint64_t ExitCountDownState = 0; // Interactor_ExitTrigger -> CountDownState (0x12D8)
    uint64_t EvacAreaSceneRoot = 0;  // EvacAreaBase -> SceneRoot (0x3C8)
    uint64_t MorseCodePassword = 0;  // InteractorOptHackPCMorseCodeExecuteComponent -> Password (0x178，SDK未导出，按ClassSize推断)
    uint64_t GeneratePasswordVerify = 0; // InteractorGeneratePasswordComponent -> VerifyPassword (0x108)
    uint64_t DustbinBoxID = 0;       // Interactor_SingleItemContainer -> DustbinBoxID (0x1238)
    uint64_t SafeBoxId = 0;          // Interactor_SingleItemContainer -> SafeBoxId (0x127C)
    uint64_t CachedOpenBox = 0;      // Interactor_SingleItemContainer -> CachedOpenBox (0x1268)
    uint64_t bFinished = 0;          // Interactor_SingleItemContainer -> bFinished (0x1298)

    uint64_t FInventoryItemInfo = 0;
    uint64_t FFDFMCommonItemRow = 0;
    uint64_t DeadBodyBoxInfo = 0;//struct FDeadBodyBoxInfo DeadBodyBoxInfo;
    uint64_t DeadBodyPlayerName = 0;//InventoryPickup_DeadBody -> PlayerName_Buffer (FString, 0x28C8)
    uint64_t DeadBodyIsAI = 0;      //InventoryPickup_DeadBody -> bIsAI (0x2A12)
    uint64_t DeadBodyOwner = 0;     //InventoryPickup_DeadBody -> LootingCharacterOwner (0x2A18)


    uintptr_t MyHUD = 0;
    uintptr_t HUDarray = 0;
    uintptr_t ChildControllers = 0;
    uintptr_t View = 0;

    uintptr_t preShouldDrawOffset = 0;
    uintptr_t MapinfoOffset = 0;//MarkSoundEvent + 0x8
    uintptr_t CurrentScaleOffset = 0;

    uintptr_t FiringAnimOff = 0;
    uintptr_t FireRecoil = 0; // WeaponFireRecoilDFM object pointer (resolved in Character::GetBulletSpeed)
    uintptr_t FireShakeComponent = 0; // WeaponBase -> WeaponFuncComponentFireShake (0xBD0)
    uintptr_t FireShakeRecoil = 0; // WeaponFuncComponentFireShake -> WeaponFireRecoilDFM (0x978)
    uintptr_t FireRecoilTargetRotation = 0; // WeaponFireRecoilDFM -> TargetRotation Vector2D{X=Yaw,Y=Pitch} (0x1C40)

    // Previously hard-coded in Read.cpp / Update.cpp; centralized here so a
    // game update only needs to touch the offset table.
    uintptr_t HudManager = 0x4A8;             // BaseHUD -> HudManager
    uintptr_t HudEntity = 0x130;              // HudManager -> HudEntity
    uintptr_t HudEntityData = 0x28;           // HudEntity -> TMap data
    uintptr_t HudEntityCount = 0x30;          // HudEntity -> TMap count
    uintptr_t HudView = 0x228;                // HudController -> View
    uintptr_t MapWorldCenter = 0x524;         // DFMapBaseHUDView -> WorldCenter
    uintptr_t MapWorldExtent = 0x530;         // DFMapBaseHUDView -> WorldExtent
    uintptr_t MapBigScale = 0x5B0;            // DFBigMapHUDView -> CurrentScale
    uintptr_t MapPlayerUV = 0x5B4;            // DFMapBaseHUDView -> self UV
    uintptr_t OptExecuteComponents = 0x1128;  // InteractorBaseProxy -> OptExecuteComponents
    uintptr_t BlueprintCreatedComponents = 0x280; // Actor -> BlueprintCreatedComponents
    uintptr_t CharacterMovementLastUpdate = 0x2A0; // CharacterMovement -> EncTransform/LastUpdateLocation
    uintptr_t CharacterMovementLocation = 0x1D0;   // CharacterMovement -> LastUpdateLocation
};
