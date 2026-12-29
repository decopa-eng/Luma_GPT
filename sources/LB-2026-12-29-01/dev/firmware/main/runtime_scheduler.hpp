#pragma once

#include "audio_start_grant.hpp"
#include "output_owner.hpp"
#include "leased_output_port.hpp"
#include "luma/contracts/checked_arithmetic.hpp"
#include <atomic>
#include <limits>

namespace luma::app {

// One runtime owner; seed must be a trusted lifetime high-water mark.
class EpochIssuer final {
    std::uint64_t last_;
public:
    explicit EpochIssuer(std::uint64_t last) noexcept : last_(last) {}
    EpochIssuer(const EpochIssuer&)=delete;
    EpochIssuer& operator=(const EpochIssuer&)=delete;
    [[nodiscard]] contracts::Result<std::uint64_t> next() noexcept {
        using R=contracts::Result<std::uint64_t>;
        if (last_==std::numeric_limits<std::uint64_t>::max()) return R::failure(contracts::Status::resource_limit);
        ++last_; return R::success(std::uint64_t{last_});
    }
};

// External bytes include all separately charged backend/native buffers, stack,
// alignment and issuer costs not already counted. No nominal SRAM assumption.
template<class... Objects>
[[nodiscard]] constexpr contracts::Result<resources::ResourceCredits> runtime_credits(
        std::uint32_t external_bytes,std::uint32_t cycles) noexcept {
    using R=contracts::Result<resources::ResourceCredits>;
    std::uint32_t bytes=external_bytes;
    if (!external_bytes || !cycles || !((sizeof(Objects)<=std::numeric_limits<std::uint32_t>::max() &&
          contracts::checked_add(bytes,static_cast<std::uint32_t>(sizeof(Objects)),bytes)) && ...))
        return R::failure(contracts::Status::resource_limit);
    return R::success(resources::ResourceCredits{bytes,cycles});
}

enum class RuntimePhase : std::uint8_t { dormant, running, draining, maintenance, retired };

// Private application composition. Except signal_protection, all methods
// run on the one owner task;
// independent physical protection must never wait for this scheduler. Safety
// port owns global admission closure, audio epoch/stop and physical cutoff.
// All port/proof methods are bounded, noexcept and non-reentrant. A positive
// proof must remain held until retirement; this is NOT flash authorization.
template<class Owner,class Port,class Safety>
class RuntimeScheduler final {
    using Status=contracts::Status;
    using Phase=contracts::TxPhase;
    using Live=std::optional<render::OutputAdmission>;
public:
    RuntimeScheduler(Owner& owner,Port& port,Safety& safety,std::uint64_t epoch,
                     std::uint64_t origin,std::uint64_t service_gap,std::uint64_t tx_timeout) noexcept
        : owner_(owner),port_(port),safety_(safety),epoch_(epoch),last_(origin),last_service_(origin),gap_(service_gap),tx_timeout_(tx_timeout) {}
    RuntimeScheduler(const RuntimeScheduler&)=delete;
    RuntimeScheduler& operator=(const RuntimeScheduler&)=delete;
    [[nodiscard]] static constexpr auto credits(std::uint32_t external,std::uint32_t cycles) noexcept {
        if (!external || !cycles) return contracts::Result<resources::ResourceCredits>::failure(Status::resource_limit);
        if constexpr (requires { Safety::resident_audio_bytes(); }) {
            constexpr auto resident=Safety::resident_audio_bytes();
            if (resident>std::numeric_limits<std::uint32_t>::max() ||
                !contracts::checked_add(external,static_cast<std::uint32_t>(resident),external))
                return contracts::Result<resources::ResourceCredits>::failure(Status::resource_limit);
        }
        return runtime_credits<Owner,Port,RuntimeScheduler>(external,cycles);
    }
    [[nodiscard]] RuntimePhase phase() const noexcept { return phase_; }
    [[nodiscard]] bool faulted() const noexcept { return fault_; }
    [[nodiscard]] bool released() const noexcept { return released_; }
    // Trusted application composition identity and live owner admission.
    [[nodiscard]] bool bind_control(const void* audience,const Owner& owner,const Port& port,const Safety& safety,
                                    std::uint64_t epoch) noexcept {
        if (control_binding_ || !audience || &owner_!=&owner || &port_!=&port || &safety_!=&safety ||
            epoch!=epoch_ || !composition_matches()) return false;
        control_binding_=audience;return true;
    }
    [[nodiscard]] bool control_ready() noexcept { return normal(); }
    // Cross-task sticky notification only. Producer lifetime must be fenced
    // before destruction. Physical protection is independent of this bit.
    void signal_protection() noexcept { protection_.store(1,std::memory_order_release); }
    [[nodiscard]] Status install_model(std::uint64_t g,std::span<const render::PortBudget> p,render::TotalBudget t) noexcept {
        if (!normal()) return Status::conflict;
        return owner_.install_model(g,p,t);
    }
    [[nodiscard]] Status arm(render::OutputAdmission a) noexcept {
        if (!normal()) return Status::conflict;
        return owner_.arm(a);
    }
    [[nodiscard]] auto poll(Live live) noexcept {
        using R=contracts::Result<render::FrameTicket>;
        if (!normal()) return R::failure(Status::conflict);
        return owner_.poll(live);
    }
    [[nodiscard]] Status prepare(render::FrameTicket t,render::OutputAdmission a,
                                 std::span<const contracts::FinalRgb8> c,Live live) noexcept {
        if (!normal()) return Status::conflict;
        return owner_.prepare(t,a,c,live);
    }
    template<class Fill>
    [[nodiscard]] Status prepare_generated(render::FrameTicket t,render::OutputAdmission a,Live live,Fill&& fill) noexcept {
        if (!normal()) return Status::conflict;
        return owner_.prepare_generated(t,a,live,static_cast<Fill&&>(fill));
    }
    // Claim credits() through the issuer before construction. Attach rechecks
    // the complete minimum. Failed attach is terminal; ambiguous registration
    // is drained, unbound claim cleanup remains with the trusted issuer.
    [[nodiscard]] Status activate(std::uint32_t mask,std::uint32_t external,std::uint32_t cycles) noexcept {
        if (phase_!=RuntimePhase::dormant) return Status::conflict;
        if (!composition_matches()) {
            fault_=true; phase_=RuntimePhase::retired; return Status::conflict;
        }
        if (observe_protection()) return Status::conflict;
        if (!safety_.healthy()) { protect(); return Status::driver_fault; }
        auto c=credits(external,cycles);
        if (!epoch_ || !gap_ || !tx_timeout_ || !c.ok() || !clock(false)) { protect(); return Status::invalid; }
        const auto s=port_.attach(mask,*c.get());
        if (s!=Status::ok) { protect(); return s; }
        if (safety_.activate_scope(epoch_)!=Status::ok) { protect(); return Status::driver_fault; }
        phase_=RuntimePhase::running;
        if (!clock(true)) { protect(); return Status::timeout; }
        if (observe_protection()) return Status::driver_fault;
        return Status::ok;
    }
    // Explicit trusted local maintenance admission. No queued normal work or
    // automatic ON may bypass this one-way transition.
    [[nodiscard]] Status request_maintenance(std::uint64_t deadline,bool authorized) noexcept {
        if (observe_protection()) return Status::driver_fault;
        if (!authorized) return Status::unauthorized;
        if (phase_!=RuntimePhase::running) return Status::conflict;
        if (!safety_.healthy()) { protect(); return Status::driver_fault; }
        if (!clock(true)) { protect(); return Status::timeout; }
        if (deadline<=last_) return Status::invalid;
        deadline_=deadline; wanted_=true; drain();
        return fault_?Status::driver_fault:Status::ok;
    }
    // Reserved safety lane: no queue, no normal admission or deadline needed.
    void protect() noexcept {
        fault_=true;
        if (!composition_matches()) { phase_=RuntimePhase::retired; return; }
        drain();
    }
    // Trusted owner only. Physical protection remains independent; check
    // before and after synchronous capture start (including its duration).
    template<class Authority>
    [[nodiscard]] bool matches_consent(const Authority& authority) const noexcept {
        if constexpr (requires { safety_.consent_matches(authority); })
            return composition_matches() && safety_.consent_matches(authority);
        else return false;
    }
    [[nodiscard]] Status start_capture(AudioStartPermit& permit) noexcept
        requires requires(Safety& s) { s.start_authorized_audio(permit,std::uint64_t{}); } {
        if (!normal()) return Status::conflict;
        const auto s=safety_.start_authorized_audio(permit,last_);
        if (!safety_.healthy() || !clock(true)) {protect();return Status::driver_fault;}
        if (observe_protection()) return Status::driver_fault;
        if (s==Status::ok && last_>=permit.grant().expires_us) {
            if (safety_.request_audio_stop(epoch_)!=Status::ok) {protect();return Status::driver_fault;}
            return Status::timeout;
        }
        return s;
    }
    template<class Token>
    [[nodiscard]] Status stop_capture(Token token) noexcept
        requires requires(Safety& s) { s.stop_authorized_audio(token); } {
        return safety_.stop_authorized_audio(token);
    }
    [[nodiscard]] Status step(Live live) noexcept {
        return step_with(live,[&]() noexcept {return owner_.dispatch(live,tx_timeout_);});
    }
    template<class Consumer>
    [[nodiscard]] Status step_modulated(Live live,Consumer& consumer,bool consent) noexcept {
        if (!consumer.matches(safety_,epoch_)) return step(live); // safe neutral, no unrelated stop
        if (!consent) consumer.withdraw_consent();
        return step_with(live,[&]() noexcept {
            return owner_.dispatch_modulated(live,tx_timeout_,consumer,consent,[this]() noexcept {
                const auto now=port_.now_us();
                return protection_.load(std::memory_order_acquire)==0 && now>=last_ &&
                    now>=last_service_ && now-last_service_<=gap_;
            });
        });
    }
private:
    template<class Dispatch>
    [[nodiscard]] Status step_with(Live live,Dispatch&& dispatch) noexcept {
        static_assert(noexcept(dispatch()));
        (void)observe_protection();
        if (phase_==RuntimePhase::running) {
            if (!safety_.healthy()) { protect(); return Status::driver_fault; }
            if (!clock(true)) { protect(); return Status::timeout; }
            if constexpr (requires { safety_.service_audio(last_); }) {
                safety_.service_audio(last_);
                if (!safety_.healthy() || !clock(true)) {protect();return Status::driver_fault;}
                if (observe_protection()) return Status::driver_fault;
            }
            const auto s=owner_.service(live);
            if (s!=Status::ok) { protect(); return s; }
            if (!clock(true)) { protect(); return Status::timeout; }
            if (observe_protection()) return Status::driver_fault;
            if ((owner_.phase()==Phase::free && owner_.blackout_pending()) || owner_.phase()==Phase::ready) {
                auto r=dispatch();
                if (!r.ok() && r.status()!=Status::busy && r.status()!=Status::conflict) { protect(); return r.status(); }
            }
            if (!clock(true)) { protect(); return Status::timeout; }
            if (observe_protection()) return Status::driver_fault;
            last_service_=last_;
            return Status::ok;
        }
        if (phase_==RuntimePhase::draining) {
            if (!clock(false) || (wanted_ && last_>=deadline_)) fault_=true;
            if (!released_) {
                if (!port_.bound() && safety_.verify_cutoff(epoch_)==Status::ok) {
                    released_=port_.rollback_unbound()==Status::ok;
                } else if (!detached_) {
                    if (owner_.phase()==Phase::quarantined && owner_.driver_phase()==Phase::quarantined)
                        (void)owner_.reclaim_after_stop();
                    detached_=owner_.close()==Status::ok;
                }
                if (!released_ && detached_ && safety_.verify_cutoff(epoch_)==Status::ok)
                    released_=port_.release()==Status::ok;
            }
            (void)safety_.verify_audio_stopped(epoch_); // cleanup even when maintenance vetoed
            if (!clock(false) || (wanted_ && last_>=deadline_)) fault_=true;
            return fault_?Status::driver_fault:Status::busy;
        }
        if (phase_==RuntimePhase::maintenance) {
            if (fault_ || !clock(false) || !proofs() || !clock(false) || last_>=deadline_ || observe_protection()) { protect(); return Status::driver_fault; }
            return Status::ok;
        }
        return Status::conflict;
    }
public:
    // Fresh checks, not a cached readiness flag. Exactly one logical entry;
    // caller must hold global safety barrier throughout separate worker IO.
    [[nodiscard]] Status enter_maintenance() noexcept {
        if (observe_protection() || phase_!=RuntimePhase::draining || !wanted_ || fault_) return Status::conflict;
        if (!clock(false) || last_>=deadline_) { protect(); return Status::timeout; }
        if (!released_ || !proofs()) return Status::busy;
        if (!clock(false) || last_>=deadline_) { protect(); return Status::timeout; }
        if (observe_protection()) return Status::driver_fault;
        if (safety_.enter_scope(epoch_)!=Status::ok) { protect(); return Status::driver_fault; }
        if (!clock(false) || last_>=deadline_ || observe_protection()) { protect(); return Status::driver_fault; }
        phase_=RuntimePhase::maintenance; return Status::ok;
    }
    template<class Work>
    [[nodiscard]] Status run_worker(Work&& work) noexcept {
        static_assert(noexcept(work()));
        if (phase_!=RuntimePhase::maintenance || fault_ || observe_protection()) return Status::conflict;
        if (!clock(false) || last_>=deadline_ || !proofs() || observe_protection()) { protect(); return Status::driver_fault; }
        const auto s=safety_.run_worker(epoch_,static_cast<Work&&>(work));
        if (s!=Status::ok || !clock(false) || last_>=deadline_ || !proofs() || observe_protection()) { protect(); return Status::driver_fault; }
        return Status::ok;
    }
    [[nodiscard]] Status retire() noexcept {
        if (phase_!=RuntimePhase::maintenance || fault_ || observe_protection()) return Status::conflict;
        if (!clock(false) || !proofs() || !clock(false) || observe_protection()) { protect(); return Status::driver_fault; }
        if (last_>=deadline_) { protect(); return Status::timeout; }
        if (auto s=safety_.finish_scope(epoch_);s!=Status::ok) return s;
        if (!clock(false) || last_>=deadline_ || !proofs() || observe_protection()) { protect(); return Status::driver_fault; }
        phase_=RuntimePhase::retired; return Status::ok;
    }
private:
    [[nodiscard]] bool composition_matches() const noexcept {
        return port_.epoch()==epoch_ && owner_.matches(port_,epoch_,port_.lease_generation()) && safety_.matches(epoch_,port_);
    }
    [[nodiscard]] bool observe_protection() noexcept {
        if (protection_.load(std::memory_order_acquire)==0) return false;
        protect(); return true;
    }
    [[nodiscard]] bool normal() noexcept {
        if (observe_protection() || phase_!=RuntimePhase::running) return false;
        if (!safety_.healthy() || !clock(true)) { protect(); return false; }
        return true;
    }
    [[nodiscard]] bool clock(bool enforce_gap) noexcept {
        const auto n=port_.now_us();
        if (n<last_ || (enforce_gap && n-last_service_>gap_)) return false;
        last_=n; return true;
    }
    [[nodiscard]] bool proofs() noexcept {
        return safety_.verify_cutoff(epoch_)==Status::ok && safety_.verify_audio_stopped(epoch_)==Status::ok &&
               safety_.verify_quiescent(epoch_)==Status::ok;
    }
    void drain() noexcept {
        if (phase_==RuntimePhase::draining) return;
        if (phase_==RuntimePhase::maintenance || phase_==RuntimePhase::retired) return;
        phase_=RuntimePhase::draining;
        // Request all safety operations even if one fails; request != proof.
        if (safety_.request_cutoff(epoch_)!=Status::ok) fault_=true;
        if (safety_.block_new_leases(epoch_)!=Status::ok) fault_=true;
        if (safety_.request_audio_stop(epoch_)!=Status::ok) fault_=true;
        (void)owner_.close();
    }
    Owner& owner_; Port& port_; Safety& safety_;
    const std::uint64_t epoch_;
    std::uint64_t last_,last_service_;
    const std::uint64_t gap_,tx_timeout_;
    std::uint64_t deadline_{};
    RuntimePhase phase_{RuntimePhase::dormant};
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
    std::atomic<std::uint32_t> protection_{0};
    const void* control_binding_{};
    bool wanted_{},fault_{},detached_{},released_{};
};

} // namespace luma::app
