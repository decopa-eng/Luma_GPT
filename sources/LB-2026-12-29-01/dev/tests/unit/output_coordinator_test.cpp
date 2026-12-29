#include "luma/render/output_coordinator.hpp"
#include "luma/simulator/virtual_led.hpp"
#include "luma/control/light_scene_owner.hpp"
#include <cstdio>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::simulator;
using namespace luma::control;
using Coordinator=OutputCoordinator<3,1>;

int main() {
    VirtualClock clock;
    VirtualLed<3> led(1,clock);
    Coordinator c(1,1,0);
    LightIntentOwner intent(1,255,{255,0,0});
    LightSceneOwner scene(intent);
    std::optional<TxToken> physical, mapped;
    unsigned sends=0;
    TxFault fault=TxFault::none;
    bool reject=false;
    auto send=[&](TxToken token,std::span<const DutyRgb8> codes) noexcept {
        ++sends;
        if(reject) return Status::busy;
        std::array<Rgb8,3> bytes{};
        for(std::size_t i=0;i<3;++i) bytes[i]={codes[i].r,codes[i].g,codes[i].b};
        auto tx=led.submit(bytes,10,100,fault);
        if(!tx.ok()) return tx.status();
        physical=*tx.get(); mapped=token; return Status::ok;
    };
    const auto now=[&]{return clock.monotonic_us();};
    auto advance=[&](std::uint64_t n){return clock.advance(n)==Status::ok;};
    auto on=[&]{const auto s=intent.snapshot().stamp;
        if(intent.apply({PowerIntent::on,{},{}},{s.epoch,s.off_fence,s.revision})!=Status::ok) return false;
        auto p=PreparedLightScene::prepare(intent.snapshot(),255);
        return p.ok() && scene.commit_at_boundary(*p.get())==Status::ok;};
    std::uint64_t generation=1, resource=1, expiry=1000000;
    auto live=[&]() -> std::optional<OutputAdmission> {auto s=scene.eligible_lit_scene();
        if(!s) return std::nullopt;
        return OutputAdmission{{s->request_stamp,s->applied_revision},generation,resource,expiry};};
    auto done=[&](TxToken token){if(mapped!=token || !advance(10) || led.poll(*physical)!=Status::ok) return Status::driver_fault;
        return c.complete({token,Status::ok},live(),now());};
    std::array model{PortBudget{3,1,255,255,255,303}};
    std::array<DutyRgb8,3> input{{{255,0,0},{255,0,0},{255,0,0}}};
    if(!on() || c.install_model(1,model,{0,303},now())!=Status::ok || !c.blackout_pending() ||
       c.arm(*live(),now())!=Status::conflict) return 1;
    auto boot=c.dispatch(live(),now(),100,send);
    if(!boot.ok() || done(*boot.get())!=Status::ok || c.blackout_pending() || c.armed() ||
       led.recorded_pixel(2)!=Rgb8{} || c.arm(*live(),now())!=Status::ok) return 2;
    auto tick1=c.poll(live(),now());
    if(!tick1.ok() || c.prepare(*tick1.get(),*live(),input,live(),now())!=Status::ok) return 3;
    auto wrong=*live(); ++wrong.model_generation;
    if(c.prepare(*tick1.get(),wrong,input,live(),now())!=Status::conflict) return 4;
    auto old=*live(); model[0].limit_uA=3;
    auto a1=c.dispatch(live(),now(),100,send);
    if(!a1.ok() || c.complete({*boot.get(),Status::ok},live(),now())!=Status::conflict || done(*a1.get())!=Status::ok || led.recorded_pixel(0)!=Rgb8{100,0,0} ||
       !c.last_outcome()->counted || c.stats().completed!=1) return 5;
    if(c.complete({*a1.get(),Status::ok},live(),now())!=Status::conflict) return 6;
    if(!advance(16667-now())) return 7;
    auto tick2=c.poll(live(),now());
    if(!tick2.ok() || c.prepare(*tick2.get(),old,input,live(),now())!=Status::ok) return 8;
    input.fill({0,255,0});
    if(c.prepare(*tick2.get(),old,input,live(),now())!=Status::ok) return 9;
    input.fill({255,0,0});
    auto a2=c.dispatch(live(),now(),100,send);
    if(!a2.ok() || done(*a2.get())!=Status::ok || led.recorded_pixel(1)!=Rgb8{0,100,0}) return 10;
    if(!advance(33434-now())) return 11;
    auto tick3=c.poll(live(),now());
    if(!tick3.ok() || c.prepare(*tick3.get(),old,input,live(),now())!=Status::ok) return 12;
    // Changed applied revision cannot send old READY data.
    auto p=PreparedLightScene::prepare(intent.snapshot(),200);
    if(!p.ok() || scene.commit_at_boundary(*p.get())!=Status::ok ||
       c.dispatch(live(),now(),100,send).status()!=Status::conflict || c.phase()!=TxPhase::free) return 13;
    if(c.prepare(*tick3.get(),*live(),input,live(),now())!=Status::ok) return 14;
    ++generation;
    if(c.install_model(generation,model,{0,3},now())!=Status::ok || !c.blackout_pending() ||
       c.phase()!=TxPhase::free || c.arm(*live(),now())!=Status::conflict) return 15;
    auto a3=c.dispatch(live(),now(),100,send);
    if(!a3.ok() || done(*a3.get())!=Status::ok || led.recorded_pixel(0)!=Rgb8{} || c.armed()) return 16;
    if(c.arm(*live(),now())!=Status::ok || !advance(50000-now())) return 17;
    auto tick4=c.poll(live(),now());
    if(!tick4.ok() || c.prepare(*tick4.get(),old,input,live(),now())!=Status::conflict ||
       c.prepare(*tick4.get(),*live(),input,live(),now())!=Status::ok) return 18;
    auto a4=c.dispatch(live(),now(),100,send);
    if(!a4.ok() || intent.protect_off()!=Status::ok) return 19;
    c.request_blackout(now());
    if(c.dispatch(live(),now(),100,send).status()!=Status::busy || !c.blackout_pending() || c.armed() ||
       done(*a4.get())!=Status::ok || c.last_outcome()->counted || !c.blackout_pending()) return 20;
    fault=TxFault::drop;
    auto black1=c.dispatch(live(),now(),100,send);
    if(!black1.ok() || !advance(100) || led.poll(*physical)!=Status::timeout || c.check_timeout(now())!=Status::timeout ||
       c.phase()!=TxPhase::quarantined || c.complete({*black1.get(),Status::ok},live(),now())!=Status::conflict ||
       c.dispatch(live(),now(),100,send).status()!=Status::busy || c.reclaim_after_quiescence(*a4.get())!=Status::conflict) return 21;
    if(led.stop_simulated_and_reclaim(*physical)!=Status::ok || c.reclaim_after_quiescence(*black1.get())!=Status::ok) return 22;
    fault=TxFault::none; auto black_retry=c.dispatch(live(),now(),100,send);
    if(!black_retry.ok() || done(*black_retry.get())!=Status::ok || c.blackout_pending() || c.armed() ||
       intent.clear_protection_after_local_recovery()!=Status::ok || live() || c.poll(live(),now()).status()!=Status::conflict) return 23;
    if(!on() || c.arm(*live(),now())!=Status::ok || !advance(66667-now())) return 24;
    auto tick5=c.poll(live(),now());
    if(!tick5.ok() || c.prepare(*tick5.get(),*live(),input,live(),now())!=Status::ok) return 25;
    ++resource;
    // Revocation cannot send the ready lit frame; reserved lane sends black.
    const auto before=sends;
    auto black2=c.dispatch(live(),now(),100,send);
    if(!black2.ok() || sends!=before+1 || done(*black2.get())!=Status::ok || !c.last_outcome()->blackout || c.armed()) return 26;
    if(c.arm(*live(),now())!=Status::ok || !advance(83334-now())) return 27;
    auto tick6=c.poll(live(),now());
    if(!tick6.ok() || c.prepare(*tick6.get(),*live(),input,live(),now())!=Status::ok) return 28;
    reject=true;
    if(c.dispatch(live(),now(),100,send).status()!=Status::driver_fault || c.phase()!=TxPhase::quarantined ||
       !c.blackout_pending() || c.armed() || !c.last_outcome()) return 29;
    // Simulated rejection is known to have no pending driver work here.
    if(led.phase()!=TxPhase::free || c.reclaim_after_quiescence(c.last_outcome()->token)!=Status::ok) return 30;
    reject=false; auto black_reject=c.dispatch(live(),now(),100,send);
    if(!black_reject.ok() || done(*black_reject.get())!=Status::ok || c.arm(*live(),now())!=Status::ok) return 31;
    ++generation; model[0].pixels=2;
    if(c.install_model(generation,model,{0,3},now())!=Status::invalid ||
       c.install_model(generation-1,model,{0,3},now())!=Status::conflict || !c.blackout_pending()) return 32;
    auto black3=c.dispatch(live(),now(),100,send);
    if(!black3.ok() || done(*black3.get())!=Status::ok || c.arm(*live(),now())!=Status::conflict) return 33;
    // Impossible idle budget rejects normal preparation and requests black.
    ++generation; model[0].pixels=3;
    if(c.install_model(generation,model,{0,2},now())!=Status::ok) return 34;
    auto black4=c.dispatch(live(),now(),100,send);
    if(!black4.ok() || done(*black4.get())!=Status::ok || c.arm(*live(),now())!=Status::ok || !advance(100000-now())) return 35;
    auto tick7=c.poll(live(),now());
    if(!tick7.ok() || c.prepare(*tick7.get(),*live(),input,live(),now())!=Status::resource_limit ||
       !c.blackout_pending() || c.phase()!=TxPhase::free) return 36;
    if(c.dispatch(live(),now()-1,100,send).status()!=Status::driver_fault ||
       c.dispatch(live(),now(),100,send).status()!=Status::driver_fault) return 37;
    // Independent deterministic adapter fixture: no driver or physical ACK.
    Coordinator d(2,2,0);
    OutputAdmission admission{{{2,1,1},1},1,1,1000000};
    const std::array m{PortBudget{3,1,255,255,255,303}};
    auto accept=[](TxToken,std::span<const DutyRgb8>) noexcept {return Status::ok;};
    if(d.install_model(1,m,{0,303},0)!=Status::ok) return 38;
    auto initial=d.dispatch(admission,0,100,accept);
    if(!initial.ok() || d.complete({*initial.get(),Status::ok},admission,1)!=Status::ok ||
       d.arm(admission,1)!=Status::ok || d.arm(admission,1)!=Status::conflict) return 39;
    auto t=d.poll(admission,1);
    if(!t.ok() || d.prepare(*t.get(),admission,input,admission,1)!=Status::ok ||
       d.dispatch(admission,t.get()->deadline_us,100,accept).status()!=Status::conflict ||
       d.stats().missed!=1 || d.phase()!=TxPhase::free) return 40;
    auto t2=d.poll(admission,16667);
    if(!t2.ok() || d.prepare(*t2.get(),admission,input,admission,16667)!=Status::ok) return 41;
    auto tx=d.dispatch(admission,16667,100,accept);
    if(!tx.ok() || d.install_model(2,m,{0,303},16668)!=Status::ok || d.phase()!=TxPhase::in_flight ||
       d.complete({*tx.get(),Status::ok},admission,16669)!=Status::ok || d.last_outcome()->counted || !d.blackout_pending()) return 42;
    admission.model_generation=2;
    auto off=d.dispatch(admission,16669,100,accept);
    if(!off.ok() || d.complete({*off.get(),Status::ok},admission,16769)!=Status::timeout ||
       d.phase()!=TxPhase::quarantined || !d.blackout_pending() || d.reclaim_after_quiescence(*off.get())!=Status::ok) return 43;
    auto retry=d.dispatch(admission,16769,100,accept);
    if(!retry.ok() || d.complete({*retry.get(),Status::ok},admission,16770)!=Status::ok || d.armed()) return 44;
    admission.expires_us=33435;
    if(d.arm(admission,16770)!=Status::ok) return 45;
    auto t3=d.poll(admission,33434);
    if(!t3.ok() || d.prepare(*t3.get(),admission,input,admission,33434)!=Status::ok) return 46;
    auto expiry_black=d.dispatch(admission,33435,100,accept);
    if(!expiry_black.ok() || !d.blackout_pending() || d.armed() ||
       d.complete({*expiry_black.get(),Status::ok},admission,33436)!=Status::ok || !d.last_outcome()->blackout) return 47;
    if(d.arm(admission,33436)!=Status::conflict) return 48;
    std::puts("output coordinator: 48 assertion groups PASS");
}
