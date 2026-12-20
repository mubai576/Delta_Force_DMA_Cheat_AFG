#include"Draw.h"
#include "../Imguibase/imguibase.h"
#include "../Function/Function.h"
#include "../RTModel/RTModel.h"
#include "../AimBot/AimBot.h"
#include "../Imgui/esp_preview.h"
#include <filesystem>
#include <unordered_map>
#include <mutex>
std::unordered_map<uint64_t, float> playerConditionTimer; // 假设玩家 ID 是 int 类型
static float 最近距离 = FLT_MAX;
static FVector2D 最近头骨骼点;

// 定义比较函数，用于按价格从高到低排序
bool CompareByPriceDesc(const Pickup& a, const Pickup& b) {
    return a.InitialGuidePrice > b.InitialGuidePrice;
}



// ===== 大地图绘制（样式参考 解密1203 网页雷达） =====
namespace {
ImColor BigMapTeamColor(int TeamId)
{
    // 1203 雷达 TEAM_COLORS 调色板，按 TeamId 循环取色。
    static const ImColor colors[] = {
        ImColor(0x45, 0xd6, 0xff), ImColor(0xff, 0x9f, 0x43),
        ImColor(0xb4, 0x7c, 0xff), ImColor(0x2e, 0xe6, 0xa6),
        ImColor(0xff, 0x6b, 0x9d), ImColor(0xff, 0xd1, 0x66),
        ImColor(0x7f, 0x9c, 0xff), ImColor(0xff, 0x7f, 0x6b),
        ImColor(0x8d, 0xe0, 0x6a), ImColor(0xe8, 0x79, 0xf9),
    };
    if (TeamId > 0) {
        return colors[(TeamId - 1) % (sizeof(colors) / sizeof(colors[0]))];
    }
    return ImColor(0x8a, 0xa5, 0xb3);
}

ImColor BigMapQualityColor(int Quality)
{
    // 1203 雷达 qualityColors（0=未知，1~6 对应品质）。
    static const ImColor colors[] = {
        ImColor(0x8a, 0x9a, 0xa5), ImColor(0xd9, 0xed, 0xf8),
        ImColor(0x66, 0xd1, 0x7a), ImColor(0x4d, 0xb7, 0xff),
        ImColor(0xbd, 0x7d, 0xff), ImColor(0xff, 0xd1, 0x5c),
        ImColor(0xff, 0x5d, 0x73),
    };
    if (Quality >= 0 && Quality <= 6) return colors[Quality];
    return colors[0];
}

// UTF-8 取前 MaxChars 个字符（超出加省略号），对应 1203 雷达 shortName。
std::string BigMapShortName(const std::string& Name, size_t MaxChars = 10)
{
    size_t count = 0;
    for (size_t i = 0; i < Name.size(); ++i) {
        if ((static_cast<unsigned char>(Name[i]) & 0xC0) != 0x80) {
            if (count == MaxChars) return Name.substr(0, i) + u8"…";
            ++count;
        }
    }
    return Name;
}

std::string BigMapFirstChar(const std::string& Name)
{
    if (Name.empty()) return "?";
    const unsigned char lead = static_cast<unsigned char>(Name[0]);
    size_t len = 1;
    if ((lead & 0xE0) == 0xC0) len = 2;
    else if ((lead & 0xF0) == 0xE0) len = 3;
    else if ((lead & 0xF8) == 0xF0) len = 4;
    if (len > Name.size()) return "?";
    return Name.substr(0, len);
}

bool BigMapOnScreen(const FVector2D& s)
{
    if (!std::isfinite(s.X) || !std::isfinite(s.Y)) return false;
    const float w = GameCamera.ScreenSize.X, h = GameCamera.ScreenSize.Y;
    return s.X >= -20.f && s.Y >= -20.f && s.X <= w + 20.f && s.Y <= h + 20.f &&
           !(s.X == 0.f && s.Y == 0.f);
}

// 与 1203 网页雷达 coordLimit=100000 一致：坐标绝对值越界视为迷雾玩家。
// 游戏对超出网络相关性的远端玩家会把 Root Z 写成 -200000（mesh 约 -200086）
// 并停止更新该 Actor 的 Transform，客户端内存里不再有其实时位置。
bool BigMapIsFog(const FVector& Pos)
{
    constexpr float kCoordLimit = 100000.f;
    return !std::isfinite(Pos.X) || !std::isfinite(Pos.Y) || !std::isfinite(Pos.Z) ||
           std::fabs(Pos.X) > kCoordLimit || std::fabs(Pos.Y) > kCoordLimit ||
           std::fabs(Pos.Z) > kCoordLimit;
}

struct BigMapResolveEntry { FVector pos; std::chrono::steady_clock::time_point seen; };
struct BigMapResolveState {
    std::mutex mtx;
    std::unordered_map<uint64_t, BigMapResolveEntry> cache;
    std::chrono::steady_clock::time_point lastSweep = std::chrono::steady_clock::now();
};
BigMapResolveState& GetBigMapResolveState()
{
    static BigMapResolveState s;
    return s;
}

// 与 1203 网页 rawPoints() 一致：越界(迷雾)坐标不按原始哨兵值绘制。
// 有效坐标写入该玩家最后有效位置；越界时仅在开启迷雾开关且存在历史有效
// 坐标时，用最后有效位置画带 ? 的标记；从未拿到有效坐标的玩家直接隐藏，
// 避免把 Z=-200000 的冻结位置当成实时坐标显示。
bool BigMapResolvePlayerPos(uint64_t Key, const FVector& Raw, bool ShowFog,
                            FVector& Out, bool& Fog)
{
    auto& st = GetBigMapResolveState();
    std::lock_guard<std::mutex> lk(st.mtx);
    auto& cache = st.cache;
    auto& lastSweep = st.lastSweep;
    const auto now = std::chrono::steady_clock::now();
    if (now - lastSweep >= std::chrono::seconds(5)) {
        lastSweep = now;
        for (auto it = cache.begin(); it != cache.end();) {
            if (now - it->second.seen > std::chrono::seconds(60)) it = cache.erase(it);
            else ++it;
        }
    }
    if (!std::isfinite(Raw.X) || !std::isfinite(Raw.Y) || !std::isfinite(Raw.Z)) return false;
    if (!BigMapIsFog(Raw) && !(Raw.X == 0.f && Raw.Y == 0.f)) {
        cache[Key] = BigMapResolveEntry{Raw, now};
        Out = Raw;
        Fog = false;
        return true;
    }
    const auto it = cache.find(Key);
    if (it == cache.end()) return false;
    it->second.seen = now;
    if (!ShowFog) return false;
    Out = it->second.pos;
    Fog = true;
    return true;
}

// 1203 风格干员头像：<程序目录>/avatars/<HeroID>.png，按需加载并缓存。
struct BigMapAvatarTexture
{
    ID3D11ShaderResourceView* srv = nullptr;
    int width = 0;
    int height = 0;
};

const BigMapAvatarTexture* BigMapGetAvatar(uint64_t HeroId)
{
    if (HeroId == 0) return nullptr;
    static std::unordered_map<uint64_t, BigMapAvatarTexture> cache;
    auto it = cache.find(HeroId);
    if (it != cache.end())
        return it->second.srv ? &it->second : nullptr;

    BigMapAvatarTexture entry;
    std::error_code ec;
    const auto file = std::filesystem::current_path(ec) / "avatars" /
                      (std::to_string(HeroId) + ".png");
    if (!ec && std::filesystem::exists(file, ec) && !ec) {
        int w = 0, h = 0;
        if (LoadTextureFromFile(file.string().c_str(), &entry.srv, &w, &h)) {
            entry.width = w;
            entry.height = h;
        }
    }
    auto inserted = cache.emplace(HeroId, entry);
    return inserted.first->second.srv ? &inserted.first->second : nullptr;
}

// 绘制 1203 风格玩家标记：干员头像/深色圆底 + 队伍色描边/朝向箭头 + 血量外环 + 名称描边。
void DrawBigMapPlayerMarker(ImDrawList* Draw, const FVector2D& s, const FVector2D& a,
                            const ImColor& color, bool downed, bool hasVitals,
                            float healthFrac, bool isLocal, uint64_t heroId,
                            const std::string& rawName, bool fog = false)
{
    // 原默认圆点大小=10 时半径都只有 10px，头像偏小；按 1.8 倍放大（默认 18px）。
    const float radius = (std::max)(10.0f, (std::min)(32.0f, 开关.大地图雷达圆点大小 * 1.8f));
    const float lw = (std::max)(2.5f, radius * 0.25f);
    const ImVec2 center(s.X, s.Y);
    const ImColor markerColor = fog
        ? ImColor(color.Value.x, color.Value.y, color.Value.z, color.Value.w * 0.45f)
        : color;
    const ImColor ringBase = fog ? ImColor(0x8a, 0x96, 0x9e, 110)
        : (hasVitals ? ImColor(0x8a, 0x96, 0x9e) : color);
    const ImColor ringFill = markerColor;

    if (!downed) {
        const float dx = a.X - s.X, dy = a.Y - s.Y;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len > 0.001f) {
            const float nx = dx / len, ny = dy / len;
            const float tipDist = radius + (std::max)(6.0f, radius * 0.6f);
            const float baseDist = radius + (std::max)(3.0f, radius * 0.25f);
            const float half = (std::max)(3.0f, radius * 0.25f);
            const ImVec2 tip(s.X + nx * tipDist, s.Y + ny * tipDist);
            const ImVec2 base(s.X + nx * baseDist, s.Y + ny * baseDist);
            const ImVec2 perp(-ny * half, nx * half);
            Draw->AddTriangleFilled(tip, ImVec2(base.x + perp.x, base.y + perp.y),
                                    ImVec2(base.x - perp.x, base.y - perp.y), markerColor);
        }
    }

    Draw->AddCircleFilled(center, radius, ImColor(0x0b, 0x17, 0x20), 32);

    const std::string shortName = BigMapShortName(rawName);
    const BigMapAvatarTexture* avatar = BigMapGetAvatar(heroId);
    if (avatar && avatar->srv && avatar->width > 0 && avatar->height > 0) {
        // 1203 做法：取头像居中正方形并按圆形裁剪（128x169 立绘裁中间的头像区域）。
        const float inner = (std::max)(2.0f, radius - 1.0f);
        const float iw = static_cast<float>(avatar->width);
        const float ih = static_cast<float>(avatar->height);
        const float side = (std::min)(iw, ih);
        const float sx = (iw - side) * 0.5f;
        const float sy = (ih - side) * 0.5f;
        const ImVec2 uv0(sx / iw, sy / ih);
        const ImVec2 uv1((sx + side) / iw, (sy + side) / ih);
        const ImU32 tint = fog ? IM_COL32(168, 178, 188, 150)
            : (downed ? IM_COL32(156, 166, 174, 255) : IM_COL32(255, 255, 255, 255));
        Draw->AddImageRounded(avatar->srv, ImVec2(s.X - inner, s.Y - inner),
                              ImVec2(s.X + inner, s.Y + inner), uv0, uv1, tint,
                              inner, ImDrawFlags_RoundCornersAll);
        if (downed)
            Draw->AddCircleFilled(center, inner, ImColor(123, 135, 144, 118), 32);
    } else {
        const std::string mark = BigMapFirstChar(shortName);
        const float markSize = (std::max)(8.0f, radius * 0.9f);
        const ImVec2 markTextSize = ImGui::CountTextSize(font::calibri_bold_hint, mark.c_str(), markSize);
        Draw->AddCircleFilled(center, (std::max)(1.0f, radius - 1.0f),
                              ImColor(markerColor.Value.x, markerColor.Value.y, markerColor.Value.z, 0.72f), 32);
        Draw->AddText(font::calibri_bold_hint, markSize,
                      ImVec2(s.X - markTextSize.x * 0.5f, s.Y - markTextSize.y * 0.5f),
                      IM_COL32(255, 255, 255, 255), mark.c_str());
    }

    if (fog) {
        // 1203 迷雾标记：头像上叠加半透明白色 "?"，提示该坐标为最后已知位置。
        const char* qmark = "?";
        const float qSize = (std::max)(10.0f, radius * 1.35f);
        const ImVec2 qsz = ImGui::CountTextSize(font::calibri_bold_hint, qmark, qSize);
        Draw->AddText(font::calibri_bold_hint, qSize,
                      ImVec2(s.X - qsz.x * 0.5f + 1.5f, s.Y - qsz.y * 0.5f + 1.5f),
                      IM_COL32(4, 14, 22, 140), qmark);
        Draw->AddText(font::calibri_bold_hint, qSize,
                      ImVec2(s.X - qsz.x * 0.5f, s.Y - qsz.y * 0.5f),
                      IM_COL32(255, 255, 255, 205), qmark);
    }

    if (hasVitals) {
        Draw->AddCircle(center, radius, ringBase, 32, lw);
        if (healthFrac > 0.001f) {
            const float a0 = -3.14159265f * 0.5f;
            Draw->PathArcTo(center, radius, a0, a0 + 6.2831853f * (std::min)(1.0f, healthFrac), 32);
            Draw->PathStroke(ringFill, 0, lw);
        }
    } else {
        Draw->AddCircle(center, radius, ringBase, 32, lw);
    }

    if (isLocal) {
        Draw->AddCircle(center, radius + lw, ImColor(255, 255, 255, 166), 32, 1.0f);
    }

    if (!downed) {
        const float fontSize = 开关.大地图雷达字体大小;
        if (fontSize > 0.0f) {
            const std::string label = shortName;
            const ImVec2 labelSize = ImGui::CountTextSize(font::calibri_bold_hint, label.c_str(), fontSize);
            const float labelY = s.Y - radius - (std::max)(6.0f, radius * 0.6f) - labelSize.y;
            绘制字体描边(fontSize, s.X - labelSize.x * 0.5f, labelY, ImColor(255, 255, 255, 255), label.c_str());
        }
    }
}

// 大地图高价值物资：1203 雷达风格菱形标记，按品质色 + 名称/价值标签。
void DrawBigMapHighValueLoot(ImDrawList* Draw, const std::vector<Pickup>& pickups)
{
    if (!开关.绘制大地图雷达 || 开关.大战场 || 开关.靶场 || !Map::DrawMap) return;
    const int limit = 开关.高价值物资表数量过滤;
    if (limit <= 0) return;
    const float minPrice = 开关.高价值物资表价格过滤;

    struct Entry { const Pickup* item; float priceW; };
    std::vector<Entry> entries;
    entries.reserve(pickups.size());
    for (const auto& item : pickups) {
        if (item.Objaddr == 0 || item.Name.empty()) continue;
        const FVector& pos = item.RelativeLocation;
        if (!std::isfinite(pos.X) || !std::isfinite(pos.Y)) continue;
        if (pos.X == 0.f && pos.Y == 0.f) continue;
        const float priceW = std::floor((static_cast<float>(item.InitialGuidePrice) / 10000.0f) * 100.0f) / 100.0f;
        if (priceW <= 开关.物品价格过滤 || priceW <= minPrice) continue;
        if (item.Quality == 1 && !开关.一级物品) continue;
        if (item.Quality == 2 && !开关.二级物品) continue;
        if (item.Quality == 3 && !开关.三级物品) continue;
        if (item.Quality == 4 && !开关.四级物品) continue;
        if (item.Quality == 5 && !开关.五级物品) continue;
        if (item.Quality == 6 && !开关.六级物品) continue;
        entries.push_back({ &item, priceW });
    }
    if (entries.empty()) return;
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.priceW != b.priceW) return a.priceW > b.priceW;
        return a.item->InitialGuidePrice > b.item->InitialGuidePrice;
    });
    if (static_cast<int>(entries.size()) > limit) entries.resize(static_cast<size_t>(limit));

    const float r = (std::max)(4.0f, (std::min)(10.0f, 开关.大地图雷达圆点大小 * 0.6f));
    const float fontSize = 开关.大地图雷达字体大小 > 0.0f ? (std::max)(9.0f, 开关.大地图雷达字体大小 - 2.0f) : 0.0f;
    for (const auto& e : entries) {
        FVector2D s, a;
        Map::GetMapScreenPos(e.item->RelativeLocation, 0.0f, s, a);
        if (!BigMapOnScreen(s)) continue;
        const ImColor color = BigMapQualityColor(e.item->Quality);
        const ImVec2 top(s.X, s.Y - r), right(s.X + r, s.Y), bottom(s.X, s.Y + r), left(s.X - r, s.Y);
        Draw->AddQuadFilled(top, right, bottom, left, color);
        const ImVec2 outline[4] = { top, right, bottom, left };
        Draw->AddPolyline(outline, 4, IM_COL32(0x06, 0x10, 0x19, 255), ImDrawFlags_Closed, 2.0f);

        if (fontSize > 0.0f) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << e.priceW;
            std::string price = oss.str();
            while (price.size() > 1 && price.back() == '0') price.pop_back();
            if (!price.empty() && price.back() == '.') price.pop_back();
            const std::string label = e.item->Name + " " + price + u8"万";
            const ImVec2 labelSize = ImGui::CountTextSize(font::calibri_bold_hint, label.c_str(), fontSize);
            const float labelY = s.Y - r - 9.0f - labelSize.y;
            绘制字体描边(fontSize, s.X - labelSize.x * 0.5f, labelY, color, label.c_str());
        }
    }
}
} // namespace

// Clears the last-known-position cache on world change so recycled actor
// addresses cannot show a previous match's ghost marker.
void BigMapResetPlayerCache()
{
    auto& st = GetBigMapResolveState();
    std::lock_guard<std::mutex> lk(st.mtx);
    st.cache.clear();
    st.lastSweep = std::chrono::steady_clock::now();
}

void Draw()
{
    ImDrawList* Draw = ImGui::GetForegroundDrawList();
    // [相机快照] Draw 入口持 CamLock 拷贝相机/矩阵到本线程局部，全程用快照投影。
    // 根因: ScatterCamera 在 CamLock 下写 GData::ACamera/AMatrix, 绘制线程裸读 -> 撕裂读(半新半旧相机)
    // -> 所有投影(框/骨/血)逐帧抖动=闪。持 shared 锁拷快照后本帧一致, 消除撕裂。
    FMinimalViewInfo DrawCam; FMatrix DrawMat;
    { extern std::shared_mutex CamLock; std::shared_lock<std::shared_mutex> _cl(CamLock); DrawCam = GData::ACamera; DrawMat = GData::AMatrix; }
    // [玩家快照] ScatterBoxData 写 LPlayere 时持 PlayerLock 独占锁；绘制线程一次拷贝所需字段。
    int drawWeaponType = 0;
    FRotator drawRecoil{};
    FVector drawSelfPos{};
    float drawAmmoCount = 0.0f;
    bool drawZooming = false;
    uint64_t drawLastOwnerUin = 0;
    uint32_t drawSelfTeamId = 0;
    uint64_t drawSelfHeroId = 0;
    {
        extern std::shared_mutex PlayerLock;
        std::shared_lock<std::shared_mutex> _pl(PlayerLock);
        drawWeaponType = GData::LPlayere.WeaponType;
        drawRecoil = GData::LPlayere.Recoil;
        drawSelfPos = GData::LPlayere.RelativeLocation;
        drawAmmoCount = GData::LPlayere.WeaponAmmoCount;
        drawZooming = GData::LPlayere.bIsZooming;
        drawLastOwnerUin = GData::LPlayere.LastOwnerUin;
        drawSelfTeamId = GData::LPlayere.TeamId;
        drawSelfHeroId = static_cast<uint64_t>(GData::LPlayere.HeroID);
    }
    std::vector<Character> ACharacter;
    std::vector<Pickup> APickup;
    std::vector<Pickup> ADbug;
    std::vector<Box> ABox;
    std::vector<Box> ADBox;
    std::vector<CodedLock> ACodedLock;
    std::vector<Exit> AExit;

    DrawA.lock_shared();
    APickup = GData::APickup;
    ADbug = GData::ADbug;
    ACodedLock = GData::ACodedLock;
    AExit = GData::AExit;
    DrawA.unlock_shared();

    DrawB.lock_shared();
    ACharacter = GData::DrawACharacter;
    DrawB.unlock_shared();


    DrawC.lock_shared();
    ABox = GData::DrawABox;
    ADBox = GData::DrawADBox;
    DrawC.unlock_shared();

    const float Scale = (float)16.f / 14.f;
    float Size = 开关.玩家预警大小 * Scale;
    float AngleXSize = 3.f * Scale;
    float AngleYSize = 8.f * Scale;
    // 获取摄像机的方向向量（前方向）
    ImVec2 CameraForward = ImVec2(cos(DrawCam.Rotation.Yaw * M_PI / 180), sin(DrawCam.Rotation.Yaw * M_PI / 180));

    // 获取配置中的视场角（FOV），假设单位为度
    float FOV = DrawCam.FOV; // 例如 90 度
    float HalfFOV = FOV / 2.0f;
    int 百米预警人数 = 0;

    float FOVRatio = GameCamera.ScreenSize.X / DrawCam.FOV;
    float 自瞄范围 = (开关.武器.自瞄范围 * 10) * (16.0f * 0.01);
    float 扳机范围 = (开关.武器.扳机范围 * 10) * (16.0f * 0.01);

    if (开关.武器.自瞄动态范围)
    {
        自瞄范围 = (开关.武器.自瞄范围 * 10) * (FOVRatio * 0.01);
    }
    if (开关.武器.扳机动态范围)
    {
        扳机范围 = (开关.武器.扳机范围 * 10) * (FOVRatio * 0.01);
    }

    if (drawWeaponType == 8)
    {
        自瞄范围 = 0;
        扳机范围 = 0;
    }

    if (KmBoxNet状态 || KmBoxBPro状态)
    {
        if (开关.武器.显示范围 && 开关.武器.启用自瞄)//自瞄范围 
        {
            Draw->AddCircle({ px,py }, 自瞄范围, ImColor(255, 255, 255, 255), 0, 1.5);
        }

        if (开关.武器.扳机显示范围 && 开关.武器.磁性扳机)//自瞄范围 
        {
            Draw->AddCircle({ px,py }, 扳机范围, ImColor(120, 50, 50, 255), 0, 1.5);
        }
    }

    FVector 视线结束点;
    {
        // 假设你有以下变量的定义
        FVector 摄像机位置 = DrawCam.Location;       // 自行填充摄像机坐标
        FRotator 摄像机旋转 = DrawCam.Rotation + drawRecoil;      // 自行获取旋转角度（度数）
        摄像机旋转.Clamp();

        // ======================== 以下是关键修正 ========================
        const float 视线距离 = 100000;

        // 手动计算三维方向向量
        float yawRad = ToRadians(摄像机旋转.Yaw);
        float pitchRad = ToRadians(摄像机旋转.Pitch);

        // 注意: 使用std::sin/std::cos
        FVector 视线方向;
        视线方向.X = cos(yawRad) * cos(pitchRad);
        视线方向.Y = sin(yawRad) * cos(pitchRad);
        视线方向.Z = sin(pitchRad);

        // 方向向量归一化（手动实现）
        float length = sqrt(
            视线方向.X * 视线方向.X +
            视线方向.Y * 视线方向.Y +
            视线方向.Z * 视线方向.Z
        );
        if (length > 0) {
            视线方向.X /= length;
            视线方向.Y /= length;
            视线方向.Z /= length;
        }
        else {
            视线方向.X = 视线方向.Y = 0;
            视线方向.Z = 1.0f; // 默认向前
        }

        // 计算终点坐标

        视线结束点.X = 摄像机位置.X + 视线方向.X * 视线距离;
        视线结束点.Y = 摄像机位置.Y + 视线方向.Y * 视线距离;
        视线结束点.Z = 摄像机位置.Z + 视线方向.Z * 视线距离;

        // ============ 然后进行投影即可 ============
        FVector2D 屏幕点;
        if (WorldToScreen2D(视线结束点, 屏幕点, DrawMat, DrawCam)) {
            开关.准星x = 屏幕点.X;
            开关.准星y = 屏幕点.Y;
        }
    }

    if (开关.显示准星)
    {
        Draw->AddCircleFilled({ 开关.准星x, 开关.准星y }, 3, ImColor(0, 255, 0, 255));
    }


    double closestDistance = std::numeric_limits<double>::infinity();
    double banjiDistance = std::numeric_limits<double>::infinity();

    bool targetFound = false;//是否有目标
    bool banjiFound = false;//是否有目标

    if (key.IsKeyDown(VK_SHIFT) && false)
    {
        FVector2D 碰撞屏幕点;
        if (!RTModel::DeBugIsVisible(DrawCam.Location, 视线结束点)) {
            //WorldToScreen2D(pzmode.MmodelLocation, 碰撞屏幕点, DrawMat, DrawCam);

            WorldToScreen2D(HitPos, 碰撞屏幕点, DrawMat, DrawCam);

            for (int j = 0; j < pzmode.IndicesCount; ++j)
            {
                uint16_t idx0 = 0;
                uint16_t idx1 = 0;
                uint16_t idx2 = 0;
                if (j * 3 + 2 < pzmode.IndicesCount * 3) // 确保访问的索引不越界
                {
                    idx0 = pzmode.Indices[j * 3 + 0];
                    idx1 = pzmode.Indices[j * 3 + 1];
                    idx2 = pzmode.Indices[j * 3 + 2];
                }

                // 计算顶点坐标
                FVector Vertex0 = pzmode.MmodelLocation + RotateVectorByQuaternion(pzmode.Vertices[idx0] * pzmode.Verticesscale, pzmode.VerticesQ);
                FVector Vertex1 = pzmode.MmodelLocation + RotateVectorByQuaternion(pzmode.Vertices[idx1] * pzmode.Verticesscale, pzmode.VerticesQ);
                FVector Vertex2 = pzmode.MmodelLocation + RotateVectorByQuaternion(pzmode.Vertices[idx2] * pzmode.Verticesscale, pzmode.VerticesQ);
                FVector2D DR0, DR1, DR2;
                if (WorldToScreen2D(Vertex0, DR0, DrawMat, DrawCam))
                {
                    if (WorldToScreen2D(Vertex1, DR1, DrawMat, DrawCam))
                    {
                        if (WorldToScreen2D(Vertex2, DR2, DrawMat, DrawCam))
                        {
                            Draw->AddLine({ DR0.X, DR0.Y }, { DR1.X, DR1.Y }, ImColor(255, 255, 255, 255), 开关.玩家骨骼粗细);
                            Draw->AddLine({ DR1.X, DR1.Y }, { DR2.X, DR2.Y }, ImColor(255, 255, 255, 255), 开关.玩家骨骼粗细);
                            Draw->AddLine({ DR2.X, DR2.Y }, { DR0.X, DR0.Y }, ImColor(255, 255, 255, 255), 开关.玩家骨骼粗细);
                        }
                    }
                }
            }


            Draw->AddCircleFilled({ 碰撞屏幕点.X,碰撞屏幕点.Y }, 3, ImColor(255, 0, 0, 255));
        }

    }

    if (开关.绘制雷达 && (开关.场景 == 3 || 开关.当前地图 != u8"大厅")) {
        Draw->AddCircle({ 开关.雷达左边,开关.雷达顶边 }, 130, ImColor(255, 255, 255, 255), 0, 1);
        //Draw->AddLine({ (float)开关.雷达左边, (float)开关.雷达顶边 - 130 }, { (float)开关.雷达左边, (float)开关.雷达顶边 }, ImColor(255, 255, 255, 255), 1);
        Draw->AddLine({ (float)开关.雷达左边 - 130, (float)开关.雷达顶边 }, { (float)开关.雷达左边 + 130, (float)开关.雷达顶边 }, ImColor(255, 255, 255, 255), 1);
        Draw->AddLine({ (float)开关.雷达左边, (float)开关.雷达顶边 }, { 开关.雷达左边 + 97.5f, 开关.雷达顶边 - 85 }, ImColor(255, 255, 255, 255), 1);
        Draw->AddLine({ (float)开关.雷达左边, (float)开关.雷达顶边 }, { 开关.雷达左边 - 97.5f, 开关.雷达顶边 - 85 }, ImColor(255, 255, 255, 255), 1);
    }


    FVector selfMapPos = drawSelfPos;
    if (std::fabs(selfMapPos.X) < 1.f && std::fabs(selfMapPos.Y) < 1.f)
        selfMapPos = DrawCam.Location;

    if (开关.绘制大地图雷达 && Map::DrawMap)
        DrawBigMapHighValueLoot(Draw, APickup);

    if (开关.绘制大地图雷达 && 开关.显示自己 && Map::DrawMap)
    {
        FVector2D s;
        FVector2D a;
        Map::GetMapScreenPos(selfMapPos, DrawCam.Rotation.Yaw, s, a);
        if (BigMapOnScreen(s))
        {
            const ImColor selfColor = drawSelfTeamId > 0
                ? BigMapTeamColor(static_cast<int>(drawSelfTeamId))
                : ImColor(0x45, 0xd6, 0xff);
            DrawBigMapPlayerMarker(Draw, s, a, selfColor, false, false, 0.0f, true, drawSelfHeroId, u8"本人");
        }
    }

    if ((!开关.靶场 && !开关.大战场) && !Map::DrawMap)
    {
        FVector2D s;
        FVector2D a;
        Map::GetMiniMapScreenPos(selfMapPos, DrawCam.Rotation.Yaw, s, a);
        if (s.X != 0 && s.Y != 0)
        {
            Draw->AddLine({ s.X, s.Y }, { a.X, a.Y }, ImColor(255, 0, 0, 255), 3);
            Draw->AddCircleFilled({ s.X,s.Y }, 8, ImColor(255, 0, 0, 255));
        }
    }


    //人物绘制
    for (size_t i = 0; i < ACharacter.size(); i++)
    {
        Character Player = ACharacter[i];
        int textindex = 0;
        if (开关.血条位置 == 1)
        {
            textindex++;
        }
        FQuat Box;


        if (开关.绘制雷达 && (开关.场景 == 3 || 开关.当前地图 != u8"大厅") && !Player.BisMyTeam)
        {

            FVector2D  Radar = DrawRadar({ selfMapPos.X ,selfMapPos.Y }, { Player.FActor.Translation.X ,Player.FActor.Translation.Y }, DrawCam.Rotation.Yaw, 开关.雷达左边, 开关.雷达顶边);

            // 雷达中心点位置
            float centerX = 开关.雷达左边;
            float centerY = 开关.雷达顶边;
            float radius = 130.0f; // 雷达的半径（圆形）

            // 计算点到圆心的距离
            float distX = Radar.X - centerX;
            float distY = Radar.Y - centerY;
            float distanceSquared = distX * distX + distY * distY;

            // 如果点的距离超过了圆形的半径，调整位置
            if (distanceSquared > radius * radius)
            {
                // 计算归一化的方向向量
                float distance = std::sqrt(distanceSquared);
                float scale = radius / distance; // 缩放比例

                // 重新计算雷达点位置，确保它位于圆形边界上
                Radar.X = centerX + distX * scale;
                Radar.Y = centerY + distY * scale;
            }

            // 根据条件选择颜色
            ImColor selectedColor = GetTeamColor(Player.TeamId); // 默认颜色

            if (开关.绘制人机雷达 && Player.bIsAI)
            {
                Draw->AddCircleFilled({ Radar.X,Radar.Y }, 7, Player.bIsAI ? ImColor(255, 255, 255, 255) : selectedColor);
                绘制字体描边(9, Radar.X - 2, Radar.Y - 5, ImColor(255, 255, 255, 255), std::to_string(Player.TeamId).c_str());
            }
            else if (!Player.bIsAI)
            {
                Draw->AddCircleFilled({ Radar.X,Radar.Y }, 7, Player.bIsAI ? ImColor(255, 255, 255, 255) : selectedColor);
                绘制字体描边(9, Radar.X - 2, Radar.Y - 5, ImColor(255, 255, 255, 255), std::to_string(Player.TeamId).c_str());
            }

        }

        if (开关.绘制大地图雷达 && Map::DrawMap && !Player.bIsAI) {
            // 大地图只绘制真人玩家（含队友/敌人），不绘制任何人机或 Boss。
            FVector ppos;
            bool fog = false;
            if (BigMapResolvePlayerPos(static_cast<uint64_t>(Player.Objaddr),
                                       Player.FActor.Translation,
                                       开关.大地图显示迷雾玩家, ppos, fog))
            {
                FVector2D s, a;
                Map::GetMapScreenPos(ppos, Player.RotationYaw, s, a);
                if (BigMapOnScreen(s))
                {
                    const bool downed = (Player.IsAlive == 3);
                    const bool hasVitals = std::isfinite(Player.MaxHealth) && Player.MaxHealth > 0.01f &&
                                           std::isfinite(Player.CurHealth) && Player.CurHealth >= 0.0f;
                    const float healthFrac = hasVitals
                        ? (std::max)(0.0f, (std::min)(1.0f, Player.CurHealth / Player.MaxHealth))
                        : 0.0f;
                    const ImColor color = downed
                        ? ImColor(0x8a, 0x96, 0x9e)
                        : (Player.TeamId > 0 ? BigMapTeamColor(static_cast<int>(Player.TeamId))
                                             : ImColor(0xe5, 0xed, 0xf2));
                    std::string label = Player.PlayerNamePrivate;
                    if (label.empty()) label = Player.BisMyTeam ? u8"队友" : u8"敌人";
                    DrawBigMapPlayerMarker(Draw, s, a, color, downed, hasVitals, healthFrac, false, static_cast<uint64_t>(Player.HeroID), label, fog);
                }
            }
        }

        //迷你小地图雷达
        if (!Player.bIsAI && !Map::DrawMap && !Player.BisMyTeam)
        {
            FVector2D s, a;
            ImColor selectedColor = GetTeamColor(Player.TeamId); // 默认颜色
            Map::GetMiniMapScreenPos(Player.FActor.Translation, Player.RotationYaw, s, a);

            if (s.X != 0 && s.Y != 0)
            {
                auto Size = ImGui::CountTextSize(font::calibri_bold_hint, std::to_string(Player.TeamId).c_str(), 开关.大地图雷达字体大小);
                ImColor color = Player.bIsAI ? ImColor(255, 255, 255, 255) : selectedColor; // AI 使用白色，非 AI 使用队伍颜色
                Draw->AddLine({ s.X, s.Y }, { a.X, a.Y }, color, 3);
                Draw->AddCircleFilled({ s.X, s.Y }, 开关.大地图雷达圆点大小, color);
                绘制字体描边(开关.大地图雷达字体大小, s.X - 开关.大地图雷达圆点大小 + Size.x / 2, s.Y - 开关.大地图雷达圆点大小, ImColor(255, 255, 255, 255), std::to_string(Player.TeamId).c_str());
            }
        }

        if (Player.BisMyTeam)
            continue;


        if (开关.大战场)
        {
            if (Player.IsAlive != 1)
                continue;
        }

        Player.Dis = GetDis(DrawCam.Location, Player.FActor.Translation);

        if (开关.玩家预警 && !Player.bIsAI)
        {
            if (Player.Dis <= 开关.玩家预警距离)
            {

                // 计算玩家与摄像机之间的向量
                ImVec2 PlayerDirection = ImVec2(Player.FActor.Translation.X - DrawCam.Location.X, Player.FActor.Translation.Y - DrawCam.Location.Y);
                PlayerDirection = Normalize(PlayerDirection); // 归一化

                // 计算玩家方向与摄像机前方向的点积
                float DotProduct = CameraForward.x * PlayerDirection.x + CameraForward.y * PlayerDirection.y;

                // 计算玩家方向与摄像机前方向的夹角（弧度）
                float AngleToPlayer = acos(DotProduct) * 180 / M_PI;

                bool 可预警 = true;
                // 如果玩家在视场角内，跳过绘制
                if (AngleToPlayer <= HalfFOV)
                {
                    可预警 = false;
                }

                if (可预警)
                {
                    if (Player.Dis <= 100)
                    {
                        百米预警人数++;
                    }

                    // 计算玩家与摄像机之间的角度
                    float Angle = atan2(DrawCam.Location.Y - Player.FActor.Translation.Y, DrawCam.Location.X - Player.FActor.Translation.X);
                    // 将弧度转换为角度
                    Angle = Angle * 180 / M_PI;
                    // 调整角度，确保角度值在0到360度之间
                    Angle = DrawCam.Rotation.Yaw + 360 - Angle; // 注意：由于存储顺序的不同，Y实际上是X

                    // 定义三角形的三个顶点
                    ImVec2 A, B, C;
                    // 计算顶点A的位置
                    A.x = (Size + AngleYSize) * sin(Angle * M_PI / 180) + px;
                    A.y = (Size + AngleYSize) * cos(Angle * M_PI / 180) + py;
                    // 计算顶点B的位置
                    B.x = (Size - AngleYSize) * sin((Angle - AngleXSize) * M_PI / 180) + px;
                    B.y = (Size - AngleYSize) * cos((Angle - AngleXSize) * M_PI / 180) + py;
                    // 计算顶点C的位置
                    C.x = (Size - AngleYSize) * sin((Angle + AngleXSize) * M_PI / 180) + px;
                    C.y = (Size - AngleYSize) * cos((Angle + AngleXSize) * M_PI / 180) + py;

                    if (开关.绘制预警距离)
                    {
                        绘制字体描边(开关.玩家文本大小, A.x, A.y, Player.bIsVisual ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家预警颜色), std::to_string(Player.Dis).c_str());
                    }

                    Draw->AddTriangleFilled(A, B, C, Player.bIsVisual ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家预警颜色));

                }
            }
        }

        if (WorldToScreen4D(Player.FActor.Translation, Box, DrawMat, DrawCam) && Player.IsAlive != 2.0f)
        {
            FVector2D 头骨骼点;
            WorldToScreen2D(Player.BonePos[0], 头骨骼点, DrawMat, DrawCam);

            if (!Player.bIsAI)
            {
                if (开关.自定义样式)
                {

                    if (Player.Dis >= 开关.玩家显示距离)continue;

                    if (开关.玩家方框)
                    {
                        DrawBox({ Box.X,Box.Y }, { Box.W,Box.Z }, 开关.玩家方框颜色, 开关.玩家方框粗细);
                    }

                    if (开关.玩家射线)
                    {
                        Draw->AddLine({ px,0 }, { Box.X + (Box.W / 2), Box.Y - 14.0f }, To_ImColor(开关.玩家射线颜色), 开关.玩家方框粗细);
                    }

                    if (开关.玩家骨骼)
                    {
                        //每个骨骼点进行碰撞，得到骨点的可视结果
                        for (int j = 0; j < 18; j++)
                        {
                            FVector2D 起始屏幕骨骼点;
                            FVector2D 结束屏幕骨骼点;

                            FVector 起始骨骼XYZ = Player.BonePos[三角骨骼连线表[j][0]];
                            FVector 结束骨骼XYZ = Player.BonePos[三角骨骼连线表[j][1]];
                            bool 骨骼点可视 = false;
                            if (WorldToScreen2D(起始骨骼XYZ, 起始屏幕骨骼点, DrawMat, DrawCam))
                            {
                                if (WorldToScreen2D(结束骨骼XYZ, 结束屏幕骨骼点, DrawMat, DrawCam))
                                {
                                    if (RTModel::GetBoneVis(Player.Objaddr, 三角骨骼连线表[j][1]))
                                        骨骼点可视 = true;

                                    Draw->AddLine({ 起始屏幕骨骼点.X,起始屏幕骨骼点.Y }, { 结束屏幕骨骼点.X,结束屏幕骨骼点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                }
                            }
                        }
                    }

                    if (开关.玩家头部 && 头骨骼点.X)
                    {
                        bool 骨骼点可视 = false;
                        if (RTModel::GetBoneVis(Player.Objaddr, 0))
                            骨骼点可视 = true;

                        Draw->AddCircle({ 头骨骼点.X,头骨骼点.Y }, Box.W / 7, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家头部颜色), 0, 开关.玩家骨骼粗细);
                    }

                    if (开关.玩家视线 && 头骨骼点.X)
                    {
                        FVector 视线结束XYZ;
                        视线结束XYZ.X = Player.BonePos[0].X + cos(Player.RotationYaw * 3.1415926 / 180) * 100;
                        视线结束XYZ.Y = Player.BonePos[0].Y + sin(Player.RotationYaw * 3.1415926 / 180) * 100;
                        视线结束XYZ.Z = Player.BonePos[0].Z + sin(0 * 3.1415926 / 180) * 100;
                        FVector2D 视线起始屏幕点;
                        FVector2D 视线结束屏幕点;
                        bool 骨骼点可视 = false;
                        if (RTModel::GetBoneVis(Player.Objaddr, 0))
                            骨骼点可视 = true;

                        if (WorldToScreen2D(视线结束XYZ, 视线结束屏幕点, DrawMat, DrawCam)) {
                            Draw->AddLine({ 头骨骼点.X, 头骨骼点.Y }, { 视线结束屏幕点.X, 视线结束屏幕点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家骨骼颜色), 1.5);
                        }

                    }

                    if (开关.被瞄射线 && !开关.大战场)
                    {
                        FVector2D temp = 内存自瞄算法(Player.BonePos[0], DrawCam.Location);
                        float delta = std::abs(temp.X - Player.RotationYaw);

                        // 检查条件
                        if (delta <= 10) {
                            // 如果条件满足，增加计时器
                            playerConditionTimer[Player.Objaddr] += ImGui::GetIO().DeltaTime;
                        }
                        else {
                            // 如果条件不满足，重置计时器
                            playerConditionTimer[Player.Objaddr] = 0.0f;
                        }

                        if (playerConditionTimer[Player.Objaddr] >= 1.0f) {
                            Draw->AddLine({ 头骨骼点.X, 头骨骼点.Y }, { px, GameCamera.ScreenSize.Y }, To_ImColor(开关.被瞄射线颜色), 2);
                        }
                    }

                    if (Player.IsAlive == 3)
                    {
                        std::string a = "";
                        a += u8"以倒地";
                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                        绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y - Size.y - 4, ImColor(255, 0, 0, 255), a.c_str());
                    }

                    if (开关.玩家健康)
                    {
                        DrawHealth(Player.CurHealth, Player.MaxHealth, To_ImColor(开关.玩家健康颜色), Box);
                    }

                    // 初始化计数器和方框
                    int counters[4] = { 0 }; // 0:top, 1:bottom, 2:left, 3:right
                    preview_box box{ {Box.X, Box.Y}, {Box.W, Box.Z} };

                    esp_preview temp;

                    std::vector<item_state> Tmptext = {};

                    Tmptext = esp->text;
                    
                    for (int d = 0; d < Tmptext.size(); d++)
                    {
                        if (esp->text[d].name == u8"[5]")
                        {
                            std::string a = "";
                            if (开关.玩家团队)
                            {
                                a += "[";
                                a += std::to_string(Player.TeamId);
                                a += "]";
                            }
                            Tmptext[d].name = a;
                            Tmptext[d].color = GetTeamColor(Player.TeamId);
                        }

                        if (esp->text[d].name == u8"[威龙]")
                        {
                            std::string a = "";
                            if (开关.玩家英雄)
                            {
                                a += "[";
                                a += GetHeroName(Player.HeroID);
                                a += "]";
                            }
                            Tmptext[d].name = a;
                            Tmptext[d].color = To_ImColor(开关.玩家名称颜色);
                        }

                        if (esp->text[d].name == u8"玩家名称")
                        {
                            std::string a = "";
                            if (开关.玩家名称)
                            {
                                a += Player.PlayerNamePrivate;
                            }
                            Tmptext[d].name = a;
                            Tmptext[d].color = To_ImColor(开关.玩家名称颜色);
                        }


                        if (esp->text[d].name == u8"1337M")
                        {
                            std::string a = "";
                            if (开关.玩家距离)
                            {
                                a += std::to_string(Player.Dis);
                                a += "M";
                            }
                            Tmptext[d].name = a;
                            Tmptext[d].color = To_ImColor(开关.玩家距离颜色);
                        }

                        if (开关.玩家头甲)
                        {

                            int 头 = 0;
                            int 头血 = 0;
                            int 甲 = 0;
                            int 甲血 = 0;

                            头 = Player.EquipTarryLevel[0];
                            头血 = Player.ArmorHP[0];

                            甲 = Player.EquipTarryLevel[1];
                            甲血 = Player.ArmorHP[1];

                            // 绘制头文本
                            std::string 头文本 = "";
                            头文本 += std::to_string(头);
                            头文本 += u8"头";
                            if (开关.玩家头甲耐久)
                            {
                                头文本 += "(";
                                头文本 += std::to_string(头血);
                                头文本 += ")";
                            }
                            ImColor 头色 = LevelGetColor(头);

                            if (头 == 0)
                            {
                                头文本 = "";
                            }

                            // 绘制甲文本
                            std::string 甲文本 = "";
                            甲文本 += std::to_string(甲);
                            甲文本 += u8"甲";
                            if (开关.玩家头甲耐久)
                            {
                                甲文本 += "(";
                                甲文本 += std::to_string(甲血);
                                甲文本 += ")";
                            }
                            ImColor  甲色 = LevelGetColor(甲);

                            if (甲 == 0)
                            {
                                甲文本 = "";
                            }


                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽头甲 && Player.Dis >= 开关.完整信息距离)
                                {
                                    头 = 0;
                                    甲 = 0;
                                }
                            }

                            if (esp->text[d].name == u8"头(45)")
                            {
                                std::string a = "";
                                a += 头文本;
                                Tmptext[d].name = a;
                                Tmptext[d].color = 头色;
                            }

                            if (esp->text[d].name == u8"甲(12)")
                            {
                                std::string a = "";
                                a += 甲文本;
                                Tmptext[d].name = a;
                                Tmptext[d].color = 甲色;
                            }


                        }

                        if (esp->text[d].name == u8"M4A1")
                        {
                            std::string a = "";
                            if (开关.玩家手持)
                            {
                                a += GetWeaponName(Player.WeaponID);
                            }
                            Tmptext[d].name = a;
                            Tmptext[d].color = To_ImColor(开关.玩家手持颜色);
                        }
                    }

                    for (int d = 0; d < Tmptext.size(); d++)
                    {
                        auto& item = Tmptext[d];
                        // 计算文本尺寸
                        auto text_size = ImGui::CountTextSize(font::calibri_bold_hint, item.name.c_str(), 开关.玩家文本大小);
                        ImVec2 position;
                        bool is_top = (item.position == position_top);
                        bool is_bottom = (item.position == position_bottom);
                        //检查是否需要合并
                        if ((is_top && esp->merge_top_enabled) || (is_bottom && esp->merge_bottom_enabled)) {
                            auto same_pos_items = esp_utils::get_sorted_items_by_position(Tmptext, item.position);
                            position = esp_utils::calculate_merged_position(item, same_pos_items, box, text_size.y, 开关.玩家文本大小, is_top, is_top ? esp->merge_top_count : esp->merge_bottom_count);
                        }
                        else {
                            position = esp_utils::calculate_regular_position(item.position, box, text_size.x, text_size.y, counters[item.position]);
                        }
                        绘制字体描边(开关.玩家文本大小, position.x, position.y, item.color, item.name.c_str());
                    }

                }
                else
                {

                    if (Player.Dis >= 开关.玩家显示距离)continue;

                    if (开关.玩家方框)
                    {
                        DrawBox({ Box.X,Box.Y }, { Box.W,Box.Z }, 开关.玩家方框颜色, 开关.玩家方框粗细);
                    }

                    if (开关.玩家射线)
                    {
                        Draw->AddLine({ px,0 }, { Box.X + (Box.W / 2), Box.Y - 14.0f }, To_ImColor(开关.玩家射线颜色), 开关.玩家方框粗细);
                    }

                    if (开关.玩家骨骼)
                    {
                        //每个骨骼点进行碰撞，得到骨点的可视结果
                        for (int j = 0; j < 18; j++)
                        {
                            FVector2D 起始屏幕骨骼点;
                            FVector2D 结束屏幕骨骼点;

                            FVector 起始骨骼XYZ = Player.BonePos[三角骨骼连线表[j][0]];
                            FVector 结束骨骼XYZ = Player.BonePos[三角骨骼连线表[j][1]];
                            bool 骨骼点可视 = false;
                            if (WorldToScreen2D(起始骨骼XYZ, 起始屏幕骨骼点, DrawMat, DrawCam))
                            {
                                if (WorldToScreen2D(结束骨骼XYZ, 结束屏幕骨骼点, DrawMat, DrawCam))
                                {
                                    if (RTModel::GetBoneVis(Player.Objaddr, 三角骨骼连线表[j][1]))
                                        骨骼点可视 = true;

                                    Draw->AddLine({ 起始屏幕骨骼点.X,起始屏幕骨骼点.Y }, { 结束屏幕骨骼点.X,结束屏幕骨骼点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家骨骼颜色), 开关.玩家骨骼粗细);
                                }
                            }
                        }
                    }

                    if (开关.玩家头部 && 头骨骼点.X)
                    {
                        bool 骨骼点可视 = false;
                        if (RTModel::GetBoneVis(Player.Objaddr, 0))
                            骨骼点可视 = true;

                        Draw->AddCircle({ 头骨骼点.X,头骨骼点.Y }, Box.W / 7, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家头部颜色), 0, 开关.玩家骨骼粗细);
                    }

                    if (开关.玩家距离)
                    {
                        std::string a = "";
                        std::string b = "";
                        textindex++;
                        if (开关.玩家距离)
                        {
                            b += std::to_string(Player.Dis);
                            b += "M";
                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽距离 && Player.Dis >= 开关.完整信息距离)
                                {
                                    b = "";
                                }
                            }
                        }

                        a += b;
                        if (a != "")
                        {
                            auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, To_ImColor(开关.玩家距离颜色), a.c_str());
                        }
                        else
                        {
                            textindex -= 1;
                        }

                    }

                    if (开关.玩家视线 && 头骨骼点.X)
                    {
                        FVector 视线结束XYZ;
                        视线结束XYZ.X = Player.BonePos[0].X + cos(Player.RotationYaw * 3.1415926 / 180) * 100;
                        视线结束XYZ.Y = Player.BonePos[0].Y + sin(Player.RotationYaw * 3.1415926 / 180) * 100;
                        视线结束XYZ.Z = Player.BonePos[0].Z + sin(0 * 3.1415926 / 180) * 100;
                        FVector2D 视线起始屏幕点;
                        FVector2D 视线结束屏幕点;
                        bool 骨骼点可视 = false;
                        if (RTModel::GetBoneVis(Player.Objaddr, 0))
                            骨骼点可视 = true;

                        if (WorldToScreen2D(视线结束XYZ, 视线结束屏幕点, DrawMat, DrawCam)) {
                            Draw->AddLine({ 头骨骼点.X, 头骨骼点.Y }, { 视线结束屏幕点.X, 视线结束屏幕点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.玩家骨骼颜色), 1.5);
                        }

                    }

                    if (开关.被瞄射线 && !开关.大战场)
                    {
                        FVector2D temp = 内存自瞄算法(Player.BonePos[0], DrawCam.Location);
                        float delta = std::abs(temp.X - Player.RotationYaw);

                        // 检查条件
                        if (delta <= 10) {
                            // 如果条件满足，增加计时器
                            playerConditionTimer[Player.Objaddr] += ImGui::GetIO().DeltaTime;
                        }
                        else {
                            // 如果条件不满足，重置计时器
                            playerConditionTimer[Player.Objaddr] = 0.0f;
                        }

                        if (playerConditionTimer[Player.Objaddr] >= 1.0f) {
                            Draw->AddLine({ 头骨骼点.X, 头骨骼点.Y }, { px, GameCamera.ScreenSize.Y }, To_ImColor(开关.被瞄射线颜色), 2);
                        }
                    }

                    if (开关.玩家名称 || 开关.玩家团队 || 开关.玩家英雄)
                    {
                        std::string a = "";
                        std::string b = "";
                        std::string c = "";
                        std::string d = "";
                        textindex++;

                        if (开关.玩家团队)
                        {
                            b += "[";
                            b += std::to_string(Player.TeamId);
                            b += "]";

                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽队伍 && Player.Dis >= 开关.完整信息距离)
                                {
                                    b = "";
                                }
                            }
                        }

                        if (开关.玩家英雄)
                        {
                            c += "[";
                            c += GetHeroName(Player.HeroID);
                            c += "]";

                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽英雄 && Player.Dis >= 开关.完整信息距离)
                                {
                                    c = "";
                                }
                            }
                        }

                        if (开关.玩家名称)
                        {
                            d += Player.PlayerNamePrivate;
                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽名称 && Player.Dis >= 开关.完整信息距离)
                                {
                                    d = "";
                                }
                            }
                        }

                        //a += b;
                        a += c;
                        a += d;

                        if (a != "" || b != "")
                        {
                            auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                            auto bSize = ImGui::CountTextSize(font::calibri_bold_hint, b.c_str(), 开关.玩家文本大小);
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2) + (bSize.x / 2), Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, To_ImColor(开关.玩家名称颜色), a.c_str());
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2) - (bSize.x / 2), Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, GetTeamColor(Player.TeamId), b.c_str());
                        }
                        else
                        {
                            textindex -= 1;
                        }

                    }

                    if (Player.IsAlive == 3)
                    {
                        std::string a = "";
                        a += u8"以倒地";
                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                        绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y - Size.y - 4, ImColor(255, 0, 0, 255), a.c_str());
                    }

                    if (开关.玩家头甲)
                    {
                        int 头 = 0;
                        int 头血 = 0;
                        int 甲 = 0;
                        int 甲血 = 0;

                        头 = Player.EquipTarryLevel[0];
                        头血 = Player.ArmorHP[0];

                        甲 = Player.EquipTarryLevel[1];
                        甲血 = Player.ArmorHP[1];

                        // 绘制头文本
                        std::string 头文本 = "";
                        头文本 += std::to_string(头);
                        头文本 += u8"头";
                        if (开关.玩家头甲耐久)
                        {
                            头文本 += "(";
                            头文本 += std::to_string(头血);
                            头文本 += ")";
                        }
                        if (头血 && 甲血)
                        {
                            头文本 += " ";
                        }
                        ImColor 头色 = LevelGetColor(头);
                        float 头文本宽度 = 0.0f; // 记录头文本宽度
                        auto 头Size = ImGui::CountTextSize(font::calibri_bold_hint, 头文本.c_str(), 开关.玩家文本大小);

                        if (甲血)
                        {
                            头文本宽度 = 头Size.x;
                        }

                        // 绘制甲文本
                        std::string 甲文本 = "";
                        甲文本 += std::to_string(甲);
                        甲文本 += u8"甲";
                        if (开关.玩家头甲耐久)
                        {
                            甲文本 += "(";
                            甲文本 += std::to_string(甲血);
                            甲文本 += ")";
                        }

                        float 甲文本宽度 = 0.0f; // 记录头文本宽度
                        ImColor 甲色 = LevelGetColor(甲);
                        auto 甲Size = ImGui::CountTextSize(font::calibri_bold_hint, 甲文本.c_str(), 开关.玩家文本大小);
                        if (头血)
                        {
                            甲文本宽度 = 甲Size.x;
                        }

                        if (!开关.战斗模式)
                        {
                            if (开关.屏蔽头甲 && Player.Dis >= 开关.完整信息距离)
                            {
                                头血 = 0;
                                甲血 = 0;
                            }
                        }


                        if (头血 || 甲血)
                        {
                            textindex++;
                        }


                        if (头血)
                        {
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (头Size.x / 2) - 头文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, 头色, 头文本.c_str());
                        }

                        if (甲血)
                        {
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (甲Size.x / 2) + 甲文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, 甲色, 甲文本.c_str());
                        }
                    }

                    if (开关.玩家手持)
                    {
                        std::string a = "";
                        std::string b = "";
                        textindex++;

                        if (开关.玩家手持)
                        {
                            b += GetWeaponName(Player.WeaponID);
                            if (!开关.战斗模式)
                            {
                                if (开关.屏蔽手持 && Player.Dis >= 开关.完整信息距离)
                                {
                                    b = "";
                                }
                            }
                        }

                        a += b;
                        if (a != "")
                        {
                            auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.玩家文本大小);
                            绘制字体描边(开关.玩家文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y + Box.Z + (textindex - 1) * 开关.玩家文本大小, bIsProp(Player.WeaponID) ? ImColor(255, 0, 0, 255) : To_ImColor(开关.玩家手持颜色), a.c_str());
                        }
                        else
                        {
                            textindex -= 1;
                        }

                    }

                    if (开关.玩家健康)
                    {
                        DrawHealth(Player.CurHealth, Player.MaxHealth, To_ImColor(开关.玩家健康颜色), Box);
                    }
                }
            }
            else if (Player.bIsAI && Player.PlayerNamePrivate != "Boss") {
                //人机单独绘制内容
                if (Player.Dis >= 开关.人机显示距离)continue;

                if (开关.人机智能过滤 && !Player.bIsVisual && Player.Dis >= 35)continue;

                if (!开关.战斗模式 && 开关.屏蔽人机)continue;

                if (开关.人机方框)
                {
                    DrawBox({ Box.X,Box.Y }, { Box.W,Box.Z }, 开关.人机方框颜色, 1);
                }

                if (开关.人机射线)
                {
                    Draw->AddLine({ px,0 }, { Box.X + (Box.W / 2), Box.Y - 14.0f }, To_ImColor(开关.人机射线颜色), 1);
                }

                if (开关.人机骨骼)
                {
                    //每个骨骼点进行碰撞，得到骨点的可视结果
                    for (int j = 0; j < 18; j++)
                    {
                        FVector2D 起始屏幕骨骼点;
                        FVector2D 结束屏幕骨骼点;

                        FVector 起始骨骼XYZ = Player.BonePos[三角骨骼连线表[j][0]];
                        FVector 结束骨骼XYZ = Player.BonePos[三角骨骼连线表[j][1]];
                        bool 骨骼点可视 = false;
                        if (WorldToScreen2D(起始骨骼XYZ, 起始屏幕骨骼点, DrawMat, DrawCam))
                        {
                            if (WorldToScreen2D(结束骨骼XYZ, 结束屏幕骨骼点, DrawMat, DrawCam))
                            {
                                if (Player.bIsVisual)
                                    骨骼点可视 = true;

                                Draw->AddLine({ 起始屏幕骨骼点.X,起始屏幕骨骼点.Y }, { 结束屏幕骨骼点.X,结束屏幕骨骼点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.人机骨骼颜色), 开关.玩家骨骼粗细);
                            }
                        }
                    }
                }

                if (开关.人机头部 && 头骨骼点.X)
                {
                    bool 骨骼点可视 = false;
                    if (Player.bIsVisual)
                        骨骼点可视 = true;

                    Draw->AddCircle({ 头骨骼点.X,头骨骼点.Y }, Box.W / 7, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.人机头部颜色), 0, 开关.玩家骨骼粗细);
                }

                if (开关.人机名称 || 开关.人机距离)
                {
                    std::string a = "";
                    textindex++;

                    if (开关.人机名称)
                    {
                        a += Player.PlayerNamePrivate;
                    }

                    if (开关.人机名称 && 开关.人机距离)//两个同时开中间就有隔开
                    {
                        a += "-";
                    }

                    if (开关.人机距离)
                    {
                        a += std::to_string(Player.Dis);
                        a += "M\n";
                        //a += std::to_string(Player.LastRenderTimeOnScreen - Player.LastSubmitTime);
                        //a += std::to_string(Player.Objaddr);

                    }
                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.人机文本大小);
                    绘制字体描边(开关.人机文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y + Box.Z, To_ImColor(开关.人机距离颜色), a.c_str());
                }

                if (开关.人机健康)
                {
                    DrawHealth(Player.CurHealth, Player.MaxHealth, To_ImColor(开关.人机健康颜色), Box);
                }

                if (开关.人机头甲)
                {
                    int 头 = 0;
                    int 头血 = 0;
                    int 甲 = 0;
                    int 甲血 = 0;

                    头 = Player.EquipTarryLevel[0];
                    头血 = Player.ArmorHP[0];

                    甲 = Player.EquipTarryLevel[1];
                    甲血 = Player.ArmorHP[1];

                    if (头 <= 3) 头血 = 0;
                    if (甲 <= 3) 甲血 = 0;

                    // 绘制头文本
                    std::string 头文本 = "";
                    头文本 += std::to_string(头);
                    头文本 += u8"头";
                    if (头血 && 甲血)
                    {
                        头文本 += " ";
                    }
                    ImColor 头色 = LevelGetColor(头);
                    float 头文本宽度 = 0.0f; // 记录头文本宽度
                    auto 头Size = ImGui::CountTextSize(font::calibri_bold_hint, 头文本.c_str(), 开关.人机文本大小);

                    if (甲血)
                    {
                        头文本宽度 = 头Size.x;
                    }

                    // 绘制甲文本
                    std::string 甲文本 = "";
                    甲文本 += std::to_string(甲);
                    甲文本 += u8"甲";
                    float 甲文本宽度 = 0.0f; // 记录头文本宽度
                    ImColor 甲色 = LevelGetColor(甲);
                    auto 甲Size = ImGui::CountTextSize(font::calibri_bold_hint, 甲文本.c_str(), 开关.人机文本大小);
                    if (头血)
                    {
                        甲文本宽度 = 甲Size.x;
                    }

                    if (!开关.战斗模式)
                    {
                        if (开关.屏蔽头甲)
                        {
                            头血 = 0;
                            甲血 = 0;
                        }
                    }


                    if (头血 || 甲血)
                    {
                        textindex++;
                    }


                    if (头血)
                    {
                        绘制字体描边(开关.人机文本大小, (Box.X + (Box.W / 2)) - (头Size.x / 2) - 头文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.人机文本大小, 头色, 头文本.c_str());
                    }

                    if (甲血)
                    {
                        绘制字体描边(开关.人机文本大小, (Box.X + (Box.W / 2)) - (甲Size.x / 2) + 甲文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.人机文本大小, 甲色, 甲文本.c_str());
                    }

                }

            }
            else if (Player.bIsAI && Player.PlayerNamePrivate == "Boss") {
                //Boss单独绘制

                if (Player.Dis >= 开关.老大显示距离)continue;

                if (!开关.战斗模式 && 开关.屏蔽老大 && Player.Dis >= 开关.完整信息距离)continue;

                if (开关.老大方框)
                {
                    DrawBox({ Box.X,Box.Y }, { Box.W,Box.Z }, 开关.老大方框颜色, 1);
                }

                if (开关.老大射线)
                {
                    Draw->AddLine({ px,0 }, { Box.X + (Box.W / 2), Box.Y - 14.0f }, To_ImColor(开关.老大射线颜色), 1);
                }

                if (开关.老大骨骼)
                {
                    if (Player.cotne != 51)
                    {
                        //每个骨骼点进行碰撞，得到骨点的可视结果
                        for (int j = 0; j < 18; j++)
                        {
                            FVector2D 起始屏幕骨骼点;
                            FVector2D 结束屏幕骨骼点;

                            FVector 起始骨骼XYZ = Player.BonePos[三角骨骼连线表[j][0]];
                            FVector 结束骨骼XYZ = Player.BonePos[三角骨骼连线表[j][1]];
                            bool 骨骼点可视 = false;
                            if (WorldToScreen2D(起始骨骼XYZ, 起始屏幕骨骼点, DrawMat, DrawCam))
                            {
                                if (WorldToScreen2D(结束骨骼XYZ, 结束屏幕骨骼点, DrawMat, DrawCam))
                                {
                                    if (RTModel::GetBoneVis(Player.Objaddr, 三角骨骼连线表[j][1]))
                                        骨骼点可视 = true;

                                    Draw->AddLine({ 起始屏幕骨骼点.X,起始屏幕骨骼点.Y }, { 结束屏幕骨骼点.X,结束屏幕骨骼点.Y }, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.老大骨骼颜色), 开关.玩家骨骼粗细);
                                }
                            }
                        }
                    }
                    else
                    {
                        DrawBox({ Box.X,Box.Y }, { Box.W,Box.Z }, 开关.老大方框颜色, 1);
                    }
                }

                if (开关.老大头部 && 头骨骼点.X)
                {
                    bool 骨骼点可视 = false;
                    if (Player.bIsVisual)
                        骨骼点可视 = true;

                    Draw->AddCircle({ 头骨骼点.X,头骨骼点.Y }, Box.W / 7, 骨骼点可视 ? To_ImColor(开关.玩家可视颜色) : To_ImColor(开关.老大头部颜色), 0, 开关.玩家骨骼粗细);
                }

                if (开关.老大名称 || 开关.老大距离)
                {
                    std::string a = "";
                    textindex++;

                    if (开关.老大名称)
                    {
                        a += Player.PlayerNamePrivate;
                    }

                    if (开关.老大名称 && 开关.老大距离)//两个同时开中间就有隔开
                    {
                        a += "-";
                    }

                    if (开关.老大距离)
                    {
                        a += std::to_string(Player.Dis);
                        a += "M";
                        //a += std::to_string(Player.cotne);


                    }
                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.老大文本大小);
                    绘制字体描边(开关.老大文本大小, (Box.X + (Box.W / 2)) - (Size.x / 2), Box.Y + Box.Z, To_ImColor(开关.老大距离颜色), a.c_str());
                }

                if (开关.老大健康)
                {
                    DrawHealth(Player.CurHealth, Player.MaxHealth, To_ImColor(开关.老大健康颜色), Box);
                }

                if (开关.老大头甲)
                {
                    int 头 = 0;
                    int 头血 = 0;
                    int 甲 = 0;
                    int 甲血 = 0;

                    头 = Player.EquipTarryLevel[0];
                    头血 = Player.ArmorHP[0];

                    甲 = Player.EquipTarryLevel[1];
                    甲血 = Player.ArmorHP[1];

                    if (头 <= 3) 头血 = 0;
                    if (甲 <= 3) 甲血 = 0;

                    // 绘制头文本
                    std::string 头文本 = "";
                    头文本 += std::to_string(头);
                    头文本 += u8"头";
                    if (头血 && 甲血)
                    {
                        头文本 += " ";
                    }
                    ImColor 头色 = LevelGetColor(头);
                    float 头文本宽度 = 0.0f; // 记录头文本宽度
                    auto 头Size = ImGui::CountTextSize(font::calibri_bold_hint, 头文本.c_str(), 开关.老大文本大小);

                    if (甲血)
                    {
                        头文本宽度 = 头Size.x;
                    }

                    // 绘制甲文本
                    std::string 甲文本 = "";
                    甲文本 += std::to_string(甲);
                    甲文本 += u8"甲";
                    float 甲文本宽度 = 0.0f; // 记录头文本宽度
                    ImColor 甲色 = LevelGetColor(甲);
                    auto 甲Size = ImGui::CountTextSize(font::calibri_bold_hint, 甲文本.c_str(), 开关.老大文本大小);
                    if (头血)
                    {
                        甲文本宽度 = 甲Size.x;
                    }

                    if (!开关.战斗模式)
                    {
                        if (开关.屏蔽头甲)
                        {
                            头血 = 0;
                            甲血 = 0;
                        }
                    }


                    if (头血 || 甲血)
                    {
                        textindex++;
                    }


                    if (头血)
                    {
                        绘制字体描边(开关.老大文本大小, (Box.X + (Box.W / 2)) - (头Size.x / 2) - 头文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.老大文本大小, 头色, 头文本.c_str());
                    }

                    if (甲血)
                    {
                        绘制字体描边(开关.老大文本大小, (Box.X + (Box.W / 2)) - (甲Size.x / 2) + 甲文本宽度 / 2, Box.Y + Box.Z + (textindex - 1) * 开关.老大文本大小, 甲色, 甲文本.c_str());
                    }
                }

            }

            if (开关.武器.启用自瞄)
            {
                if (开关.武器.忽略障碍)
                    Player.bIsVisual = true;//强行定义可视，

                if (Player.bIsVisual && drawWeaponType != 7)
                {
                    bool shouldSkip = false;
                    // 自瞄过滤条件
                    if (开关.武器.忽略人机 && Player.bIsAI && Player.PlayerNamePrivate != "Boss") shouldSkip = true;
                    if (开关.武器.忽略倒地 && Player.IsAlive == 3) shouldSkip = true;
                    if (Player.Dis >= 开关.武器.自瞄距离) shouldSkip = true;

                    if (开关.武器.持续锁定)//    锁定检查  
                    {
                        if (锁定 && Player.Objaddr != 目标玩家.Objaddr)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (开关.武器.判断子弹)
                    {
                        if (drawAmmoCount <= 0)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (开关.武器.判断开镜)
                    {
                        if (!drawZooming)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (!shouldSkip)
                    {
                        bool 角色可视 = true;
                        if (!开关.武器.忽略障碍)
                            角色可视 = RTModel::GetBoneVis(Player.Objaddr, 0);
                        if (角色可视)
                        {
                            for (int d = 0; d < Player.BoneID.size(); d++)
                            {
                                FVector2D DR;
                                if (WorldToScreen2D(Player.BonePos[d], DR, DrawMat, DrawCam))
                                {
                                    double distance = std::sqrt(std::pow(DR.X - px, 2) + std::pow(DR.Y - py, 2));
                                    if (distance < closestDistance && distance < 自瞄范围)
                                    {
                                        closestDistance = distance;
                                        目标玩家 = Player;
                                        targetFound = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (开关.武器.启用扳机)
            {
                if (Player.bIsVisual && drawWeaponType != 7)
                {
                    bool shouldSkip = false;
                    // 扳机过滤条件
                    if (开关.武器.扳机忽略人机 && Player.bIsAI && Player.PlayerNamePrivate != "Boss") shouldSkip = true;
                    if (开关.武器.扳机忽略倒地 && Player.IsAlive == 3) shouldSkip = true;
                    if (Player.Dis >= 开关.武器.扳机距离) shouldSkip = true;

                    if (开关.武器.扳机持续锁定)//    锁定检查  
                    {
                        if (扳机锁定 && Player.Objaddr != 扳机目标玩家.Objaddr)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (开关.武器.扳机判断子弹)
                    {
                        if (drawAmmoCount <= 0)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (开关.武器.扳机判断开镜)
                    {
                        if (!drawZooming)
                        {
                            shouldSkip = true;
                        }
                    }

                    if (!shouldSkip)
                    {
                        bool 扳机角色可视 = true;
                        if (!开关.武器.忽略障碍)
                            扳机角色可视 = RTModel::GetBoneVis(Player.Objaddr, 0);
                        if (扳机角色可视)
                        {
                            for (int d = 0; d < Player.BoneID.size(); d++)
                            {
                                FVector2D DR;
                                if (WorldToScreen2D(Player.BonePos[d], DR, DrawMat, DrawCam))
                                {
                                    double distance = std::sqrt(std::pow(DR.X - px, 2) + std::pow(DR.Y - py, 2));
                                    if (distance < banjiDistance && distance < 扳机范围)
                                    {
                                        banjiDistance = distance;
                                        扳机目标玩家 = Player;
                                        banjiFound = true;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (目标玩家.Objaddr != 0 && 开关.武器.自瞄射线)
    {
        FVector2D DR;
        if (WorldToScreen2D(目标玩家.BonePos[0], DR, DrawMat, DrawCam))
        {
            Draw->AddLine({ DR.X,DR.Y }, { px,py }, ImColor(255, 255, 255, 255), 2);
        }
    }

    if (!targetFound) {
        目标玩家 = Character(0, "");
        closestDistance = std::numeric_limits<double>::infinity();
    }

    if (!banjiFound) {
        扳机目标玩家 = Character(0, "");
        banjiDistance = std::numeric_limits<double>::infinity();
    }

    if (开关.玩家预警 && 百米预警人数)
    {
        std::string a = "";
        a += u8"当前视野盲区内100米有[";
        a += std::to_string(百米预警人数);
        a += u8"]人";

        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 18);
        绘制字体描边(18, px - (Size.x / 2), GameCamera.ScreenSize.Y - 120, To_ImColor(开关.玩家预警颜色), a.c_str());
    }


    if (!开关.大战场 && !开关.靶场)
    {
        // 在绘制之前对 APickup 数组进行排序
        std::sort(APickup.begin(), APickup.end(), CompareByPriceDesc);

        int Itemindex = -1;
        //物品绘制
        for (size_t i = 0; i < APickup.size(); i++) {

            Pickup Item = APickup[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);
            ImColor Color = LevelGetColor(Item.Quality);
            Item.Price = std::floor((float(Item.InitialGuidePrice) / 10000) * 100) / 100;
            if (Item.Price <= 开关.物品价格过滤)continue;
            // 检查物品的品质和开关是否符合要求
            if (Item.Quality == 1 && !开关.一级物品)continue;
            if (Item.Quality == 2 && !开关.二级物品)continue;
            if (Item.Quality == 3 && !开关.三级物品)continue;
            if (Item.Quality == 4 && !开关.四级物品)continue;
            if (Item.Quality == 5 && !开关.五级物品)continue;
            if (Item.Quality == 6 && !开关.六级物品)continue;

            if (!开关.战斗模式 && 开关.屏蔽高价值物资表)
            {

            }
            else if (开关.高价值物资表)
            {
                if (Item.Price > 开关.高价值物资表价格过滤 && Itemindex < 开关.高价值物资表数量过滤 - 1)
                {
                    Itemindex++;
                    DrawItemDetails(Itemindex, 开关.大小比例, 开关.列表左边, 开关.列表顶边, Item.Name, Item.Price, Dis, Item.Image, Color);
                }
            }

            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式)
            {
                if (Dis >= 开关.物品显示距离)continue;

                if (开关.物品图片)
                {
                    if (Item.Image)
                    {
                        D3D11_TEXTURE2D_DESC desc;
                        ID3D11Resource* resource = nullptr;
                        Item.Image->GetResource(&resource);
                        ID3D11Texture2D* texture = (ID3D11Texture2D*)resource;
                        texture->GetDesc(&desc);
                        ImVec2 size = ImVec2((float)desc.Width * 0.15, (float)desc.Height * 0.15) * 开关.图片大小比例; // 使用图像的原始尺寸
                        Draw->AddRectFilled(ImVec2{ Dr.X - size.x, Dr.Y - size.y - 25 }, ImVec2{ Dr.X + size.x, Dr.Y - size.y - 28 }, ImGui::GetColorU32(ImColor(Color.Value.x, Color.Value.y, Color.Value.z), 1.0f));
                        Draw->AddImage(Item.Image, ImVec2{ Dr.X, Dr.Y - 20 } - size, ImVec2{ Dr.X, Dr.Y - 20 } + size);
                    }
                }

                if (开关.物品名称 || 开关.物品价值 || 开关.物品距离)
                {
                    std::string a = "";

                    if (开关.物品名称)
                    {
                        a += Item.Name;
                    }

                    if (开关.物品价值)
                    {
                        a += "(";
                        std::ostringstream oss;
                        oss.precision(2);
                        oss << std::fixed << Item.Price;  // 使用 std::fixed 和精度控制
                        a += oss.str();
                        a += " W)";
                    }

                    if (开关.物品距离) {
                        a += std::to_string(Dis);
                        a += "M";
                    }

                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.物品文本大小);
                    绘制字体描边(开关.物品文本大小, Dr.X - (Size.x / 2), Dr.Y, Color, a.c_str());
                }
            }
        }


        if (开关.高价值物资表 && Itemindex >= 0)
        {
            DrawHighValueHeader(开关.大小比例, 开关.列表左边, 开关.列表顶边, u8"高价值物资表");
        }


        int DBoxItemindex = -1;
        //尸体绘制
        for (size_t i = 0; i < ADBox.size(); i++) {
            Box Item = ADBox[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);

            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式)
            {
                if (Dis >= 开关.尸体显示距离)continue;

                if (Item.Name == u8"人机盒子")
                {
                    if (开关.人机尸体)
                    {
                        std::string a = "";

                        if (开关.人机尸体)
                        {
                            a += Item.Name;
                            //a += std::to_string(Item.Objaddr);
                        }

                        if (开关.尸体距离)
                        {
                            a += std::to_string(Dis);
                            a += "M";
                            //a += std::to_string(Item.Objaddr);
                        }
                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.尸体文本大小);
                        绘制字体描边(开关.尸体文本大小, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.人机尸体颜色), a.c_str());
                    }
                }
                else if (Item.Name == u8"BOSS盒子")
                {

                    if (开关.老大尸体)
                    {
                        std::string a = "";

                        if (开关.老大尸体)
                        {
                            a += Item.Name;
                        }

                        if (开关.尸体距离)
                        {
                            a += std::to_string(Dis);
                            a += "M";
                        }
                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.尸体文本大小);
                        绘制字体描边(开关.尸体文本大小, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.老大尸体颜色), a.c_str());
                    }
                }
                else
                {
                    if (开关.玩家尸体)
                    {
                        std::string a = "";
                        if (开关.玩家尸体) {
                            a += Item.Name;
                        }

                        if (开关.尸体距离)
                        {
                            a += std::to_string(Dis);
                            a += "M";
                        }
                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.尸体文本大小);
                        绘制字体描边(开关.尸体文本大小, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.玩家尸体颜色), a.c_str());
                    }
                }
            }


            if (开关.盒内物品 && 开关.盒内列表式呈现)
            {
                if (Item.CurrentLootingPlayers == drawLastOwnerUin) {
                    for (int c = 0; c < Item.Items.size(); c++)
                    {
                        std::string a = "";
                        ImColor Color = LevelGetColor(Item.Items[c].Quality);
                        Item.Items[c].Price = std::floor((float(Item.Items[c].InitialGuidePrice) / 10000) * 100) / 100;
                        if (Item.Items[c].Price <= 开关.盒内过滤价格)continue;
                        DBoxItemindex++;
                        DrawItemDetails(DBoxItemindex, 开关.盒内列表大小比例, 开关.盒内列表左边, 开关.盒内列表顶边, Item.Items[c].Name, Item.Items[c].Price, 0, Item.Items[c].Image, Color);

                    }
                    DrawHighValueHeader(开关.盒内列表大小比例, 开关.盒内列表左边, 开关.盒内列表顶边, Item.Name);
                }
            }


            if (Item.Name == u8"人机盒子" && !开关.人机尸体)
            {
                continue;
            }
            else if (Item.Name == u8"BOSS盒子" && !开关.老大尸体) {
                continue;
            }

            if (开关.盒内物品 && 开关.盒内绘制式呈现 && 开关.战斗模式)
            {
                if (开关.盒内物品 && Dis <= 开关.盒内显示距离)
                {
                    int validIndex = 1;
                    for (int c = 0; c < Item.Items.size(); c++)
                    {
                        std::string a = "";
                        ImColor Color = LevelGetColor(Item.Items[c].Quality);
                        Item.Items[c].Price = std::floor((float(Item.Items[c].InitialGuidePrice) / 10000) * 100) / 100;
                        if (Item.Items[c].Price <= 开关.盒内过滤价格)continue;

                        if (开关.物品名称)
                        {
                            a += Item.Items[c].Name;
                        }

                        if (开关.物品价值)
                        {
                            a += "(";
                            std::ostringstream oss;
                            oss.precision(2);
                            oss << std::fixed << Item.Items[c].Price;  // 使用 std::fixed 和精度控制
                            a += oss.str();
                            a += " W)";
                        }

                        auto Size = ImGui::CountTextSize(NULL, a.c_str(), 开关.尸体文本大小);
                        绘制字体描边(开关.尸体文本大小, Dr.X - (Size.x / 2), Dr.Y - validIndex * (开关.尸体文本大小 + 2), Color, a.c_str());
                        validIndex++;
                    }
                }
            }

        }

        //容器绘制
        for (size_t i = 0; i < ABox.size(); i++) {

            Box Item = ABox[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);

            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式 && GetBox(Item.Name))
            {
                if (Dis >= 开关.容器显示距离)continue;

                if (!(开关.容器忽略开启 && Item.bHasOpened == 1)) {

                    if (开关.容器名称 || 开关.容器距离)
                    {
                        std::string a = "";

                        if (开关.容器名称) {
                            a += Item.Name;
                            //a += std::to_string(Item.ID);
                        }

                        if (开关.容器距离)
                        {
                            a += std::to_string(Dis);
                            a += "M";
                        }

                        auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.容器文本大小);
                        绘制字体描边(开关.容器文本大小, Dr.X - (Size.x / 2), Dr.Y, Item.bHasOpened ? To_ImColor(开关.已开容器颜色) : Item.Color, a.c_str());
                    }

                    if (开关.容器图片) {
                        if (Item.Image)
                        {
                            D3D11_TEXTURE2D_DESC desc;
                            ID3D11Resource* resource = nullptr;
                            Item.Image->GetResource(&resource);
                            ID3D11Texture2D* texture = (ID3D11Texture2D*)resource;
                            texture->GetDesc(&desc);

                            ImVec2 size = ImVec2((float)desc.Width * 0.25, (float)desc.Height * 0.25); // 使用图像的原始尺寸
                            Draw->AddImage(Item.Image, ImVec2{ Dr.X, Dr.Y + 开关.容器文本大小 * 2.5f } - size, ImVec2{ Dr.X, Dr.Y + 开关.容器文本大小 * 2.5f } + size, ImVec2(0, 0), ImVec2(1, 1), Item.bHasOpened ? To_ImColor(开关.已开容器颜色) : Item.Color);
                        }
                    }
                }
            }

            if (开关.容器内物品 && 开关.容器内列表式呈现)
            {
                if (Item.CurrentLootingPlayers == drawLastOwnerUin) {
                    for (int c = 0; c < Item.Items.size(); c++)
                    {
                        std::string a = "";
                        ImColor Color = LevelGetColor(Item.Items[c].Quality);
                        Item.Items[c].Price = std::floor((float(Item.Items[c].InitialGuidePrice) / 10000) * 100) / 100;
                        if (Item.Items[c].Price <= 开关.容器内价格过滤)continue;
                        DBoxItemindex++;
                        DrawItemDetails(DBoxItemindex, 开关.容器内列表大小比例, 开关.容器内列表左边, 开关.容器内列表顶边, Item.Items[c].Name, Item.Items[c].Price, 0, Item.Items[c].Image, Color);
                    }
                    DrawHighValueHeader(开关.容器内列表大小比例, 开关.容器内列表左边, 开关.容器内列表顶边, Item.Name);
                }
            }

            if (开关.容器内物品 && 开关.容器内绘制式呈现 && 开关.战斗模式 && GetBox(Item.Name))
            {
                if (开关.容器内物品 && Dis <= 开关.容器内显示距离)
                {
                    int validIndex = 1;
                    for (int c = 0; c < Item.Items.size(); c++)
                    {
                        std::string a = "";
                        ImColor Color = LevelGetColor(Item.Items[c].Quality);
                        Item.Items[c].Price = std::floor((float(Item.Items[c].InitialGuidePrice) / 10000) * 100) / 100;
                        if (Item.Items[c].Price <= 开关.容器内价格过滤)continue;

                        if (开关.物品名称)
                        {
                            a += Item.Items[c].Name;
                        }

                        if (开关.物品价值)
                        {
                            a += "(";
                            std::ostringstream oss;
                            oss.precision(2);
                            oss << std::fixed << Item.Items[c].Price;  // 使用 std::fixed 和精度控制
                            a += oss.str();
                            a += " W)";
                        }

                        auto Size = ImGui::CountTextSize(NULL, a.c_str(), 开关.容器文本大小);
                        绘制字体描边(开关.容器文本大小, Dr.X - (Size.x / 2), Dr.Y - validIndex * (开关.容器文本大小 + 2), Color, a.c_str());
                        validIndex++;
                    }
                }
            }
        }

        //密码锁绘制
        for (size_t i = 0; i < ACodedLock.size(); i++) {

            CodedLock Item = ACodedLock[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);

            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式)
            {
                if (Dis >= 30)continue;
                if (开关.密码显示)
                {
                    std::string a = "";
                    a += u8"密码: ";
                    std::string _pwd = std::to_string(Item.PwdSum);
                    if (Item.Digits >= 1 && Item.Digits <= 12)
                        while ((int)_pwd.size() < (int)Item.Digits) _pwd = "0" + _pwd;
                    a += _pwd;
                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 12);
                    绘制字体描边(12, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.密码锁颜色), a.c_str());
                }
            }
        }

        //拉闸撤离绘制
        for (size_t i = 0; i < AExit.size(); i++) {

            Exit Item = AExit[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);
            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式)
            {
                if (Item.Name == u8"撤离点")
                {
                    std::string a = "";
                    a += Item.Name;
                    a += " ";
                    a += std::to_string(Dis);
                    a += "M";
                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 12);
                    绘制字体描边(12, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.撤离点颜色), a.c_str());
                }

                if (Item.Name == u8"拉闸点")
                {
                    std::string a = "";
                    a += Item.Name;
                    a += " ";
                    a += std::to_string(Dis);
                    a += "M";
                    auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 12);
                    绘制字体描边(12, Dr.X - (Size.x / 2), Dr.Y, To_ImColor(开关.拉闸点颜色), a.c_str());
                }
            }
        }

    }

    //const auto& Keyroom = GetKtyroom(开关.当前地图);
    ////钥匙房绘制
    //for (const auto& tmpKey : Keyroom) {
    //    FVector2D Dr;
    //    int Dis = GetDis(DrawCam.Location, tmpKey.Location);
    //    if (WorldToScreen2D(tmpKey.Location, Dr, DrawMat, DrawCam) && 开关.战斗模式)
    //    {
    //        std::string a = "";
    //        ImColor Color = LevelGetColor(tmpKey.Keylevel);
    //        a += tmpKey.Name;
    //        a += " ";
    //        a += std::to_string(Dis);
    //        a += "M";

    //        auto Size = ImGui::CountTextSize(NULL, a.c_str(), 开关.容器文本大小);
    //        绘制字体描边(开关.容器文本大小, Dr.X - (Size.x / 2), Dr.Y, Color, a.c_str());
    //    }
    //}



    if (开关.调试模式)
    {
        //物品绘制
        for (size_t i = 0; i < ADbug.size(); i++) {

            Pickup Item = ADbug[i];
            FVector2D Dr;
            int Dis = GetDis(DrawCam.Location, Item.RelativeLocation);
            if (WorldToScreen2D(Item.RelativeLocation, Dr, DrawMat, DrawCam) && 开关.战斗模式)
            {
                if (Dis >= 开关.物品显示距离)continue;
                std::string a = "";
                a += Item.ClassName;

                a += std::to_string(Item.Objaddr);
                auto Size = ImGui::CountTextSize(font::calibri_bold_hint, a.c_str(), 开关.物品文本大小);
                绘制字体描边(开关.物品文本大小, Dr.X - (Size.x / 2), Dr.Y, ImColor(255, 255, 255, 255), a.c_str());
            }
        }
    }

}


