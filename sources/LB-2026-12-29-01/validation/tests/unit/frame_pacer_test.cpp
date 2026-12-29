#include "luma/render/frame_pacer.hpp"
#include "luma/render/frame_slot.hpp"
#include "luma/render/power_governor.hpp"
#include "luma/control/light_scene_owner.hpp"
#include "luma/effects/basic_effects.hpp"
#include "luma/simulator/virtual_led.hpp"
#include <cstdio>
#include <limits>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::control;
using namespace luma::domain;
using namespace luma::effects;
using namespace luma::simulator;

int main() {
    FramePacer invalid(0,0);
    if (invalid.poll(0).status()!=Status::invalid || !invalid.stats().faulted) return 1;
    FramePacer p(1,100);
    auto first=p.poll(100);
    if (!first.ok() || *first.get()!=FrameTicket{1,0,100,16767} || p.poll(101).status()!=Status::busy) return 2;
    if (p.finish(*first.get(),16766,Status::ok)!=Status::ok || p.stats().completed!=1 || p.stats().missed) return 3;
    auto next=p.poll(16767);
    if (!next.ok() || next.get()->index!=1 || next.get()->deadline_us!=33434) return 4;
    if (p.finish(*next.get(),33434,Status::ok)!=Status::timeout || p.stats().completed!=1 || p.stats().missed!=1) return 5;
    auto late=p.poll(100100);
    if (!late.ok() || late.get()->index!=6 || p.stats().opportunities!=7 || p.stats().missed!=5 || !p.stats().pending) return 6;
    auto latest=p.poll(116767);
    if (!latest.ok() || latest.get()->index!=7 || p.stats().missed!=6 || p.eligible(*late.get(),116767) ||
        p.finish(*late.get(),116767,Status::ok)!=Status::conflict) return 7;
    auto wrong=*latest.get(); wrong.epoch=2;
    if (p.finish(wrong,116767,Status::ok)!=Status::conflict || p.finish(*latest.get(),116767,Status::busy)!=Status::invalid ||
        !p.eligible(*latest.get(),116767)) return 8;
    if (p.finish(*latest.get(),116768,Status::driver_fault)!=Status::driver_fault || p.stats().missed!=7 || p.stats().pending) return 9;
    if (p.poll(116767).status()!=Status::invalid || !p.stats().faulted || p.poll(200000).status()!=Status::driver_fault) return 10;
    // One synthetic 24-hour timeline, not a real-time soak. Independent
    // rational oracle stays within uint64_t for this specific test range.
    FramePacer day(2,0);
    constexpr std::uint64_t ticks=24U*60U*60U*60U;
    for (std::uint64_t i=0;i<ticks;++i) {
        const auto t=(i*1000000U+59U)/60U;
        auto r=day.poll(t);
        if (!r.ok() || r.get()->index!=i || r.get()->start_us!=t ||
            r.get()->deadline_us!=((i+1U)*1000000U+59U)/60U ||
            day.finish(*r.get(),t,Status::ok)!=Status::ok) return 11;
    }
    if (day.stats().opportunities!=ticks || day.stats().completed!=ticks || day.stats().missed) return 12;
    constexpr auto max=std::numeric_limits<std::uint64_t>::max();
    FramePacer end(3,max-16667);
    auto last=end.poll(max-16667);
    if (!last.ok() || last.get()->deadline_us!=max || end.finish(*last.get(),max-1,Status::ok)!=Status::ok ||
        end.poll(max).status()!=Status::resource_limit || !end.stats().faulted) return 13;
    FramePacer jump(4,0);
    auto huge=jump.poll(max-1000000U);
    if (!huge.ok() || huge.get()->start_us>max-1000000U || huge.get()->deadline_us<=max-1000000U ||
        jump.stats().opportunities!=huge.get()->index+1 || jump.stats().missed!=huge.get()->index) return 14;

    // Host composition fixture, not a production gateway or output owner.
    // Distinct frame and simulated driver tokens are correlated by this test.
    VirtualClock clock;
    FramePacer pacing(5,0);
    LightIntentOwner intent(5,255,{255,0,0});
    LightSceneOwner scene(intent);
    FrameSlot<3> slot(5,1);
    VirtualLed<3> led(5,clock);
    auto stamp=intent.snapshot().stamp;
    if (intent.apply({PowerIntent::on,{},{}},{stamp.epoch,stamp.off_fence,stamp.revision})!=Status::ok) return 15;
    auto prepared=PreparedLightScene::prepare(intent.snapshot(),255);
    if (!prepared.ok() || scene.commit_at_boundary(*prepared.get())!=Status::ok) return 16;
    auto live=[&]() -> std::optional<FrameSceneKey> {
        auto s=scene.eligible_lit_scene();
        if (!s) return std::nullopt;
        return FrameSceneKey{s->request_stamp,s->applied_revision};
    };
    auto mapping=StripMapping::create(Geometry::strip,3,0,3,1,false,false);
    auto effect=PreparedBasicEffect::prepare("candidate-solid",1,*mapping.get(),LinearRgb16{65535,0,0});
    std::array<LinearRgb16,3> linear{};
    std::array<DutyRgb8,3> duty{};
    std::array<Rgb8,3> bytes{};
    const std::array model{PortBudget{3,1,255,255,255,303}};
    using G=PowerGovernor<3,1>;
    if (!effect.ok() || effect.get()->render(linear)!=Status::ok) return 17;
    for (std::size_t i=0;i<3;++i) duty[i]={quantize_linear(linear[i].r),0,0};
    if (!G::limit(duty,model,{0,303}).ok() || duty[0].r!=100) return 18;
    for (std::size_t i=0;i<3;++i) bytes[i]={duty[i].r,duty[i].g,duty[i].b};
    auto t=pacing.poll(clock.monotonic_us());
    auto f=slot.prepare(*live(),bytes);
    if (!t.ok() || !f.ok() || !pacing.eligible(*t.get(),clock.monotonic_us())) return 19;
    // Ready work must be discarded on superseded ticket; actual TX is never
    // reclaimed by the pacer. Model provenance is external to this fixture.
    if (clock.advance(16667)!=Status::ok) return 20;
    auto current=pacing.poll(clock.monotonic_us());
    if (!current.ok() || pacing.eligible(*t.get(),clock.monotonic_us()) || slot.discard_ready(*f.get())!=Status::ok) return 21;
    auto fresh=slot.prepare(*live(),bytes);
    if (!fresh.ok() || slot.copy_ready(*fresh.get(),live(),bytes)!=Status::ok ||
        slot.submit(*fresh.get(),live())!=Status::ok) return 22;
    auto tx=led.submit(bytes,1000,2000,TxFault::none);
    if (!tx.ok() || intent.protect_off()!=Status::ok || live() ||
        clock.advance(1000)!=Status::ok || led.poll(*tx.get())!=Status::ok ||
        slot.complete({*fresh.get(),Status::ok})!=Status::ok || slot.completed_for(live()) ||
        pacing.finish(*current.get(),clock.monotonic_us(),Status::conflict)!=Status::conflict) return 23;
    // Blackout is separate from normal scene eligibility and pacing. It can
    // only submit after the simulated driver is free. No optical assertion.
    if (G::blackout_codes(duty)!=Status::ok) return 24;
    for (std::size_t i=0;i<3;++i) bytes[i]={duty[i].r,duty[i].g,duty[i].b};
    auto black=led.submit(bytes,100,200,TxFault::drop);
    if (!black.ok() || clock.advance(200)!=Status::ok || led.poll(*black.get())!=Status::timeout ||
        led.submit(bytes,100,200,TxFault::none).status()!=Status::busy ||
        led.stop_simulated_and_reclaim(*black.get())!=Status::ok) return 25;
    auto retry=led.submit(bytes,100,200,TxFault::none);
    if (!retry.ok() || clock.advance(100)!=Status::ok || led.poll(*retry.get())!=Status::ok ||
        led.recorded_pixel(0)!=Rgb8{} || led.recorded_pixel(2)!=Rgb8{} || live() ||
        pacing.stats().missed!=2 || pacing.stats().completed!=0) return 26;
    // Recovery never turns on by itself; a new explicit intent and fresh
    // frame are needed before the next correlated completion can count.
    if (intent.clear_protection_after_local_recovery()!=Status::ok || live() ||
        intent.snapshot().requested_on) return 27;
    stamp=intent.snapshot().stamp;
    if (intent.apply({PowerIntent::on,{},{}},{stamp.epoch,stamp.off_fence,stamp.revision})!=Status::ok) return 28;
    auto restored=PreparedLightScene::prepare(intent.snapshot(),255);
    if (!restored.ok() || scene.commit_at_boundary(*restored.get())!=Status::ok || !live() ||
        clock.advance(33434-clock.monotonic_us())!=Status::ok) return 29;
    auto opportunity=pacing.poll(clock.monotonic_us());
    if (!opportunity.ok() || !pacing.eligible(*opportunity.get(),clock.monotonic_us()) ||
        pacing.eligible(*opportunity.get(),opportunity.get()->deadline_us)) return 30;
    // Failed new power admission leaves the previous codes unchanged, but
    // the fixture must not submit those codes. The normal attempt is missed.
    duty.fill({100,0,0});
    if (G::limit(duty,model,{0,2}).status()!=Status::resource_limit ||
        duty[0]!=DutyRgb8{100,0,0} ||
        pacing.finish(*opportunity.get(),clock.monotonic_us(),Status::resource_limit)!=Status::resource_limit ||
        led.last_success()!=*retry.get()) return 31;
    if (clock.advance(16666)!=Status::ok) return 32;
    auto final=pacing.poll(clock.monotonic_us());
    if (!final.ok() || !G::limit(duty,model,{0,303}).ok()) return 33;
    for (std::size_t i=0;i<3;++i) bytes[i]={duty[i].r,duty[i].g,duty[i].b};
    auto ready=slot.prepare(*live(),bytes);
    if (!ready.ok() || !pacing.eligible(*final.get(),clock.monotonic_us()) ||
        slot.copy_ready(*ready.get(),live(),bytes)!=Status::ok || slot.submit(*ready.get(),live())!=Status::ok) return 34;
    auto sent=led.submit(bytes,100,200,TxFault::none);
    if (!sent.ok() || clock.advance(100)!=Status::ok || led.poll(*sent.get())!=Status::ok ||
        slot.complete({*ready.get(),Status::ok})!=Status::ok || !slot.completed_for(live()) ||
        pacing.finish(*final.get(),clock.monotonic_us(),Status::ok)!=Status::ok ||
        pacing.finish(*final.get(),clock.monotonic_us(),Status::ok)!=Status::conflict ||
        pacing.stats().opportunities!=4 || pacing.stats().completed!=1 || pacing.stats().missed!=3) return 35;
    std::puts("frame pacer: 5184000 synthetic ticks and 33 further assertion groups PASS");
    return 0;
}
