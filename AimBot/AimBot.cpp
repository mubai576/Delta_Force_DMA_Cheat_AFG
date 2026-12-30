#include "AimBot.h"
#include "../Function/Logger.h"
#include "../App/ObservationAccess.h"
#include "../Features/Aiming/MotionControl.h"
#include "../Features/Aiming/TargetPrediction.h"
#include "../Features/Aiming/TriggerControl.h"
#include "../Platform/Atk/AtkFeatureRuntime.h"
#include "../RTModel/RTModel.h"
#include <algorithm>
#include <atomic>
#include <cfloat>
#include <chrono>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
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
constexpr float kAimBoneSwitchMarginPx = 6.0f;

// Draw 线程发布实际准星位置，自瞄线程只做原子读取，避免为了两个浮点数持有相机锁。
std::atomic<float> g_actualCrosshairX{ 0.0f };
std::atomic<float> g_actualCrosshairY{ 0.0f };

struct CameraSnapshot {
    bool available = false;
    FMinimalViewInfo view{};
    FMatrix matrix{};
    uint64_t epochGeneration = 0;
    uint64_t revision = 0;
    double capturedAtSeconds = 0.0;
};

CameraSnapshot SnapshotCameraFrame() {
    // 相机、投影矩阵、Epoch 与修订号来自同一个不可变观测快照。
    CameraSnapshot frame;
    const auto observation = afg::runtime::current_observation();
    const auto& camera = observation.camera();
    if (!camera.available()) return frame;

    const auto& source = *camera.payload;
    frame.view.Location = FVector{
        source.world_location.x,
        source.world_location.y,
        source.world_location.z,
    };
    frame.view.Rotation = FRotator{
        source.pitch_degrees,
        source.yaw_degrees,
        source.roll_degrees,
    };
    frame.view.FOV = source.vertical_fov_degrees;
    std::memcpy(
        frame.matrix.M,
        source.view_projection.values.data(),
        sizeof(frame.matrix.M));
    frame.available = true;
    frame.epochGeneration = observation.epoch().generation;
    frame.revision = camera.revision;
    frame.capturedAtSeconds = std::chrono::duration<double>(
        camera.captured_at.time_since_epoch()).count();
    return frame;
}

struct PlayerSnapshot {
    // 一次加锁复制本帧控制逻辑需要的全部玩家状态，避免同轮读取跨帧拼接。
    bool firing = false;
    float firingMode = 0.0f;
    float bulletSpeed = 0.0f;
    FRotator recoil{};
    uint64_t weaponId = 0;
};

PlayerSnapshot SnapshotPlayerState() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return PlayerSnapshot{
        GData::LPlayere.bIsFiring,
        GData::LPlayere.FiringMode,
        GData::LastBulletSpeed,
        GData::LPlayere.Recoil,
        GData::LastWeaponID,
    };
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

struct TargetPair {
    TargetSnapshot aim{};
    TargetSnapshot trigger{};
};

TargetPair SnapshotTargets() {
    std::shared_lock<std::shared_mutex> lk(TargetLock);
    return TargetPair{
        MakeTargetSnapshot(目标玩家),
        MakeTargetSnapshot(扳机目标玩家),
    };
}

FVector PredictPosition(
    const TargetSnapshot& target,
    FVector Pos,
    FVector Location,
    float BulletSpeed,
    float LeadDelayMs) {
    using afg::features::aiming::WorldPoint3;
    const WorldPoint3 predicted = afg::features::aiming::PredictTargetPosition(
        WorldPoint3{ Pos.X, Pos.Y, Pos.Z },
        WorldPoint3{
            target.Velocity.X,
            target.Velocity.Y,
            target.Velocity.Z,
        },
        WorldPoint3{ Location.X, Location.Y, Location.Z },
        BulletSpeed,
        LeadDelayMs);
    if (!std::isfinite(predicted.x) ||
        !std::isfinite(predicted.y) ||
        !std::isfinite(predicted.z)) {
        return Pos;
    }
    return FVector{
        static_cast<float>(predicted.x),
        static_cast<float>(predicted.y),
        static_cast<float>(predicted.z),
    };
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
    const CameraSnapshot& camera,
    int preferredBone = -1,
    float switchMarginPx = 0.0f) {
    if (!target.Objaddr) return -1;
    int best = -1;
    float bestDist = FLT_MAX;
    float preferredDist = FLT_MAX;
    for (int d = 0; d < target.BoneCount && d < kMaxBones; ++d) {
        if (hitbox && !hitbox[d]) continue;
        if (!RTModel::GetBoneVis(target.Objaddr, d)) continue;
        const float dist = DistanceToCrosshairWithCamera(
            target.BonePos[d],
            camera);
        if (d == preferredBone) preferredDist = dist;
        if (dist < bestDist) {
            bestDist = dist;
            best = d;
        }
    }
    // 已锁部位仍可见且没有被明显更近的部位取代时保持不动，避免头/胸抖动。
    if (preferredBone >= 0 &&
        preferredDist < FLT_MAX &&
        best != preferredBone &&
        preferredDist <= bestDist + (std::max)(0.0f, switchMarginPx)) {
        return preferredBone;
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
            selected = PickNearestVisible(
                target,
                cfg.hitbox2,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            // 锁定部位不可见，或开火时尚未建立锁定（lock.bone == -1）→ 重新选择
            selected = PickNearestVisible(
                target,
                cfg.hitbox2,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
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
            selected = PickNearestVisible(
                target,
                nullptr,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            selected = PickNearestVisible(
                target,
                nullptr,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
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
            selected = PickNearestVisible(
                target,
                cfg.扳机hitbox2,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            // 不可见或开火时尚未建立锁定（lock.bone == -1）→ 用与初次选择相同的 hitbox2 重选
            selected = PickNearestVisible(
                target,
                cfg.扳机hitbox2,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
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
            selected = PickNearestVisible(
                target,
                nullptr,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
            lock.bone = selected;
        }
        else if (IsBoneVisible(target, lock.bone)) {
            selected = lock.bone;
        }
        else {
            selected = PickNearestVisible(
                target,
                nullptr,
                camera,
                lock.bone,
                kAimBoneSwitchMarginPx);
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
    AtkHid,
};

MouseBackend CurrentBackend() {
    switch (开关.输入设备) {
    case 输入设备模式::AtkHid:
        return atk_features::InputReady() ? MouseBackend::AtkHid
                                          : MouseBackend::Local;
    case 输入设备模式::KmBoxNet:
        return KmBoxNet状态 ? MouseBackend::KmBoxNet
                            : MouseBackend::Local;
    case 输入设备模式::KmBoxBPro:
        return KmBoxBPro状态 ? MouseBackend::KmBoxBPro
                             : MouseBackend::Local;
    default:
        return MouseBackend::Local;
    }
}

// 返回 true 表示移动确实已提交；false 表示被节流/发送失败（调用方应保留余数与门控状态）。
bool MoveInternal(int x, int y) {
    // 所有后端共用一把输入锁，防止自瞄与后坐力补偿同时操作同一相对位移。
    if (x == 0 && y == 0) return false;

    std::lock_guard<std::mutex> lk(g_inputLock);

    switch (CurrentBackend()) {
    case MouseBackend::AtkHid:
        return atk_features::MouseMove(x, y);

    case MouseBackend::KmBoxNet: {
        // kmNet_mouse_move 参数是 short，先夹紧避免大位移溢出成反向移动。
        const int sx = std::clamp(x, static_cast<int>(SHRT_MIN), static_cast<int>(SHRT_MAX));
        const int sy = std::clamp(y, static_cast<int>(SHRT_MIN), static_cast<int>(SHRT_MAX));
        return kmNet_mouse_move(static_cast<short>(sx), static_cast<short>(sy)) == 0;
    }

    case MouseBackend::KmBoxBPro: {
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

    case MouseBackend::Local:
    default: {
        INPUT in = {};
        in.type = INPUT_MOUSE;
        in.mi.dx = x;
        in.mi.dy = y;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        return SendInput(1, &in, sizeof(INPUT)) != 0;
    }
    }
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
    case MouseBackend::AtkHid:
        return atk_features::MouseButton(
            down ? atk_features::kMouseBtnLeftDown
                 : atk_features::kMouseBtnLeftUp);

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
// 控制面辅助：观测适配、角度换算与触发窗口归一化
// ---------------------------------------------------------------------------

afg::features::aiming::AimTuning MakeAimTuning(
    float maxStepX,
    float maxStepY) {
    afg::features::aiming::AimTuning tuning;
    tuning.max_step_x = maxStepX;
    tuning.max_step_y = maxStepY;
    return tuning;
}

afg::features::aiming::PixelPoint ComputeAimErrorPixels(
    const FVector& targetPosition,
    bool compensateRecoil,
    const PlayerSnapshot& player,
    const CameraSnapshot& camera) {
    using afg::features::aiming::PixelPoint;
    if (!camera.available) return {};

    FVector2D targetScreen{};
    if (!WorldToScreen2D(
            targetPosition,
            targetScreen,
            camera.matrix,
            camera.view) ||
        !std::isfinite(targetScreen.X) ||
        !std::isfinite(targetScreen.Y)) {
        return {};
    }

    FVector2D crosshair{ px, py };
    if (compensateRecoil) {
        FRotator crosshairRotation = camera.view.Rotation;
        crosshairRotation.Yaw += player.recoil.Yaw;
        crosshairRotation.Pitch += player.recoil.Pitch;
        crosshairRotation.Clamp();
        const float yawRadians = ConvertToRadians(crosshairRotation.Yaw);
        const float pitchRadians = ConvertToRadians(crosshairRotation.Pitch);
        const FVector direction{
            std::cos(yawRadians) * std::cos(pitchRadians),
            std::sin(yawRadians) * std::cos(pitchRadians),
            std::sin(pitchRadians),
        };
        const FVector endpoint{
            camera.view.Location.X + direction.X * 100000.0f,
            camera.view.Location.Y + direction.Y * 100000.0f,
            camera.view.Location.Z + direction.Z * 100000.0f,
        };
        FVector2D projectedCrosshair{};
        if (WorldToScreen2D(
                endpoint,
                projectedCrosshair,
                camera.matrix,
                camera.view) &&
            std::isfinite(projectedCrosshair.X) &&
            std::isfinite(projectedCrosshair.Y)) {
            crosshair = projectedCrosshair;
        }
    }

    const float dx = targetScreen.X - crosshair.X;
    const float dy = targetScreen.Y - crosshair.Y;
    if (!std::isfinite(dx) || !std::isfinite(dy)) return {};
    return PixelPoint{ dx, dy };
}

double ComputeTriggerErrorRatio(
    const FVector& targetPosition,
    int bone,
    float firingMode,
    const CameraSnapshot& camera) {
    const double no_window = std::numeric_limits<double>::infinity();
    if (!camera.available) return no_window;

    FQuat box{};
    if (!WorldToScreen4D(
            targetPosition,
            box,
            camera.matrix,
            camera.view) ||
        !std::isfinite(box.W)) {
        return no_window;
    }

    float tolerance = box.W / TriggerToleranceDivisor(bone);
    if (firingMode == 0.0f) tolerance *= 2.0f;
    if (!std::isfinite(tolerance) || tolerance <= 0.0f) return no_window;
    tolerance = std::clamp(tolerance, 1.0f, 2000.0f);

    FVector2D targetScreen{};
    if (!WorldToScreen2D(
            targetPosition,
            targetScreen,
            camera.matrix,
            camera.view) ||
        !std::isfinite(targetScreen.X) ||
        !std::isfinite(targetScreen.Y)) {
        return no_window;
    }

    const FVector2D crosshair = CurrentCrosshairSnapshot();
    const double dx = std::fabs(
        static_cast<double>(targetScreen.X) -
        static_cast<double>(crosshair.X));
    const double dy = std::fabs(
        static_cast<double>(targetScreen.Y) -
        static_cast<double>(crosshair.Y));
    return (std::max)(dx, dy) / static_cast<double>(tolerance);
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

void LeftClick2() {
    (void)PressLeft();
}

void LeftUP2() {
    (void)ReleaseLeft();
}

void AimThread() {
    using namespace afg::features::aiming;

    // 主控制循环按小时间片运行。每轮依次采样快照、选择目标、计算逐轴限幅修正、
    // 执行扳机判断，最后按日志级别汇总诊断。
    BoneLock aimLock;
    BoneLock triggerLock;
    MotionController motionController;
    TriggerController triggerController;
    LeftButtonGuard leftGuard;

    const auto threadStart = std::chrono::steady_clock::now();
    auto startTime2 = threadStart;
    auto lastSimMove = startTime2 - std::chrono::milliseconds(50);
    bool simWasFiring = false;

    uint64_t lastLockedAimObj = 0;
    uint64_t switchCooldownFromObj = 0;
    bool switchCooldownActive = false;
    std::chrono::steady_clock::time_point switchCooldownUntil{};

    while (!g_exitRequested.load(std::memory_order_relaxed)) {
        const 武器配置 cfg = 开关.武器;
        const PlayerSnapshot player = SnapshotPlayerState();
        const bool firing = player.firing;
        const TargetPair targets = SnapshotTargets();
        const TargetSnapshot& aimTarget = targets.aim;
        const TargetSnapshot& triggerTarget = targets.trigger;
        const auto frameNow = std::chrono::steady_clock::now();
        const CameraSnapshot frameCamera = SnapshotCameraFrame();
        const double nowMs = std::chrono::duration<double, std::milli>(
            frameNow - threadStart).count();

        MotionRequest motionRequest;
        if (frameCamera.available) {
            motionRequest.frame = MotionFrame{
                frameCamera.epochGeneration,
                frameCamera.revision,
                frameCamera.capturedAtSeconds,
            };
        }

        bool logAimHasPoint = false;
        int logAimBone = -1;
        FVector logAimBasePos{};
        FVector logAimFinalPos{};
        FVector2D logAimMoveXY{};
        bool logAimMoveComputed = false;

        // ------------------------- 目标跟踪 -------------------------
        const bool normalAimKeyHeld =
            key.IsKeyDown(cfg.自瞄按键1) || key.IsKeyDown(cfg.自瞄按键2);
        const bool magnetKeyHeld =
            cfg.磁性扳机 && key.IsKeyDown(cfg.磁性扳机按键);
        const bool normalAimActive = cfg.启用自瞄 && normalAimKeyHeld;
        const bool aimKeyHeld = normalAimActive || magnetKeyHeld;
        const MotionOwner aimOwner = normalAimActive
            ? MotionOwner::aim
            : MotionOwner::trigger_magnet;
        if (!aimKeyHeld) {
            lastLockedAimObj = 0;
            switchCooldownFromObj = 0;
            switchCooldownActive = false;
        }

        if (aimKeyHeld) {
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

            if (!switchCooldownActive &&
                aimTarget.Objaddr != 0 &&
                frameCamera.available) {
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
                        aimPos = PredictPosition(
                            aimTarget,
                            aimPos,
                            frameCamera.view.Location,
                            player.bulletSpeed,
                            cfg.玩家预判延迟);
                    }
                    logAimHasPoint = true;
                    logAimBone = bone;
                    logAimBasePos = aimBasePos;
                    logAimFinalPos = aimPos;
                    logAimMoveComputed = true;

                    motionRequest.active = true;
                    motionRequest.owner = aimOwner;
                    motionRequest.target_id = aimTarget.Objaddr;
                    motionRequest.error_px = ComputeAimErrorPixels(
                        aimPos,
                        cfg.算法压枪,
                        player,
                        frameCamera);
                    lastLockedAimObj = aimTarget.Objaddr;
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
        else {
            aimLock.Reset();
            锁定.store(false, std::memory_order_relaxed);
        }

        // ------------------------- 触发控制 -------------------------
        const bool triggerKeyHeld = cfg.启用扳机 &&
            key.IsKeyDown(cfg.扳机按键1);
        bool triggerTargetValid = false;
        double triggerErrorRatio = std::numeric_limits<double>::infinity();
        if (cfg.启用扳机) {
            if (triggerTarget.Objaddr != 0 && frameCamera.available) {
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
                    if (cfg.启用预判) {
                        triggerPos = PredictPosition(
                            triggerTarget,
                            triggerPos,
                            frameCamera.view.Location,
                            player.bulletSpeed,
                            cfg.玩家预判延迟);
                    }
                    triggerTargetValid = true;
                    if (triggerKeyHeld) {
                        triggerErrorRatio = ComputeTriggerErrorRatio(
                            triggerPos,
                            bone,
                            player.firingMode,
                            frameCamera);
                    }
                }
            }
            else if (triggerTarget.Objaddr == 0) {
                triggerLock.Reset();
            }
        }
        else {
            triggerLock.Reset();
        }

        TriggerPolicy triggerPolicy;
        triggerPolicy.minimum_hold_ms = cfg.扳机最小持续时间;
        triggerController.Configure(triggerPolicy);
        TriggerSample triggerSample;
        triggerSample.key_held = triggerKeyHeld;
        triggerSample.target_valid = triggerTargetValid;
        triggerSample.error_ratio = triggerErrorRatio;
        triggerSample.now_ms = nowMs;
        const TriggerDecision triggerDecision =
            triggerController.Update(triggerSample);
        if (triggerDecision.command == FireCommand::press) {
            const bool sent = PressLeft();
            triggerController.AcknowledgePress(sent, nowMs);
        }
        else if (triggerDecision.command == FireCommand::release) {
            const bool sent = ReleaseLeft();
            triggerController.AcknowledgeRelease(sent, nowMs);
        }
        扳机锁定.store(triggerDecision.locked, std::memory_order_relaxed);

        // 自瞄与磁性扳机共用同一逐轴限幅通道；同一相机帧只提交一次。
        motionController.Configure(MakeAimTuning(
            cfg.单次移动最大值X,
            cfg.单次移动最大值Y));
        const MotionCommand motionCommand =
            motionController.Update(motionRequest);
        if (motionCommand.has_command) {
            const bool sent = MoveInternal(
                motionCommand.dx,
                motionCommand.dy);
            motionController.Acknowledge(sent);
            if (motionRequest.owner == MotionOwner::aim ||
                motionRequest.owner == MotionOwner::trigger_magnet) {
                logAimMoveXY = FVector2D{
                    static_cast<float>(motionCommand.dx),
                    static_cast<float>(motionCommand.dy),
                };
            }
        }

        // ------------------------- 模拟弹道补偿 -------------------------
        const bool simRecoilEnabled =
            开关.模拟压枪 && getWeaponType(player.weaponId) != 8;
        const bool debugTiming = 开关.调试计时;
        if (simRecoilEnabled) {
            const auto now = std::chrono::steady_clock::now();
            if (firing) {
                simWasFiring = true;
                if (!motionRequest.active &&
                    now - lastSimMove >= std::chrono::milliseconds(50)) {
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
            static float prevLeadDelayMs = 0.0f;
            static bool prevAimRecoil = false;
            static bool prevMagnet = false;
            static float prevMaxStepX = 70.0f;
            static float prevMaxStepY = 50.0f;
            static float prevTriggerMinMs = 120.0f;
            static bool prevFiring = false;

            const auto debugNow = std::chrono::steady_clock::now();
            const bool togglesChanged = !debugPrimed ||
                prevAimPre != cfg.启用预判 ||
                std::fabs(prevLeadDelayMs - cfg.玩家预判延迟) > 0.5f ||
                prevAimRecoil != cfg.算法压枪 ||
                prevMagnet != cfg.磁性扳机 ||
                std::fabs(prevMaxStepX - cfg.单次移动最大值X) > 0.01f ||
                std::fabs(prevMaxStepY - cfg.单次移动最大值Y) > 0.01f ||
                std::fabs(prevTriggerMinMs - cfg.扳机最小持续时间) > 0.5f ||
                prevFiring != firing;

            if (togglesChanged || debugNow - debugLast >= std::chrono::seconds(1)) {
                debugLast = debugNow;
                debugPrimed = true;
                prevAimPre = cfg.启用预判;
                prevLeadDelayMs = cfg.玩家预判延迟;
                prevAimRecoil = cfg.算法压枪;
                prevMagnet = cfg.磁性扳机;
                prevMaxStepX = cfg.单次移动最大值X;
                prevMaxStepY = cfg.单次移动最大值Y;
                prevTriggerMinMs = cfg.扳机最小持续时间;
                prevFiring = firing;

                const FMinimalViewInfo& camNow = frameCamera.view;
                const FRotator recoilNow = player.recoil;
                const uint64_t weaponId = player.weaponId;
                const int weaponType = getWeaponType(weaponId);

                LOG_DEBUG("瞄准统计",
                    "自瞄=%d 扳机=%d 磁性扳机=%d(按键=%d) | 预判=%d(玩家延迟=%.0fms) "
                    "算法压枪=%d | 步长=(%.0f,%.0f) | 扳机最小持续=%.0fms | "
                    "模拟压枪=%d | 开火=%d 模式=%.1f | "
                    "动作=%s 触发窗=%d 扳机按下=%d | 目标=0x%llX 武器类型=%d | "
                    "相机(俯仰=%.3f 偏航=%.3f 视野=%.1f) "
                    "后坐力(俯仰=%.4f 偏航=%.4f)。",
                    static_cast<int>(cfg.启用自瞄), static_cast<int>(cfg.启用扳机), static_cast<int>(cfg.磁性扳机),
                    cfg.磁性扳机按键,
                    static_cast<int>(cfg.启用预判), cfg.玩家预判延迟, static_cast<int>(cfg.算法压枪),
                    cfg.单次移动最大值X, cfg.单次移动最大值Y, cfg.扳机最小持续时间,
                    static_cast<int>(开关.模拟压枪),
                    static_cast<int>(firing), player.firingMode,
                    MotionOwnerName(motionRequest.owner),
                    static_cast<int>(triggerController.in_window()),
                    static_cast<int>(triggerController.down()),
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
                        logAimMoveComputed ? "" : "（未激活自瞄/磁性扳机）");
                }
            }
        }

        Sleep(1);
    }
}
