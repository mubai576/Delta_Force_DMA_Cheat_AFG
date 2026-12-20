#include "AimBot.h"
#include "../RTModel/RTModel.h"
#include <random>
#include <cstdio>
#include <cmath>
#include <windows.h>
namespace {
FMinimalViewInfo SnapshotCamera() {
    std::shared_lock<std::shared_mutex> lk(CamLock);
    return GData::ACamera;
}
void SnapshotCameraMatrix(FMinimalViewInfo& cam, FMatrix& mat) {
    std::shared_lock<std::shared_mutex> lk(CamLock);
    cam = GData::ACamera;
    mat = GData::AMatrix;
}
bool PlayerIsFiring() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LPlayere.bIsFiring;
}
float PlayerFiringMode() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LPlayere.FiringMode;
}
float LastBulletSpeedSnapshot() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LastBulletSpeed;
}
FRotator PlayerRecoilSnapshot() {
    std::shared_lock<std::shared_mutex> lk(PlayerLock);
    return GData::LPlayere.Recoil;
}
} // namespace

float RemainMouseX = 0.0f;
float RemainMouseY = 0.0f;
bool 锁定 = false;
bool 扳机锁定 = false;

Character 目标玩家 = Character(0, "");
Character 上次目标玩家 = Character(0, "");
Character 扳机目标玩家 = Character(0, "");
Character 上次扳机目标玩家 = Character(0, "");

std::chrono::steady_clock::time_point 上次移动时间;
void Move(int x, int y) {

    if (KmBoxNet状态) {
        kmNet_mouse_move(x, y);
    }
    else if (KmBoxBPro状态) {
        auto now = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - 上次移动时间).count();
        if (elapsed > 开关.Bpro延迟) {  // 10 毫秒限制
            上次移动时间 = now;
            KmBox::Move(x, y);
        }
    }
    else {
        // 本地方案（无 KMBox 硬件）：向系统注入相对鼠标移动
        INPUT in = {};
        in.type = INPUT_MOUSE;
        in.mi.dx = x;
        in.mi.dy = y;
        in.mi.dwFlags = MOUSEEVENTF_MOVE;
        SendInput(1, &in, sizeof(INPUT));
    }
}

bool IsValidMousePosition(int MouseX, int MouseY) {
    return MouseX >= 0 && MouseX <= GameCamera.ScreenSize.X && MouseY >= 0 && MouseY <= GameCamera.ScreenSize.Y;
}

void AimBotAPI(FVector2D MoveXY)
{
    if (IsValidMousePosition(MoveXY.X, MoveXY.Y)) {
        float moveX = (MoveXY.X - px);
        float moveY = (MoveXY.Y - py);

        float smoothingFactorX = (std::abs(moveX) < 10.0f) ? 1.0f : (float)开关.武器.自瞄平滑X;
        float smoothingFactorY = (std::abs(moveY) < 10.0f) ? 1.0f : (float)开关.武器.自瞄平滑Y;
        if (!(smoothingFactorX > 0.0f) || !std::isfinite(smoothingFactorX)) smoothingFactorX = 1.0f;
        if (!(smoothingFactorY > 0.0f) || !std::isfinite(smoothingFactorY)) smoothingFactorY = 1.0f;

        float AmoveX = moveX / smoothingFactorX;
        float AmoveY = moveY / smoothingFactorY;
        int X = static_cast<int>(std::round(AmoveX));
        int Y = static_cast<int>(std::round(AmoveY));
        Move(X, Y);
    }
}

void AimBotAPI3(FVector2D MoveXY, float 平滑X, float 平滑Y)
{
    // 检查输入是否为 NaN
    if (std::isnan(MoveXY.X) || std::isnan(MoveXY.Y) || std::isnan(平滑X) || std::isnan(平滑Y)) {
        RemainMouseX = RemainMouseY = 0.0f;
        return;
    }

    // 检查 MoveXY 的长度
    if (MoveXY.Length() == 0) {
        RemainMouseX = RemainMouseY = 0.0f;
        return;
    }

    FVector FMouseXY = { (float)MoveXY.X, (float)MoveXY.Y, 0.0f };
    float Length = FMouseXY.Length();
    if (Length > 0.0f) {
        FMouseXY.Normalize();
    }
    else {
        RemainMouseX = RemainMouseY = 0.0f;
        return;
    }

    float ClampedX = std::clamp(平滑X * FMouseXY.X, -(float)abs(MoveXY.X), (float)abs(MoveXY.X));
    float ClampedY = std::clamp(平滑Y * FMouseXY.Y, -(float)abs(MoveXY.Y), (float)abs(MoveXY.Y));
    if (std::isnan(ClampedX) || std::isnan(ClampedY)) {
        RemainMouseX = RemainMouseY = 0.0f;
        return;
    }

    float MouseX = RemainMouseX + ClampedX;
    float MouseY = RemainMouseY + ClampedY;
    RemainMouseX = MouseX - truncf(MouseX);
    RemainMouseY = MouseY - truncf(MouseY);

    if (abs(MouseX) > 0 || abs(MouseY) > 0) {
        Move(MouseX, MouseY);
    }
}

float 计算距离到准星(FVector 部位坐标, int px, int py) {
    // 将 3D 世界坐标转换为 2D 屏幕坐标
    FVector2D 屏幕坐标;
    FMinimalViewInfo camSnap; FMatrix matSnap;
    SnapshotCameraMatrix(camSnap, matSnap);

    if (WorldToScreen2D(部位坐标, 屏幕坐标, matSnap, camSnap))
    {
        // 计算屏幕坐标与准星的距离
        float dx = 屏幕坐标.X - px;
        float dy = 屏幕坐标.Y - py;
        return sqrtf(dx * dx + dy * dy); // 返回欧几里得距离
    }

    return 0;
}

FVector2D GetMoveXY(FVector 自瞄对象坐标, bool 是否压枪, float 压枪强度,float 自瞄强度) {
    if (!std::isfinite(自瞄强度) || 自瞄强度 <= 0.0001f) return FVector2D{ 0.0f, 0.0f };
    if (!std::isfinite(压枪强度)) 压枪强度 = 0.0f;
    const float screenX = (float)GameCamera.ScreenSize.X;
    if (!(screenX > 0.0f)) return FVector2D{ 0.0f, 0.0f };

    // 获取相机的位置和旋转（持锁快照，避免与 ScatterCamera 发布撕裂）
    const FMinimalViewInfo camSnap = SnapshotCamera();
    FVector 相机位置 = camSnap.Location;
    FRotator 相机旋转 = camSnap.Rotation;
    if (!std::isfinite(camSnap.FOV) || camSnap.FOV <= 0.001f) return FVector2D{ 0.0f, 0.0f };

    // 如果需要压枪，调整旋转
    if (是否压枪) {
        const FRotator recoil = PlayerRecoilSnapshot();
        相机旋转.Yaw += recoil.Yaw;
        相机旋转.Pitch += recoil.Pitch * 压枪强度;
    }

    // 计算自瞄方向与当前相机方向的角度差
    FRotator RotationInput = (自瞄对象坐标 - 相机位置).GetDirectionRotator() - 相机旋转;
    RotationInput.Clamp();

    const float strength = 自瞄强度 * 0.1f;
    if (!(strength > 0.0001f)) return FVector2D{ 0.0f, 0.0f };

    // 将角度差转换为鼠标移动量
    auto GetMouseXY = [&](FRotator RotationInput) {
        RotationInput.Clamp();
        return FVector2D{
            float(RotationInput.Yaw / strength * (screenX / camSnap.FOV)),
            float(-RotationInput.Pitch / strength * (screenX / camSnap.FOV))
        };
    };

    FVector2D MoveXY = GetMouseXY(RotationInput);
    return MoveXY;
}

void LeftClick() {
    if (KmBoxNet状态 == true) {
        kmNet_mouse_left(1);
        kmNet_mouse_left(0);
    }
    else if (KmBoxBPro状态 == true) {
        char cmd[1024] = { 0 };
        sprintf_s(cmd, "km.left(1)\r\n");
        KmBox::write(cmd);
        sprintf_s(cmd, "km.left(0)\r\n");
        KmBox::write(cmd);
    }
    else {
        INPUT down = {}; down.type = INPUT_MOUSE; down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN; SendInput(1, &down, sizeof(INPUT));
        INPUT up = {}; up.type = INPUT_MOUSE; up.mi.dwFlags = MOUSEEVENTF_LEFTUP; SendInput(1, &up, sizeof(INPUT));
    }
}

bool 左键已按下 = false;

void LeftClick2() {

    // 原来的逻辑保持不变
    if (KmBoxNet状态 == true) {
        kmNet_mouse_left(1);
        左键已按下 = true;
    }
    else if (KmBoxBPro状态 == true) {
        char cmd[1024] = { 0 };
        sprintf_s(cmd, "km.left(1)\r\n");
        KmBox::write(cmd);
        左键已按下 = true;
    }
    else {
        INPUT down = {}; down.type = INPUT_MOUSE; down.mi.dwFlags = MOUSEEVENTF_LEFTDOWN; SendInput(1, &down, sizeof(INPUT));
        左键已按下 = true;
    }
}
void LeftUP2() {
    if (KmBoxNet状态 == true) {
        kmNet_mouse_left(0);
        左键已按下 = false;
    }
    else if (KmBoxBPro状态 == true) {
        char cmd[1024] = { 0 };
        sprintf_s(cmd, "km.left(0)\r\n");
        KmBox::write(cmd);
        左键已按下 = false;
    }
    else {
        INPUT up = {}; up.type = INPUT_MOUSE; up.mi.dwFlags = MOUSEEVENTF_LEFTUP; SendInput(1, &up, sizeof(INPUT));
        左键已按下 = false;
    }
    
}


clock_t 上次按下时间 = 0;
clock_t 上次按住时间 = 0;

void AimThread() {

    int 锁定部位ID = -1;  // 用于保存锁定的部位 ID，初始值为 -1 表示未锁定
    bool 目标丢失 = false; // 标志位，用于标记是否已经处理过丢失目标的情况
    auto startTime2 = std::chrono::steady_clock::now();; // 用于记录开始时间
    auto LastTime = std::chrono::system_clock::now();

    while (!g_exitRequested.load(std::memory_order_relaxed)) {

        //解决扳机卡左键
        static auto 上次按住时间 = std::chrono::steady_clock::now();
        if ((KmBoxBPro状态 || KmBoxNet状态) && 开关.武器.启用扳机)
        {
            if (左键已按下)
            {
                auto 当前时间 = std::chrono::steady_clock::now();
                auto 时间间隔 = std::chrono::duration_cast<std::chrono::milliseconds>(当前时间 - 上次按住时间);
                if (时间间隔.count() >= 开关.武器.持续按住时间)
                {
                    上次按住时间 = 当前时间; // 更新触发时间
                    LeftUP2();    // 再释放左键
                }
            }
        }

        //printf("左键按下状态 = %d\n",左键已按下);


        {
            static auto _aimLast = std::chrono::steady_clock::now();
            auto _aimNow = std::chrono::steady_clock::now();
            if (_aimNow - _aimLast >= std::chrono::seconds(1)) {
                _aimLast = _aimNow;
                printf("[AIM-STAT] 启用=%d 目标=%llu KmNet=%d KmBPro=%d\n",
                    (int)开关.武器.启用自瞄, (unsigned long long)目标玩家.Objaddr,
                    (int)KmBoxNet状态, (int)KmBoxBPro状态);
                fflush(stdout);
            }
        }

        if (开关.武器.启用自瞄 && 目标玩家.Objaddr)
        {
            FVector 自瞄对象坐标;
            bool CanAim = false;

            if (开关.武器.命中框逻辑 == 0)
            {
                for (int d = 0; d < 目标玩家.BoneID.size(); d++)
                {
                    if (开关.武器.hitbox[d]) {
                        bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, d);
                        if (部位可视)
                        {
                            自瞄对象坐标 = 目标玩家.BonePos[d];
                            CanAim = true;
                            break;
                        }
                    }
                }
            }

            if (开关.武器.命中框逻辑 == 1)
            {
                if (!PlayerIsFiring()) {
                    float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                    for (int d = 0; d < 目标玩家.BoneID.size(); d++)
                    {
                        if (开关.武器.hitbox2[d]) {
                            bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, d);
                            if (部位可视)
                            {
                                float 距离 = 计算距离到准星(目标玩家.BonePos[d], px, py);
                                if (距离 < 最小距离) {
                                    最小距离 = 距离;
                                    自瞄对象坐标 = 目标玩家.BonePos[d];
                                    锁定部位ID = d;
                                    CanAim = true;
                                }
                            }
                        }
                    }
                }
                else {
                    // 开火时：锁定已选定的部位，如果不可视则重新寻找
                    if (锁定部位ID != -1) {
                        bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, 锁定部位ID);
                        if (部位可视) {
                            自瞄对象坐标 = 目标玩家.BonePos[锁定部位ID];
                            CanAim = true;
                        }
                        else {
                            // 如果锁定的部位不可视，重新寻找新的可视部位
                            锁定部位ID = -1; // 取消当前锁定
                            float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                            for (int d = 0; d < 目标玩家.BoneID.size(); d++) {
                                if (开关.武器.hitbox[d]) {
                                    bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, d);
                                    if (部位可视) {
                                        float 距离 = 计算距离到准星(目标玩家.BonePos[d], px, py);
                                        if (距离 < 最小距离) {
                                            最小距离 = 距离;
                                            自瞄对象坐标 = 目标玩家.BonePos[d];
                                            锁定部位ID = d; // 保存新的锁定部位 ID
                                            CanAim = true;
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                if (CanAim && key.IsKeyDown(开关.武器.锁头按键))
                {
                    自瞄对象坐标 = 目标玩家.BonePos[0];
                }
            }

            if (开关.武器.命中框逻辑 == 2)
            {
                int Boneindex = -1;
                if (开关.武器.自瞄部位 == 0)
                {
                    Boneindex = 0;
                }
                if (开关.武器.自瞄部位 == 1)
                {
                    Boneindex = 2;
                }
                if (开关.武器.自瞄部位 == 2)
                {
                    Boneindex = 4;
                }
                if (开关.武器.自瞄部位 == 3)
                {
                    Boneindex = 14;
                }

                if (key.IsKeyDown(开关.武器.锁头按键))
                {
                    Boneindex = 0;
                }

                if (Boneindex != -1)
                {
                    bool 优先部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, Boneindex);
                    if (优先部位可视)
                    {
                        自瞄对象坐标 = 目标玩家.BonePos[Boneindex];
                        CanAim = true;
                    }
                    else
                    {
                        if (!PlayerIsFiring()) {
                            float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                            for (int d = 0; d < 目标玩家.BoneID.size(); d++)
                            {

                                bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, d);
                                if (部位可视)
                                {
                                    float 距离 = 计算距离到准星(目标玩家.BonePos[d], px, py);
                                    if (距离 < 最小距离) {
                                        最小距离 = 距离;
                                        自瞄对象坐标 = 目标玩家.BonePos[d];
                                        锁定部位ID = d;
                                        CanAim = true;
                                    }
                                }

                            }
                        }
                        else {
                            // 开火时：锁定已选定的部位，如果不可视则重新寻找
                            if (锁定部位ID != -1) {
                                bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, 锁定部位ID);
                                if (部位可视) {
                                    自瞄对象坐标 = 目标玩家.BonePos[锁定部位ID];
                                    CanAim = true;
                                }
                                else {
                                    // 如果锁定的部位不可视，重新寻找新的可视部位
                                    锁定部位ID = -1; // 取消当前锁定
                                    float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                                    for (int d = 0; d < 目标玩家.BoneID.size(); d++) {

                                        bool 部位可视 = RTModel::GetBoneVis(目标玩家.Objaddr, d);
                                        if (部位可视) {
                                            float 距离 = 计算距离到准星(目标玩家.BonePos[d], px, py);
                                            if (距离 < 最小距离) {
                                                最小距离 = 距离;
                                                自瞄对象坐标 = 目标玩家.BonePos[d];
                                                锁定部位ID = d; // 保存新的锁定部位 ID
                                                CanAim = true;
                                            }
                                        }

                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (开关.武器.启用预判 && CanAim)
            {
                自瞄对象坐标 = 目标玩家.GetVelocity(自瞄对象坐标, SnapshotCamera().Location, LastBulletSpeedSnapshot());
            }

            if (CanAim)
            {
                上次目标玩家 = 目标玩家;
                FVector2D MoveXY = GetMoveXY(自瞄对象坐标, 开关.武器.算法压枪,开关.武器.算法压枪强度, 开关.武器.自瞄强度);
                if (key.IsKeyDown(开关.武器.自瞄按键1) || key.IsKeyDown(开关.武器.自瞄按键2))
                {
                    锁定 = true;
                    AimBotAPI3(MoveXY,开关.武器.自瞄平滑X / 2, 开关.武器.自瞄平滑Y);
                }
                else
                {
                    锁定 = false;
                }
            }
            else
            {
                锁定 = false;
            }
        }
        else
        {
            锁定 = false;
        }

        if (开关.武器.启用扳机)
        {
            if (扳机目标玩家.Objaddr)
            {
                目标丢失 = false; // 重置标志位，因为目标未丢失
                FVector 扳机对象坐标;
                bool CanAim = false;
                float 容错倍数 = 11;

                if (开关.武器.扳机命中框逻辑 == 0)
                {
                    for (int d = 0; d < 扳机目标玩家.BoneID.size(); d++)
                    {
                        if (开关.武器.扳机hitbox[d]) {
                            bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, d);
                            if (部位可视)
                            {
                                if (d == 0)
                                {
                                    容错倍数 = 7.5;
                                }
                                if (d == 2 || d == 3 || d == 4)
                                {
                                    容错倍数 = 5;
                                }
                                扳机对象坐标 = 扳机目标玩家.BonePos[d];
                                CanAim = true;
                                break;
                            }
                        }
                    }
                }

                if (开关.武器.扳机命中框逻辑 == 1)
                {
                    if (!PlayerIsFiring() && !扳机锁定) {
                        float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                        for (int d = 0; d < 扳机目标玩家.BoneID.size(); d++)
                        {
                            if (开关.武器.扳机hitbox2[d]) {
                                bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, d);
                                if (部位可视)
                                {
                                    float 距离 = 计算距离到准星(扳机目标玩家.BonePos[d], px, py);
                                    if (距离 < 最小距离) {
                                        最小距离 = 距离;
                                        if (d == 0)
                                        {
                                            容错倍数 = 7.5;
                                        }
                                        if (d == 2 || d == 3 || d == 4)
                                        {
                                            容错倍数 = 5;
                                        }
                                        扳机对象坐标 = 扳机目标玩家.BonePos[d];
                                        锁定部位ID = d;
                                        CanAim = true;
                                    }
                                }
                            }
                        }
                    }
                    else {
                        // 开火时：锁定已选定的部位，如果不可视则重新寻找
                        if (锁定部位ID != -1) {
                            bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, 锁定部位ID);
                            if (部位可视) {
                                if (锁定部位ID == 0)
                                {
                                    容错倍数 = 7.5;
                                }
                                if (锁定部位ID == 2 || 锁定部位ID == 3 || 锁定部位ID == 4)
                                {
                                    容错倍数 = 5;
                                }
                                扳机对象坐标 = 扳机目标玩家.BonePos[锁定部位ID];
                                CanAim = true;
                            }
                            else {
                                // 如果锁定的部位不可视，重新寻找新的可视部位
                                锁定部位ID = -1; // 取消当前锁定
                                float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                                for (int d = 0; d < 扳机目标玩家.BoneID.size(); d++) {
                                    if (开关.武器.扳机hitbox[d]) {
                                        bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, d);
                                        if (部位可视) {
                                            float 距离 = 计算距离到准星(扳机目标玩家.BonePos[d], px, py);
                                            if (距离 < 最小距离) {
                                                最小距离 = 距离;
                                                if (d == 0)
                                                {
                                                    容错倍数 = 7.5;
                                                }
                                                if (d == 2 || d == 3 || d == 4)
                                                {
                                                    容错倍数 = 5;
                                                }
                                                扳机对象坐标 = 扳机目标玩家.BonePos[d];
                                                锁定部位ID = d; // 保存新的锁定部位 ID
                                                CanAim = true;
                                            }
                                        }
                                    }
                                }
                            }
                        }


                    }

                    if (CanAim && key.IsKeyDown(开关.武器.扳机锁头按键))
                    {
                        扳机对象坐标 = 扳机目标玩家.BonePos[0];
                    }
                }

                if (开关.武器.扳机命中框逻辑 == 2)
                {
                    int Boneindex = -1;
                    if (开关.武器.扳机部位 == 0)
                    {
                        Boneindex = 0;
                    }
                    if (开关.武器.扳机部位 == 1)
                    {
                        Boneindex = 2;
                    }
                    if (开关.武器.扳机部位 == 2)
                    {
                        Boneindex = 4;
                    }
                    if (开关.武器.扳机部位 == 3)
                    {
                        Boneindex = 14;
                    }

                    if (key.IsKeyDown(开关.武器.扳机锁头按键))
                    {
                        Boneindex = 0;
                    }

                    if (Boneindex != -1)
                    {
                        bool 优先部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, Boneindex);
                        if (优先部位可视)
                        {
                            if (Boneindex == 0)
                            {
                                容错倍数 = 7.5;
                            }
                            if (Boneindex == 2 || Boneindex == 3 || Boneindex == 4)
                            {
                                容错倍数 = 5;
                            }
                            扳机对象坐标 = 扳机目标玩家.BonePos[Boneindex];
                            CanAim = true;
                        }
                        else
                        {
                            if (!PlayerIsFiring()) {
                                float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                                for (int d = 0; d < 扳机目标玩家.BoneID.size(); d++)
                                {

                                    bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, d);
                                    if (部位可视)
                                    {
                                        float 距离 = 计算距离到准星(扳机目标玩家.BonePos[d], px, py);
                                        if (距离 < 最小距离) {
                                            最小距离 = 距离;
                                            if (d == 0)
                                            {
                                                容错倍数 = 7.5;
                                            }
                                            if (d == 2 || d == 3 || d == 4)
                                            {
                                                容错倍数 = 5;
                                            }
                                            扳机对象坐标 = 扳机目标玩家.BonePos[d];
                                            锁定部位ID = d;
                                            CanAim = true;
                                        }
                                    }

                                }
                            }
                            else {
                                // 开火时：锁定已选定的部位，如果不可视则重新寻找
                                if (锁定部位ID != -1) {
                                    bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, 锁定部位ID);
                                    if (部位可视) {
                                        if (锁定部位ID == 0)
                                        {
                                            容错倍数 = 7.5;
                                        }
                                        if (锁定部位ID == 2 || 锁定部位ID == 3 || 锁定部位ID == 4)
                                        {
                                            容错倍数 = 5;
                                        }
                                        扳机对象坐标 = 扳机目标玩家.BonePos[锁定部位ID];
                                        CanAim = true;
                                    }
                                    else {
                                        // 如果锁定的部位不可视，重新寻找新的可视部位
                                        锁定部位ID = -1; // 取消当前锁定
                                        float 最小距离 = FLT_MAX; // 初始化为最大浮点值

                                        for (int d = 0; d < 扳机目标玩家.BoneID.size(); d++) {

                                            bool 部位可视 = RTModel::GetBoneVis(扳机目标玩家.Objaddr, d);
                                            if (部位可视) {
                                                float 距离 = 计算距离到准星(扳机目标玩家.BonePos[d], px, py);
                                                if (距离 < 最小距离) {
                                                    最小距离 = 距离;
                                                    if (d == 0)
                                                    {
                                                        容错倍数 = 7.5;
                                                    }
                                                    if (d == 2 || d == 3 || d == 4)
                                                    {
                                                        容错倍数 = 5;
                                                    }
                                                    扳机对象坐标 = 扳机目标玩家.BonePos[d];
                                                    锁定部位ID = d; // 保存新的锁定部位 ID
                                                    CanAim = true;
                                                }
                                            }

                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                if (开关.武器.扳机启用预判 && CanAim)
                {
                    扳机对象坐标 = 扳机目标玩家.GetVelocity(扳机对象坐标, SnapshotCamera().Location, LastBulletSpeedSnapshot());
                }

                if (CanAim)
                {
                    上次扳机目标玩家 = 扳机目标玩家;
                    FVector2D MoveXY = GetMoveXY(扳机对象坐标, 开关.武器.扳机算法压枪, 开关.武器.扳机算法压枪强度,开关.武器.扳机强度);
                    bool shouldPerformAction = false;

                    FQuat Box;
                    FMinimalViewInfo camSnap; FMatrix matSnap;
                    SnapshotCameraMatrix(camSnap, matSnap);
                    if (WorldToScreen4D(扳机对象坐标, Box, matSnap, camSnap))
                    {
                        FVector2D 扳机对象屏幕点;
                        float 扳机容错 = Box.W / 容错倍数;
                        if (PlayerFiringMode() == 0) 扳机容错 *= 2.0f;

                        if (WorldToScreen2D(扳机对象坐标, 扳机对象屏幕点, matSnap, camSnap))
                        {
                            if (扳机对象屏幕点.X >= 开关.准星x - 扳机容错 && 扳机对象屏幕点.X <= 开关.准星x + 扳机容错 &&
                                扳机对象屏幕点.Y >= 开关.准星y - 扳机容错 && 扳机对象屏幕点.Y <= 开关.准星y + 扳机容错) {
                                shouldPerformAction = true;
                            }
                        }
                    }

                    if (key.IsKeyDown(开关.武器.扳机按键1) || key.IsKeyDown(开关.武器.扳机按键2))
                    {
                        扳机锁定 = true;

                        if (开关.武器.启用扳机)
                        {
                            if (shouldPerformAction == true)
                            {
                                LeftClick2();
                            }
                        }

                        if (开关.武器.磁性扳机)
                        {
                            AimBotAPI3(MoveXY, 开关.武器.扳机平滑X / 2, 开关.武器.扳机平滑Y);
                        }
                    }
                    else
                    {
                        扳机锁定 = false;
                    }
                }
                else
                {
                    扳机锁定 = false;
                }
            }
            else
            {
                扳机锁定 = false;
            }
        }

        if (开关.模拟压枪 && getWeaponType(GData::LastWeaponID)!= 8 )
        {
            // 处理计时逻辑
            if (!PlayerIsFiring()) {
                // 如果 bIsFiring 从 false 变为 true，开始计时
                startTime2 = std::chrono::steady_clock::now();
            }

            if (开关.模拟压枪)
            {
                auto Curtime = std::chrono::system_clock::now();
                if (Curtime - LastTime > std::chrono::milliseconds(50) && PlayerIsFiring()) {
                    LastTime = Curtime;
                    auto endTime = std::chrono::steady_clock::now();
                    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime2).count();

                    // 判断是否进入第二段后坐力
                    if (duration >= 开关.第二阶段延迟 * 100) {
                        // 第二段后坐力，压枪力度加倍
                        Move(开关.第二阶段X軸力度, 开关.第二阶段Y軸力度);
                    }
                    else {
                        // 第一段后坐力，正常压枪
                        Move(开关.压枪X軸力度, 开关.压枪Y軸力度);
                    }
                }
            }

            if (开关.调试计时)
            {
                if (PlayerIsFiring()) {
                    // 如果 bIsFiring 从 true 变为 false，停止计时并输出结果
                    auto endTime = std::chrono::steady_clock::now();
                    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime2).count();
                    std::cout << "第二阶段延迟应设置为: " << duration / 100 << std::endl;
                }
            }
        }

        Sleep(1);
    }
}
