#include "../Game/SceneClassifier.h"

#include <iostream>
#include <string_view>

namespace {

using namespace scene_classifier;

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

constexpr std::uint64_t kWorldA = 0x1000000ULL;
constexpr std::uint64_t kWorldB = 0x2000000ULL;
constexpr std::uint64_t kWorldC = 0x4000000ULL;

SceneObservation MatchObservation(std::uint64_t world = kWorldA,
                                  std::uint32_t mapId = 2201u) {
    SceneObservation observation;
    observation.worldReadOk = true;
    observation.world = world;
    observation.mapReadOk = true;
    observation.rawMapId = mapId;
    observation.mirrorMapId = mapId;
    observation.gameStateReadOk = true;
    observation.isSafehouse = false;
    observation.pawnReadOk = true;
    observation.pawnKind = PawnKind::Match;
    return observation;
}

SceneObservation SafehouseObservation(PawnKind pawnKind,
                                      std::uint64_t world = kWorldA) {
    SceneObservation observation;
    observation.worldReadOk = true;
    observation.world = world;
    observation.mapReadOk = true;
    observation.rawMapId = 0u;
    observation.mirrorMapId = 0u;
    observation.gameStateReadOk = true;
    observation.isSafehouse = true;
    observation.pawnReadOk = true;
    observation.pawnKind = pawnKind;
    return observation;
}

void Confirm(SceneClassifier& classifier,
             const SceneObservation& observation,
             std::size_t count = kDefaultConfirmationCount) {
    for (std::size_t i = 0u; i < count; ++i) {
        (void)classifier.Observe(observation);
    }
}

void TestPawnAndMapHelpers() {
    CHECK(ClassifyPawnClassName("BP_DFMCharacter_Range_C") == PawnKind::Range);
    CHECK(ClassifyPawnClassName("BP_DFMCharacter_SafeHouse_C") ==
          PawnKind::Lobby);
    CHECK(ClassifyPawnClassName("BP_DFMCharacter_C") == PawnKind::Match);
    CHECK(ClassifyPawnClassName("AI_DT_Enemy") == PawnKind::Match);
    CHECK(ClassifyPawnClassName("") == PawnKind::Unknown);
    CHECK(ClassifyPawnClassName("BP_Unknown_C") == PawnKind::Unknown);

    CHECK(IsPlausibleWorldAddress(kMinimumWorldAddress));
    CHECK(IsPlausibleWorldAddress(kMaximumWorldAddress));
    CHECK(!IsPlausibleWorldAddress(kMinimumWorldAddress - 8ULL));
    CHECK(!IsPlausibleWorldAddress(kMaximumWorldAddress + 8ULL));
    CHECK(!IsPlausibleWorldAddress(kMinimumWorldAddress + 2ULL));

    bool valid = false;
    CHECK(ResolveMapId(2201u, 2201u, &valid) == 2201u && valid);
    CHECK(ResolveMapId(0u, 1901u, &valid) == 1901u && valid);
    CHECK(ResolveMapId(3901u, 0u, &valid) == 3901u && valid);
    CHECK(ResolveMapId(0u, 0u, &valid) == 0u && valid);
    CHECK(ResolveMapId(2201u, 1901u, &valid) == 0u && !valid);
    CHECK(ResolveMapId(2201u, 1901u, nullptr) == 0u);

    CHECK(IsKnownMapId(2201u));
    CHECK(IsKnownMapId(1901u));
    CHECK(IsKnownMapId(3901u));
    CHECK(IsKnownMapId(8101u));
    CHECK(IsKnownMapId(8801u));
    CHECK(!IsKnownMapId(0u));
    CHECK(std::string_view(MapNameForId(2201u)) == u8"零号大坝");
    CHECK(std::string_view(MapNameForId(1901u)) == u8"长弓溪谷");
    CHECK(std::string_view(MapNameForId(3901u)) == u8"航天基地");
    CHECK(std::string_view(MapNameForId(8101u)) == u8"巴克什");
    CHECK(std::string_view(MapNameForId(8801u)) == u8"潮汐监狱");
    CHECK(std::string_view(MapNameForId(7777u)) == u8"未知");
}

void TestIncompleteObservationNeverClassifies() {
    const auto expectUnknown = [](SceneObservation observation) {
        SceneClassifier classifier;
        Confirm(classifier, observation);
        CHECK(classifier.snapshot().scene == Scene::Unknown);
        CHECK(classifier.snapshot().mapName == u8"未知");
        CHECK(!classifier.snapshot().isSafehouse);
        CHECK(!classifier.snapshot().isMatch);
    };

    SceneObservation observation = MatchObservation();
    observation.worldReadOk = false;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.world = 0u;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.mapReadOk = false;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.gameStateReadOk = false;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.pawnReadOk = false;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.pawnKind = PawnKind::Unknown;
    expectUnknown(observation);

    observation = SafehouseObservation(PawnKind::Lobby);
    observation.isSafehouse = false;
    expectUnknown(observation);

    observation = MatchObservation();
    observation.rawMapId = 2201u;
    observation.mirrorMapId = 1901u;
    expectUnknown(observation);
}

void TestTransientMapFailureKeepsPublishedState() {
    SceneClassifier classifier;
    Confirm(classifier, MatchObservation(kWorldA, 2201u));
    CHECK(classifier.snapshot().scene == Scene::Match);
    CHECK(classifier.snapshot().mapId == 2201u);
    CHECK(classifier.snapshot().mapName == u8"零号大坝");

    SceneObservation failed = MatchObservation(kWorldA, 1901u);
    failed.mapReadOk = false;
    Confirm(classifier, failed, 5u);
    CHECK(classifier.snapshot().scene == Scene::Match);
    CHECK(classifier.snapshot().mapId == 2201u);
    CHECK(classifier.snapshot().mapName == u8"零号大坝");

    SceneObservation zero = MatchObservation(kWorldA, 2201u);
    zero.rawMapId = 0u;
    zero.mirrorMapId = 0u;
    Confirm(classifier, zero, 5u);
    CHECK(classifier.snapshot().scene == Scene::Match);
    CHECK(classifier.snapshot().mapId == 2201u);
    CHECK(classifier.snapshot().mapName == u8"零号大坝");
}

void TestSafehouseFallbackAndStableSubtype() {
    SceneClassifier classifier;
    SceneObservation observation = SafehouseObservation(PawnKind::Range);
    observation.pawnReadOk = false;
    CHECK(classifier.Observe(observation).scene == Scene::Unknown);
    CHECK(classifier.Observe(observation).scene == Scene::Unknown);
    CHECK(classifier.Observe(observation).scene == Scene::SafeHouse);
    CHECK(classifier.snapshot().isSafehouse);
    CHECK(!classifier.snapshot().isTrainingRange);
    CHECK(ModelTargetName(classifier.snapshot()) == u8"靶场");
    CHECK(!PositionKeyAcquisitionAllowed(classifier.snapshot(), observation));

    Confirm(classifier, SafehouseObservation(PawnKind::Lobby));
    CHECK(classifier.snapshot().scene == Scene::Lobby);
    CHECK(classifier.snapshot().isSafehouse);
    CHECK(!classifier.snapshot().isTrainingRange);

    observation = SafehouseObservation(PawnKind::Lobby);
    observation.pawnReadOk = false;
    Confirm(classifier, observation, 4u);
    CHECK(classifier.snapshot().scene == Scene::Lobby);

    Confirm(classifier, SafehouseObservation(PawnKind::Range));
    CHECK(classifier.snapshot().scene == Scene::Range);
    CHECK(classifier.snapshot().isSafehouse);
    CHECK(classifier.snapshot().isTrainingRange);

    observation = SafehouseObservation(PawnKind::Range);
    observation.pawnReadOk = false;
    Confirm(classifier, observation, 4u);
    CHECK(classifier.snapshot().scene == Scene::Range);
}

void TestSafehouseIgnoresUnstableMapFields() {
    SceneClassifier classifier;
    SceneObservation staleMap = SafehouseObservation(PawnKind::Range);
    staleMap.rawMapId = 2201u;
    staleMap.mirrorMapId = 2201u;
    Confirm(classifier, staleMap);
    CHECK(classifier.snapshot().scene == Scene::Range);
    CHECK(classifier.snapshot().mapId == 0u);
    CHECK(classifier.snapshot().mapName == u8"靶场");
    CHECK(classifier.snapshot().isTrainingRange);

    SceneClassifier conflictClassifier;
    SceneObservation conflicting = SafehouseObservation(PawnKind::Lobby);
    conflicting.rawMapId = 2201u;
    conflicting.mirrorMapId = 1901u;
    Confirm(conflictClassifier, conflicting);
    CHECK(conflictClassifier.snapshot().scene == Scene::Lobby);
    CHECK(conflictClassifier.snapshot().mapId == 0u);
    CHECK(conflictClassifier.snapshot().mapName == u8"大厅");

    SceneClassifier unreadableMapClassifier;
    SceneObservation mapUnreadable = SafehouseObservation(PawnKind::Lobby);
    mapUnreadable.mapReadOk = false;
    Confirm(unreadableMapClassifier, mapUnreadable);
    CHECK(unreadableMapClassifier.snapshot().scene == Scene::Lobby);
}

void TestConfirmationThresholdAndCandidateReset() {
    SceneClassifier classifier;
    Confirm(classifier, MatchObservation(kWorldA, 2201u));
    CHECK(classifier.snapshot().scene == Scene::Match);
    CHECK(classifier.snapshot().mapId == 2201u);

    const SceneObservation candidateB = MatchObservation(kWorldA, 1901u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 1901u);

    const SceneObservation candidateC = MatchObservation(kWorldA, 3901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    CHECK(classifier.Observe(candidateB).mapId == 1901u);
    CHECK(classifier.Observe(candidateB).mapId == 1901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    CHECK(classifier.Observe(candidateC).mapId == 3901u);

    SceneClassifier fromUnknown;
    CHECK(fromUnknown.Observe(candidateB).scene == Scene::Unknown);
    CHECK(fromUnknown.Observe(candidateB).scene == Scene::Unknown);
    CHECK(fromUnknown.Observe(candidateB).scene == Scene::Match);
}

void TestWorldFailuresAndWorldChange() {
    SceneClassifier classifier;
    Confirm(classifier, MatchObservation(kWorldA, 2201u));
    CHECK(classifier.snapshot().world == kWorldA);

    SceneObservation failedWorld = MatchObservation(kWorldA, 1901u);
    failedWorld.worldReadOk = false;
    Confirm(classifier, failedWorld, 4u);
    CHECK(classifier.snapshot().world == kWorldA);
    CHECK(classifier.snapshot().mapId == 2201u);

    SceneObservation invalidWorld = MatchObservation(kWorldA, 1901u);
    invalidWorld.world = 0x1002ULL;
    Confirm(classifier, invalidWorld, 4u);
    CHECK(classifier.snapshot().world == kWorldA);
    CHECK(classifier.snapshot().mapId == 2201u);

    // 新 World 的候选必须重新连续确认；旧已发布状态在新候选确认前保留。
    const SceneObservation candidateB = MatchObservation(kWorldB, 1901u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.snapshot().world == kWorldA);
    CHECK(classifier.Observe(candidateB).mapId == 1901u);
    CHECK(classifier.snapshot().world == kWorldB);

    // World 再次变化会取消前两票，不能与之前 World 的计数拼接。
    const SceneObservation candidateC = MatchObservation(kWorldC, 3901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    CHECK(classifier.Observe(candidateC).mapId == 1901u);
    const SceneObservation anotherWorld =
        MatchObservation(kWorldC + 0x1000ULL, 3901u);
    CHECK(classifier.Observe(anotherWorld).mapId == 1901u);
    CHECK(classifier.Observe(anotherWorld).mapId == 1901u);
    CHECK(classifier.snapshot().mapId == 1901u);
    CHECK(classifier.Observe(anotherWorld).mapId == 3901u);
}

void TestLegacyCandidateIsCancelledByReadFailure() {
    SceneClassifier classifier;
    Confirm(classifier, MatchObservation(kWorldA, 2201u));

    const SceneObservation candidateB = MatchObservation(kWorldA, 1901u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);

    SceneObservation incomplete = candidateB;
    incomplete.pawnReadOk = false;
    CHECK(classifier.Observe(incomplete).mapId == 2201u);

    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 2201u);
    CHECK(classifier.Observe(candidateB).mapId == 1901u);
}

void TestUnsupportedBattleModelUnload() {
    SceneClassifier classifier;
    const SceneObservation unsupported = MatchObservation(kWorldA, 7777u);
    Confirm(classifier, unsupported);
    CHECK(classifier.snapshot().scene == Scene::UnsupportedBattle);
    CHECK(classifier.snapshot().isLargeBattlefield);
    CHECK(!classifier.snapshot().isMatch);
    CHECK(!classifier.snapshot().isSafehouse);
    CHECK(classifier.snapshot().mapId == 7777u);
    CHECK(DecideModelAction(classifier.snapshot(), u8"零号大坝") ==
          ModelAction::Unload);
    CHECK(DecideModelAction(classifier.snapshot(), "") ==
          ModelAction::Unload);

    SceneObservation conflicting = unsupported;
    conflicting.isSafehouse = true;
    CHECK(classifier.Observe(conflicting).scene == Scene::UnsupportedBattle);
}

void TestSafehouseModelTargetAndActions() {
    SceneClassifier lobbyClassifier;
    Confirm(lobbyClassifier, SafehouseObservation(PawnKind::Lobby));
    const SceneSnapshot lobby = lobbyClassifier.snapshot();
    CHECK(lobby.scene == Scene::Lobby);
    CHECK(ModelTargetName(lobby) == u8"靶场");

    SceneClassifier rangeClassifier;
    Confirm(rangeClassifier, SafehouseObservation(PawnKind::Range));
    const SceneSnapshot range = rangeClassifier.snapshot();
    CHECK(range.scene == Scene::Range);
    CHECK(ModelTargetName(range) == u8"靶场");
    CHECK(SameModelTarget(lobby, range));
    CHECK(DecideModelAction(lobby, u8"靶场") == ModelAction::Hold);
    CHECK(DecideModelAction(range, u8"靶场") == ModelAction::Hold);
    CHECK(DecideModelAction(range, "") == ModelAction::Load);

    // 大厅与靶场切换时模型目标不变，不应要求重新加载。
    CHECK(DecideModelAction(lobby, ModelTargetName(range)) == ModelAction::Hold);
}

void TestUnknownHoldsAndMatchModelActions() {
    const SceneSnapshot unknown;
    CHECK(unknown.scene == Scene::Unknown);
    CHECK(DecideModelAction(unknown, u8"零号大坝") == ModelAction::Hold);
    CHECK(DecideModelAction(unknown, "") == ModelAction::Hold);
    CHECK(ModelTargetName(unknown).empty());
    CHECK(!SameModelTarget(unknown, unknown));

    SceneClassifier classifier;
    Confirm(classifier, MatchObservation(kWorldA, 2201u));
    const SceneSnapshot match = classifier.snapshot();
    CHECK(ModelTargetName(match) == u8"零号大坝");
    CHECK(DecideModelAction(match, u8"零号大坝") == ModelAction::Hold);
    CHECK(DecideModelAction(match, u8"长弓溪谷") == ModelAction::Load);

    SceneObservation unknownCandidate = MatchObservation(kWorldA, 7777u);
    unknownCandidate.pawnKind = PawnKind::Unknown;
    Confirm(classifier, unknownCandidate, 5u);
    CHECK(classifier.snapshot().scene == Scene::Match);
    CHECK(classifier.snapshot().mapId == 2201u);
}

void TestPositionKeyAcquisitionPolicy() {
    SceneClassifier classifier;
    const SceneObservation match = MatchObservation(kWorldA, 2201u);
    CHECK(!PositionKeyAcquisitionAllowed(classifier.snapshot(), match));
    Confirm(classifier, match);
    CHECK(PositionKeyAcquisitionAllowed(classifier.snapshot(), match));

    SceneObservation failedMap = match;
    failedMap.mapReadOk = false;
    CHECK(PositionKeyAcquisitionAllowed(classifier.snapshot(), failedMap));

    SceneObservation failedWorld = match;
    failedWorld.worldReadOk = false;
    CHECK(PositionKeyAcquisitionAllowed(classifier.snapshot(), failedWorld));

    SceneObservation unconfirmedWorld = MatchObservation(kWorldB, 2201u);
    unconfirmedWorld.worldReadOk = false;
    CHECK(!PositionKeyAcquisitionAllowed(classifier.snapshot(),
                                         unconfirmedWorld));

    SceneObservation safehouse = SafehouseObservation(PawnKind::Range);
    // 单次 SafeHouse 观测不能反向关闭已确认对局的密钥链路；必须等分类器
    // 连续确认并发布稳定场景后才切换。
    CHECK(PositionKeyAcquisitionAllowed(classifier.snapshot(), safehouse));
    Confirm(classifier, safehouse);
    CHECK(classifier.snapshot().scene == Scene::Range);
    CHECK(!PositionKeyAcquisitionAllowed(classifier.snapshot(), safehouse));

    SceneObservation newWorld = MatchObservation(kWorldB, 2201u);
    CHECK(!PositionKeyAcquisitionAllowed(classifier.snapshot(), newWorld));
    Confirm(classifier, newWorld);
    CHECK(classifier.snapshot().world == kWorldB);
    CHECK(PositionKeyAcquisitionAllowed(classifier.snapshot(), newWorld));

    SceneClassifier unsupportedClassifier;
    const SceneObservation unsupported = MatchObservation(kWorldA, 7777u);
    Confirm(unsupportedClassifier, unsupported);
    CHECK(unsupportedClassifier.snapshot().scene ==
          Scene::UnsupportedBattle);
    CHECK(PositionKeyAcquisitionAllowed(
        unsupportedClassifier.snapshot(), unsupported));
}

}  // namespace

int main() {
    TestPawnAndMapHelpers();
    TestIncompleteObservationNeverClassifies();
    TestTransientMapFailureKeepsPublishedState();
    TestSafehouseFallbackAndStableSubtype();
    TestSafehouseIgnoresUnstableMapFields();
    TestConfirmationThresholdAndCandidateReset();
    TestWorldFailuresAndWorldChange();
    TestLegacyCandidateIsCancelledByReadFailure();
    TestUnsupportedBattleModelUnload();
    TestSafehouseModelTargetAndActions();
    TestUnknownHoldsAndMatchModelActions();
    TestPositionKeyAcquisitionPolicy();

    if (g_failures != 0) {
        std::cerr << "SceneClassifierTests: " << g_failures
                  << " failure(s)\n";
        return 1;
    }
    std::cout << "SceneClassifierTests: all checks passed\n";
    return 0;
}
