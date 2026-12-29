#pragma once

#include "luma/contracts/result.hpp"
#include <cstdint>

namespace luma::simulator {

// Host-only one-shot failure of the Nth explicitly instrumented preparation
// attempt (1-based). Zero disables. Saturating countdown cannot wrap.
class AllocationFault final {
public:
    explicit AllocationFault(std::uint64_t nth) noexcept : remaining_(nth) {}
    AllocationFault(const AllocationFault&) = delete;
    AllocationFault& operator=(const AllocationFault&) = delete;
    [[nodiscard]] contracts::Status checkpoint() noexcept {
        if (remaining_ == 0) return contracts::Status::ok;
        --remaining_;
        return remaining_ == 0 ? contracts::Status::resource_limit : contracts::Status::ok;
    }
private:
    std::uint64_t remaining_;
};

} // namespace luma::simulator
