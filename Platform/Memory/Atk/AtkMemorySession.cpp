#include "AtkMemorySession.h"
#include "../Contracts/ReadPlanRunner.h"

#include "../../../Memory/AtkChain.h"
#include "../../../Memory/AtkThreadXState.h"
#include "../../../Memory/Backend.h"
#include "../../../Memory/Mem.h"

#include <cstring>
#include <memory>
#include <vector>

// ATK 适配实现：会话身份取自旧 Memory 全局读取状态，执行计划时先快照身份，
// 再通过 VMM 连通性校验阻止跨进程或跨模块刷新继续写入调用方缓冲区。
namespace afg::memory::atk {

SessionIdentity AtkMemorySession::identity() const {
    return SessionIdentity{
        mem::ReaderIdentity(),
        static_cast<std::uint32_t>(DmaData::PID),
        mem::Baseaddr,
    };
}

bool AtkMemorySession::is_current(const SessionIdentity& expected) const {
    return expected.valid() && mem::ReaderReady() && identity() == expected;
}

MemoryCapabilities AtkMemorySession::capabilities() const {
    MemoryCapabilities result;
    result.batch_read = true;
    result.dependent_read = true;
    result.chained_batch = atk_chain::Available();
    result.thread_context_capture = atk_xstate::CaptureAvailable();
    return result;
}

ReadPlanResult AtkMemorySession::execute(const ReadPlan& plan) const {
    const auto initial = identity();
    return execute_read_plan(
        plan,
        initial,
        [this](const SessionIdentity& expected) {
            return is_current(expected);
        },
        [](const std::vector<ConcreteReadRequest>& requests,
           std::vector<ConcreteReadResult>& results) {
            std::vector<mem::ReadSpec> specs;
            std::unique_ptr<bool[]> completed;
            specs.reserve(requests.size());
            completed.reset(new bool[requests.size()]());
            for (const auto& request : requests) {
                specs.push_back(mem::ReadSpec{
                    request.address,
                    request.destination,
                    request.size,
                });
            }
            (void)mem::ReadBatchChecked(
                specs.data(), specs.size(), completed.get());
            results.resize(requests.size());
            for (std::size_t index = 0; index < requests.size(); ++index) {
                results[index].completed = completed[index];
                results[index].bytes_read =
                    completed[index] ? requests[index].size : 0;
            }
            return true;
        });
}

}  // namespace afg::memory::atk
