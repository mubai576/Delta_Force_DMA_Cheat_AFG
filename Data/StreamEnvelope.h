#pragma once

#include "../Core/Types.h"

#include <memory>
#include <string>
#include <utility>

// 观测流信封：所有生产者和消费者都通过它共享不可变载荷、修订号、采集时间和有效性，
// 避免用一个全局可变结构体交换数据。
namespace afg::data {

// unavailable 表示当前流没有可用事实；valid 表示完整快照；partial 表示保留部分数据并携带原因。
enum class Validity {
    unavailable,
    valid,
    partial,
};

// 已发布到数据面的只读快照；payload 使用共享只读指针，发布后不会被原地修改。
template <typename T>
struct StreamSnapshot {
    std::shared_ptr<const T> payload;
    core::StreamRevision revision = 0;
    core::SteadyTime captured_at{};
    core::SteadyTime published_at{};
    Validity validity = Validity::unavailable;
    std::string reason;

    bool available() const noexcept {
        return payload != nullptr && validity != Validity::unavailable;
    }
};

// 生产者提交前的数据：由 Store 补充修订号和发布时间，并校验载荷与有效性的匹配关系。
template <typename T>
struct StreamUpdate {
    std::shared_ptr<const T> payload;
    core::SteadyTime captured_at{};
    Validity validity = Validity::valid;
    std::string reason;
};

template <typename T>
StreamUpdate<T> make_valid_update(T value, core::SteadyTime captured_at) {
    return StreamUpdate<T>{
        std::make_shared<const T>(std::move(value)),
        captured_at,
        Validity::valid,
        {},
    };
}

template <typename T>
StreamUpdate<T> make_partial_update(
    T value,
    core::SteadyTime captured_at,
    std::string reason) {
    return StreamUpdate<T>{
        std::make_shared<const T>(std::move(value)),
        captured_at,
        Validity::partial,
        std::move(reason),
    };
}

template <typename T>
StreamUpdate<T> make_unavailable_update(
    core::SteadyTime captured_at,
    std::string reason) {
    return StreamUpdate<T>{
        nullptr,
        captured_at,
        Validity::unavailable,
        std::move(reason),
    };
}

template <typename T>
bool is_publishable(const StreamUpdate<T>& update) noexcept {
    switch (update.validity) {
    case Validity::valid:
        return update.payload != nullptr;
    case Validity::partial:
        return update.payload != nullptr && !update.reason.empty();
    case Validity::unavailable:
        return update.payload == nullptr && !update.reason.empty();
    }
    return false;
}

template <typename T>
StreamSnapshot<T> make_snapshot(
    const StreamUpdate<T>& update,
    core::StreamRevision revision,
    core::SteadyTime published_at) {
    StreamSnapshot<T> snapshot;
    snapshot.payload = update.payload;
    snapshot.revision = revision;
    snapshot.captured_at = update.captured_at;
    snapshot.published_at = published_at;
    snapshot.validity = update.validity;
    snapshot.reason = update.reason;
    return snapshot;
}

}  // namespace afg::data
