#pragma once

#include "owner_command_admission.hpp"
#include "luma/resources/reservation_ledger.hpp"

namespace luma::app {

// One owner; credits for the logical replacement only, not a native scene,
// DMA allocation or TX lease. The shared ledger and owner outlive this object.
// No callback, IO or borrowed preparation escapes the synchronous transaction.
// Caller charges physical/render/native resources separately until proof.
template<class Owner,class Ledger>
class LedgerLightCommit final {
    using Status=contracts::Status;
    using Handle=resources::ReservationHandle;
public:
    LedgerLightCommit(Owner& owner,Ledger& ledger,resources::ResourceCredits cost) noexcept
        : owner_(owner),ledger_(ledger),cost_(cost) {}
    LedgerLightCommit(const LedgerLightCommit&)=delete;
    LedgerLightCommit& operator=(const LedgerLightCommit&)=delete;
    [[nodiscard]] bool faulted() const noexcept {return fault_;}
    [[nodiscard]] Status apply(Owner& owner,const OwnerCommand& c,
                               contracts::CommandExpectation expected,std::uint64_t now) noexcept {
        if (&owner!=&owner_ || fault_ || retired_) return Status::conflict;
        if ((c.operation!=CommandOperation::light && c.operation!=CommandOperation::preset_manual) || c.patch.power==contracts::PowerIntent::off || c.patch.brightness==0)
            return Status::invalid; // reserved OFF lane does not need new credits
        if (c.operation==CommandOperation::preset_manual) {
            if (!valid_preset_reference(c)) return Status::invalid;
        } else if (auto s=contracts::validate_light_patch(c.patch);s!=Status::ok) return s;
        if (now>=c.expires_us) return Status::timeout;
        const auto live=owner_.snapshot();
        if (live.protection_latched || live.terminal_fault || c.epoch!=expected.epoch || c.revision!=expected.revision)
            return Status::conflict;
        if (auto s=contracts::check_expectation(live.stamp,expected);s!=Status::ok) return s;
        // Manual is association-only: no intent mutation or replacement credit.
        if (c.operation==CommandOperation::preset_manual) return Status::ok;
        if ((!c.patch.power || live.requested_on) &&
            (!c.patch.brightness || *c.patch.brightness==live.preferred_brightness) &&
            (!c.patch.color || *c.patch.color==live.color) &&
            (!c.patch.effect || *c.patch.effect==live.effect)) return owner_.apply(c.patch,expected);
        if (!cost_.bytes || !cost_.cycles) return Status::resource_limit;
        auto staged=ledger_.reserve(cost_,now,c.expires_us);
        if (!staged.ok()) return staged.status();
        const auto h=*staged.get();
        if (h.incarnation!=live.stamp.epoch) {
            if (ledger_.cancel(h)!=Status::ok) return fail_closed();
            return Status::conflict;
        }
        if (auto s=ledger_.commit(h,now);s!=Status::ok) {
            if (ledger_.cancel(h)!=Status::ok) return fail_closed();
            return s;
        }
        // Commit credits BEFORE publishing intent; no external callbacks
        // between the freshness check, reserve, commit and logical mutation.
        if (auto s=owner_.apply(c.patch,expected);s!=Status::ok) {
            if (ledger_.release(h)!=Status::ok) return fail_closed();
            return s;
        }
        // A ledger invariant breach after publish forces OFF; no pretend
        // rollback of an already published revision. Hold ambiguous credits.
        const auto old=current_; current_=h;
        if (old && ledger_.release(*old)!=Status::ok) {quarantine_=old;return fail_closed();}
        return Status::ok;
    }
    // Logical intent metadata only. Never release native/frame/scene credits
    // through this method. One-way retirement after explicit owner OFF.
    [[nodiscard]] Status retire() noexcept {
        if (fault_ || owner_.snapshot().requested_on) return Status::conflict;
        if (current_ && ledger_.release(*current_)!=Status::ok) return fail_closed();
        current_.reset();retired_=true;return Status::ok;
    }
private:
    [[nodiscard]] Status fail_closed() noexcept {
        fault_=true;(void)owner_.protect_off();return Status::driver_fault;
    }
    Owner& owner_; Ledger& ledger_;
    const resources::ResourceCredits cost_;
    std::optional<Handle> current_,quarantine_;
    bool fault_{},retired_{};
};

} // namespace luma::app
