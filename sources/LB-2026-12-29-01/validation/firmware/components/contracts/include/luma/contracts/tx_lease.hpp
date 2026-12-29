#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/result.hpp"
#include <cstdint>
#include <limits>

namespace luma::contracts {

struct TxToken {
    std::uint64_t epoch;
    std::uint32_t slot;
    std::uint64_t sequence;
    constexpr bool operator==(const TxToken&) const noexcept = default;
};
enum class TxPhase : std::uint8_t { free, filling, ready, in_flight, quarantined };
struct DriverCompletion {
    TxToken token;
    Status status;
};

// Logical metadata for one owner-managed buffer, not a buffer or allocator.
// Single task only; ISR notifications must be delivered to that task. The
// owner must never recreate the same (epoch, slot) while stale tokens exist.
// Success completion must prove TX ownership ended. Timeout/failure does not.
// Never destroy/reuse backing memory before external quiescence is confirmed.
template<UnsignedInteger Sequence = std::uint64_t>
requires (sizeof(Sequence) <= sizeof(std::uint64_t))
class TxLease final {
public:
    TxLease(std::uint64_t epoch, std::uint32_t slot) noexcept : token_{epoch, slot, 0} {}
    TxLease(const TxLease&) = delete;
    TxLease& operator=(const TxLease&) = delete;
    [[nodiscard]] TxPhase phase() const noexcept { return phase_; }
    [[nodiscard]] Result<TxToken> begin_fill() noexcept {
        if (token_.epoch == 0) return Result<TxToken>::failure(Status::invalid);
        if (phase_ != TxPhase::free) return Result<TxToken>::failure(Status::busy);
        if (token_.sequence == std::numeric_limits<Sequence>::max())
            return Result<TxToken>::failure(Status::resource_limit);
        ++token_.sequence;
        phase_ = TxPhase::filling;
        return Result<TxToken>::success(TxToken{token_});
    }
    [[nodiscard]] Status ready(TxToken token) noexcept {
        return transition(token, TxPhase::filling, TxPhase::ready);
    }
    // Producer explicitly abandons filling (no outstanding writes).
    [[nodiscard]] Status abort_fill(TxToken token) noexcept {
        return transition(token, TxPhase::filling, TxPhase::free);
    }
    // Latest-wins replacement is allowed ONLY for an unsubmitted ready slot.
    [[nodiscard]] Status discard_ready(TxToken token) noexcept {
        return transition(token, TxPhase::ready, TxPhase::free);
    }
    [[nodiscard]] Status submit(TxToken token) noexcept {
        return transition(token, TxPhase::ready, TxPhase::in_flight);
    }
    [[nodiscard]] Status complete(DriverCompletion event) noexcept {
        if (event.token != token_ || phase_ != TxPhase::in_flight) return Status::conflict;
        if (event.status != Status::ok) {
            phase_ = TxPhase::quarantined;
            return Status::driver_fault;
        }
        phase_ = TxPhase::free;
        return Status::ok;
    }
    [[nodiscard]] Status timeout(TxToken token) noexcept {
        return transition(token, TxPhase::in_flight, TxPhase::quarantined);
    }
    // Trusted driver-owner boundary ONLY: external stop/quiescence ACK must
    // already have been verified. Late completion alone is not such an ACK.
    [[nodiscard]] Status reclaim_after_quiescence(TxToken token) noexcept {
        return transition(token, TxPhase::quarantined, TxPhase::free);
    }
private:
    [[nodiscard]] Status transition(TxToken token, TxPhase from, TxPhase to) noexcept {
        if (token != token_ || phase_ != from) return Status::conflict;
        phase_ = to;
        return Status::ok;
    }
    TxToken token_;
    TxPhase phase_{TxPhase::free};
};

} // namespace luma::contracts
