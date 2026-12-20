#pragma once
#include "../ImguiBase/imguibase.h"
#include "../KmBox/Net/kmboxNet.h"
#include "../KmBox/Bpro/KmBox.h"
#include "../Function/Function.h"
#include "../Update/Update.h"
#include <atomic>
#include <shared_mutex>

void Move(int x, int y);
void AimThread();
void LeftClick2();
void LeftUP2();

// 目标发布锁：Draw 线程写，AimThread 读快照。目标对象包含 vector/string，必须加锁。
extern std::shared_mutex TargetLock;
extern Character 目标玩家;
extern Character 扳机目标玩家;

extern bool 左键已按下;
extern std::atomic_bool 锁定;
extern std::atomic_bool 扳机锁定;
extern bool 已经有过磁性目标;

// 由 Draw 线程发布当前实际准星屏幕坐标（相机 + 后坐力偏移）。
void SetActualCrosshair(float x, float y);
// 计算子弹飞行时间
// 参数：距离Distance、子弹初速度bulletSpeed
// 返回：飞行时间
inline double calculateBulletFlightTime(double Distance, double bulletSpeed) {
    return Distance / bulletSpeed; // 飞行时间 = 距离 / 速度
}

// 计算子弹下坠
// 参数：飞行时间flightTime
// 返回：子弹下坠高度
inline double calculateBulletDrop(double flightTime) {
    return flightTime * flightTime * 450 / 2; // 下坠高度 = 0.5 * 重力加速度 * (飞行时间)^2
}

// 计算两个三维坐标之间的距离
// 参数：坐标A、坐标B
// 返回：两点之间的距离
inline double calculateDistance3D(FVector A, FVector B) {
    double dx = A.X - B.X;
    double dy = A.Y - B.Y;
    double dz = A.Z - B.Z;
    return sqrt(dx * dx + dy * dy + dz * dz); // 勾股定理计算距离
}

// 预判计算函数
// 参数：
// enemy: 敌人坐标
// self: 自身坐标
// enemySpeedOffset: 敌人速度偏移
// speed: 子弹速度
// 返回：预判后的坐标

inline FVector predictTarget(FVector enemy, FVector self, FVector enemySpeedOffset, double speed) {
    const double allowedError = 0.01; // 允许的误差范围
    FVector realCoordinate = enemy; // 真实坐标（初始值为敌人坐标）
    FVector aimCoordinate = realCoordinate; // 瞄准坐标
    double totalDistance, flightTime; // 总距离和飞行时间
    double weaponDrop = 0; // 武器下坠（默认设置为 0，可根据武器特性调整）
    int iterationCount = 0; // 迭代计数

    // 计算初始的预判值
    totalDistance = calculateDistance3D(aimCoordinate, self); // 计算自身到目标的总距离
    flightTime = calculateBulletFlightTime(totalDistance, speed); // 计算子弹飞行时间

    // 根据敌人速度偏移和飞行时间预测目标位置
    realCoordinate.X = enemy.X + enemySpeedOffset.X * flightTime;
    realCoordinate.Y = enemy.Y + enemySpeedOffset.Y * flightTime;
    if (totalDistance > weaponDrop) {
        // 如果距离大于武器下坠范围，计算下坠高度
        realCoordinate.Z = enemy.Z + enemySpeedOffset.Z * flightTime +
            calculateBulletDrop(flightTime * (totalDistance - weaponDrop) / totalDistance);
    }
    else {
        // 否则忽略下坠
        realCoordinate.Z = enemy.Z + enemySpeedOffset.Z * flightTime;
    }

    // 迭代计算，直到误差小于允许范围或超过最大迭代次数
    while (calculateDistance3D(aimCoordinate, realCoordinate) > allowedError) {
        totalDistance = calculateDistance3D(aimCoordinate, self); // 更新总距离
        flightTime = calculateBulletFlightTime(totalDistance, speed); // 更新飞行时间

        // 更新真实坐标
        realCoordinate.X = enemy.X + enemySpeedOffset.X * flightTime;
        realCoordinate.Y = enemy.Y + enemySpeedOffset.Y * flightTime;
        if (totalDistance > weaponDrop) {
            // 计算下坠高度
            realCoordinate.Z = enemy.Z + enemySpeedOffset.Z * flightTime +
                calculateBulletDrop(flightTime * (totalDistance - weaponDrop) / totalDistance);
        }
        else {
            // 忽略下坠
            realCoordinate.Z = enemy.Z + enemySpeedOffset.Z * flightTime;
        }

        iterationCount++; // 迭代计数增加
        if (iterationCount > 8) {
            break; // 超过最大迭代次数，跳出循环
        }
    }

    return realCoordinate; // 返回预判后的坐标
}

float 计算距离到准星(FVector 部位坐标);
void AimBotAPI3(FVector2D MoveXY, float 平滑X, float 平滑Y);
FVector2D GetMoveXY(FVector 自瞄对象坐标, bool 是否压枪, float 压枪强度, float 自瞄强度);
