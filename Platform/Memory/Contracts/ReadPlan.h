#pragma once

#include "Types.h"

#include <cstdint>
#include <vector>

// 声明式读取计划：请求按轮次分组，同轮可批量并发，后续轮次可消费前序结果中的指针。
// 每个请求独立返回状态，使部分失败、依赖缺失和会话切换不会破坏调用方缓冲区。
namespace afg::memory {

// required 项失败会使整个计划失败；optional 项失败只使计划降为 partial。
enum class ReadRequirement {
    required,
    optional,
};

// 失败时是否清零目标缓冲区；未完成字节的处理也由执行器统一保证。
enum class FailureFill {
    none,
    zero,
};

// 依赖地址：读取前序请求结果中的 64 位指针，并在加上有符号偏移后发起读取。
struct DerivedAddress {
    RequestId source_id = 0;
    std::uint8_t source_offset = 0;
    std::int64_t addend = 0;
};

// 一条读取请求；derive_address 为 true 时忽略 address，改用 derived 描述计算来源。
struct ReadRequest {
    RequestId id = 0;
    Address address = 0;
    bool derive_address = false;
    DerivedAddress derived;
    std::uint8_t* destination = nullptr;
    std::uint32_t size = 0;
    ReadRequirement requirement = ReadRequirement::required;
    FailureFill failure_fill = FailureFill::none;
};

// 一轮请求会交给后端批量执行，轮内不保证先后顺序；派生地址只能依赖更早轮次。
struct ReadRound {
    std::vector<ReadRequest> requests;
};

// 完整读取计划；空轮次、重复 ID、越界地址或无效依赖都会在开始读取前判为 invalid。
struct ReadPlan {
    std::vector<ReadRound> rounds;
};

// 单条请求结果，区分设备读取失败、数据不完整、依赖不可用和会话已经切换。
enum class ReadItemStatus {
    invalid_request,
    completed,
    partial,
    failed,
    dependency_unavailable,
    session_changed,
};

struct ReadItemResult {
    RequestId id = 0;
    ReadItemStatus status = ReadItemStatus::invalid_request;
    std::uint32_t bytes_read = 0;

    bool completed() const noexcept {
        return status == ReadItemStatus::completed;
    }
};

// 整份计划结果；partial 表示必选请求齐全但仍有可选/依赖项未完成。
enum class ReadPlanStatus {
    invalid,
    ok,
    partial,
    failed,
    session_changed,
};

struct ReadPlanResult {
    ReadPlanStatus status = ReadPlanStatus::invalid;
    SessionIdentity session;
    std::vector<ReadItemResult> items;
    // 逻辑请求数与本轮实际提交给后端的请求数分开统计，便于观察相邻合并和去重收益。
    struct Metrics {
        std::uint32_t batches = 0;
        std::uint32_t requests = 0;
        std::uint32_t issued_requests = 0;
        std::uint64_t requested_bytes = 0;
        std::uint64_t issued_bytes = 0;
    } metrics;
};

}  // namespace afg::memory
