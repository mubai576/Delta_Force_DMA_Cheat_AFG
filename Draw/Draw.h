#pragma once
#include "../struct.h"
#include <unordered_map>
extern std::unordered_map<uint64_t, float> playerConditionTimer;

void Draw();
// Clears BigMapResolvePlayerPos's last-known-position cache on world change so
// recycled actor addresses cannot show a previous match's ghost marker.
void BigMapResetPlayerCache();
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
