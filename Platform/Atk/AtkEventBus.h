#pragma once

#include "AtkEventBusWire.h"

#include <cstdint>
#include <string>

namespace atk_event_bus {

struct Status {
    bool api_loaded = false;
    bool connected = false;
    bool hub_active = false;
    std::uint64_t input_events = 0u;
    std::uint64_t capture_events = 0u;
    std::uint64_t probe_events = 0u;
    std::uint64_t dropped_events = 0u;
    std::string state;
};

using ChannelNotification = void (*)(void* context);

// Starts the one process-wide EventHub consumer. The worker owns the ATK
// client, registers a single shared-memory view, drains both rings, and
// reconnects automatically when the binding becomes inactive.
void Start();
void Stop();

// True for ATK transports that expose the R3 shared-view EventHub
// (Local named pipe and authenticated VMCALL/VMEXIT). QUIC/L2 keep the
// legacy polling paths.
bool IsBackendSupported() noexcept;

Status GetStatus();

bool AreInputNotificationsActive() noexcept;
bool ReadInputState(InputListenState* out_state) noexcept;
bool IsVirtualKeyDown(std::uint32_t virtual_key) noexcept;

std::uint64_t ProbeGeneration() noexcept;
bool WaitForProbeEvent(std::uint64_t* observed_generation,
                       std::uint32_t timeout_ms) noexcept;

// A channel callback runs on the EventHub worker thread. Keep it short and
// non-blocking; callers normally signal their own condition variable.
bool SetChannelNotification(std::uint16_t channel,
                            ChannelNotification callback,
                            void* context) noexcept;
bool ClearChannelNotification(std::uint16_t channel,
                              ChannelNotification callback,
                              void* context) noexcept;

}  // namespace atk_event_bus
