#pragma once
#include "../struct.h"
#include <unordered_map>
extern std::unordered_map<uint64_t, float> playerConditionTimer;

// Draw 是本地叠加层：读取旧 GData 快照与统一相机视图，在 ImGui 前台列表上绘制
// ESP、小地图、大地图和战术面板。它不访问游戏内存，也不负责 Radar/ 的网页外发。
void Draw();

// 世界切换时清空大地图玩家的最后有效位置缓存，
// 防止复用的 Actor 地址把上一局的“幽灵标记”带到新对局。
void BigMapResetPlayerCache();

// 角度与四元数辅助函数只做数学转换，不持有任何绘制状态。
inline float ToRadians(float degrees) {
    return degrees * 3.1415926535f / 180.0f;
}
inline FVector RotateVectorByQuaternion(const FVector& vertex, const FQuat& rotation)
{
    FQuat vertexQuat(vertex.X, vertex.Y, vertex.Z, 0.0f);
    FQuat rotationConjugate = rotation.getConjugate();
    FQuat transformedQuat = rotation * vertexQuat * rotationConjugate;
    return FVector(transformedQuat.X, transformedQuat.Y, transformedQuat.Z);
}
inline int 三角骨骼连线表[][2]
{
    {0, 1},//头	锁骨
    {1, 2}, //锁骨	胸口
    {2, 3}, //胸口	腹部
    {3, 4},//腹部	裆

    {1, 5},//锁骨	右肩膀
    {5, 6}, //右肩膀	右手肘
    {6,7}, //右手肘	右腱子
    {7, 8}, //右腱子	右手腕

    {1, 9}, //锁骨左	左肩膀
    {9,10}, //左肩膀	左手肘
    {10, 11}, //左手肘	左腱子
    {11, 12},//左腱子	左手腕

    {4, 13},//鸡巴	右屁股
    {13, 14},//右屁股	右膝盖
    {14, 15},//右膝盖	右脚跟

    {4, 16},//鸡巴	左屁股
    {16, 17},//左屁股	左膝盖
    {17, 18},//左膝盖	左脚跟
};
