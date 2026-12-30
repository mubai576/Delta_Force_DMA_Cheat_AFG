#pragma once

#include "AtkFeatureSettings.h"

#include <cstdint>
#include <string>

namespace atk_features {

struct Status {
    bool api_loaded = false;
    bool connected = false;
    bool vt_enabled = false;
    bool input_active = false;
    bool screen_active = false;
    bool protect_active = false;
    std::uint32_t input_mouse_hook_active = 0u;
    std::uint32_t input_keyboard_hook_active = 0u;
    std::uint64_t input_mixed_events = 0u;
    std::uint64_t input_dropped_events = 0u;
    std::uint64_t screen_blocked_attempts = 0u;
    std::uint64_t protect_blocked_open = 0u;
    std::uint64_t protect_blocked_read = 0u;
    std::uint64_t protect_blocked_write = 0u;
    std::uint64_t protect_hidden_queries = 0u;
    std::uint32_t protect_xo_pages = 0u;
    bool event_bus_active = false;
    std::uint64_t event_bus_input_events = 0u;
    std::uint64_t event_bus_capture_events = 0u;
    std::uint64_t event_bus_probe_events = 0u;
    std::uint64_t event_bus_dropped_events = 0u;
    std::string connection_state;
    std::string input_state;
    std::string screen_state;
    std::string protect_state;
    std::string event_bus_state;
};

// 启动/停止后台协调线程；Stop 会同步撤销输入、反截图和应用保护。
void Start();
void Stop();

// 仅更新期望状态；实际连接与 ATK 调用由后台线程异步完成。
void Configure(const Settings& settings);

// 由覆盖层窗口创建/销毁路径设置；窗口变化会重新注册 Screen Guard。
void SetOverlayWindow(void* hwnd);

Status GetStatus();

// AimBot 热路径先用原子标志快速判定，再与协调线程互斥提交事件；
// 不再因 try_lock 失败而静默丢弃（尤其是按键释放事件）。
bool InputReady() noexcept;
bool MouseMove(int delta_x, int delta_y) noexcept;
bool MouseButton(std::uint16_t button_flags, std::int16_t button_data = 0,
                 std::uint32_t ttl_ms = 0u) noexcept;
bool KeyEvent(std::uint16_t make_code, std::uint16_t key_flags,
              std::uint32_t ttl_ms = 0u) noexcept;

}  // namespace atk_features
