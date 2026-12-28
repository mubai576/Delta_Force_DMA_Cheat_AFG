#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>

namespace afg::core {

using SessionId = std::uint64_t;
using WorldId = std::uint64_t;
using BuildId = std::uint64_t;
using StreamRevision = std::uint64_t;
using SteadyTime = std::chrono::steady_clock::time_point;
using Clock = std::function<SteadyTime()>;

struct WorldEpoch {
    std::uint64_t generation = 0;
    SessionId session = 0;
    WorldId world = 0;
    BuildId build = 0;

    bool valid() const noexcept {
        return generation != 0;
    }

    friend bool operator==(const WorldEpoch& left, const WorldEpoch& right) noexcept {
        return left.generation == right.generation &&
            left.session == right.session &&
            left.world == right.world &&
            left.build == right.build;
    }

    friend bool operator!=(const WorldEpoch& left, const WorldEpoch& right) noexcept {
        return !(left == right);
    }
};

struct EntityId {
    std::uint64_t value = 0;

    bool valid() const noexcept {
        return value != 0;
    }

    friend bool operator==(const EntityId& left, const EntityId& right) noexcept {
        return left.value == right.value;
    }

    friend bool operator!=(const EntityId& left, const EntityId& right) noexcept {
        return !(left == right);
    }

    friend bool operator<(const EntityId& left, const EntityId& right) noexcept {
        return left.value < right.value;
    }
};

struct EntityIdHash {
    std::size_t operator()(const EntityId& id) const noexcept {
        return std::hash<std::uint64_t>{}(id.value);
    }
};

}  // namespace afg::core
