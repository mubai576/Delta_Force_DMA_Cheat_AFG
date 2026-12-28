#pragma once

#include "../Contracts/MemorySession.h"

namespace afg::memory::atk {

class AtkMemorySession final : public MemorySession {
public:
    SessionIdentity identity() const override;
    bool is_current(const SessionIdentity& identity) const override;
    MemoryCapabilities capabilities() const override;
    ReadPlanResult execute(const ReadPlan& plan) const override;
};

}  // namespace afg::memory::atk
