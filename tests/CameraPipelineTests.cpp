#include "../Acquisition/Pipelines/CameraPipeline.h"
#include "../App/ObservationAccess.h"
#include "../App/ObservationRuntime.h"
#include "../Game/Readers/CameraReader.h"
#include "../Platform/Memory/Contracts/ReadPlanRunner.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace {

using namespace afg;

constexpr memory::Address kCameraEntry = 0x10000;
constexpr memory::Address kCameraMatrix = 0x11000;

int g_failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::printf("[FAIL] %s\n", message);
        ++g_failures;
    }
}

bool same_float(float left, float right) {
    return left == right;
}

struct PlainCameraSample {
    float location_x = 0.0f;
    float location_y = 0.0f;
    float location_z = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
    float fov = 0.0f;
};

static_assert(sizeof(PlainCameraSample) == 28, "camera sample layout");

class FakeMemorySession final : public memory::MemorySession {
public:
    struct Block {
        std::array<std::uint8_t, 128> bytes{};
        std::uint32_t available = 0;
    };

    mutable memory::SessionIdentity identity_{17, 1234, 0x140000000ULL};
    std::map<memory::Address, Block> blocks;
    bool session_valid = true;
    bool transport_ok = true;
    mutable bool change_session_after_batch = false;
    mutable int batch_calls = 0;
    mutable std::size_t last_batch_size = 0;

    memory::SessionIdentity identity() const override {
        return identity_;
    }

    bool is_current(const memory::SessionIdentity& expected) const override {
        return session_valid && identity_ == expected;
    }

    memory::MemoryCapabilities capabilities() const override {
        memory::MemoryCapabilities result;
        result.batch_read = true;
        result.dependent_read = true;
        return result;
    }

    memory::ReadPlanResult execute(const memory::ReadPlan& plan) const override {
        return memory::execute_read_plan(
            plan,
            identity(),
            [this](const memory::SessionIdentity& expected) {
                return is_current(expected);
            },
            [this](
                const std::vector<memory::ConcreteReadRequest>& requests,
                std::vector<memory::ConcreteReadResult>& results) {
                ++batch_calls;
                last_batch_size = requests.size();
                if (!transport_ok) {
                    results.assign(requests.size(), memory::ConcreteReadResult{});
                    return false;
                }
                results.resize(requests.size());
                for (std::size_t index = 0; index < requests.size(); ++index) {
                    const auto& request = requests[index];
                    for (const auto& entry : blocks) {
                        const auto& block_address = entry.first;
                        const auto& block = entry.second;
                        if (request.address < block_address ||
                            block.available == 0) {
                            continue;
                        }
                        const auto offset = static_cast<std::size_t>(
                            request.address - block_address);
                        if (offset >= block.available) {
                            continue;
                        }
                        const auto available = (std::min)(
                            static_cast<std::size_t>(block.available) - offset,
                            static_cast<std::size_t>(request.size));
                        if (available == 0) {
                            break;
                        }
                        std::memcpy(
                            request.destination,
                            block.bytes.data() + offset,
                            available);
                        results[index].bytes_read =
                            static_cast<std::uint32_t>(available);
                        results[index].completed = available == request.size;
                        break;
                    }
                }
                if (change_session_after_batch) {
                    ++identity_.session;
                    change_session_after_batch = false;
                }
                return true;
            });
    }

    void set_block(
        memory::Address address,
        const void* data,
        std::size_t size) {
        set_block(address, data, size, static_cast<std::uint32_t>(size));
    }

    void set_block(
        memory::Address address,
        const void* data,
        std::size_t size,
        std::uint32_t available) {
        Block& block = blocks[address];
        std::memcpy(block.bytes.data(), data, size);
        block.available = available;
    }
};

void store_float(
    std::array<std::uint8_t, 32>& bytes,
    std::size_t offset,
    float value) {
    std::memcpy(bytes.data() + offset, &value, sizeof(value));
}

void set_encrypted_camera(
    FakeMemorySession& memory,
    float location_x,
    float fov = 90.0f,
    float location_y = 20.0f,
    float location_z = 30.0f) {
    std::array<std::uint8_t, 32> bytes{};
    store_float(bytes, 0x00, location_x);
    store_float(bytes, 0x04, location_y);
    store_float(bytes, 0x08, location_z);
    store_float(bytes, 0x10, 11.0f);
    store_float(bytes, 0x14, 22.0f);
    store_float(bytes, 0x18, 3.0f);
    store_float(bytes, 0x1C, fov);
    memory.set_block(kCameraEntry, bytes.data(), bytes.size());
}

void set_plain_camera(
    FakeMemorySession& memory,
    float location_x,
    float fov = 95.0f) {
    PlainCameraSample camera;
    camera.location_x = location_x;
    camera.location_y = 40.0f;
    camera.location_z = 50.0f;
    camera.pitch = 6.0f;
    camera.yaw = 7.0f;
    camera.roll = 8.0f;
    camera.fov = fov;
    memory.set_block(kCameraEntry, &camera, sizeof(camera));

    std::array<float, 16> matrix{};
    for (std::size_t index = 0; index < matrix.size(); ++index) {
        matrix[index] = static_cast<float>(index) + 0.25f;
    }
    memory.set_block(kCameraMatrix, matrix.data(), sizeof(matrix));
}

void test_reader_encrypted_batch() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 123.0f);

    const auto result = game::read_camera(
        memory,
        game::CameraReadInput{kCameraEntry, 0, true});

    check(result.valid(), "encrypted camera read must succeed");
    check(same_float(result.state.world_location.x, 123.0f),
        "encrypted camera X mismatch");
    check(same_float(result.state.world_location.y, 20.0f),
        "encrypted camera Y mismatch");
    check(same_float(result.state.world_location.z, 30.0f),
        "encrypted camera Z mismatch");
    check(same_float(result.state.pitch_degrees, 11.0f),
        "encrypted camera pitch mismatch");
    check(same_float(result.state.yaw_degrees, 22.0f),
        "encrypted camera yaw mismatch");
    check(same_float(result.state.roll_degrees, 3.0f),
        "encrypted camera roll mismatch");
    check(same_float(result.state.vertical_fov_degrees, 90.0f),
        "encrypted camera FOV mismatch");
    check(memory.batch_calls == 1 && memory.last_batch_size == 2,
        "encrypted camera must coalesce seven fields into two contiguous spans");
}

void test_reader_plain_batch() {
    FakeMemorySession memory;
    set_plain_camera(memory, 321.0f);

    const auto result = game::read_camera(
        memory,
        game::CameraReadInput{kCameraEntry, kCameraMatrix, false});

    check(result.valid(), "plain camera read must succeed");
    check(same_float(result.state.world_location.x, 321.0f),
        "plain camera X mismatch");
    check(same_float(result.state.vertical_fov_degrees, 95.0f),
        "plain camera FOV mismatch");
    check(same_float(result.state.view_projection.values[15], 15.25f),
        "plain camera matrix mismatch");
    check(memory.batch_calls == 1 && memory.last_batch_size == 2,
        "plain camera must batch matrix and camera together");
}

void test_reader_rejections() {
    FakeMemorySession invalid_input_memory;
    const auto invalid_input = game::read_camera(
        invalid_input_memory,
        game::CameraReadInput{0, 0, false});
    check(invalid_input.status == game::CameraReadStatus::invalid_input,
        "missing camera pointers must be invalid input");

    FakeMemorySession invalid_sample_memory;
    set_encrypted_camera(invalid_sample_memory, 100.0f, 0.0f);
    const auto invalid_fov = game::read_camera(
        invalid_sample_memory,
        game::CameraReadInput{kCameraEntry, 0, true});
    check(invalid_fov.status == game::CameraReadStatus::invalid_sample,
        "zero camera FOV must be rejected");

    FakeMemorySession zero_location_memory;
    set_encrypted_camera(
        zero_location_memory,
        0.0f,
        90.0f,
        0.0f,
        0.0f);
    const auto zero_location = game::read_camera(
        zero_location_memory,
        game::CameraReadInput{kCameraEntry, 0, true});
    check(zero_location.status == game::CameraReadStatus::invalid_sample,
        "zero camera location must be rejected");

    FakeMemorySession failed_memory;
    const auto failed = game::read_camera(
        failed_memory,
        game::CameraReadInput{kCameraEntry, 0, true});
    check(failed.status == game::CameraReadStatus::read_failed,
        "missing camera memory must fail the batch read");
}

void test_reader_session_change() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 50.0f);
    memory.change_session_after_batch = true;

    const auto result = game::read_camera(
        memory,
        game::CameraReadInput{kCameraEntry, 0, true});

    check(result.status == game::CameraReadStatus::session_changed,
        "session change during a camera batch must be reported");
}

class RecordingPublisher final : public data::CameraPublisher {
public:
    bool publish_camera(
        const core::WorldEpoch&,
        data::StreamUpdate<data::CameraState> update) override {
        updates.push_back(std::move(update));
        return true;
    }

    std::vector<data::StreamUpdate<data::CameraState>> updates;
};

acquisition::CameraPipeline make_pipeline(
    const memory::MemorySession& memory,
    data::CameraPublisher& publisher,
    app::ObservationRuntime& runtime,
    bool encrypted = true) {
    return acquisition::CameraPipeline(
        memory,
        publisher,
        [&runtime]() { return runtime.current_epoch(); },
        [encrypted]() {
            return acquisition::CameraReadTargets{
                kCameraEntry,
                encrypted ? 0 : kCameraMatrix,
                encrypted,
            };
        });
}

void test_pipeline_keeps_last_good_within_epoch() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 111.0f);
    app::ObservationRuntime runtime;
    check(runtime.start(1, 10, 3), "runtime start failed");
    auto pipeline = make_pipeline(memory, runtime, runtime);

    check(pipeline.update_once(), "valid camera publish failed");
    const auto first = runtime.view();
    check(first.camera().available(), "published camera must be available");
    check(first.camera().validity == data::Validity::valid,
        "published camera must be valid");
    check(same_float(first.camera().payload->world_location.x, 111.0f),
        "published camera payload mismatch");
    const auto* original_payload = first.camera().payload.get();
    const auto original_capture = first.camera().captured_at;

    set_encrypted_camera(memory, 222.0f, 0.0f);
    check(pipeline.update_once(), "partial camera publish failed");
    const auto second = runtime.view();
    check(second.camera().validity == data::Validity::partial,
        "failed read must publish partial after a valid sample");
    check(second.camera().payload.get() == original_payload,
        "partial update must retain the last good payload");
    check(second.camera().captured_at == original_capture,
        "partial update must retain the original capture time");
    check(second.camera().revision == first.camera().revision + 1,
        "partial update must advance the camera revision");
    check(second.camera().reason ==
            game::camera_read_reason(game::CameraReadStatus::invalid_sample),
        "partial update must preserve the read failure reason");
}

void test_pipeline_world_change_drops_last_good() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 123.0f);
    app::ObservationRuntime runtime;
    check(runtime.start(1, 100, 3), "runtime start failed");
    auto pipeline = make_pipeline(memory, runtime, runtime);
    check(pipeline.update_once(), "initial camera publish failed");

    check(runtime.advance_world(101), "world epoch advance failed");
    set_encrypted_camera(memory, 0.0f, 0.0f);
    check(pipeline.update_once(), "new epoch camera publish failed");

    const auto view = runtime.view();
    check(view.epoch().world == 101, "view did not enter the new world");
    check(!view.camera().available(), "new world must not reuse old camera");
    check(view.camera().validity == data::Validity::unavailable,
        "new world camera must be unavailable after a failed read");
    check(view.camera().payload == nullptr,
        "new world camera must not retain the old payload");
}

void test_pipeline_session_change_drops_last_good() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 77.0f);
    app::ObservationRuntime runtime;
    check(runtime.start(1, 200, 3), "runtime start failed");
    auto pipeline = make_pipeline(memory, runtime, runtime);
    check(pipeline.update_once(), "initial camera publish failed");

    memory.change_session_after_batch = true;
    check(pipeline.update_once(), "session-change camera publish failed");
    const auto after_change = runtime.view();
    check(after_change.camera().validity == data::Validity::unavailable,
        "session change must invalidate cached camera");
    check(after_change.camera().payload == nullptr,
        "session change must clear the cached camera payload");
    check(after_change.camera().reason ==
            game::camera_read_reason(game::CameraReadStatus::session_changed),
        "session change must be exposed as the camera failure reason");

    check(pipeline.update_once(), "camera did not recover after session change");
    const auto recovered = runtime.view();
    check(recovered.camera().validity == data::Validity::valid &&
            recovered.camera().available(),
        "camera must recover only from a fresh successful read");
}

void test_pipeline_discards_read_across_epoch_change() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 9.0f);
    RecordingPublisher publisher;
    const core::WorldEpoch first{1, 7, 70, 700};
    const core::WorldEpoch second{2, 7, 71, 700};
    int epoch_reads = 0;
    acquisition::CameraPipeline pipeline(
        memory,
        publisher,
        [&]() {
            return epoch_reads++ == 0 ? first : second;
        },
        []() {
            return acquisition::CameraReadTargets{kCameraEntry, 0, true};
        });

    check(!pipeline.update_once(),
        "a read spanning two epochs must not be published");
    check(publisher.updates.empty(),
        "no camera data may cross an epoch boundary");
}

void test_pipeline_without_epoch_publishes_unavailable() {
    FakeMemorySession memory;
    set_encrypted_camera(memory, 9.0f);
    RecordingPublisher publisher;
    acquisition::CameraPipeline pipeline(
        memory,
        publisher,
        []() { return core::WorldEpoch{}; },
        []() {
            return acquisition::CameraReadTargets{kCameraEntry, 0, true};
        });

    check(pipeline.update_once(), "unavailable epoch publish failed");
    check(publisher.updates.size() == 1,
        "missing epoch must publish one unavailable update");
    check(publisher.updates.front().validity == data::Validity::unavailable &&
            publisher.updates.front().payload == nullptr,
        "missing epoch must not expose camera payload");
}

void test_observation_access_advances_world() {
    app::ObservationRuntime runtime;
    check(runtime.start(5, 41, 3), "runtime start failed");
    check(afg::runtime::install_observation(runtime),
        "observation access install failed");

    check(afg::runtime::advance_observation_world(42),
        "observation access world advance failed");
    const auto view = afg::runtime::current_observation();
    check(view.epoch().world == 42,
        "observation access did not expose the new world");

    afg::runtime::clear_observation(runtime);
    check(!afg::runtime::current_observation().epoch().valid(),
        "cleared observation access must expose an empty view");
    check(!afg::runtime::advance_observation_world(43),
        "cleared observation access must reject world advance");
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    test_reader_encrypted_batch();
    test_reader_plain_batch();
    test_reader_rejections();
    test_reader_session_change();
    test_pipeline_keeps_last_good_within_epoch();
    test_pipeline_world_change_drops_last_good();
    test_pipeline_session_change_drops_last_good();
    test_pipeline_discards_read_across_epoch_change();
    test_pipeline_without_epoch_publishes_unavailable();
    test_observation_access_advances_world();

    if (g_failures != 0) {
        std::printf("Camera pipeline tests failed: %d\n", g_failures);
        return 1;
    }
    std::printf("PASS: camera reader and pipeline tests\n");
    return 0;
}
