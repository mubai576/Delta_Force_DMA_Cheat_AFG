#pragma once
// 坐标捕获接入：通过 ATK 统一捕获 API 观测游戏坐标解密分发器，
// 将成对的入口/出口寄存器事件转换为组件坐标，并为坐标读取器提供带新鲜度校验的缓存。
// Position capture integration for the ATK unified capture API.
//
// Installs a short-lived PROBE_PAIR group on the game encrypted-vector
// dispatcher (RVA 0x3187F60), polls `ExitXmm0` results into a component-keyed
// cache, associates components with players through the GameState PlayerArray
// (PlayerState+0x3F8 -> Pawn -> RootComponent/MeshComponent), and exposes a
// fresh-value lookup for the position reader. Any miss/stale entry lets the
// existing AES-NI / ACE shadow decode path take over.
#include <cstddef>
#include <cstdint>

struct FVector;

namespace position_capture {

struct Stats {
  bool enabled = false;
  bool allowed = false;
  bool started = false;
  bool installed = false;
  std::uint32_t pid = 0;
  std::uint32_t exit_count = 0;
  std::uint64_t capture_id = 0;
  std::uint64_t target_address = 0;
  std::uint64_t last_seq = 0;
  std::uint64_t dropped_events = 0;
  std::size_t players = 0;
  std::size_t mapped_components = 0;
  std::size_t cached_positions = 0;
  std::uint64_t polls = 0;
  std::uint64_t poll_errors = 0;
  std::uint64_t events = 0;
  std::uint64_t events_player = 0;
  std::uint64_t events_other = 0;
  std::uint64_t events_rejected = 0;
  std::uint64_t requests = 0;
  std::uint64_t hits = 0;
  std::uint64_t misses = 0;
  std::uint64_t stale = 0;
  std::uint64_t fallbacks = 0;
};

// Returns a fresh captured position for a component when the opt-in capture
// feature is enabled and available. The first eligible request lazily starts
// the capture poll thread; disabled or unavailable capture returns false.
bool ReadComponentFromCapture(std::uint64_t component, std::uint32_t pid,
                              std::uint64_t base, std::uint64_t world,
                              FVector& position);

// Local decode fallback counter (only counted while capture is running).
void NoteLocalFallback();

// Runtime scene policy. Disallowing removes an installed capture group,
// clears queued samples and keeps the worker idle until a confirmed match.
void SetAcquisitionAllowed(bool allowed);

// Called by GamePositions::SetWorld. Clears per-world caches and asks the
// poll thread to discard events queued for the previous world.
void OnWorldChanged(std::uint64_t world);

// Stops the poll thread, removes the capture group and drains/ignores queued
// events. Safe to call multiple times; call after worker threads have joined.
void Shutdown();

Stats GetStats();

}  // namespace position_capture
