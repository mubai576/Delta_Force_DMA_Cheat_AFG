#pragma once

#include "ReadPlan.h"

namespace afg::memory {

class MemorySession {
public:
    virtual ~MemorySession() = default;

    virtual SessionIdentity identity() const = 0;
    virtual bool is_current(const SessionIdentity& identity) const = 0;
    virtual MemoryCapabilities capabilities() const = 0;
    virtual ReadPlanResult execute(const ReadPlan& plan) const = 0;
};

}  // namespace afg::memory
