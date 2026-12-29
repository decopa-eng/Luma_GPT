#pragma once

#include "luma/contracts/light_patch.hpp"
#include "luma/contracts/tx_lease.hpp"
#include "luma/simulator/virtual_clock.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace luma::simulator {

enum class TxFault : std::uint8_t { none, fail, drop };

// Host only, single owner. The clock must outlive this adapter. One owned
// staging buffer and one historical successful-frame record. One instance per
// uniquely issued runtime epoch (slot zero); no borrowed
// pixel memory survives submit. Poll models delivery, not physical timing.
template<std::size_t Capacity>
requires (Capacity > 0)
class VirtualLed final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    using Pixel = contracts::Rgb8;
public:
    VirtualLed(std::uint64_t epoch, const VirtualClock& clock) noexcept
        : lease_(epoch, 0), clock_(clock) {}
    VirtualLed(std::uint64_t, const VirtualClock&&) = delete;
    VirtualLed(const VirtualLed&) = delete;
    VirtualLed& operator=(const VirtualLed&) = delete;
    [[nodiscard]] contracts::TxPhase phase() const noexcept { return lease_.phase(); }
    [[nodiscard]] std::optional<Token> last_success() const noexcept { return last_; }
    [[nodiscard]] std::size_t recorded_size() const noexcept { return recorded_size_; }
    [[nodiscard]] std::optional<Pixel> recorded_pixel(std::size_t i) const noexcept {
        if (i >= recorded_size_) return std::nullopt;
        return recorded_[i];
    }
    [[nodiscard]] contracts::Result<Token> submit(std::span<const Pixel> pixels,
            std::uint64_t delay_us, std::uint64_t timeout_us, TxFault fault) noexcept {
        using R = contracts::Result<Token>;
        if (pixels.empty() || pixels.size() > Capacity || timeout_us == 0 ||
            (fault != TxFault::none && fault != TxFault::fail && fault != TxFault::drop))
            return R::failure(Status::invalid);
        if (lease_.phase() != contracts::TxPhase::free) return R::failure(Status::busy);
        std::uint64_t due{}, deadline{};
        const auto now = clock_.monotonic_us();
        if (!contracts::checked_add(now, delay_us, due) ||
            !contracts::checked_add(now, timeout_us, deadline)) return R::failure(Status::resource_limit);
        auto r = lease_.begin_fill();
        if (!r.ok()) return R::failure(r.status());
        const auto token = *r.get();
        for (std::size_t i = 0; i < pixels.size(); ++i) staging_[i] = pixels[i];
        pending_size_ = pixels.size();
        due_ = due;
        deadline_ = deadline;
        fault_ = fault;
        active_ = token;
        if (lease_.ready(token) != Status::ok || lease_.submit(token) != Status::ok)
            return R::failure(Status::driver_fault); // internal invariant; do not reuse
        return R::success(Token{token});
    }
    // A delivered event at/after the deadline loses to timeout even when due
    // earlier. A dropped event never completes. An old token cannot affect a
    // newer transfer. Timeout/fault retains the staging slot in quarantine.
    [[nodiscard]] Status poll(Token token) noexcept {
        if (!active_ || token != *active_ || lease_.phase() != contracts::TxPhase::in_flight)
            return Status::conflict;
        const auto now = clock_.monotonic_us();
        if (now >= deadline_) {
            if (lease_.timeout(token) != Status::ok) return Status::driver_fault;
            return Status::timeout;
        }
        if (now < due_ || fault_ == TxFault::drop) return Status::busy;
        const auto status = lease_.complete({token, fault_ == TxFault::fail ? Status::driver_fault : Status::ok});
        if (status != Status::ok) return status;
        for (std::size_t i = 0; i < pending_size_; ++i) recorded_[i] = staging_[i];
        recorded_size_ = pending_size_;
        last_ = token;
        active_.reset();
        return Status::ok;
    }
    // Simulation has no asynchronous worker: this synchronously cancels its
    // one pending event. Never use this as a physical driver quiescence ACK.
    [[nodiscard]] Status stop_simulated_and_reclaim(Token token) noexcept {
        if (!active_ || token != *active_ || lease_.phase() != contracts::TxPhase::quarantined)
            return Status::conflict;
        const auto status = lease_.reclaim_after_quiescence(token);
        if (status == Status::ok) active_.reset();
        return status;
    }
private:
    contracts::TxLease<> lease_;
    const VirtualClock& clock_;
    std::array<Pixel, Capacity> staging_{}, recorded_{};
    std::optional<Token> active_, last_;
    std::size_t pending_size_{}, recorded_size_{};
    std::uint64_t due_{}, deadline_{};
    TxFault fault_{TxFault::none};
};

} // namespace luma::simulator
