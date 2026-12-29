#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/result.hpp"
#include <optional>

namespace luma::render {

struct FrameTicket {
    std::uint64_t epoch, index, start_us, deadline_us;
    constexpr bool operator==(const FrameTicket&) const noexcept = default;
};
struct PacingStats {
    std::uint64_t opportunities, completed, missed;
    bool pending, faulted;
};

// Single-owner reference 60 Hz clock, not a task or driver. Tick zero is
// origin; tick k starts at ceil(k*1000000/60). Completion must be strictly
// before the next tick. No catch-up queue, no physical TX ownership implied.
class FramePacer final {
    using Status = contracts::Status;
public:
    constexpr FramePacer(std::uint64_t epoch, std::uint64_t origin) noexcept
        : epoch_(epoch), origin_(origin), last_now_(origin) {}
    FramePacer(const FramePacer&) = delete;
    FramePacer& operator=(const FramePacer&) = delete;

    [[nodiscard]] constexpr contracts::Result<FrameTicket> poll(std::uint64_t now) noexcept {
        using R = contracts::Result<FrameTicket>;
        const auto status = observe(now);
        if (status != Status::ok) return R::failure(status);
        const auto elapsed = now - origin_;
        // Divide before multiply: valid even at UINT64_MAX elapsed.
        const auto index = (elapsed / 1000000U) * 60U + (elapsed % 1000000U) * 60U / 1000000U;
        if (index < opportunities_) return R::failure(Status::busy);
        std::uint64_t start{}, end{};
        if (!boundary(index, start) || !boundary(index + 1U, end)) {
            fail();
            return R::failure(Status::resource_limit);
        }
        // Replaces an overdue opportunity, not any driver-owned frame.
        // Skipped ticks count as misses in stats(); no per-tick loop.
        opportunities_ = index + 1U;
        pending_ = FrameTicket{epoch_, index, start, end};
        return R::success(FrameTicket{*pending_});
    }
    [[nodiscard]] constexpr bool eligible(FrameTicket ticket, std::uint64_t now) const noexcept {
        return !faulted_ && pending_ && ticket == *pending_ && now >= last_now_ &&
            now >= ticket.start_us && now < ticket.deadline_us;
    }
    // Only correlated TX completion may be reported as ok by the caller.
    // A failed or late attempt is settled as a miss, never as a success.
    [[nodiscard]] constexpr Status finish(FrameTicket ticket, std::uint64_t now, Status outcome) noexcept {
        const auto status = observe(now);
        if (status != Status::ok) return status;
        if (!pending_ || ticket != *pending_) return Status::conflict;
        if (outcome != Status::ok && outcome != Status::timeout && outcome != Status::driver_fault &&
            outcome != Status::conflict && outcome != Status::resource_limit) return Status::invalid;
        pending_.reset();
        if (now >= ticket.deadline_us) return Status::timeout;
        if (outcome == Status::ok) ++completed_;
        return outcome;
    }
    [[nodiscard]] constexpr PacingStats stats() const noexcept {
        return {opportunities_, completed_, opportunities_ - completed_ - (pending_ ? 1U : 0U),
            pending_.has_value(), faulted_};
    }
private:
    constexpr void fail() noexcept { faulted_ = true; pending_.reset(); }
    [[nodiscard]] constexpr Status observe(std::uint64_t now) noexcept {
        if (faulted_) return Status::driver_fault;
        if (epoch_ == 0 || now < last_now_) { fail(); return Status::invalid; }
        last_now_ = now;
        return Status::ok;
    }
    [[nodiscard]] constexpr bool boundary(std::uint64_t index, std::uint64_t& out) const noexcept {
        std::uint64_t whole{}, delta{};
        const auto fraction = ((index % 60U) * 1000000U + 59U) / 60U;
        return contracts::checked_mul(index / 60U, std::uint64_t{1000000}, whole) &&
            contracts::checked_add(whole, fraction, delta) && contracts::checked_add(origin_, delta, out);
    }
    const std::uint64_t epoch_, origin_;
    std::uint64_t last_now_, opportunities_{}, completed_{};
    std::optional<FrameTicket> pending_;
    bool faulted_{};
};

} // namespace luma::render
