#include "../Features/Aiming/MotionControl.h"
#include "../Features/Aiming/TargetPrediction.h"
#include "../Features/Aiming/TriggerControl.h"

#include <cmath>
#include <iostream>

namespace {

using namespace afg::features::aiming;

int g_failures = 0;

void Check(bool condition, int line, const char* expression) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expression << "\n";
        ++g_failures;
    }
}

#define CHECK(expression) Check((expression), __LINE__, #expression)

bool Near(double left, double right, double epsilon = 0.01) {
    return std::fabs(left - right) <= epsilon;
}

MotionRequest MakeMotionRequest(
    std::uint64_t revision,
    double captured_at,
    float error_x,
    float error_y = 0.0f) {
    MotionRequest request;
    request.active = true;
    request.owner = MotionOwner::aim;
    request.target_id = 0x100;
    request.frame = MotionFrame{ 1, revision, captured_at };
    request.error_px = PixelPoint{ error_x, error_y };
    return request;
}

void TestDirectClampAndAxisIndependence() {
    AimTuning tuning;
    tuning.max_step_x = 70.0f;
    tuning.max_step_y = 50.0f;

    const PixelPoint capped =
        ComputeAimStep(PixelPoint{ 5000.0f, -5000.0f }, tuning);
    CHECK(capped.x == 70.0f);
    CHECK(capped.y == -50.0f);

    const PixelPoint direct =
        ComputeAimStep(PixelPoint{ 20.0f, -10.0f }, tuning);
    CHECK(direct.x == 20.0f);
    CHECK(direct.y == -10.0f);

    AimTuning independent;
    independent.max_step_x = 12.0f;
    independent.max_step_y = 90.0f;
    const PixelPoint split =
        ComputeAimStep(PixelPoint{ 100.0f, -40.0f }, independent);
    CHECK(split.x == 12.0f);
    CHECK(split.y == -40.0f);

    AimTuning x_disabled = independent;
    x_disabled.max_step_x = 0.0f;
    const PixelPoint x_off =
        ComputeAimStep(PixelPoint{ 100.0f, 20.0f }, x_disabled);
    CHECK(x_off.x == 0.0f);
    CHECK(x_off.y == 20.0f);

    const PixelPoint subpixel =
        ComputeAimStep(PixelPoint{ 0.2f, -0.1f }, tuning);
    CHECK(Near(subpixel.x, 0.2));
    CHECK(Near(subpixel.y, -0.1));

    AimTuning invalid;
    invalid.max_step_x = NAN;
    invalid.max_step_y = -5.0f;
    const AimTuning safe = SanitizeAimTuning(invalid);
    CHECK(safe.max_step_x == 70.0f);
    CHECK(safe.max_step_y == 0.0f);
}

void TestMotionFrameGateRetryAndOwnerArbitration() {
    AimTuning tuning;
    tuning.max_step_x = 100.0f;
    tuning.max_step_y = 100.0f;

    MotionController controller(tuning);
    MotionRequest request = MakeMotionRequest(10, 0.0, 100.0f);

    const MotionCommand first = controller.Update(request);
    CHECK(first.has_command && first.dx == 100 && first.dy == 0);
    CHECK(!first.retry);

    controller.Acknowledge(false);
    CHECK(controller.HasPending());
    request.frame = MotionFrame{ 1, 11, 0.008 };
    const MotionCommand retry = controller.Update(request);
    CHECK(retry.has_command && retry.dx == 100 && retry.dy == 0);
    CHECK(retry.retry);
    controller.Acknowledge(true);

    request.frame = MotionFrame{ 1, 10, 0.0 };
    const MotionCommand duplicate = controller.Update(request);
    CHECK(!duplicate.has_command);

    request.frame = MotionFrame{ 1, 11, 0.0 };
    const MotionCommand partial_republish = controller.Update(request);
    CHECK(!partial_republish.has_command);

    request.frame = MotionFrame{ 1, 11, 0.008 };
    const MotionCommand consumed_by_retry = controller.Update(request);
    CHECK(!consumed_by_retry.has_command);

    request.frame = MotionFrame{ 1, 12, 0.016 };
    const MotionCommand next = controller.Update(request);
    CHECK(next.has_command && next.dx == 100);
    controller.Acknowledge(true);

    request.owner = MotionOwner::trigger_magnet;
    const MotionCommand same_frame_other_owner = controller.Update(request);
    CHECK(!same_frame_other_owner.has_command);

    request.frame = MotionFrame{ 1, 13, 0.024 };
    const MotionCommand magnet = controller.Update(request);
    CHECK(magnet.has_command && magnet.dx == 100);
    controller.Acknowledge(false);
    CHECK(controller.pending_owner() == MotionOwner::trigger_magnet);

    request.owner = MotionOwner::aim;
    request.frame = MotionFrame{ 1, 14, 0.032 };
    const MotionCommand switched = controller.Update(request);
    CHECK(switched.has_command && switched.dx == 100);
    CHECK(!switched.retry);
    CHECK(controller.pending_owner() == MotionOwner::aim);

    request.active = false;
    const MotionCommand inactive = controller.Update(request);
    CHECK(!inactive.has_command);
    CHECK(!controller.HasPending());

    MotionController target_switch(tuning);
    MotionRequest old_target = MakeMotionRequest(50, 1.0, 100.0f);
    const MotionCommand old_command = target_switch.Update(old_target);
    CHECK(old_command.has_command && old_command.dx == 100);
    target_switch.Acknowledge(true);

    MotionRequest new_target = old_target;
    new_target.target_id = 0x200;
    new_target.error_px = PixelPoint{ -100.0f, 0.0f };
    const MotionCommand same_frame_switch = target_switch.Update(new_target);
    CHECK(!same_frame_switch.has_command);

    new_target.frame = MotionFrame{ 1, 51, 1.008 };
    const MotionCommand new_command = target_switch.Update(new_target);
    CHECK(new_command.has_command && new_command.dx == -100);
    CHECK(!new_command.retry);
}

void TestMotionSubpixelQuantizationDoesNotAccumulateAcrossFrames() {
    AimTuning tuning;
    tuning.max_step_x = 100.0f;
    tuning.max_step_y = 100.0f;

    MotionController controller(tuning);
    const MotionRequest first = MakeMotionRequest(100, 0.0, 0.4f);
    const MotionCommand no_pixel = controller.Update(first);
    CHECK(!no_pixel.has_command);

    const MotionCommand duplicate = controller.Update(first);
    CHECK(!duplicate.has_command);

    const MotionRequest still_small = MakeMotionRequest(101, 0.008, 0.4f);
    const MotionCommand no_accumulation = controller.Update(still_small);
    CHECK(!no_accumulation.has_command);

    const MotionRequest half_pixel = MakeMotionRequest(102, 0.016, 0.5f);
    const MotionCommand deadband = controller.Update(half_pixel);
    CHECK(!deadband.has_command);

    const MotionRequest above_deadband =
        MakeMotionRequest(103, 0.024, 0.6f);
    const MotionCommand one_pixel = controller.Update(above_deadband);
    CHECK(one_pixel.has_command && one_pixel.dx == 1);
    controller.Acknowledge(true);

    const MotionRequest feedback_after_move =
        MakeMotionRequest(104, 0.032, -0.4f);
    const MotionCommand settled = controller.Update(feedback_after_move);
    CHECK(!settled.has_command);

    const MotionRequest opposite_error =
        MakeMotionRequest(105, 0.040, -0.6f);
    const MotionCommand reverse = controller.Update(opposite_error);
    CHECK(reverse.has_command && reverse.dx == -1);
}

void TestPredictionDelayIsIndependentFromFlightTime() {
    const WorldPoint3 target{ 0.0, 0.0, 0.0 };
    const WorldPoint3 velocity{ 100.0, 0.0, 0.0 };
    const WorldPoint3 shooter{ 0.0, 1000.0, 0.0 };

    const WorldPoint3 fast =
        PredictTargetPosition(target, velocity, shooter, 10000.0, 100.0);
    const WorldPoint3 slow =
        PredictTargetPosition(target, velocity, shooter, 5000.0, 100.0);
    CHECK(Near(fast.x, 10.0));
    CHECK(Near(slow.x, 10.0));
    CHECK(Near(fast.z, 2.3));
    CHECK(Near(slow.z, 9.2));
    CHECK(slow.z > fast.z);

    const WorldPoint3 no_lead =
        PredictTargetPosition(target, velocity, shooter, 10000.0, 0.0);
    CHECK(Near(no_lead.x, 0.0));
    CHECK(Near(no_lead.z, 2.3));

    const WorldPoint3 invalid_speed =
        PredictTargetPosition(target, velocity, shooter, NAN, 100.0);
    CHECK(Near(invalid_speed.x, 10.0));

    const WorldPoint3 invalid_velocity =
        PredictTargetPosition(
            target,
            WorldPoint3{ NAN, 0.0, 0.0 },
            shooter,
            10000.0,
            100.0);
    CHECK(Near(invalid_velocity.x, 0.0));
}

TriggerSample MakeTriggerSample(
    double now_ms,
    double error_ratio = 0.5,
    bool key_held = true,
    bool target_valid = true) {
    TriggerSample sample;
    sample.key_held = key_held;
    sample.target_valid = target_valid;
    sample.error_ratio = error_ratio;
    sample.now_ms = now_ms;
    return sample;
}

void TestTriggerMinimumHoldDefaultsTo120ms() {
    TriggerPolicy policy;
    CHECK(policy.minimum_hold_ms == 120.0);

    TriggerController trigger;
    TriggerDecision decision = trigger.Update(MakeTriggerSample(0.0));
    CHECK(decision.command == FireCommand::press);
    CHECK(decision.in_window);
    CHECK(decision.locked);
    trigger.AcknowledgePress(true, 0.0);
    CHECK(trigger.down());

    decision = trigger.Update(MakeTriggerSample(50.0, 1.2));
    CHECK(decision.command == FireCommand::none);
    CHECK(trigger.down());

    decision = trigger.Update(MakeTriggerSample(119.0, 1.2));
    CHECK(decision.command == FireCommand::none);
    CHECK(trigger.down());

    decision = trigger.Update(MakeTriggerSample(120.0, 1.2));
    CHECK(decision.command == FireCommand::release);
    trigger.AcknowledgeRelease(true, 120.0);
    CHECK(!trigger.down());

    decision = trigger.Update(MakeTriggerSample(121.0, 1.2));
    CHECK(decision.command == FireCommand::none);

    decision = trigger.Update(MakeTriggerSample(122.0, 0.5));
    CHECK(decision.command == FireCommand::press);
}

void TestTriggerReleasesImmediatelyOnKeyOrTargetLoss() {
    TriggerController key_loss;
    TriggerDecision decision = key_loss.Update(MakeTriggerSample(0.0));
    CHECK(decision.command == FireCommand::press);
    key_loss.AcknowledgePress(true, 0.0);

    decision = key_loss.Update(
        MakeTriggerSample(30.0, 0.5, false, true));
    CHECK(!decision.locked);
    CHECK(decision.command == FireCommand::release);
    key_loss.AcknowledgeRelease(true, 30.0);
    CHECK(!key_loss.down());

    TriggerController target_loss;
    decision = target_loss.Update(MakeTriggerSample(0.0));
    CHECK(decision.command == FireCommand::press);
    target_loss.AcknowledgePress(true, 0.0);

    decision = target_loss.Update(
        MakeTriggerSample(30.0, 0.5, true, false));
    CHECK(!decision.locked);
    CHECK(decision.command == FireCommand::none);
    CHECK(target_loss.down());

    decision = target_loss.Update(
        MakeTriggerSample(119.0, 0.5, true, false));
    CHECK(decision.command == FireCommand::none);
    CHECK(target_loss.down());

    decision = target_loss.Update(
        MakeTriggerSample(120.0, 0.5, true, false));
    CHECK(decision.command == FireCommand::release);
    target_loss.AcknowledgeRelease(true, 120.0);
    CHECK(!target_loss.down());
}

void TestTriggerFailureRetriesWithoutChatter() {
    TriggerController trigger;
    TriggerDecision decision = trigger.Update(MakeTriggerSample(0.0));
    CHECK(decision.command == FireCommand::press);
    trigger.AcknowledgePress(false, 0.0);
    CHECK(!trigger.down());

    decision = trigger.Update(MakeTriggerSample(1.0));
    CHECK(decision.command == FireCommand::press);
    trigger.AcknowledgePress(true, 1.0);

    decision = trigger.Update(MakeTriggerSample(121.0, 1.2));
    CHECK(decision.command == FireCommand::release);
    trigger.AcknowledgeRelease(false, 121.0);
    CHECK(trigger.down());

    decision = trigger.Update(MakeTriggerSample(122.0, 1.2));
    CHECK(decision.command == FireCommand::release);
    trigger.AcknowledgeRelease(true, 122.0);

    decision = trigger.Update(MakeTriggerSample(123.0, 1.2));
    CHECK(decision.command == FireCommand::none);
}

void TestTriggerZeroHoldAndPolicySanitize() {
    TriggerPolicy zero;
    zero.minimum_hold_ms = 0.0;
    TriggerController immediate(zero);
    TriggerDecision decision = immediate.Update(MakeTriggerSample(0.0));
    CHECK(decision.command == FireCommand::press);
    immediate.AcknowledgePress(true, 0.0);

    decision = immediate.Update(MakeTriggerSample(1.0, 1.2));
    CHECK(decision.command == FireCommand::release);

    TriggerPolicy policy;
    policy.minimum_hold_ms = NAN;
    const TriggerPolicy safe = SanitizeTriggerPolicy(policy);
    CHECK(safe.minimum_hold_ms == 120.0);

    policy.minimum_hold_ms = -5.0;
    CHECK(SanitizeTriggerPolicy(policy).minimum_hold_ms == 0.0);

    policy.minimum_hold_ms = 99999.0;
    CHECK(SanitizeTriggerPolicy(policy).minimum_hold_ms == 2000.0);
}

}  // namespace

int main() {
    TestDirectClampAndAxisIndependence();
    TestMotionFrameGateRetryAndOwnerArbitration();
    TestMotionSubpixelQuantizationDoesNotAccumulateAcrossFrames();
    TestPredictionDelayIsIndependentFromFlightTime();
    TestTriggerMinimumHoldDefaultsTo120ms();
    TestTriggerReleasesImmediatelyOnKeyOrTargetLoss();
    TestTriggerFailureRetriesWithoutChatter();
    TestTriggerZeroHoldAndPolicySanitize();

    if (g_failures != 0) {
        std::cerr << g_failures << " check(s) failed.\n";
        return 1;
    }
    std::cout << "PASS: aim control tests\n";
    return 0;
}
