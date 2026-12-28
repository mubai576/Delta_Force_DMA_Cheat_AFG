#pragma once
// 坐标捕获事件解析：校验 ATK 捕获事件所属的进程、目标、捕获组和寄存器快照，
// 从成对事件中提取组件地址与已解密的 X/Y/Z 坐标。该文件保持纯函数，便于离线测试。
// Pure helpers for interpreting ATK unified-capture PROBE_PAIR events emitted
// by the game's encrypted-vector dispatcher (RVA 0x3187F60):
//   RDX at entry = component + 0x240 (ACE handler root)
//   XMM0 return  = decrypted 16-byte FVector (X/Y/Z floats)
//
// Kept header-only and dependency-free so offline tests can cover the
// validation logic without Windows/VMM/ATK runtime dependencies.
#include "../Memory/AtkThreadXStateWire.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace position_capture {

inline constexpr std::uint64_t kComponentHandlerOffset = 0x240ULL;

// ATK 坐标捕获是显式启用的可选加速特性，只有精确值 "1" 才开启；
// 未设置、空值、0 或其他值都保持默认的本地解密路径。
inline bool CaptureEnabledFromEnvValue(const char* value) {
  return value != nullptr && std::strcmp(value, "1") == 0;
}

struct DispatcherSample {
  std::uint64_t component = 0;
  float x = 0.f;
  float y = 0.f;
  float z = 0.f;
};

enum class DecodeFailure : std::uint8_t {
  None = 0,
  Context,        // capture id / pid / target mismatch
  Flags,          // missing paired/entry/exit-xmm0 flags
  Rdx,            // entry RDX not a component handler pointer
  Component,      // component address out of range / unaligned
  PositionBad,    // non-finite or out of bounds float
  PositionZero,   // all |xyz| < 1 (uninitialized / zeroed)
};

inline bool ValidCapturedPosition(float x, float y, float z) {
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return false;
  if (std::fabs(x) > 1.0e6f || std::fabs(y) > 1.0e6f ||
      std::fabs(z) > 5.0e5f) {
    return false;
  }
  // TenProtect may zero X/Y while leaving Z; keep Z-only values so mesh
  // decoding can pair them with the root component.
  return std::fabs(x) >= 1.f || std::fabs(y) >= 1.f || std::fabs(z) >= 1.f;
}

// Extracts the component and decrypted position from one paired capture event.
// Returns false for events that do not belong to this capture group / target
// or lack the required entry/exit register snapshots.
inline bool DecodeDispatcherPairEx(
    const atk_xstate::WireCaptureEvent& evt,
    std::uint64_t expected_target,
    std::uint64_t expected_capture_id,
    std::uint32_t expected_pid,
    DispatcherSample* out,
    DecodeFailure* out_failure = nullptr) {
  DecodeFailure failure = DecodeFailure::None;
  auto fail = [&](DecodeFailure reason) {
    if (out_failure) *out_failure = reason;
    return false;
  };
  if (!out) return fail(DecodeFailure::Context);
  if (evt.capture_id != expected_capture_id ||
      evt.process_id != expected_pid ||
      evt.target_address != expected_target) {
    return fail(DecodeFailure::Context);
  }
  constexpr std::uint32_t kRequiredFlags =
      atk_xstate::kCapEvtFlagPaired |
      atk_xstate::kCapEvtFlagHasEntryRegs |
      atk_xstate::kCapEvtFlagHasExitXmm0;
  if ((evt.flags & kRequiredFlags) != kRequiredFlags) {
    return fail(DecodeFailure::Flags);
  }
  const std::uint64_t rdx =
      evt.entry_gpr[atk_xstate::kCapRegRdx - 1u];
  if (rdx <= kComponentHandlerOffset) return fail(DecodeFailure::Rdx);
  const std::uint64_t component = rdx - kComponentHandlerOffset;
  if (component < 0x10000ULL || component > 0x7FFFFFFFFFFFULL ||
      (component & 7ULL) != 0ULL) {
    return fail(DecodeFailure::Component);
  }
  float x = 0.f, y = 0.f, z = 0.f;
  std::memcpy(&x, evt.exit_xmm0 + 0, sizeof(x));
  std::memcpy(&y, evt.exit_xmm0 + 4, sizeof(y));
  std::memcpy(&z, evt.exit_xmm0 + 8, sizeof(z));
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) ||
      std::fabs(x) > 1.0e6f || std::fabs(y) > 1.0e6f ||
      std::fabs(z) > 5.0e5f) {
    return fail(DecodeFailure::PositionBad);
  }
  if (std::fabs(x) < 1.f && std::fabs(y) < 1.f && std::fabs(z) < 1.f) {
    return fail(DecodeFailure::PositionZero);
  }
  out->component = component;
  out->x = x;
  out->y = y;
  out->z = z;
  if (out_failure) *out_failure = failure;
  return true;
}

inline bool DecodeDispatcherPair(const atk_xstate::WireCaptureEvent& evt,
                                 std::uint64_t expected_target,
                                 std::uint64_t expected_capture_id,
                                 std::uint32_t expected_pid,
                                 DispatcherSample* out) {
  return DecodeDispatcherPairEx(evt, expected_target, expected_capture_id,
                                expected_pid, out, nullptr);
}

}  // namespace position_capture
