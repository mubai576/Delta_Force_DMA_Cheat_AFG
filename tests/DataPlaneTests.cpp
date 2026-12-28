#include "../Data/Control/ControlStore.h"
#include "../Data/Observation/ObservationStore.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>

namespace {

using afg::core::EntityId;
using afg::core::SteadyTime;
using afg::core::WorldEpoch;
using namespace afg::data;

int g_failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::printf("[FAIL] %s\n", message);
        ++g_failures;
    }
}

WorldEpoch epoch(std::uint64_t generation) {
    return WorldEpoch{generation, 100 + generation, 200 + generation, 300 + generation};
}

afg::core::Clock make_clock() {
    auto current = std::make_shared<SteadyTime>();
    return [current]() {
        *current += std::chrono::milliseconds(1);
        return *current;
    };
}

CameraState camera(std::uint64_t tag) {
    CameraState state;
    state.world_location.x = static_cast<float>(tag);
    state.vertical_fov_degrees = 90.0f;
    return state;
}

void test_empty_view() {
    ObservationStore store(make_clock());
    const auto view = store.view();
    check(!view.epoch().valid(), "empty store must not expose an epoch");
    check(!view.world().available(), "empty world stream must be unavailable");
    check(!view.camera().available(), "empty camera stream must be unavailable");
    check(view.camera().revision == 0, "empty stream revision must be zero");
}

void test_epoch_and_stale_publish() {
    ObservationStore store(make_clock());
    const auto first = epoch(1);
    const auto stale = epoch(2);

    check(!store.publish_camera(first, make_valid_update(camera(1), SteadyTime{})),
        "publishing before begin_epoch must fail");
    check(!store.begin_epoch(WorldEpoch{}), "invalid epoch must be rejected");
    check(store.begin_epoch(first), "first epoch must be accepted");
    check(!store.begin_epoch(first), "duplicate epoch must be rejected");
    check(store.publish_camera(first, make_valid_update(camera(1), SteadyTime{})),
        "current epoch publish must succeed");
    check(store.begin_epoch(stale), "newer epoch must be accepted");
    check(!store.publish_camera(first, make_valid_update(camera(2), SteadyTime{})),
        "publish from an old epoch must be rejected");

    const auto view = store.view();
    check(view.epoch() == stale, "view must expose the newest epoch");
    check(!view.camera().available(), "new epoch must clear prior stream data");
    check(view.camera().revision == 0, "new epoch must reset stream revision");
}

void test_view_pins_immutable_revision() {
    ObservationStore store(make_clock());
    const auto current = epoch(1);
    check(store.begin_epoch(current), "epoch setup failed");

    const auto first = make_valid_update(camera(11), SteadyTime{});
    const auto* original_payload = first.payload.get();
    check(store.publish_camera(current, first), "first camera publish failed");
    const auto old_view = store.view();
    const auto old_revision = old_view.camera().revision;

    check(store.publish_camera(current, make_valid_update(camera(22), SteadyTime{})),
        "second camera publish failed");
    const auto new_view = store.view();

    check(old_view.camera().revision == old_revision, "old view revision changed");
    check(old_view.camera().payload.get() == original_payload,
        "old view payload changed after a new publish");
    check(old_view.epoch() == current, "old view epoch changed");
    check(new_view.camera().revision == old_revision + 1,
        "new view revision did not advance");
    check(new_view.camera().payload->world_location.x == 22.0f,
        "new view did not contain the new payload");
}

void test_independent_streams_and_validity() {
    ObservationStore store(make_clock());
    const auto current = epoch(1);
    check(store.begin_epoch(current), "epoch setup failed");

    const auto captured_camera = SteadyTime{} + std::chrono::seconds(4);
    check(store.publish_camera(
        current,
        make_valid_update(camera(4), captured_camera)),
        "camera publish failed");
    check(store.publish_characters(
        current,
        make_partial_update(CharacterSet{}, SteadyTime{} + std::chrono::seconds(2),
            "one entity read failed")),
        "partial character publish failed");
    check(!store.publish_world(
        current,
        StreamUpdate<WorldState>{
            std::make_shared<const WorldState>(),
            SteadyTime{},
            Validity::unavailable,
            {},
        }),
        "unavailable update without reason must be rejected");

    const auto view = store.view();
    check(view.camera().revision == 1, "camera revision must be independent");
    check(view.characters().revision == 1, "character revision must be independent");
    check(view.camera().captured_at == captured_camera,
        "captured time was not preserved");
    check(view.characters().validity == Validity::partial,
        "partial validity was not preserved");
    check(view.characters().reason == "one entity read failed",
        "partial reason was not preserved");
    check(view.world().revision == 0, "failed publish must not advance revision");

    check(store.publish_world(
        current,
        make_unavailable_update<WorldState>(SteadyTime{}, "world not resolved")),
        "unavailable update with reason must be accepted");
    const auto unavailable = store.view();
    check(!unavailable.world().available(), "unavailable stream reported available");
    check(unavailable.world().payload == nullptr,
        "unavailable stream must not retain a payload");
    check(unavailable.world().revision == 1,
        "unavailable state must still be a published revision");
    check(unavailable.world().reason == "world not resolved",
        "unavailable reason was not preserved");
}

void test_control_plane_epoch_and_view() {
    ControlStore store(make_clock());
    const auto first = epoch(1);
    const auto second = epoch(2);
    check(store.begin_epoch(first), "control epoch setup failed");

    TargetSelection selection;
    selection.target = EntityId{44};
    selection.aim_point.bone_index = 7;
    selection.reason = "selected";
    check(store.publish_target_selection(
        first,
        make_valid_update(selection, SteadyTime{})),
        "target selection publish failed");

    const auto old_view = store.view();
    check(old_view.target_selection().available(), "target selection unavailable");
    check(old_view.target_selection().payload->target == EntityId{44},
        "target id was not retained");
    check(store.begin_epoch(second), "second control epoch failed");
    check(!store.publish_target_selection(
        first,
        make_valid_update(selection, SteadyTime{})),
        "stale control publish must be rejected");
    const auto new_view = store.view();
    check(!new_view.target_selection().available(),
        "control plane did not clear on new epoch");
    check(old_view.epoch() == first && old_view.target_selection().available(),
        "old control view must remain stable");
}

void test_concurrent_readers_and_independent_writers() {
    ObservationStore store(make_clock());
    const auto current = epoch(1);
    check(store.begin_epoch(current), "concurrency epoch setup failed");

    constexpr int camera_count = 12000;
    constexpr int character_count = 6000;
    std::atomic<bool> writers_done{false};
    std::atomic<int> reader_errors{0};
    std::atomic<int> views_read{0};

    std::thread reader([&]() {
        while (!writers_done.load(std::memory_order_acquire)) {
            const auto view = store.view();
            if (view.epoch() != current) {
                ++reader_errors;
                continue;
            }
            const auto& camera_slot = view.camera();
            const auto& character_slot = view.characters();
            if (camera_slot.available()) {
                const auto expected = static_cast<std::uint64_t>(
                    camera_slot.payload->world_location.x);
                if (expected != camera_slot.revision) {
                    ++reader_errors;
                }
            }
            if (character_slot.available() &&
                character_slot.payload->size() !=
                    static_cast<std::size_t>(character_slot.revision)) {
                ++reader_errors;
            }
            ++views_read;
        }
    });

    std::thread camera_writer([&]() {
        for (int index = 1; index <= camera_count; ++index) {
            if (!store.publish_camera(
                current,
                make_valid_update(
                    camera(static_cast<std::uint64_t>(index)),
                    SteadyTime{}))) {
                ++reader_errors;
            }
        }
    });

    std::thread character_writer([&]() {
        for (int index = 1; index <= character_count; ++index) {
            CharacterSet characters(static_cast<std::size_t>(index));
            if (!store.publish_characters(
                current,
                make_valid_update(std::move(characters), SteadyTime{}))) {
                ++reader_errors;
            }
        }
    });

    camera_writer.join();
    character_writer.join();
    writers_done.store(true, std::memory_order_release);
    reader.join();

    const auto view = store.view();
    check(reader_errors.load() == 0, "concurrent reader observed inconsistent data");
    check(views_read.load() > 0, "reader did not run");
    check(view.camera().revision == static_cast<std::uint64_t>(camera_count),
        "concurrent camera publish lost a revision");
    check(view.characters().revision == static_cast<std::uint64_t>(character_count),
        "concurrent character publish lost a revision");
    check(view.camera().payload->world_location.x ==
        static_cast<float>(camera_count),
        "final camera payload mismatch");
    check(view.characters().payload->size() ==
        static_cast<std::size_t>(character_count),
        "final character payload mismatch");
}

}  // namespace

int main() {
    test_empty_view();
    test_epoch_and_stale_publish();
    test_view_pins_immutable_revision();
    test_independent_streams_and_validity();
    test_control_plane_epoch_and_view();
    test_concurrent_readers_and_independent_writers();

    if (g_failures == 0) {
        std::printf("PASS: data plane epochs, immutable views, validity, control plane and concurrency\n");
        return 0;
    }
    std::printf("FAILED: %d data plane checks\n", g_failures);
    return 1;
}
