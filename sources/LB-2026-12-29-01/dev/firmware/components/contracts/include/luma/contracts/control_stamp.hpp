#pragma once

#include "luma/contracts/result.hpp"
#include <cstdint>
#include <optional>

namespace luma::contracts {

// Value copied by the owning task; not a shared or atomic 64-bit object.
struct ControlStamp {
    std::uint64_t epoch;
    std::uint64_t revision;
    std::uint64_t off_fence;
};

// Captured by trusted admission code, not a client-supplied OFF fence.
// Native commands may require exact revision; standard HA has no such field.
struct CommandExpectation {
    std::uint64_t epoch;
    std::uint64_t off_fence;
    std::optional<std::uint64_t> revision;
};

// Freshness predicate for normal queued/prepared work. Not authentication,
// latch checking, deduplication, reservation, or an OFF admission decision.
[[nodiscard]] constexpr Status check_expectation(ControlStamp current, CommandExpectation expected) noexcept {
    if (current.epoch == 0 || expected.epoch == 0) return Status::invalid;
    if (current.epoch != expected.epoch || current.off_fence != expected.off_fence ||
        (expected.revision && *expected.revision != current.revision)) return Status::conflict;
    return Status::ok;
}

} // namespace luma::contracts
