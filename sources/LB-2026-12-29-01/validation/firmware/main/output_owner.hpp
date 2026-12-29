#pragma once

#include "luma/platform/native_output_inbox.hpp"
#include "luma/platform/output_wire_driver.hpp"
#include "luma/render/output_coordinator.hpp"

namespace luma::app {

// Private application composition. One owner task; publish is the sole
// producer entry point. Port outlives this object, is bounded/non-reentrant,
// and supplies trusted monotonic time, resource generation and native proofs.
// Never destroy until close proves callback deregistration AND TX quiescence.
// A terminal/poisoned owner cannot be rearmed; independent cutoff remains mandatory.
template<std::size_t Pixels, std::size_t Ports, std::uint16_t Chunk,
         std::uint32_t Capacity, std::uint32_t Budget, class Port>
requires (Budget > 0 && Budget <= Capacity)
class OutputOwner final {
    using Status=contracts::Status;
    using Token=contracts::TxToken;
    using Phase=contracts::TxPhase;
    using Live=std::optional<render::OutputAdmission>;
    using Driver=platform::OutputWireDriver<Pixels,Chunk,Port>;
    using R=contracts::Result<Token>;
public:
    OutputOwner(Port& port,std::uint64_t epoch,std::uint32_t upstream,std::uint32_t wire,
                std::uint32_t native,std::uint64_t origin,std::uint32_t hz,
                std::uint64_t generation,std::size_t reserved) noexcept
        : port_(port), coordinator_(epoch,upstream,origin),
          driver_(port,epoch,upstream,wire,native,hz,Driver::storage_bytes()),
          idle_token_{epoch,upstream,1}, generation_(generation), reserved_(reserved) {
        static_assert(noexcept(port.now_us()) && noexcept(port.resource_generation()) &&
                      noexcept(port.request_detach(epoch)) && noexcept(port.verify_detached(epoch)));
    }
    OutputOwner(const OutputOwner&)=delete;
    OutputOwner& operator=(const OutputOwner&)=delete;
    static constexpr std::uint32_t pixel_capacity() noexcept {static_assert(Pixels>0 && Pixels<=UINT32_MAX);return static_cast<std::uint32_t>(Pixels);}
    static constexpr std::size_t storage_bytes() noexcept { return sizeof(OutputOwner); }
    [[nodiscard]] bool matches(const Port& port,std::uint64_t epoch,std::uint64_t generation) const noexcept {
        return &port_==&port && idle_token_.epoch==epoch && generation_==generation;
    }
    [[nodiscard]] auto tokens() const noexcept { return driver_.tokens(); }
    [[nodiscard]] Phase phase() const noexcept { return coordinator_.phase(); }
    [[nodiscard]] Phase driver_phase() const noexcept { return driver_.phase(); }
    [[nodiscard]] bool terminal() const noexcept { return terminal_; }
    [[nodiscard]] bool armed() const noexcept { return coordinator_.armed(); }
    [[nodiscard]] bool blackout_pending() const noexcept { return coordinator_.blackout_pending(); }
    [[nodiscard]] auto last_outcome() const noexcept { return coordinator_.last_outcome(); }
    [[nodiscard]] auto stop_request_status() const noexcept { return driver_.stop_request_status(); }
    // Producer must stop invoking this entry point before verified detach.
    [[nodiscard]] Status publish(platform::NativeOutputEvent e) noexcept { return inbox_.publish(e); }
    [[nodiscard]] Status install_model(std::uint64_t g,std::span<const render::PortBudget> p,
                                      render::TotalBudget t) noexcept {
        if (auto s=health();s!=Status::ok) return s;
        return coordinator_.install_model(g,p,t,now_);
    }
    [[nodiscard]] Status arm(render::OutputAdmission a) noexcept {
        if (auto s=health();s!=Status::ok) return s;
        if (a.resource_generation!=generation_) return Status::conflict;
        return coordinator_.arm(a,now_);
    }
    void request_blackout() noexcept { coordinator_.request_blackout(port_.now_us()); (void)health(); }
    [[nodiscard]] auto poll(Live live) noexcept {
        using T=contracts::Result<render::FrameTicket>;
        if (auto s=health();s!=Status::ok) return T::failure(s);
        return coordinator_.poll(bound(live),now_);
    }
    [[nodiscard]] Status prepare(render::FrameTicket t,render::OutputAdmission source,
                                 std::span<const contracts::FinalRgb8> codes,Live live) noexcept {
        if (auto s=health();s!=Status::ok) return s;
        return coordinator_.prepare(t,source,codes,bound(live),now_);
    }
    template<class Fill>
    [[nodiscard]] Status prepare_generated(render::FrameTicket t,render::OutputAdmission source,Live live,Fill&& fill) noexcept {
        if (auto s=health();s!=Status::ok) return s;
        return coordinator_.prepare_generated(t,source,bound(live),now_,static_cast<Fill&&>(fill));
    }
    [[nodiscard]] auto pacing_stats() const noexcept {return coordinator_.stats();}
    [[nodiscard]] R dispatch(Live live,std::uint64_t timeout) noexcept {
        return dispatch_with(live,timeout,[](render::OutputAdmission,render::FrameTicket,std::uint64_t) noexcept {
            return contracts::Result<render::AudioModulation>::success(render::AudioModulation{});
        },[]() noexcept {return true;});
    }
    template<class Consumer,class Allowed>
    [[nodiscard]] R dispatch_modulated(Live live,std::uint64_t timeout,Consumer& consumer,bool consent,Allowed&& allowed) noexcept {
        static_assert(noexcept(allowed()));
        if (!consent) consumer.withdraw_consent();
        std::optional<typename Consumer::Decision> decision;
        std::uint64_t frame_deadline{};
        auto select=[&](render::OutputAdmission a,render::FrameTicket ticket,std::uint64_t now) noexcept {
            using M=contracts::Result<render::AudioModulation>;
            auto d=consumer.select(a,armed(),consent,now);
            if (!d.ok()) return M::failure(d.status());
            decision=*d.get(); frame_deadline=ticket.deadline_us;
            return M::success(render::AudioModulation{decision->modulation});
        };
        auto verify=[&]() noexcept {
            if (!decision) return true; // blackout never depends on microphone
            if (!allowed()) return false;
            const auto current=port_.now_us();
            return current<frame_deadline && consumer.verify(*decision,bound(live),armed(),consent,current);
        };
        return dispatch_with(live,timeout,select,verify);
    }
private:
    template<class Select,class Verify>
    [[nodiscard]] R dispatch_with(Live live,std::uint64_t timeout,Select&& select,Verify&& verify) noexcept {
        if (auto s=health();s!=Status::ok) return R::failure(s);
        if (auto s=driver_.preflight();s!=Status::ok) return R::failure(s);
        auto r=coordinator_.dispatch_with(bound(live),now_,timeout,static_cast<Select&&>(select),verify,
            [this,&verify](Token t,std::span<const contracts::FinalRgb8> c) noexcept {
                if (!verify()) return driver_.start(t,c,false);
                return driver_.start(t,c,!inbox_.lost() && port_.resource_generation()==generation_);
            });
        if (!r.ok()) {
            synchronize();
            if (phase()==Phase::quarantined && !driver_.tokens()) trip();
            (void)health();
            return R::failure(r.status());
        }
        if (!driver_.tokens() || driver_.tokens()->upstream!=*r.get()) { trip(); return R::failure(Status::driver_fault); }
        if (auto s=health();s!=Status::ok) return R::failure(s);
        return R::success(Token{driver_.tokens()->native});
    }
public:
    // At most Budget dequeues including stale notices. Sample clock/loss
    // before each action and after the loop. Idle service still detects loss.
    [[nodiscard]] Status service(Live live) noexcept {
        for (std::uint32_t i=0;i<Budget;++i) {
            if (auto s=health();s!=Status::ok) return s;
            const auto active=driver_.tokens();
            auto e=inbox_.take_for(active?active->native:idle_token_);
            if (e.status()==Status::busy) break;
            if (e.status()==Status::conflict) continue;
            if (!e.ok()) { trip(); return e.status(); }
            if (!active) continue; // Never act on idle notices.
            if (auto s=health();s!=Status::ok) return s;
            const auto n=e.get()->token;
            switch(e.get()->kind) {
            case platform::NativeEventKind::refill:
                if (driver_.refill(n,e.get()->capacity)!=Status::ok) { fault(); return Status::driver_fault; }
                break;
            case platform::NativeEventKind::completion:
                if (driver_.verify_completion(n,Status::ok)!=Status::ok) { fault(); return Status::driver_fault; }
                if (auto s=health();s!=Status::ok) return s;
                if (coordinator_.complete({active->upstream,Status::ok},bound(live),now_)!=Status::ok) {
                    synchronize(); return Status::driver_fault;
                }
                if (driver_.finish(n)!=Status::ok) { trip(); return Status::driver_fault; }
                break;
            case platform::NativeEventKind::fault: fault(); return Status::driver_fault;
            case platform::NativeEventKind::stop_notice: break; // No proof or reclaim.
            }
        }
        return health();
    }
    // Independent port observation, works even when inbox is poisoned.
    [[nodiscard]] Status reclaim_after_stop() noexcept {
        synchronize();
        const auto a=driver_.tokens();
        if (!a || phase()!=Phase::quarantined || driver_phase()!=Phase::quarantined) return Status::conflict;
        if (auto s=driver_.reclaim_after_stop(a->native);s!=Status::ok) return s;
        if (coordinator_.reclaim_after_quiescence(a->upstream)!=Status::ok) { trip(); return Status::driver_fault; }
        return Status::ok;
    }
    // One-way shutdown. A request is not a proof. No reset/reopen operation.
    // Independent electrical safe-state authorization is outside this class.
    [[nodiscard]] Status close() noexcept {
        trip();
        if (phase()!=Phase::free || driver_phase()!=Phase::free) return Status::busy;
        if (!detach_requested_) { detach_requested_=true; (void)port_.request_detach(idle_token_.epoch); }
        return port_.verify_detached(idle_token_.epoch)==Status::ok?Status::ok:Status::busy;
    }
private:
    [[nodiscard]] Live bound(Live a) const noexcept {
        return a && a->resource_generation==generation_?a:std::nullopt;
    }
    void synchronize() noexcept {
        const auto a=driver_.tokens();
        if (a && phase()==Phase::quarantined && driver_phase()==Phase::in_flight) (void)driver_.quarantine(a->native);
        if (a && driver_phase()==Phase::quarantined && phase()==Phase::in_flight)
            (void)coordinator_.complete({a->upstream,Status::driver_fault},std::nullopt,port_.now_us());
    }
    void fault() noexcept {
        if (auto a=driver_.tokens();a && driver_phase()==Phase::in_flight) (void)driver_.quarantine(a->native);
        synchronize(); coordinator_.request_blackout(port_.now_us()); synchronize();
    }
    void trip() noexcept { terminal_=true; fault(); }
    [[nodiscard]] Status health() noexcept {
        if (inbox_.lost() || !generation_ || reserved_<storage_bytes() ||
            port_.resource_generation()!=generation_ || !port_.resources_ready()) { trip(); return Status::resource_limit; }
        if (terminal_) return Status::driver_fault;
        now_=port_.now_us();
        const auto s=coordinator_.check_timeout(now_); synchronize();
        if (s==Status::driver_fault) { trip(); return s; }
        if (s!=Status::busy) return s;
        if (phase()==Phase::quarantined || driver_phase()==Phase::quarantined) return Status::driver_fault;
        return Status::ok;
    }
    Port& port_;
    render::OutputCoordinator<Pixels,Ports> coordinator_;
    Driver driver_;
    platform::NativeOutputInbox<Capacity,Chunk> inbox_;
    const Token idle_token_;
    const std::uint64_t generation_;
    const std::size_t reserved_;
    std::uint64_t now_{};
    bool terminal_{},detach_requested_{};
};

} // namespace luma::app
