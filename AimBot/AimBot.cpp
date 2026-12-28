#include "AimBot.h"
#include "../Function/Logger.h"
#include "../App/LegacyCameraAccess.h"
#include "../RTModel/RTModel.h"
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <mutex>
#include <shared_mutex>
#include <windows.h>

// AimBot 只在控制线程执行。目标选择与绘制共享的 Character 由 TargetLock 保护；
// 相机通过 App 兼容层读取统一观测数据面，内存读取线程不与本模块直接耦合。

std::shared_mutex TargetLock;
std::atomic_bool 锁定{ false };
std::atomic_bool 扳机锁定{ false };

Character 目标玩家 = Character(0, "");
Character 扳机目标玩家 = Character(0, "");
bool 左键已按下 = false;

namespace {

constexpr int kMaxBones = 19;

// Draw 线程发布实际准星位置，自瞄线程只做原子读取，避免为了两个浮点数持有相机锁。
std::atomic<float> g_actualCrosshairX{ 0.0f };
std::atomic<float> g_actualCrosshairY{ 0.0f };

struct CameraSnapshot {
    FMinimalViewInfo view{};
    FMatrix matrix{};
};

CameraSnapshot SnapshotCameraFrame() {
    // 相机与投影矩阵必须来自同一次统一观测快照，避免跨世界或跨帧拼接。
    CameraSnapshot frame;
    (void)afg::runtime::snapshot_legacy_camera(frame.view, frame.matrix);
    return frame;
}

FMinimalViewInfo SnapshotCamera() {
    return SnapshotCameraFrame().view;
}

struct PlayerSnapshot {
    // 只复制本帧控制逻辑需要的玩家状态，缩短 PlayerLock 的持锁时间。
    bool firing = false;
    float firingMode = 0.0f;
};

PlayerSnapshot SnapshotPlayerState() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return PlayerSnapshot{ GData::LPlayere.bIsFiring, GData::LPlayere.FiringMode };
}

float LastBulletSpeedSnapshot() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LastBulletSpeed;
}

FRotator PlayerRecoilSnapshot() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LPlayere.Recoil;
}

uint64_t LastWeaponIDSnapshot() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LastWeaponID;
}

FVector2D CurrentCrosshairSnapshot() {
    // Draw 线程每帧计算实际准星位置（相机 + 后坐力偏移）。未初始化/异常时退回屏幕中心。
    const float cx = g_actualCrosshairX.load(std::memory_order_relaxed);
    const float cy = g_actualCrosshairY.load(std::memory_order_relaxed);
    if (!std::isfinite(cx) || !std::isfinite(cy) ||
        (std::fabs(cx) < 0.01f && std::fabs(cy) < 0.01f)) {
        return FVector2D{ px, py };
    }
    return FVector2D{ cx, cy };
}

float DistanceToCrosshairWithCamera(
    const FVector& position,
    const CameraSnapshot& camera) {
    FVector2D screen{};
    if (!WorldToScreen2D(position, screen, camera.matrix, camera.view)) {
        return FLT_MAX;
    }
    if (!std::isfinite(screen.X) || !std::isfinite(screen.Y)) {
        return FLT_MAX;
    }
    const FVector2D crosshair = CurrentCrosshairSnapshot();
    const float dx = screen.X - crosshair.X;
    const float dy = screen.Y - crosshair.Y;
    const float distance = std::sqrt(dx * dx + dy * dy);
    return std::isfinite(distance) ? distance : FLT_MAX;
}

struct TargetSnapshot {
    // 值拷贝目标数据，后续筛选与预测就不再依赖共享 Character 的锁生命周期。
    uint64_t Objaddr = 0;
    int BoneCount = 0;
    FVector BonePos[kMaxBones]{};
    FVector Velocity{};
};

TargetSnapshot MakeTargetSnapshot(const Character& src) {
    TargetSnapshot out;
    out.Objaddr = src.Objaddr;
    out.BoneCount = (std::min<int>)(kMaxBones, static_cast<int>(src.BoneID.size()));
    for (int i = 0; i < out.BoneCount; ++i) {
        out.BonePos[i] = src.BonePos[i];
    }
    out.Velocity = src.Velocity;
    return out;
}

TargetSnapshot SnapshotAimTarget() {
    std::shared_lock<std::shared_mutex> lk(TargetLock);
    return MakeTargetSnapshot(目标玩家);
}

TargetSnapshot SnapshotTriggerTarget() {
    std::shared_lock<std::shared_mutex> lk(TargetLock);
    return MakeTargetSnapshot(扳机目标玩家);
}

FVector PredictPosition(const TargetSnapshot& target, FVector Pos, FVector Location, float BulletSpeed, float LeadScale, float ExtraTimeMs) {
    // 使用无锁快照，避免访问 Character 的动态成员。
    // 线性外推：目标未来位置 = 当前位置 + 速度 * 总提前时间
    // 总提前时间 = 子弹飞行时间 * 倍率 + 额外时间(ms)，重力下坠仍按真实飞行时间计算。
    constexpr float kFallbackBulletSpeed = 80000.0f; // cm/s，仅速度链读取失败时兜底
    if (!std::isfinite(BulletSpeed) || BulletSpeed <= 1.0f) BulletSpeed = kFallbackBulletSpeed;
    if (!std::isfinite(LeadScale)) LeadScale = 1.0f;
    LeadScale = std::clamp(LeadScale, 0.0f, 5.0f);
    if (!std::isfinite(ExtraTimeMs)) ExtraTimeMs = 0.0f;
    ExtraTimeMs = std::clamp(ExtraTimeMs, 0.0f, 300.0f);
    const float Distance = Pos.Distance(Location);
    const float FlyTime = Distance / BulletSpeed;
    if (!std::isfinite(FlyTime) || FlyTime < 0.0f || FlyTime > 5.0f) return Pos;
    const float LeadTime = FlyTime * LeadScale + ExtraTimeMs * 0.001f;
    if (!std::isfinite(LeadTime) || LeadTime < 0.0f) return Pos;
    FVector Vel = {
        Pos.X + target.Velocity.X * LeadTime,
        Pos.Y + target.Velocity.Y * LeadTime,
        Pos.Z + (target.Velocity.Z * LeadTime) + (230.f * FlyTime * FlyTime)
    };
    if (!std::isfinite(Vel.X) || !std::isfinite(Vel.Y) || !std::isfinite(Vel.Z)) return Pos;
    return Vel;
}

struct BoneLock {
    // 同一目标沿用已选部位，减少帧间在头/胸之间切换；目标地址变化立即解除锁定。
    uint64_t targetAddr = 0;
    int bone = -1;

    void Sync(uint64_t addr) {
        if (addr != targetAddr) {
            targetAddr = addr;
            bone = -1;
        }
    }

    void Reset() {
        targetAddr = 0;
        bone = -1;
    }
};

bool IsValidBone(const TargetSnapshot& target, int bone) {
    return bone >= 0 && bone < target.BoneCount && bone < kMaxBones;
}

bool IsBoneVisible(const TargetSnapshot& target, int bone) {
    return IsValidBone(target, bone) && RTModel::GetBoneVis(target.Objaddr, bone);
}

int PickFirstVisible(const TargetSnapshot& target, const bool* hitbox) {
    if (!target.Objaddr) return -1;
    for (int d = 0; d < target.BoneCount && d < kMaxBones; ++d) {
        if (hitbox && !hitbox[d]) continue;
        if (RTModel::GetBoneVis(target.Objaddr, d)) return d;
    }
    return -1;
}

int PickNearestVisible(
    const TargetSnapshot& target,
    const bool* hitbox,
    const CameraSnapshot& camera) {
    if (!target.Objaddr) return -1;
    int best = -1;
    float bestDist = FLT_MAX;
    for (int d = 0; d < target.BoneCount && d < kMaxBones; ++d) {
        if (hitbox && !hitbox[d]) continue;
        if (!RTModel::GetBoneVis(target.Objaddr, d)) continue;
        const float dist = DistanceToCrosshairWithCamera(
            target.BonePos[d],
            camera);
        if (dist < bestDist) {
            bestDist = dist;
            best = d;
        }
    }
    return best;
}

int MapPriorityBone(int part) {
    switch (part) {
    case 0: return 0;   // 头
    case 1: return 2;   // 胸
    case 2: return 4;   // 裆
    case 3: return 14;  // 膝盖
    default: return -1;
    }
}

int SelectAimBone(
    const TargetSnapshot& target,
    const 武器配置& cfg,
    bool firing,
    bool forceHead,
    BoneLock& lock,
    const CameraSnapshot& camera) {
    // 先尝试沿用锁定的部位；只有它消失或不可见时才按当前配置重新筛选，
    // 重新筛选的结果交给调用方写回 BoneLock。
    int selected = -1;

    if (cfg.命中框逻辑 == 0) {
        selected = PickFirstVisible(target, cfg.hitbox);
    }
    else if (cfg.命中框逻辑 == 1) {
        if (!firing) {
            selected = PickNearestVisible(target, cfg.hitbox2, camera);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            // 锁定部位不可见，或开火时尚未建立锁定（lock.bone == -1）→ 重新选择
            selected = PickNearestVisible(target, cfg.hitbox2, camera);
            lock.bone = selected;
        }
    }
    else if (cfg.命中框逻辑 == 2) {
        const int preferred = MapPriorityBone(cfg.自瞄部位);
        if (IsBoneVisible(target, preferred)) {
            selected = preferred;
            lock.bone = selected;
        }
        else if (!firing) {
            selected = PickNearestVisible(target, nullptr, camera);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            selected = PickNearestVisible(target, nullptr, camera);
            lock.bone = selected;
        }
    }

    if (selected < 0 || !IsValidBone(target, selected)) return -1;
    if (forceHead && target.BoneCount > 0) selected = 0;
    return selected;
}

float TriggerToleranceDivisor(int bone) {
    if (bone == 0) return 7.5f;
    if (bone == 2 || bone == 3 || bone == 4) return 5.0f;
    return 11.0f;
}

int SelectTriggerBone(
    const TargetSnapshot& target,
    const 武器配置& cfg,
    bool firing,
    bool triggerLockedBefore,
    bool forceHead,
    BoneLock& lock,
    const CameraSnapshot& camera) {
    // 扳机使用独立的命中框与容差规则，不复用自瞄部位状态，
    // 因而自瞄关闭时扳机仍可独立工作。
    int selected = -1;

    if (cfg.扳机命中框逻辑 == 0) {
        selected = PickFirstVisible(target, cfg.扳机hitbox);
    }
    else if (cfg.扳机命中框逻辑 == 1) {
        if (!firing && !triggerLockedBefore) {
            selected = PickNearestVisible(target, cfg.扳机hitbox2, camera);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            // 不可见或开火时尚未建立锁定（lock.bone == -1）→ 用与初次选择相同的 hitbox2 重选
            selected = PickNearestVisible(target, cfg.扳机hitbox2, camera);
            lock.bone = selected;
        }
    }
    else if (cfg.扳机命中框逻辑 == 2) {
        const int preferred = MapPriorityBone(cfg.扳机部位);
        if (IsBoneVisible(target, preferred)) {
            selected = preferred;
            lock.bone = selected;
        }
        else if (!firing) {
            selected = PickNearestVisible(target, nullptr, camera);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            selected = PickNearestVisible(target, nullptr, camera);
            lock.bone = selected;
        }
    }

    if (selected < 0 || !IsValidBone(target, selected)) return -1;
    if (forceHead && target.BoneCount > 0) selected = 0;
    return selected;
}

int SafeRoundToInt(float value) {
    if (!std::isfinite(value)) return 0;
    const double clamped = std::clamp(static_cast<double>(value), -1000000.0, 1000000.0);
    return static_cast<int>(std::lround(clamped));
}

// ---------------------------------------------------------------------------
// 输入输出层
// ---------------------------------------------------------------------------

std::mutex g_inputLock;
std::chrono::steady_clock::time_point g_lastMoveTime{};

enum class MouseBackend {
    Local,
    KmBoxNet,
    KmBoxBPro,
};

MouseBackend CurrentBackend() {
    if (KmBoxNet状态) return MouseBackend::KmBoxNet;
    if (KmBoxBPro状态) return MouseBackend::KmBoxBPro;
    return MouseBackend::Local;
}

// 返回 true 表示移动确实已提交；false 表示被节流/发送失败（调用方应保留余数与门控状态）。
bool MoveInternal(int x, int y) {
    // 所有后端共用一把输入锁，防止自瞄与后坐力补偿同时操作同一相对位移。
    if (x == 0 && y == 0) return false;

    std::lock_guard<std::mutex> lk(g_inputLock);

    if (KmBoxNet状态) {
        // kmNet_mouse_move 参数是 short，先夹紧避免大位移溢出成反向移动。
        const int sx = std::clamp(x, static_cast<int>(SHRT_MIN), static_cast<int>(SHRT_MAX));
        const int sy = std::clamp(y, static_cast<int>(SHRT_MIN), static_cast<int>(SHRT_MAX));
        return kmNet_mouse_move(static_cast<short>(sx), static_cast<short>(sy)) == 0;
    }

    if (KmBoxBPro状态) {
        const auto now = std::chrono::steady_clock::now();
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_lastMoveTime).count();
        float delay = 开关.Bpro延迟;
        if (!std::isfinite(delay) || delay < 0.0f) delay = 0.0f;
        if (static_cast<double>(elapsed) < static_cast<double>(delay)) {
            return false;
        }
        g_lastMoveTime = now;
        KmBox::Move(x, y);
        return true;
    }

    INPUT in = {};
    in.type = INPUT_MOUSE;
    in.mi.dx = x;
    in.mi.dy = y;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    return SendInput(1, &in, sizeof(INPUT)) != 0;
}

struct LeftButtonState {
    bool down = false;
    MouseBackend backend = MouseBackend::Local;
    std::chrono::steady_clock::time_point pressedAt{};
};

LeftButtonState g_leftButton;

bool SendLeftEvent(MouseBackend backend, bool down) {
    std::lock_guard<std::mutex> lk(g_inputLock);

    switch (backend) {
    case MouseBackend::KmBoxNet:
        return kmNet_mouse_left(down ? 1 : 0) == 0;

    case MouseBackend::KmBoxBPro: {
        char cmd[32] = { 0 };
        sprintf_s(cmd, "km.left(%d)\r\n", down ? 1 : 0);
        return KmBox::write(cmd) > 0;
    }

    case MouseBackend::Local:
    default: {
        INPUT ev = {};
        ev.type = INPUT_MOUSE;
        ev.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP;
        return SendInput(1, &ev, sizeof(INPUT)) != 0;
    }
    }
}

bool PressLeft() {
    if (g_leftButton.down) return true;

    const MouseBackend backend = CurrentBackend();
    if (!SendLeftEvent(backend, true)) return false;

    g_leftButton.down = true;
    g_leftButton.backend = backend;
    g_leftButton.pressedAt = std::chrono::steady_clock::now();
    左键已按下 = true;
    return true;
}

bool ReleaseLeft() {
    if (!g_leftButton.down) {
        左键已按下 = false;
        return true;
    }

    // 使用按下时记录的后端释放，避免中途切换 KmBox 配置导致原设备左键卡住。
    if (!SendLeftEvent(g_leftButton.backend, false)) {
        return false;
    }

    g_leftButton.down = false;
    左键已按下 = false;
    return true;
}

struct LeftButtonGuard {
    ~LeftButtonGuard() {
        if (g_leftButton.down) {
            ReleaseLeft();
        }
    }
};

// ---------------------------------------------------------------------------
// 瞄准输出（按通道保存门控/余数状态）
// ---------------------------------------------------------------------------

struct AimOutputState {
    float remainX = 0.0f;
    float remainY = 0.0f;
    FRotator lastCamRot{};
    FRotator lastRecoil{};
    bool haveLastCam = false;
    std::chrono::steady_clock::time_point lastSend{};
};

AimOutputState g_aimOutputState;
AimOutputState g_triggerOutputState;

float WrappedAngleDelta(float a, float b) {
    float d = std::fmod(a - b + 540.0f, 360.0f);
    if (d < 0.0f) d += 360.0f;
    return d - 180.0f;
}

void AimBotAPI3WithState(
    AimOutputState& state,
    FVector2D MoveXY,
    float 平滑X,
    float 平滑Y,
    const FMinimalViewInfo& camNow) {
    // 积分数值保存在按通道隔离的状态中。输入未真正提交时保留余数和门控，
    // 避免 KmBox 节流或发送失败造成瞄准量永久丢失。
    if (!std::isfinite(MoveXY.X) || !std::isfinite(MoveXY.Y) ||
        !std::isfinite(平滑X) || !std::isfinite(平滑Y) ||
        平滑X < 0.0f || 平滑Y < 0.0f) {
        state.remainX = state.remainY = 0.0f;
        return;
    }

    const float length = std::sqrt(MoveXY.X * MoveXY.X + MoveXY.Y * MoveXY.Y);
    if (!(length > 0.0f) || !std::isfinite(length)) {
        state.remainX = state.remainY = 0.0f;
        return;
    }

    // 平滑值表示每个轴单次修正的像素上限（沿用现有移动接口的参数语义）：
    // - 两轴都使用完整配置值，不再只把 X 除以 2；
    // - 逐轴 clamp 而不是对归一化方向乘不同系数，避免 X/Y 不同平滑时路径偏向；
    // - 负值/非法值不会造成反向移动。
    const float smoothX = (std::max)(0.0f, 平滑X);
    const float smoothY = (std::max)(0.0f, 平滑Y);
    const float stepX = std::clamp(MoveXY.X, -smoothX, smoothX);
    const float stepY = std::clamp(MoveXY.Y, -smoothY, smoothY);
    const float rawTotalX = state.remainX + stepX;
    const float rawTotalY = state.remainY + stepY;
    if (!std::isfinite(rawTotalX) || !std::isfinite(rawTotalY)) {
        state.remainX = state.remainY = 0.0f;
        return;
    }

    // 限制在安全范围，避免 lround 溢出；正常瞄准不会接近这个上限。
    const float totalX = std::clamp(rawTotalX, -1000000.0f, 1000000.0f);
    const float totalY = std::clamp(rawTotalY, -1000000.0f, 1000000.0f);
    const int sendX = static_cast<int>(std::lround(totalX));
    const int sendY = static_cast<int>(std::lround(totalY));
    const float newRemainX = totalX - static_cast<float>(sendX);
    const float newRemainY = totalY - static_cast<float>(sendY);

    if (sendX == 0 && sendY == 0) {
        // 还没有形成整像素位移：只累计余数，不占用相机帧门控。
        state.remainX = newRemainX;
        state.remainY = newRemainY;
        return;
    }

    // 相机/后坐力以离散帧更新。只有游戏处理完上一帧（角度或后坐力变化）后才允许下一次修正，
    // 避免单个游戏帧内重复叠加导致过冲；40ms 作为异常情况下的兜底。
    const FRotator recoilNow = PlayerRecoilSnapshot();
    const auto now = std::chrono::steady_clock::now();
    const bool camChanged = !state.haveLastCam ||
        std::fabs(WrappedAngleDelta(camNow.Rotation.Yaw, state.lastCamRot.Yaw)) > 0.02f ||
        std::fabs(camNow.Rotation.Pitch - state.lastCamRot.Pitch) > 0.02f ||
        std::fabs(WrappedAngleDelta(recoilNow.Yaw, state.lastRecoil.Yaw)) > 0.005f ||
        std::fabs(recoilNow.Pitch - state.lastRecoil.Pitch) > 0.005f;
    if (!camChanged && now - state.lastSend < std::chrono::milliseconds(40)) {
        return;
    }

    // 只有实际成功提交移动后才消费余数和门控状态；BPro 节流或输入提交失败时下一轮重试。
    if (!MoveInternal(sendX, sendY)) {
        return;
    }

    state.remainX = newRemainX;
    state.remainY = newRemainY;
    state.lastCamRot = camNow.Rotation;
    state.lastRecoil = recoilNow;
    state.haveLastCam = true;
    state.lastSend = now;
}

} // namespace

void SetActualCrosshair(float x, float y) {
    // 发布端只写两个独立原子值；单个值短暂不同步比持锁阻塞绘制更可接受，
    // 读取端会拒绝非有限和明显未初始化坐标。
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    g_actualCrosshairX.store(x, std::memory_order_relaxed);
    g_actualCrosshairY.store(y, std::memory_order_relaxed);
}

void Move(int x, int y) {
    (void)MoveInternal(x, y);
}

float 计算距离到准星(FVector 部位坐标) {
    return DistanceToCrosshairWithCamera(部位坐标, SnapshotCameraFrame());
}

static FVector2D GetMoveXYWithCamera(
    FVector 自瞄对象坐标,
    bool 是否压枪,
    float 压枪强度,
    float 自瞄强度,
    const FMinimalViewInfo& camSnap) {
    if (!std::isfinite(自瞄强度) || 自瞄强度 <= 0.0001f) return FVector2D{ 0.0f, 0.0f };
    if (!std::isfinite(压枪强度)) 压枪强度 = 0.0f;
    压枪强度 = (std::max)(0.0f, 压枪强度);
    if (!std::isfinite(自瞄对象坐标.X) || !std::isfinite(自瞄对象坐标.Y) ||
        !std::isfinite(自瞄对象坐标.Z)) {
        return FVector2D{ 0.0f, 0.0f };
    }

    const float screenX = GameCamera.ScreenSize.X;
    if (!(screenX > 0.0f)) return FVector2D{ 0.0f, 0.0f };

    const FVector 相机位置 = camSnap.Location;
    FRotator 相机旋转 = camSnap.Rotation;
    if (!std::isfinite(camSnap.FOV) || camSnap.FOV <= 0.001f) return FVector2D{ 0.0f, 0.0f };

    // 如需进行弹道补偿，调整旋转：Yaw/Pitch 都使用同一个补偿强度缩放
    if (是否压枪) {
        const FRotator recoil = PlayerRecoilSnapshot();
        相机旋转.Yaw += recoil.Yaw * 压枪强度;
        相机旋转.Pitch += recoil.Pitch * 压枪强度;
    }

    const FVector toTarget = 自瞄对象坐标 - 相机位置;
    if (!std::isfinite(toTarget.X) || !std::isfinite(toTarget.Y) ||
        !std::isfinite(toTarget.Z) || toTarget.Length() <= 0.0001f) {
        return FVector2D{ 0.0f, 0.0f };
    }

    // 计算目标方向与当前相机方向的角度差
    FRotator RotationInput = toTarget.GetDirectionRotator() - 相机旋转;
    RotationInput.Clamp();

    const float strength = 自瞄强度 * 0.1f;
    if (!(strength > 0.0001f) || !std::isfinite(strength)) return FVector2D{ 0.0f, 0.0f };

    // 将角度差转换为鼠标移动量
    auto GetMouseXY = [&](FRotator input) {
        input.Clamp();
        return FVector2D{
            static_cast<float>(input.Yaw / strength * (screenX / camSnap.FOV)),
            static_cast<float>(-input.Pitch / strength * (screenX / camSnap.FOV))
        };
    };

    return GetMouseXY(RotationInput);
}

FVector2D GetMoveXY(FVector 自瞄对象坐标, bool 是否压枪, float 压枪强度, float 自瞄强度) {
    return GetMoveXYWithCamera(
        自瞄对象坐标,
        是否压枪,
        压枪强度,
        自瞄强度,
        SnapshotCamera());
}

void LeftClick2() {
    (void)PressLeft();
}

void LeftUP2() {
    (void)ReleaseLeft();
}

void AimBotAPI3(FVector2D MoveXY, float 平滑X, float 平滑Y) {
    AimBotAPI3WithState(
        g_aimOutputState,
        MoveXY,
        平滑X,
        平滑Y,
        SnapshotCamera());
}

void AimThread() {
    // 主控制循环按小时间片运行。每轮依次采样快照、选择目标、闭环计算修正、
    // 执行扳机状态机并处理目标丢失后的短暂弹道补偿，最后按日志级别汇总诊断。
    BoneLock aimLock;
    BoneLock triggerLock;
    auto startTime2 = std::chrono::steady_clock::now();
    auto lastSimMove = startTime2 - std::chrono::milliseconds(50);
    bool simWasFiring = false;
    LeftButtonGuard leftGuard;

    uint64_t lastLockedAimObj = 0;
    uint64_t switchCooldownFromObj = 0;
    bool switchCooldownActive = false;
    std::chrono::steady_clock::time_point switchCooldownUntil{};
    bool aimHoldArmed = false;
    FVector lastAimTargetPos{};
    std::chrono::steady_clock::time_point lastAimOutputTime{};

    while (!g_exitRequested.load(std::memory_order_relaxed)) {
        const 武器配置 cfg = 开关.武器;
        const PlayerSnapshot playerState = SnapshotPlayerState();
        const bool firing = playerState.firing;
        const TargetSnapshot aimTarget = SnapshotAimTarget();
        const TargetSnapshot triggerTarget = SnapshotTriggerTarget();
        const auto frameNow = std::chrono::steady_clock::now();
        const CameraSnapshot frameCamera = SnapshotCameraFrame();

        bool logAimHasPoint = false;
        int logAimBone = -1;
        FVector logAimBasePos{};
        FVector logAimFinalPos{};
        FVector2D logAimMoveXY{};
        bool logAimMoveComputed = false;

        // ------------------------- 目标跟踪 -------------------------
        const bool aimKeyHeld = key.IsKeyDown(cfg.自瞄按键1) || key.IsKeyDown(cfg.自瞄按键2);
        if (!cfg.启用自瞄 || !aimKeyHeld) {
            lastLockedAimObj = 0;
            switchCooldownFromObj = 0;
            switchCooldownActive = false;
            aimHoldArmed = false;
        }

        if (cfg.启用自瞄 && aimKeyHeld) {
            const auto now = std::chrono::steady_clock::now();
            if (lastLockedAimObj != 0 && aimTarget.Objaddr != lastLockedAimObj) {
                if (cfg.切换目标延迟 > 0.0f) {
                    switchCooldownActive = true;
                    switchCooldownFromObj = lastLockedAimObj;
                    switchCooldownUntil = now + std::chrono::milliseconds(static_cast<int64_t>(cfg.切换目标延迟));
                }
                lastLockedAimObj = 0;
            }
            if (switchCooldownActive) {
                if (aimTarget.Objaddr != 0 && aimTarget.Objaddr == switchCooldownFromObj) {
                    switchCooldownActive = false;
                }
                else if (now >= switchCooldownUntil) {
                    switchCooldownActive = false;
                }
            }

            if (!switchCooldownActive && aimTarget.Objaddr != 0) {
                aimLock.Sync(aimTarget.Objaddr);
                const bool forceHead = key.IsKeyDown(cfg.锁头按键);
                const int bone = SelectAimBone(
                    aimTarget,
                    cfg,
                    firing,
                    forceHead,
                    aimLock,
                    frameCamera);
                if (bone >= 0) {
                    const FVector aimBasePos = aimTarget.BonePos[bone];
                    FVector aimPos = aimBasePos;
                    if (cfg.启用预判) {
                        aimPos = PredictPosition(aimTarget, aimPos, frameCamera.view.Location, LastBulletSpeedSnapshot(), cfg.预判强度, cfg.额外预判时间);
                    }
                    logAimHasPoint = true;
                    logAimBone = bone;
                    logAimBasePos = aimBasePos;
                    logAimFinalPos = aimPos;

                    const FVector2D moveXY = GetMoveXYWithCamera(
                        aimPos,
                        cfg.算法压枪,
                        cfg.算法压枪强度,
                        cfg.自瞄强度,
                        frameCamera.view);
                    logAimMoveXY = moveXY;
                    logAimMoveComputed = true;
                    AimBotAPI3WithState(
                        g_aimOutputState,
                        moveXY,
                        cfg.自瞄平滑X,
                        cfg.自瞄平滑Y,
                        frameCamera.view);
                    lastLockedAimObj = aimTarget.Objaddr;
                    lastAimTargetPos = aimPos;
                    lastAimOutputTime = frameNow;
                    aimHoldArmed = true;
                    锁定.store(true, std::memory_order_relaxed);
                }
                else {
                    锁定.store(false, std::memory_order_relaxed);
                }
            }
            else {
                if (aimTarget.Objaddr == 0) aimLock.Reset();
                锁定.store(false, std::memory_order_relaxed);
            }
        }
        else if (cfg.启用自瞄 && aimTarget.Objaddr != 0) {
            aimLock.Sync(aimTarget.Objaddr);
            锁定.store(false, std::memory_order_relaxed);
        }
        else {
            aimLock.Reset();
            锁定.store(false, std::memory_order_relaxed);
        }

        // 目标丢失后的弹道补偿保持：目标消失后，在设定时长内继续以最后有效目标点为参照做闭环补偿，
        // 避免脱离目标后每帧重复叠加后坐力偏移导致视角持续偏移。
        if (aimTarget.Objaddr == 0 && cfg.启用自瞄 && aimKeyHeld && cfg.算法压枪 && aimHoldArmed && firing) {
            const float holdMsRaw = cfg.压枪保持时间;
            const double holdMs = (std::isfinite(holdMsRaw) && holdMsRaw > 0.0f)
                ? static_cast<double>(holdMsRaw) : 0.0;
            const double lostMs = std::chrono::duration<double, std::milli>(frameNow - lastAimOutputTime).count();
            if (holdMs > 0.0 && lostMs >= 0.0 && lostMs <= holdMs) {
                const FVector2D moveXY = GetMoveXYWithCamera(
                    lastAimTargetPos,
                    cfg.算法压枪,
                    cfg.算法压枪强度,
                    cfg.自瞄强度,
                    frameCamera.view);
                AimBotAPI3WithState(
                    g_aimOutputState,
                    moveXY,
                    cfg.自瞄平滑X,
                    cfg.自瞄平滑Y,
                    frameCamera.view);
            }
            else if (lostMs > holdMs) {
                aimHoldArmed = false;
            }
        }

        // ------------------------- 触发控制 -------------------------
        bool wantFire = false;
        if (cfg.启用扳机) {
            if (triggerTarget.Objaddr != 0) {
                triggerLock.Sync(triggerTarget.Objaddr);
                const bool triggerLockedBefore = 扳机锁定.load(std::memory_order_relaxed);
                const bool forceHead = key.IsKeyDown(cfg.扳机锁头按键);
                const int bone = SelectTriggerBone(
                    triggerTarget,
                    cfg,
                    firing,
                    triggerLockedBefore,
                    forceHead,
                    triggerLock,
                    frameCamera);

                if (bone >= 0) {
                    FVector triggerPos = triggerTarget.BonePos[bone];
                    if (cfg.扳机启用预判) {
                        triggerPos = PredictPosition(triggerTarget, triggerPos, frameCamera.view.Location, LastBulletSpeedSnapshot(), cfg.预判强度, cfg.额外预判时间);
                    }
                    const float toleranceDivisor = TriggerToleranceDivisor(bone);
                    const bool triggerKeyHeld = key.IsKeyDown(cfg.扳机按键1);
                    bool inBox = false;

                    if (triggerKeyHeld) {
                        FQuat Box;
                        if (WorldToScreen4D(triggerPos, Box, frameCamera.matrix, frameCamera.view) && std::isfinite(Box.W)) {
                            float tolerance = Box.W / toleranceDivisor;
                            if (playerState.firingMode == 0.0f) tolerance *= 2.0f;
                            if (std::isfinite(tolerance) && tolerance >= 0.0f) {
                                FVector2D triggerScreen;
                                if (WorldToScreen2D(triggerPos, triggerScreen, frameCamera.matrix, frameCamera.view) &&
                                    std::isfinite(triggerScreen.X) && std::isfinite(triggerScreen.Y)) {
                                    const FVector2D crosshair = CurrentCrosshairSnapshot();
                                    inBox = triggerScreen.X >= crosshair.X - tolerance &&
                                            triggerScreen.X <= crosshair.X + tolerance &&
                                            triggerScreen.Y >= crosshair.Y - tolerance &&
                                            triggerScreen.Y <= crosshair.Y + tolerance;
                                }
                            }
                        }

                        if (cfg.磁性扳机) {
                            const FVector2D moveXY = GetMoveXYWithCamera(
                                triggerPos,
                                cfg.扳机算法压枪,
                                cfg.扳机算法压枪强度,
                                cfg.扳机强度,
                                frameCamera.view);
                            AimBotAPI3WithState(
                                g_triggerOutputState,
                                moveXY,
                                cfg.扳机平滑X,
                                cfg.扳机平滑Y,
                                frameCamera.view);
                        }
                    }

                    扳机锁定.store(triggerKeyHeld, std::memory_order_relaxed);
                    wantFire = triggerKeyHeld && inBox;
                }
                else {
                    扳机锁定.store(false, std::memory_order_relaxed);
                }
            }
            else {
                triggerLock.Reset();
                扳机锁定.store(false, std::memory_order_relaxed);
            }
        }
        else {
            triggerLock.Reset();
            扳机锁定.store(false, std::memory_order_relaxed);
        }

        // 左键状态机：按下时记录后端与时刻；不满足开火条件立即释放；持续到设定时长后释放以支持连发。
        if (wantFire) {
            if (!g_leftButton.down) {
                (void)PressLeft();
            }
            else {
                const float holdMsRaw = cfg.持续按住时间;
                const double holdMs = (std::isfinite(holdMsRaw) && holdMsRaw > 0.0f)
                    ? static_cast<double>(holdMsRaw) : 0.0;
                const double elapsedMs = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - g_leftButton.pressedAt).count();
                if (elapsedMs >= holdMs) {
                    (void)ReleaseLeft();
                }
            }
        }
        else if (g_leftButton.down) {
            (void)ReleaseLeft();
        }

        // ------------------------- 模拟弹道补偿 -------------------------
        const bool simRecoilEnabled = 开关.模拟压枪 && getWeaponType(LastWeaponIDSnapshot()) != 8;
        const bool debugTiming = 开关.调试计时;
        if (simRecoilEnabled) {
            const auto now = std::chrono::steady_clock::now();
            if (firing) {
                simWasFiring = true;
                if (now - lastSimMove >= std::chrono::milliseconds(50)) {
                    lastSimMove = now;
                    const auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now - startTime2).count();
                    const float stageDelay = 开关.第二阶段延迟;
                    if (std::isfinite(stageDelay) && static_cast<double>(durationMs) >= static_cast<double>(stageDelay) * 100.0) {
                        Move(SafeRoundToInt(开关.第二阶段X轴力度), SafeRoundToInt(开关.第二阶段Y轴力度));
                    }
                    else {
                        Move(SafeRoundToInt(开关.压枪X轴力度), SafeRoundToInt(开关.压枪Y轴力度));
                    }
                }
            }
            else {
                if (simWasFiring && debugTiming) {
                    const auto durationMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now - startTime2).count();
                    LOG_DEBUG("瞄准", "第二阶段延迟应设置为：%lld", static_cast<long long>(durationMs / 100));
                }
                simWasFiring = false;
                startTime2 = now;
            }
        }
        else {
            simWasFiring = false;
            startTime2 = std::chrono::steady_clock::now();
        }

        // -----------------------------------------------------------------
        // DEBUG 状态摘要；TRACE 追加逐点细节。保留原有的变化/每秒节流。
        // -----------------------------------------------------------------
        if (app_log::IsEnabled(app_log::Level::Debug)) {
            static auto debugLast = std::chrono::steady_clock::now() - std::chrono::seconds(1);
            static bool debugPrimed = false;
            static bool prevAimPre = false;
            static float prevAimPredScale = 1.15f;
            static float prevExtraLeadMs = 0.0f;
            static bool prevAimRecoil = false;
            static bool prevTriggerPre = false;
            static bool prevTriggerRecoil = false;
            static bool prevFiring = false;

            const auto debugNow = std::chrono::steady_clock::now();
            const bool togglesChanged = !debugPrimed ||
                prevAimPre != cfg.启用预判 ||
                std::fabs(prevAimPredScale - cfg.预判强度) > 0.001f ||
                std::fabs(prevExtraLeadMs - cfg.额外预判时间) > 0.5f ||
                prevAimRecoil != cfg.算法压枪 ||
                prevTriggerPre != cfg.扳机启用预判 ||
                prevTriggerRecoil != cfg.扳机算法压枪 ||
                prevFiring != firing;

            if (togglesChanged || debugNow - debugLast >= std::chrono::seconds(1)) {
                debugLast = debugNow;
                debugPrimed = true;
                prevAimPre = cfg.启用预判;
                prevAimPredScale = cfg.预判强度;
                prevExtraLeadMs = cfg.额外预判时间;
                prevAimRecoil = cfg.算法压枪;
                prevTriggerPre = cfg.扳机启用预判;
                prevTriggerRecoil = cfg.扳机算法压枪;
                prevFiring = firing;

                const FMinimalViewInfo& camNow = frameCamera.view;
                const FRotator recoilNow = PlayerRecoilSnapshot();
                const uint64_t weaponId = LastWeaponIDSnapshot();
                const int weaponType = getWeaponType(weaponId);

                LOG_DEBUG("瞄准统计",
                    "自瞄=%d 扳机=%d 磁性扳机=%d | 预判=%d(强度=%.2f 额外=%.0fms) "
                    "算法压枪=%d(强度=%.2f) | 扳机预判=%d 扳机算法压枪=%d(%.2f) | "
                    "模拟压枪=%d | 平滑=(%.0f,%.0f) 强度=%.1f | 开火=%d 模式=%.1f | "
                    "目标=0x%llX 武器类型=%d | 相机(俯仰=%.3f 偏航=%.3f 视野=%.1f) "
                    "后坐力(俯仰=%.4f 偏航=%.4f)。",
                    static_cast<int>(cfg.启用自瞄), static_cast<int>(cfg.启用扳机), static_cast<int>(cfg.磁性扳机),
                    static_cast<int>(cfg.启用预判), cfg.预判强度, cfg.额外预判时间, static_cast<int>(cfg.算法压枪), cfg.算法压枪强度,
                    static_cast<int>(cfg.扳机启用预判), static_cast<int>(cfg.扳机算法压枪), cfg.扳机算法压枪强度,
                    static_cast<int>(开关.模拟压枪),
                    cfg.自瞄平滑X, cfg.自瞄平滑Y, cfg.自瞄强度,
                    static_cast<int>(firing), playerState.firingMode,
                    static_cast<unsigned long long>(aimTarget.Objaddr), weaponType,
                    camNow.Rotation.Pitch, camNow.Rotation.Yaw, camNow.FOV,
                    recoilNow.Pitch, recoilNow.Yaw);

                if (app_log::IsEnabled(app_log::Level::Trace) && logAimHasPoint) {
                    FVector2D baseScr{};
                    FVector2D finalScr{};
                    const bool baseOk = WorldToScreen2D(
                        logAimBasePos,
                        baseScr,
                        frameCamera.matrix,
                        frameCamera.view);
                    const bool finalOk = WorldToScreen2D(
                        logAimFinalPos,
                        finalScr,
                        frameCamera.matrix,
                        frameCamera.view);
                    const FVector2D crosshair = CurrentCrosshairSnapshot();

                    float predDx = 0.0f;
                    float predDy = 0.0f;
                    float finalErrX = 0.0f;
                    float finalErrY = 0.0f;
                    if (baseOk && finalOk) {
                        predDx = finalScr.X - baseScr.X;
                        predDy = finalScr.Y - baseScr.Y;
                    }
                    if (finalOk) {
                        finalErrX = finalScr.X - crosshair.X;
                        finalErrY = finalScr.Y - crosshair.Y;
                    }
                    const float distM = (logAimFinalPos - frameCamera.view.Location).Length() / 100.0f;

                    LOG_TRACE("瞄准点",
                        "骨骼=%d 距离=%.1fm 预判偏移=(%.2f,%.2f)px "
                        "最终误差=(%.2f,%.2f)px 最终屏幕=(%.1f,%.1f) "
                        "准星=(%.1f,%.1f) 移动量=(%.2f,%.2f)%s",
                        logAimBone, distM, predDx, predDy, finalErrX, finalErrY,
                        finalOk ? finalScr.X : 0.0f, finalOk ? finalScr.Y : 0.0f,
                        crosshair.X, crosshair.Y, logAimMoveXY.X, logAimMoveXY.Y,
                        logAimMoveComputed ? "" : "（未按住瞄准键）");
                }
            }
        }

        Sleep(1);
    }
}
