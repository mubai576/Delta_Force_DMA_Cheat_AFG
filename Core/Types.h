#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>

// 全项目共享的基础标识和时钟类型，不依赖内存、游戏或渲染模块。
namespace afg::core {

using SessionId = std::uint64_t;
using WorldId = std::uint64_t;
using BuildId = std::uint64_t;
using StreamRevision = std::uint64_t;
using SteadyTime = std::chrono::steady_clock::time_point;
using Clock = std::function<SteadyTime()>;

// 一次进程会话、游戏世界和构建版本的组合标识；generation 变化表示世界切换，
// 旧观测和旧控制结果不得跨越 Epoch 继续生效。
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

// 领域实体的稳定标识，不向消费者暴露游戏对象地址。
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
