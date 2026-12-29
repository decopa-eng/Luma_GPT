#pragma once

#include "luma/render/frame_pacer.hpp"
#include "luma/render/frame_slot.hpp"
#include "luma/render/power_governor.hpp"
#include "luma/render/audio_modulation.hpp"

namespace luma::render {

// Trusted owner snapshot, not an authentication or resource lease proof.
struct OutputAdmission {
    FrameSceneKey scene;
    std::uint64_t model_generation, resource_generation, expires_us;
    constexpr bool operator==(const OutputAdmission&) const noexcept = default;
};
struct OutputOutcome {
    contracts::TxToken token;
    bool blackout;
    contracts::Status status;
    bool counted;
};

// Single owner, fixed physical topology. Send callback MUST synchronously
// copy the immutable duty bytes, not retain the span, not reenter, and map
// this token to the real driver token. A failed send is conservatively
// quarantined. Completion/stop ACK must come from the trusted driver owner.
// No physical cutoff, authorization, or asynchronous DMA borrow here.
template<std::size_t Pixels, std::size_t Ports>
class OutputCoordinator final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    using Phase = contracts::TxPhase;
    using G = PowerGovernor<Pixels, Ports>;
public:
    OutputCoordinator(std::uint64_t epoch, std::uint32_t slot, std::uint64_t origin) noexcept
        : epoch_(epoch), last_now_(origin), pacer_(epoch, origin), lease_(epoch, slot) {}
    OutputCoordinator(const OutputCoordinator&) = delete;
    OutputCoordinator& operator=(const OutputCoordinator&) = delete;
    [[nodiscard]] Phase phase() const noexcept { return lease_.phase(); }
    [[nodiscard]] bool blackout_pending() const noexcept { return blackout_; }
    [[nodiscard]] bool armed() const noexcept { return armed_; }
    [[nodiscard]] PacingStats stats() const noexcept { return pacer_.stats(); }
    [[nodiscard]] std::optional<OutputOutcome> last_outcome() const noexcept { return last_; }

    // A newer model always revokes output permission, even if invalid.
    // Old/repeated generations cannot replace the installed model.
    [[nodiscard]] Status install_model(std::uint64_t generation, std::span<const PortBudget> ports,
                                       TotalBudget total, std::uint64_t now) noexcept {
        if (!time_ok(now)) return Status::driver_fault;
        if (generation == 0 || generation <= model_generation_) return Status::conflict;
        veto(now);
        model_generation_ = generation;
        model_valid_ = false;
        if (ports.empty() || ports.size() > Ports) return Status::invalid;
        std::size_t count = 0;
        for (const auto& p : ports) {
            if (p.pixels == 0 || p.pixels > Pixels-count || !p.idle_uA || !p.red_uA ||
                !p.green_uA || !p.blue_uA) return Status::invalid;
            count += p.pixels;
        }
        if (count != Pixels) return Status::invalid;
        for (std::size_t i=0;i<ports.size();++i) model_[i]=ports[i];
        port_count_=ports.size(); total_=total; model_valid_=true;
        return Status::ok;
    }
    // Explicit trusted ON/recovery authorization, never automatic on ACK.
    [[nodiscard]] Status arm(OutputAdmission live, std::uint64_t now) noexcept {
        if (!time_ok(now)) return Status::driver_fault;
        if (armed_ || blackout_ || phase()!=Phase::free || !valid(live,now)) return Status::conflict;
        arm_stamp_=live; armed_=true;
        return Status::ok;
    }
    void request_blackout(std::uint64_t now) noexcept {
        if (time_ok(now)) veto(now);
    }
    [[nodiscard]] contracts::Result<FrameTicket> poll(std::optional<OutputAdmission> live,
                                                       std::uint64_t now) noexcept {
        using R=contracts::Result<FrameTicket>;
        if (!time_ok(now)) return R::failure(Status::driver_fault);
        if (!sync(live,now)) return R::failure(Status::conflict);
        auto t=pacer_.poll(now);
        if (!t.ok()) {
            if (t.status()!=Status::busy) veto(now);
            return R::failure(t.status());
        }
        discard_ready();
        opportunity_=*t.get();
        return R::success(FrameTicket{*t.get()});
    }
    [[nodiscard]] Status prepare(FrameTicket ticket, OutputAdmission source,
            std::span<const DutyRgb8> codes, std::optional<OutputAdmission> live, std::uint64_t now) noexcept {
        return prepare_generated(ticket,source,live,now,[&](std::span<DutyRgb8> out) noexcept {
            for (std::size_t i=0;i<Pixels;++i) out[i]=codes[i];
            return Status::ok;
        },codes.size());
    }
    // Trusted synchronous generator; span is valid only during this call.
    // Neither a network caller nor an asynchronous renderer may retain it.
    template<class Fill>
    [[nodiscard]] Status prepare_generated(FrameTicket ticket,OutputAdmission source,
            std::optional<OutputAdmission> live,std::uint64_t now,Fill&& fill,std::size_t count=Pixels) noexcept {
        static_assert(noexcept(fill(std::span<DutyRgb8>{})));
        if (!time_ok(now)) return Status::driver_fault;
        if (!sync(live,now) || source!=*live || !pacer_.eligible(ticket,now)) return Status::conflict;
        if (phase()==Phase::in_flight || phase()==Phase::quarantined) return Status::busy;
        if (count!=Pixels) return Status::invalid;
        discard_ready();
        auto t=lease_.begin_fill();
        if (!t.ok()) { veto(now); return t.status(); }
        const auto token=*t.get();
        // Clear the existing slot so a short/failed generator cannot leak
        // pixels from a previous scene. No extra framebuffer.
        (void)G::blackout_codes(data_);
        if (auto r=fill(std::span<DutyRgb8>(data_));r!=Status::ok) {
            (void)lease_.abort_fill(token);settle(now,Status::conflict);return r;
        }
        auto limited=G::limit(data_,model_span(),total_);
        if (!limited.ok()) {
            (void)lease_.abort_fill(token); veto(now); return limited.status();
        }
        active_=Active{token,false,source,ticket};
        return lease_.ready(token);
    }
    // Blackout has priority and does not require an eligible scene, model,
    // resource generation or pacing ticket. The same physical port must be
    // free; if not, independent hardware protection is still required.
    template<class Send>
    [[nodiscard]] contracts::Result<Token> dispatch(std::optional<OutputAdmission> live,
            std::uint64_t now, std::uint64_t timeout_us, Send&& send) noexcept {
        return dispatch_with(live,now,timeout_us,
            [](OutputAdmission,FrameTicket,std::uint64_t) noexcept {
                return contracts::Result<AudioModulation>::success(AudioModulation{});
            },[]() noexcept {return true;},static_cast<Send&&>(send));
    }
    // Apply attenuation only at dispatch, never queue an audio-modulated READY
    // frame. The trusted app rechecks live authorization immediately before
    // submitting and again at its native-start boundary. No new pixel buffer.
    template<class Select,class Verify,class Send>
    [[nodiscard]] contracts::Result<Token> dispatch_with(std::optional<OutputAdmission> live,
            std::uint64_t now,std::uint64_t timeout_us,Select&& select,Verify&& verify,Send&& send) noexcept {
        using R=contracts::Result<Token>;
        static_assert(noexcept(select(OutputAdmission{},FrameTicket{},now)) && noexcept(verify()));
        static_assert(noexcept(send(Token{},std::span<const DutyRgb8>{})));
        if (!time_ok(now)) return R::failure(Status::driver_fault);
        (void)sync(live,now);
        if (phase()==Phase::in_flight || phase()==Phase::quarantined) return R::failure(Status::busy);
        std::uint64_t deadline{};
        if (!timeout_us || !contracts::checked_add(now,timeout_us,deadline)) {
            veto(now); return R::failure(Status::invalid);
        }
        if (blackout_) {
            discard_ready();
            auto t=lease_.begin_fill();
            if (!t.ok()) return R::failure(t.status());
            (void)G::blackout_codes(data_);
            active_=Active{*t.get(),true,{},{}};
            if (lease_.ready(*t.get())!=Status::ok) return R::failure(Status::driver_fault);
        } else {
            if (phase()!=Phase::ready || !active_) return R::failure(Status::busy);
            if (active_->admission!=*live) { discard_ready(); return R::failure(Status::conflict); }
            if (!pacer_.eligible(active_->ticket,now)) {
                discard_ready(); settle(now,Status::timeout); return R::failure(Status::conflict);
            }
            auto m=select(*live,active_->ticket,now);
            if (!m.ok() || !verify()) { discard_ready(); settle(now,Status::conflict); return R::failure(Status::conflict); }
            if (m.get()->active) for (auto& p:data_) p=modulate(p,*m.get());
            auto e=G::estimate(data_,model_span(),total_);
            if (!e.ok() || !e.get()->within_limits) { veto(now); return R::failure(Status::resource_limit); }
            if (!verify()) { discard_ready(); settle(now,Status::conflict); return R::failure(Status::conflict); }
        }
        const auto token=active_->token;
        if (lease_.submit(token)!=Status::ok) return R::failure(Status::driver_fault);
        driver_deadline_=deadline;
        if (send(token,std::span<const DutyRgb8>(data_))!=Status::ok) {
            (void)lease_.complete({token,Status::driver_fault});
            last_=OutputOutcome{token,active_->blackout,Status::driver_fault,false};
            veto(now); return R::failure(Status::driver_fault);
        }
        return R::success(Token{token});
    }
    [[nodiscard]] Status complete(contracts::DriverCompletion event, std::optional<OutputAdmission> live,
                                  std::uint64_t now) noexcept {
        if (!time_ok(now)) return Status::driver_fault;
        (void)sync(live,now);
        if (!active_ || active_->token!=event.token || phase()!=Phase::in_flight) return Status::conflict;
        if (now>=driver_deadline_) return expire(event.token,now);
        const auto record=*active_;
        const auto status=lease_.complete(event);
        bool counted=false;
        if (status==Status::ok) {
            active_.reset();
            if (record.blackout) blackout_=false;
            else if (armed_ && live && record.admission==*live && pacer_.eligible(record.ticket,now)) {
                counted=pacer_.finish(record.ticket,now,Status::ok)==Status::ok;
                opportunity_.reset();
            } else if (opportunity_ && *opportunity_==record.ticket) settle(now,Status::conflict);
        } else veto(now);
        last_=OutputOutcome{event.token,record.blackout,status,counted};
        return status;
    }
    [[nodiscard]] Status check_timeout(std::uint64_t now) noexcept {
        if (!time_ok(now)) return Status::driver_fault;
        if (phase()!=Phase::in_flight || now<driver_deadline_) return Status::busy;
        return expire(active_->token,now);
    }
    // Only a verified external stop ACK, not timeout or late completion.
    [[nodiscard]] Status reclaim_after_quiescence(Token token) noexcept {
        const auto status=lease_.reclaim_after_quiescence(token);
        if (status==Status::ok) active_.reset();
        return status;
    }
private:
    struct Active { Token token; bool blackout; OutputAdmission admission; FrameTicket ticket; };
    [[nodiscard]] std::span<const PortBudget> model_span() const noexcept {
        return std::span<const PortBudget>(model_).first(port_count_);
    }
    [[nodiscard]] bool valid(OutputAdmission a,std::uint64_t now) const noexcept {
        return model_valid_ && epoch_!=0 && a.scene.request.epoch==epoch_ && a.scene.applied_revision!=0 &&
            a.model_generation==model_generation_ && a.resource_generation!=0 && now<a.expires_us;
    }
    [[nodiscard]] bool sync(std::optional<OutputAdmission> live,std::uint64_t now) noexcept {
        if (!armed_) return false;
        if (!live || !valid(*live,now) || live->scene.request.off_fence!=arm_stamp_.scene.request.off_fence ||
            live->resource_generation!=arm_stamp_.resource_generation) { veto(now); return false; }
        return true;
    }
    void discard_ready() noexcept {
        if (phase()==Phase::ready && active_ && lease_.discard_ready(active_->token)==Status::ok) active_.reset();
    }
    void settle(std::uint64_t now,Status status) noexcept {
        if (opportunity_) { (void)pacer_.finish(*opportunity_,now,status); opportunity_.reset(); }
    }
    void veto(std::uint64_t now) noexcept {
        armed_=false; blackout_=true; discard_ready(); settle(now,Status::conflict);
    }
    [[nodiscard]] bool time_ok(std::uint64_t now) noexcept {
        if (clock_fault_) return false;
        if (epoch_==0 || now<last_now_) {
            clock_fault_=true; veto(last_now_);
            if (phase()==Phase::in_flight) {
                (void)lease_.timeout(active_->token);
                last_=OutputOutcome{active_->token,active_->blackout,Status::driver_fault,false};
            }
            return false;
        }
        last_now_=now; return true;
    }
    [[nodiscard]] Status expire(Token token,std::uint64_t now) noexcept {
        if (lease_.timeout(token)!=Status::ok) return Status::conflict;
        last_=OutputOutcome{token,active_->blackout,Status::timeout,false};
        veto(now); return Status::timeout;
    }
    const std::uint64_t epoch_;
    std::uint64_t last_now_, model_generation_{}, driver_deadline_{};
    FramePacer pacer_;
    contracts::TxLease<> lease_;
    std::array<DutyRgb8,Pixels> data_{};
    std::array<PortBudget,Ports> model_{};
    std::size_t port_count_{};
    TotalBudget total_{};
    OutputAdmission arm_stamp_{};
    std::optional<FrameTicket> opportunity_;
    std::optional<Active> active_;
    std::optional<OutputOutcome> last_;
    bool model_valid_{}, armed_{}, blackout_{true}, clock_fault_{};
};

} // namespace luma::render
