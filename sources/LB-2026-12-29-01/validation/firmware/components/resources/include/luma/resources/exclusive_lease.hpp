#pragma once

#include "luma/resources/reservation_ledger.hpp"
#include <type_traits>

namespace luma::resources {

// Mask bits denote board-profile resource identities, not GPIO numbers.
// All methods are serialized by one owner task, never called by callbacks.
// Committed credits and exclusive bits survive revocation until verified release.
template<std::size_t Capacity, contracts::UnsignedInteger Sequence = std::uint64_t, bool Shared = false>
class ExclusiveLeaseTable final {
    using Status=contracts::Status;
    using Handle=ReservationHandle;
    using Ledger=ReservationLedger<Capacity,Sequence>;
    struct Entry { Handle handle{}; std::uint32_t mask{}; ResourceCredits credits{}; bool revoked{}, bound{}; };
public:
    ExclusiveLeaseTable(std::uint64_t epoch,ResourceCredits limit,std::uint32_t allowed) noexcept requires (!Shared)
        : ledger_(epoch,limit),allowed_(allowed) {}
    // Shared mode borrows the one actual ledger; no second embedded budget.
    ExclusiveLeaseTable(Ledger& ledger,std::uint32_t allowed) noexcept requires Shared
        : ledger_(ledger),allowed_(allowed),shared_bound_(ledger_.bind_exclusive()) {}
    template<class L>
    [[nodiscard]] bool matches_ledger(const L& ledger) const noexcept {
        if constexpr (Shared && std::is_same_v<L,Ledger>) return shared_bound_ && &ledger_==&ledger;
        else return false;
    }
    ExclusiveLeaseTable(const ExclusiveLeaseTable&)=delete;
    ExclusiveLeaseTable& operator=(const ExclusiveLeaseTable&)=delete;
    // In shared mode this is the aggregate usage, not exclusive-only usage.
    [[nodiscard]] ResourceCredits used() const noexcept { return ledger_.used(); }
    // One-way global admission closure for this issuer lifetime. Cleanup stays legal.
    [[nodiscard]] Status seal() noexcept {
        if (executing_) return Status::busy;
        if (!shared_bound_) return Status::conflict;
        if constexpr (Shared) ledger_.seal_shared();
        sealed_=true; return Status::ok;
    }
    [[nodiscard]] bool sealed() const noexcept { return sealed_ || !shared_bound_; }
    [[nodiscard]] bool quiescent() const noexcept { return sealed_ && !held_ && !executing_; }
    [[nodiscard]] auto claim(std::uint32_t mask,ResourceCredits credits,std::uint64_t now,std::uint64_t expires) noexcept {
        using R=contracts::Result<Handle>;
        if (executing_ || sealed_) return R::failure(Status::busy);
        if (!shared_bound_) return R::failure(Status::conflict);
        if (!mask || (mask&~allowed_)) return R::failure(Status::invalid);
        if (mask&held_) return R::failure(Status::busy);
        auto r=ledger_.reserve_impl(credits,now,expires,Shared);
        if (!r.ok()) return R::failure(r.status());
        const auto h=*r.get();
        if (auto s=ledger_.commit_impl(h,now,Shared);s!=Status::ok) { (void)ledger_.remove(h,Ledger::Phase::reserved,Shared); return R::failure(s); }
        entries_[h.slot]={h,mask,credits,false,false}; held_|=mask;
        return R::success(Handle{h});
    }
    [[nodiscard]] bool usable(Handle h) const noexcept { const auto* e=find(h); return e && !e->revoked && !sealed_; }
    [[nodiscard]] Status bind(Handle h,std::uint32_t mask,ResourceCredits minimum,std::uint64_t epoch) noexcept {
        if (executing_) return Status::busy;
        const auto* e=find(h);
        if (sealed_ || !e || e->revoked || e->bound || e->mask!=mask || epoch<=last_epoch_) return Status::conflict;
        if (e->credits.bytes<minimum.bytes || e->credits.cycles<minimum.cycles) return Status::resource_limit;
        entries_[h.slot].bound=true; last_epoch_=epoch; return Status::ok;
    }
    // Check and operation are one serialized owner action. Reentrant mutations
    // fail busy. This is not a lock, ISR exclusion or physical interlock.
    template<class Operation>
    [[nodiscard]] Status use(Handle h,Operation&& op) noexcept {
        static_assert(noexcept(op()));
        if (executing_) return Status::busy;
        if (!usable(h) || !entries_[h.slot].bound) return Status::conflict;
        executing_=true;
        const auto s=op();
        executing_=false;
        return s;
    }
    [[nodiscard]] Status revoke(Handle h) noexcept {
        if (executing_) return Status::busy;
        if (!find(h)) return Status::conflict;
        entries_[h.slot].revoked=true; return Status::ok;
    }
    // Trusted owner calls only after external quiescence, callback detach and
    // physical resource release. Revocation alone is never release evidence.
    template<class Verify>
    [[nodiscard]] Status release(Handle h,Verify&& verify) noexcept {
        static_assert(noexcept(verify()));
        if (executing_) return Status::busy;
        const auto* e=find(h);
        if (!e || !e->revoked) return Status::conflict;
        executing_=true;
        const auto proof=verify();
        executing_=false;
        if (proof!=Status::ok) return proof;
        if (auto s=ledger_.remove(h,Ledger::Phase::committed,Shared);s!=Status::ok) return s;
        held_&=~e->mask; entries_[h.slot]={}; return Status::ok;
    }
    // Only an unbound claim may use absence rollback. Freeze before proof;
    // a failed proof retains credits and exclusive bits for a later retry.
    template<class Verify>
    [[nodiscard]] Status rollback_unbound(Handle h,Verify&& verify) noexcept {
        static_assert(noexcept(verify()));
        if (executing_) return Status::busy;
        const auto* e=find(h);
        if (!e || e->bound) return Status::conflict;
        entries_[h.slot].revoked=true;
        return release(h,static_cast<Verify&&>(verify));
    }
private:
    [[nodiscard]] const Entry* find(Handle h) const noexcept {
        if (h.slot>=Capacity || !h.sequence) return nullptr;
        const auto& e=entries_[h.slot];
        return e.mask && e.handle.incarnation==h.incarnation && e.handle.sequence==h.sequence?&e:nullptr;
    }
    std::conditional_t<Shared,Ledger&,Ledger> ledger_;
    std::array<Entry,Capacity> entries_{};
    const std::uint32_t allowed_;
    std::uint32_t held_{};
    std::uint64_t last_epoch_{};
    bool executing_{},sealed_{},shared_bound_{true};
};

} // namespace luma::resources
