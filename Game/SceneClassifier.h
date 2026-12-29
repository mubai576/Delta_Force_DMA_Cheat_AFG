#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace scene_classifier {

inline constexpr std::size_t kDefaultConfirmationCount = 3u;
// 与 mem::IsValidPointer 保持一致，避免分类器已接受而后续世界读取直接返回。
inline constexpr std::uint64_t kMinimumWorldAddress = 0x1000000ULL;
inline constexpr std::uint64_t kMaximumWorldAddress = 0x7FFFFFF00000ULL;

enum class PawnKind : std::uint8_t {
    Unknown = 0,
    Lobby,
    Range,
    Match,
};

enum class Scene : std::uint8_t {
    Unknown = 0,
    Lobby,
    Range,
    Match,
    UnsupportedBattle,
    SafeHouse,
};

// 一次采集得到的原始证据。读取失败必须通过对应的 *ReadOk 明确表达，
// 不能把失败返回的 0 当成“大厅”或“无候选”。
struct SceneObservation {
    bool worldReadOk = false;
    std::uint64_t world = 0;

    bool mapReadOk = false;
    std::uint32_t rawMapId = 0;
    std::uint32_t mirrorMapId = 0;

    bool gameStateReadOk = false;
    bool isSafehouse = false;

    bool pawnReadOk = false;
    PawnKind pawnKind = PawnKind::Unknown;
};

// 对外发布的稳定快照；Unknown 不会覆盖上一次已确认结果。
struct SceneSnapshot {
    Scene scene = Scene::Unknown;
    std::uint64_t world = 0;
    std::uint32_t mapId = 0;
    std::string mapName = u8"未知";
    bool isSafehouse = false;
    bool isTrainingRange = false;
    bool isLargeBattlefield = false;
    bool isMatch = false;
};

struct SceneCandidate {
    bool actionable = false;
    Scene scene = Scene::Unknown;
    std::uint32_t mapId = 0;
    std::string mapName = u8"未知";
};

enum class ModelAction : std::uint8_t {
    Hold = 0,
    Load,
    Unload,
};

inline bool IsPlausibleWorldAddress(std::uint64_t world) noexcept {
    return world >= kMinimumWorldAddress &&
           world <= kMaximumWorldAddress &&
           (world & 7ULL) == 0ULL;
}

inline PawnKind ClassifyPawnClassName(std::string_view className) noexcept {
    if (className.empty()) return PawnKind::Unknown;
    if (className.find("Range") != std::string_view::npos)
        return PawnKind::Range;
    if (className.find("SafeHouse") != std::string_view::npos)
        return PawnKind::Lobby;
    if (className.find("DFMCharacter") != std::string_view::npos ||
        className.find("AI_DT") != std::string_view::npos)
        return PawnKind::Match;
    return PawnKind::Unknown;
}

inline bool IsKnownMapId(std::uint32_t mapId) noexcept {
    return (mapId >= 1900u && mapId <= 2000u) ||
           (mapId >= 2200u && mapId <= 2300u) ||
           (mapId >= 3900u && mapId <= 4000u) ||
           (mapId >= 8100u && mapId <= 8200u) ||
           (mapId >= 8800u && mapId <= 8900u);
}

inline const char* MapNameForId(std::uint32_t mapId) noexcept {
    if (mapId >= 2200u && mapId <= 2300u) return u8"零号大坝";
    if (mapId >= 1900u && mapId <= 2000u) return u8"长弓溪谷";
    if (mapId >= 8100u && mapId <= 8200u) return u8"巴克什";
    if (mapId >= 3900u && mapId <= 4000u) return u8"航天基地";
    if (mapId >= 8800u && mapId <= 8900u) return u8"潮汐监狱";
    return u8"未知";
}

// raw 与 mirror 同时为非零但值不一致时视为观测冲突；一侧为零时允许另一侧
// 提供有效地图 ID，抵消副本读取间歇性返回零造成的抖动。
inline std::uint32_t ResolveMapId(std::uint32_t rawMapId,
                                  std::uint32_t mirrorMapId,
                                  bool* valid) noexcept {
    if (valid) *valid = false;
    if (rawMapId != 0u && mirrorMapId != 0u && rawMapId != mirrorMapId) {
        return 0u;
    }
    if (valid) *valid = true;
    return rawMapId != 0u ? rawMapId : mirrorMapId;
}

inline SceneCandidate ClassifyObservation(
    const SceneObservation& observation) {
    SceneCandidate result;

    // 所有身份字段都来自同一轮观测。World/GameState 缺失时保持 Unknown；
    // GameState 已确认 SafeHouse 后，Pawn 只用于细分大厅/靶场，不再阻塞
    // 停止密钥采集和保持同一碰撞模型目标。
    if (!observation.worldReadOk ||
        !IsPlausibleWorldAddress(observation.world) ||
        !observation.gameStateReadOk) {
        return result;
    }

    // SafeHouse 的 GameState 由大厅与靶场共用，地图 ID 字段可能保留上一局
    // 的旧值甚至两侧不一致；此时以 GameState + 本地 Pawn 身份为准，避免
    // 地图字段抖动导致大厅/靶场始终无法发布。非零地图 ID 不再否决 SafeHouse。
    if (observation.isSafehouse) {
        result.actionable = true;
        // SafeHouse 是可靠场景事实；Pawn 只负责细分大厅/靶场。Pawn 暂时
        // 读不到或残留上一局类别时，先进入中性 SafeHouse，仍然立即停止
        // 坐标密钥链路，并保持与大厅/靶场相同的碰撞模型目标。
        if (observation.pawnReadOk &&
            observation.pawnKind == PawnKind::Range) {
            result.scene = Scene::Range;
        } else if (observation.pawnReadOk &&
                   observation.pawnKind == PawnKind::Lobby) {
            result.scene = Scene::Lobby;
        } else {
            result.scene = Scene::SafeHouse;
        }
        result.mapId = 0u;
        result.mapName =
            result.scene == Scene::Range ? u8"靶场" : u8"大厅";
        return result;
    }

    if (!observation.pawnReadOk ||
        observation.pawnKind == PawnKind::Unknown) {
        return result;
    }
    if (observation.pawnKind != PawnKind::Match ||
        !observation.mapReadOk) {
        return result;
    }

    bool mapResolved = false;
    const std::uint32_t mapId = ResolveMapId(
        observation.rawMapId, observation.mirrorMapId, &mapResolved);
    if (!mapResolved) return result;

    if (IsKnownMapId(mapId)) {
        result.actionable = true;
        result.scene = Scene::Match;
        result.mapId = mapId;
        result.mapName = MapNameForId(mapId);
        return result;
    }

    // 非零且不在支持列表中的地图只有在所有证据均指向对局时才视为明确的
    // 不支持战场；零值地图字段视为读取缺失，保留原稳定状态。
    if (mapId == 0u) return result;
    result.actionable = true;
    result.scene = Scene::UnsupportedBattle;
    result.mapId = mapId;
    result.mapName = u8"未知";
    return result;
}

class SceneClassifier {
public:
    explicit SceneClassifier(
        std::size_t requiredConfirmations = kDefaultConfirmationCount) noexcept
        : requiredConfirmations_(requiredConfirmations == 0u
                                     ? 1u
                                     : requiredConfirmations) {}

    SceneSnapshot Observe(const SceneObservation& observation) {
        if (!observation.worldReadOk ||
            !IsPlausibleWorldAddress(observation.world)) {
            ClearPending();
            return snapshot_;
        }

        if (activeWorld_ != observation.world) {
            activeWorld_ = observation.world;
            // World 变化时取消旧 World 的未确认候选，但发布状态必须保留到
            // 新 World 产生经过确认的完整候选为止。
            ClearPending();
        }

        SceneCandidate candidate = ClassifyObservation(observation);
        if (candidate.actionable &&
            candidate.scene == Scene::SafeHouse &&
            (snapshot_.scene == Scene::Lobby ||
             snapshot_.scene == Scene::Range)) {
            candidate.scene = snapshot_.scene;
            candidate.mapName = snapshot_.mapName;
        }
        if (!candidate.actionable) {
            ClearPending();
            return snapshot_;
        }

        if (!hasPending_ || !SameCandidate(pending_, candidate)) {
            pending_ = candidate;
            pendingCount_ = 1u;
            hasPending_ = true;
        } else {
            ++pendingCount_;
        }

        if (pendingCount_ >= requiredConfirmations_) {
            Publish(candidate);
            ClearPending();
        }
        return snapshot_;
    }

    const SceneSnapshot& snapshot() const noexcept {
        return snapshot_;
    }

    void Reset() noexcept {
        snapshot_ = SceneSnapshot{};
        pending_ = SceneCandidate{};
        pendingCount_ = 0u;
        activeWorld_ = 0u;
        hasPending_ = false;
    }

private:
    static bool SameCandidate(const SceneCandidate& left,
                              const SceneCandidate& right) noexcept {
        return left.actionable == right.actionable &&
               left.scene == right.scene &&
               left.mapId == right.mapId;
    }

    void ClearPending() noexcept {
        pending_ = SceneCandidate{};
        pendingCount_ = 0u;
        hasPending_ = false;
    }

    void Publish(const SceneCandidate& candidate) {
        SceneSnapshot published;
        published.scene = candidate.scene;
        published.world = activeWorld_;
        published.mapId = candidate.mapId;
        published.mapName = candidate.mapName;
        published.isSafehouse =
            candidate.scene == Scene::Lobby ||
            candidate.scene == Scene::Range ||
            candidate.scene == Scene::SafeHouse;
        published.isTrainingRange = candidate.scene == Scene::Range;
        published.isLargeBattlefield =
            candidate.scene == Scene::UnsupportedBattle;
        published.isMatch = candidate.scene == Scene::Match;
        snapshot_ = std::move(published);
    }

    std::size_t requiredConfirmations_ = kDefaultConfirmationCount;
    SceneSnapshot snapshot_{};
    SceneCandidate pending_{};
    std::size_t pendingCount_ = 0u;
    std::uint64_t activeWorld_ = 0u;
    bool hasPending_ = false;
};

// 大厅与靶场共用 SafeHouse 碰撞模型目标；地图名使用离线模型显示名。
inline std::string_view ModelTargetName(
    const SceneSnapshot& snapshot) noexcept {
    if (snapshot.scene == Scene::Lobby ||
        snapshot.scene == Scene::Range ||
        snapshot.scene == Scene::SafeHouse) {
        return u8"靶场";
    }
    if (snapshot.scene == Scene::Match) return snapshot.mapName;
    return {};
}

inline bool SameModelTarget(const SceneSnapshot& left,
                            const SceneSnapshot& right) noexcept {
    const std::string_view leftTarget = ModelTargetName(left);
    const std::string_view rightTarget = ModelTargetName(right);
    return !leftTarget.empty() && leftTarget == rightTarget;
}

// Unknown 必须保持当前模型；只有明确不支持的地图才卸载，其余场景按稳定
// 目标名决定保持或加载。
inline ModelAction DecideModelAction(
    const SceneSnapshot& snapshot,
    std::string_view loadedModelName) noexcept {
    if (snapshot.scene == Scene::Unknown) return ModelAction::Hold;
    if (snapshot.scene == Scene::UnsupportedBattle) {
        return ModelAction::Unload;
    }

    const std::string_view target = ModelTargetName(snapshot);
    if (target.empty()) return ModelAction::Hold;
    return loadedModelName == target ? ModelAction::Hold
                                     : ModelAction::Load;
}

// 大厅、靶场和未确认的新世界都禁止启动重量级密钥链路。当前世界已经确认
// 处于对局时，单次身份字段读取失败不能反向关闭密钥链路，否则会把它变成
// 与场景发布同频的开关抖动。
inline bool PositionKeyAcquisitionAllowed(
    const SceneSnapshot& snapshot,
    const SceneObservation& observation) noexcept {
    if (IsPlausibleWorldAddress(observation.world) &&
        snapshot.world != observation.world) {
        return false;
    }
    // 密钥链路只跟随稳定发布的场景，不能因为单次 SafeHouse 观测就立刻
    // 关闭，否则一帧误读就会反复清空并重新探测密钥。真正的大厅/靶场
    // 需要连续确认后才切换，未确认的新世界则由上面的世界地址差异立即拦截。
    return snapshot.scene == Scene::Match ||
           snapshot.scene == Scene::UnsupportedBattle;
}

}  // namespace scene_classifier
