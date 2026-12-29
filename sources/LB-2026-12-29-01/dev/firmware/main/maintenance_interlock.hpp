#pragma once

#include "audio_start_grant.hpp"
#include "luma/resources/exclusive_lease.hpp"

namespace luma::app {

// Owner-task only. Native must independently hold cutoff, stop/delete DMA,
// unregister all producers, and verify external resource/worker quiescence.
// This is a logical interlock, not authorization for physical flash or IO.
template<class Issuer,class Native,class Authority>
class MaintenanceInterlock final {
    using Status=contracts::Status;
    using Handle=resources::ReservationHandle;
public:
    static constexpr bool restartable=[]() constexpr {
        if constexpr (requires { Native::restartable_audio; }) return Native::restartable_audio;
        else return false;
    }();
    MaintenanceInterlock(Issuer& issuer,Native& native,std::uint64_t epoch,Authority& authority) noexcept
        : issuer_(issuer),native_(native),epoch_(epoch),audio_{epoch,0},authority_(&authority),consent_bound_(authority.bind(this,epoch)) {}
    template<class A>
    [[nodiscard]] bool consent_matches(const A& authority) const noexcept {
        if constexpr (std::is_same_v<A,Authority>) return consent_bound_ && authority_==&authority;
        else return false;
    }
    MaintenanceInterlock(const MaintenanceInterlock&)=delete;
    MaintenanceInterlock& operator=(const MaintenanceInterlock&)=delete;
    template<class Port>
    [[nodiscard]] bool matches(std::uint64_t epoch,const Port& port) const noexcept {
        return epoch && epoch==epoch_ && port.matches(issuer_,epoch);
    }
    template<class L>
    [[nodiscard]] bool matches_ledger(const L& ledger) const noexcept {return issuer_.matches_ledger(ledger);}
    [[nodiscard]] bool healthy() const noexcept { return !fault_ && !issuer_.sealed() && consent_bound_; }
    [[nodiscard]] Status activate_scope(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || activated_ || !healthy() || cutoff_requested_) return Status::conflict;
        activated_=true; return Status::ok;
    }
    [[nodiscard]] static constexpr std::size_t resident_audio_bytes() noexcept {
        if constexpr (restartable) return Native::resident_audio_bytes();
        else return 0;
    }
    // Both one-shot and stable ports require the same capability. A consumed
    // grant cannot be retried, even if binding failed. The caller owns any unbound claim until absence rollback.
    [[nodiscard]] Status start_authorized_audio(AudioStartPermit& permit,std::uint64_t now) noexcept {
        if (!consent_bound_) return Status::unauthorized;
        if (auto s=permit.consume(authority_,this,now);s!=Status::ok) return s;
        const auto g=permit.grant(); const auto mask=permit.mask_; const auto minimum=permit.minimum_;
        if (!g.consent_generation || now>=g.expires_us) return Status::unauthorized;
        if (!activated_ || !healthy() || cutoff_requested_ || audio_bound_ || g.token.runtime_epoch!=epoch_ ||
            g.token.capture_epoch<=epoch_ || g.token.capture_epoch<=audio_.capture_epoch ||
            g.consent_generation<=last_consent_) return Status::conflict;
        last_consent_=g.consent_generation;
        if constexpr (restartable) {
            if (stopping_ && verify_audio_stopped(epoch_)!=Status::ok) return Status::busy;
        } else {
            if (stopping_ || audio_.capture_epoch) return Status::conflict;
        }
        const auto required=native_.minimum_audio_credits();
        if (!required.ok()) return required.status();
        if (minimum.bytes<required.get()->bytes || minimum.cycles<required.get()->cycles) return Status::resource_limit;
        if (!authority_->permit_authorized(permit)) return Status::unauthorized;
        if (auto s=issuer_.bind(g.lease,mask,minimum,g.token.capture_epoch);s!=Status::ok) return s;
        audio_=g.token; audio_handle_=g.lease; audio_bound_=true; stopping_=false;
        const auto s=issuer_.use(g.lease,[this]() noexcept {return native_.start_audio(audio_);});
        if (s!=Status::ok) {fault_=true;(void)request_audio_stop(epoch_);return s;}
        if (!native_.capture_healthy()) { (void)request_audio_stop(epoch_);return Status::conflict; }
        return Status::ok;
    }
    [[nodiscard]] Status rollback_audio_claim(AudioStartGrant g) noexcept requires (restartable) {
        if (g.token.runtime_epoch!=epoch_ || g.token.capture_epoch<=epoch_) return Status::conflict;
        return issuer_.rollback_unbound(g.lease,[&]() noexcept {return native_.verify_audio_unbound(g.lease,g.token);});
    }
    [[nodiscard]] Status stop_authorized_audio(AudioCaptureToken token) noexcept {
        if (!audio_bound_ || token!=audio_) return Status::conflict;
        return request_audio_stop(epoch_);
    }
    // One hop or one proof poll; no loop or wait in the runtime scheduler.
    void service_audio(std::uint64_t now) noexcept {
        if (!consent_bound_) {fault_=true;return;}
        if (authority_->service(*this,now)!=Status::ok) fault_=true;
        if (stopping_) { if (audio_bound_) (void)verify_audio_stopped(epoch_);return; }
        if (audio_bound_) (void)native_.service(*this,audio_);
    }
    [[nodiscard]] bool accepts_audio(AudioCaptureToken token) const noexcept {
        if (!audio_bound_ || stopping_ || fault_ || cutoff_requested_ || token!=audio_ || !issuer_.usable(audio_handle_)) return false;
        return consent_bound_ && authority_->active_authorized(token,audio_handle_);
    }
    // Serialized owner check for a specific consumer binding, not a token alone.
    [[nodiscard]] bool audio_binding_matches(AudioCaptureToken token,Handle lease,const Native& port) const noexcept {
        return &native_==&port && audio_bound_ && token==audio_ && lease.incarnation==audio_handle_.incarnation &&
            lease.sequence==audio_handle_.sequence && lease.slot==audio_handle_.slot;
    }
    [[nodiscard]] bool accepts_audio(AudioCaptureToken token,Handle lease,const Native& port) const noexcept {
        return audio_binding_matches(token,lease,port) && accepts_audio(token);
    }
    [[nodiscard]] Status request_cutoff(std::uint64_t epoch) noexcept {
        if (!valid(epoch)) return Status::conflict;
        cutoff_requested_=true; return native_.request_cutoff(epoch);
    }
    [[nodiscard]] Status block_new_leases(std::uint64_t epoch) noexcept {
        if (!valid(epoch)) return Status::conflict;
        return issuer_.seal();
    }
    [[nodiscard]] Status request_audio_stop(std::uint64_t epoch) noexcept {
        if (!valid(epoch)) return Status::conflict;
        if (consent_bound_) authority_->revoke_bound();
        if (stopping_) return stop_status_;
        stopping_=true; // invalidate samples before any stop request
        if (audio_bound_ && issuer_.revoke(audio_handle_)!=Status::ok) fault_=true;
        stop_status_=native_.request_audio_stop(audio_); // capture_epoch=0 asks for absence proof
        if (stop_status_!=Status::ok) fault_=true;
        return stop_status_;
    }
    [[nodiscard]] Status verify_cutoff(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || !cutoff_requested_) return Status::conflict;
        return native_.verify_cutoff(epoch);
    }
    [[nodiscard]] Status verify_audio_stopped(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || !stopping_) return Status::conflict;
        if (auto s=native_.verify_audio_stopped(audio_);s!=Status::ok) return s;
        if (auto s=native_.verify_audio_released(audio_);s!=Status::ok) return s;
        if (audio_bound_) {
            const auto s=issuer_.release(audio_handle_,[this]() noexcept {
                if (auto proof=native_.verify_audio_stopped(audio_);proof!=Status::ok) return proof;
                return native_.verify_audio_released(audio_);
            });
            if (s!=Status::ok) return s;
            audio_bound_=false;
        }
        return Status::ok;
    }
    [[nodiscard]] Status verify_quiescent(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || fault_ || active_ || !issuer_.quiescent()) return Status::busy;
        return native_.verify_quiescent(epoch);
    }
    [[nodiscard]] Status enter_scope(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || !activated_ || opened_ || !proofs()) return Status::conflict;
        opened_=true; return Status::ok;
    }
    // Synchronous, bounded, non-reentrant worker chunk. No async start or
    // retained callback permitted. Reentrant entry/finish is rejected.
    template<class Work>
    [[nodiscard]] Status run_worker(std::uint64_t epoch,Work&& work) noexcept {
        static_assert(noexcept(work()));
        if (!valid(epoch) || !opened_ || finished_ || active_ || !proofs() || native_.verify_worker_idle(epoch)!=Status::ok) return Status::conflict;
        active_=true;
        const auto result=work();
        active_=false;
        if (result!=Status::ok || !proofs() || native_.verify_worker_idle(epoch)!=Status::ok) { fault_=true; return Status::driver_fault; }
        return Status::ok;
    }
    [[nodiscard]] Status finish_scope(std::uint64_t epoch) noexcept {
        if (!valid(epoch) || !opened_ || finished_ || active_ || !proofs()) return Status::conflict;
        if (auto s=native_.verify_worker_idle(epoch);s!=Status::ok) return s;
        finished_=true; return Status::ok;
    }
private:
    [[nodiscard]] bool valid(std::uint64_t e) const noexcept { return e && e==epoch_; }
    [[nodiscard]] bool proofs() noexcept {
        return verify_cutoff(epoch_)==Status::ok && verify_audio_stopped(epoch_)==Status::ok && verify_quiescent(epoch_)==Status::ok;
    }
    Issuer& issuer_; Native& native_;
    const std::uint64_t epoch_;
    AudioCaptureToken audio_;
    Handle audio_handle_{};
    std::uint64_t last_consent_{};
    Authority* authority_{};
    bool consent_bound_{};
    Status stop_status_{Status::invalid};
    bool activated_{},audio_bound_{},stopping_{},cutoff_requested_{},fault_{},opened_{},active_{},finished_{};
};

} // namespace luma::app
