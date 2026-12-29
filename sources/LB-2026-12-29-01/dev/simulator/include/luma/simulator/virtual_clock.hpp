#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/result.hpp"
#include <cstdint>
#include <optional>

namespace luma::simulator {

// Host-only deterministic clock. Both units are microseconds; wall time, if
// valid, is Unix UTC (nonnegative). No system clock, threads or sleep.
// Single owner, new instance per simulated runtime epoch.
class VirtualClock final {
public:
    VirtualClock() noexcept = default;
    VirtualClock(const VirtualClock&) = delete;
    VirtualClock& operator=(const VirtualClock&) = delete;
    [[nodiscard]] std::uint64_t monotonic_us() const noexcept { return monotonic_; }
    [[nodiscard]] std::optional<std::uint64_t> wall_us() const noexcept { return wall_; }
    void set_wall(std::optional<std::uint64_t> value) noexcept { wall_ = value; }
    // Advance both clocks atomically, or reject overflow without mutation.
    [[nodiscard]] contracts::Status advance(std::uint64_t delta) noexcept {
        std::uint64_t next{}, next_wall{};
        if (!contracts::checked_add(monotonic_, delta, next) ||
            (wall_ && !contracts::checked_add(*wall_, delta, next_wall)))
            return contracts::Status::resource_limit;
        monotonic_ = next;
        if (wall_) wall_ = next_wall;
        return contracts::Status::ok;
    }
private:
    std::uint64_t monotonic_{};
    std::optional<std::uint64_t> wall_;
};

} // namespace luma::simulator
