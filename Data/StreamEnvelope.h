#pragma once

#include "../Core/Types.h"

#include <memory>
#include <string>
#include <utility>

namespace afg::data {

enum class Validity {
    unavailable,
    valid,
    partial,
};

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
