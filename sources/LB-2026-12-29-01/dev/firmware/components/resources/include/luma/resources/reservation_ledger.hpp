#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/result.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace luma::resources {

struct ResourceCredits {
    std::uint32_t bytes;
    std::uint32_t cycles;
    constexpr bool operator==(const ResourceCredits&) const noexcept = default;
};

struct ReservationHandle {
    std::uint64_t incarnation;
    std::uint64_t sequence;
    std::size_t slot;
};

template<std::size_t Capacity, contracts::UnsignedInteger Sequence, bool Shared>
class ExclusiveLeaseTable;

// Logical accounting only, never an allocator or DMA/peripheral owner.
// Single owner task, no concurrent/ISR calls. Incarnation is nonzero and must
// be unique across ledger lifetimes/instances while handles may still exist.
// Deadlines are absolute monotonic microseconds in the owning runtime epoch.
// Credits must come from admitted budgets, NOT nominal SRAM. Expiry never
// releases live credits automatically. Release is explicit after owner ACK.
template<std::size_t Capacity, contracts::UnsignedInteger Sequence = std::uint64_t>
requires (Capacity > 0 && sizeof(Sequence) <= sizeof(std::uint64_t))
class ReservationLedger final {
    enum class Phase : std::uint8_t { free, reserved, committed };
    struct Entry {
        ResourceCredits credits{};
        std::uint64_t sequence{}, expires{};
        Phase phase{Phase::free};
        bool exclusive{};
    };
public:
    ReservationLedger(std::uint64_t incarnation, ResourceCredits limit) noexcept
        : incarnation_(incarnation), limit_(limit) {}
    ReservationLedger(const ReservationLedger&) = delete;
    ReservationLedger& operator=(const ReservationLedger&) = delete;
    [[nodiscard]] ResourceCredits used() const noexcept { return used_; }
    [[nodiscard]] std::uint64_t incarnation() const noexcept { return incarnation_; }
    [[nodiscard]] contracts::Result<ReservationHandle> reserve(ResourceCredits request,
            std::uint64_t now, std::uint64_t expires) noexcept {
        return reserve_impl(request,now,expires,false);
    }
    [[nodiscard]] contracts::Status commit(ReservationHandle handle, std::uint64_t now) noexcept {
        return commit_impl(handle,now,false);
    }
    [[nodiscard]] contracts::Status cancel(ReservationHandle handle) noexcept {
        return remove(handle, Phase::reserved,false);
    }
    // Metadata release only. Exclusive reservations cannot be returned here.
    [[nodiscard]] contracts::Status release(ReservationHandle handle) noexcept {
        return remove(handle, Phase::committed,false);
    }
private:
    template<std::size_t, contracts::UnsignedInteger, bool> friend class ExclusiveLeaseTable;
    // One shared issuer per ledger lifetime. No rebind even after seal.
    [[nodiscard]] bool bind_exclusive() noexcept {
        if (!incarnation_ || exclusive_bound_) return false;
        exclusive_bound_=true;return true;
    }
    void seal_shared() noexcept {sealed_=true;}
    [[nodiscard]] contracts::Result<ReservationHandle> reserve_impl(ResourceCredits request,
            std::uint64_t now, std::uint64_t expires,bool exclusive) noexcept {
        using contracts::Status;
        using R = contracts::Result<ReservationHandle>;
        if (sealed_) return R::failure(Status::busy);
        if (incarnation_ == 0 || expires <= now || request == ResourceCredits{})
            return R::failure(Status::invalid);
        ResourceCredits next{};
        if (!contracts::checked_add(used_.bytes, request.bytes, next.bytes) ||
            !contracts::checked_add(used_.cycles, request.cycles, next.cycles) ||
            next.bytes > limit_.bytes || next.cycles > limit_.cycles)
            return R::failure(Status::resource_limit);
        if (sequence_ == std::numeric_limits<Sequence>::max())
            return R::failure(Status::resource_limit); // Never wrap or recycle tokens.
        for (std::size_t i = 0; i < Capacity; ++i) {
            if (entries_[i].phase != Phase::free) continue;
            ++sequence_;
            entries_[i] = {request, sequence_, expires, Phase::reserved,exclusive};
            used_ = next;
            return R::success(ReservationHandle{incarnation_, sequence_, i});
        }
        return R::failure(Status::busy);
    }
    [[nodiscard]] contracts::Status commit_impl(ReservationHandle handle, std::uint64_t now,bool exclusive) noexcept {
        using contracts::Status;
        auto* e = find(handle,exclusive);
        if (!e || e->phase != Phase::reserved || sealed_) return Status::conflict;
        if (now >= e->expires) return Status::timeout;
        e->phase = Phase::committed;
        return Status::ok;
    }
    Entry* find(ReservationHandle h,bool exclusive) noexcept {
        if (h.incarnation != incarnation_ || h.slot >= Capacity || h.sequence == 0) return nullptr;
        auto& e = entries_[h.slot];
        return e.phase != Phase::free && e.sequence == h.sequence && e.exclusive==exclusive ? &e : nullptr;
    }
    contracts::Status remove(ReservationHandle handle, Phase phase,bool exclusive) noexcept {
        using contracts::Status;
        auto* e = find(handle,exclusive);
        if (!e || e->phase != phase) return Status::conflict;
        // Underflow impossible through public methods; check invariant anyway.
        if (e->credits.bytes > used_.bytes || e->credits.cycles > used_.cycles)
            return Status::driver_fault;
        used_.bytes -= e->credits.bytes;
        used_.cycles -= e->credits.cycles;
        *e = {};
        return Status::ok;
    }
    const std::uint64_t incarnation_;
    const ResourceCredits limit_;
    ResourceCredits used_{};
    Sequence sequence_{};
    bool exclusive_bound_{},sealed_{};
    std::array<Entry, Capacity> entries_{};
};

} // namespace luma::resources
