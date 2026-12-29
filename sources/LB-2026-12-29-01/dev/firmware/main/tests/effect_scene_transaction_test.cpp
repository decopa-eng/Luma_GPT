#include "runtime_root.hpp"
#include "local_consent_fixture.hpp"
#include <thread>
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::platform;
using namespace luma::render;
using namespace luma::resources;
#define CHECK(c,n) do { if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;} } while(false)
constexpr auto ok=Status::ok;
using Ingress=AudioIngress<2>;
struct Native {
    Ingress* context{};
    AudioCaptureToken current{};
    bool fail{},absence{};
    void (*during_start)(void*) noexcept {}; void* arg{};
    AudioCaptureToken stop{};
    unsigned starts{},stops{};
    bool stopped{},released{},readers_detached{},cutoff{},quiet{};
    unsigned quiet_calls{},quiet_fail_at{};
    Status start_audio(AudioCaptureToken t,Ingress& i) noexcept {
        current=t;context=&i;++starts;stopped=released=readers_detached=false;
        if (during_start) during_start(arg);
        return fail?Status::driver_fault:ok;
    }
    Status request_audio_stop(AudioCaptureToken t) noexcept {stop=t;++stops;return ok;}
    Status verify_audio_stopped(AudioCaptureToken t) noexcept {return t==stop&&stopped?ok:Status::busy;}
    Status verify_audio_released(AudioCaptureToken t) noexcept {return t==stop&&released?ok:Status::busy;}
    Status verify_audio_readers_detached(AudioCaptureToken t) noexcept {
        if(t!=stop || !readers_detached) return Status::busy;
        context=nullptr;return ok;
    }
    Status verify_audio_unbound(ReservationHandle,AudioCaptureToken t) noexcept {
        return absence && t!=current?ok:Status::busy;
    }
    Status request_cutoff(std::uint64_t) noexcept {cutoff=true;return ok;}
    Status verify_cutoff(std::uint64_t) noexcept {return cutoff?ok:Status::busy;}
    Status verify_quiescent(std::uint64_t) noexcept {++quiet_calls;return quiet && quiet_calls!=quiet_fail_at?ok:Status::busy;}
    Status verify_worker_idle(std::uint64_t) noexcept {return ok;}
};
struct Backend {
    TxToken tx{},stop{};
    std::uint64_t now{};
    unsigned starts{},stops{},detaches{};
    std::array<std::uint32_t,3> grb{};
    std::size_t bit_count{};
    bool final{},ack{},stopped{},detached{},released{},fail_register{};
    unsigned registrations{};
    Status register_callbacks(std::uint64_t) noexcept {++registrations;return fail_register?Status::driver_fault:ok;}
    bool resources_ready() const noexcept {return true;}
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t idle_low_us() const noexcept {return 350;}
    std::uint32_t resolution_hz() const noexcept {return 20000000;}
    Status start(TxToken t) noexcept {tx=t;++starts;final=ack=false;grb={};bit_count=0;return ok;}
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> words,bool last) noexcept {
        if(t!=tx || (bit_count==0 && (words.size()!=48 || last)) ||
            (bit_count==48 && (words.size()!=25 || !last)) || bit_count>48) return {Status::invalid,0};
        const auto timing=ws2812_v5_timing(20000000);
        for(std::size_t i=0;i<words.size() && bit_count<72;++i,++bit_count) {
            auto& pixel=grb[bit_count/24];pixel=(pixel<<1)|(words[i]==timing.get()->one?1U:0U);
        }
        final=last;return {ok,words.size()};
    }
    Status request_stop(TxToken t) noexcept {stop=t;++stops;return ok;}
    Status verify_stop(TxToken t) noexcept {return t==stop&&stopped?ok:Status::busy;}
    Status verify_completion(TxToken t) noexcept {return t==tx&&final&&ack?ok:Status::busy;}
    Status request_detach(std::uint64_t) noexcept {++detaches;return ok;}
    Status verify_detached(std::uint64_t) noexcept {return detached?ok:Status::busy;}
    Status verify_unbound(ReservationHandle,std::uint64_t) noexcept {return Status::busy;}
    Status verify_released(std::uint64_t) noexcept {return released?ok:Status::busy;}
};
using Parent=ReservationLedger<4>;
struct Auth {
    bool live{true},allow_all{};
    bool permits(const OwnerCommand& c) noexcept {return live && (allow_all || (c.peer.principal==1 && c.peer.session==10));}
};
// Actual aligned allocation in host only. Native allocator is not qualified.
// Deallocate observes the still-held parent credit before freeing storage.
struct Allocator {
    Parent& budget;
    bool fail{},held_on_free{};
    unsigned allocs{},frees{};
    void* allocate(std::size_t bytes,std::size_t alignment) noexcept {
        ++allocs;return fail?nullptr: ::operator new(bytes,std::align_val_t{alignment},std::nothrow);
    }
    void deallocate(void* p,std::size_t,std::size_t alignment) noexcept {
        held_on_free=budget.used().bytes!=0 && budget.used().cycles!=0;
        ++frees;::operator delete(p,std::align_val_t{alignment});
    }
};
using Root=RuntimeRoot<3,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,Auth,Allocator,Parent>;
using Endpoint=Root::TransportEndpoint;
template<class E> concept LeaksControl=requires(E& e) {e.dispatch();};
template<class E> concept LeaksLocal=requires(E& e) {e.prepare_local(1,1);};
template<class E> concept LeaksNative=requires(E& e) {e.deliver(NativeOutputEvent{});};
template<class E> concept LeaksRender=requires(E& e) {e.render_frame();};
template<class R> concept RawPixels=requires(R& r,std::span<const FinalRgb8> p) {r.prepare(p);};
static_assert(!LeaksControl<Endpoint> && !LeaksLocal<Endpoint> && !LeaksNative<Endpoint> && !LeaksRender<Endpoint> && !RawPixels<Root>);
static_assert(!std::is_constructible_v<Endpoint,Root&,std::uint64_t,CommandPeer>);
static_assert(!std::is_copy_constructible_v<Root> && !std::is_move_constructible_v<Root>);
constexpr ResourceCredits cap{20000,100};
constexpr std::array<PortBudget,1> model{{{3,1,255,255,255,3000}}};
constexpr Root::Config cfg{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,255,{255,0,0}};
constexpr auto rest=ControlTransport::rest, ha=ControlTransport::home_assistant, ws=ControlTransport::websocket;
constexpr LightPatch on{PowerIntent::on,{},{}}, off{PowerIntent::off,{},{}};
constexpr EffectSelection gradient{EffectId::gradient,1,{0,0,255}}, green{EffectId::gradient,1,{0,255,0}}, solid{};
constexpr LightPatch gradient_patch{{},{},{},gradient}, green_patch{{},{},{},green}, solid_patch{{},{},{},solid};
constexpr std::array<std::uint32_t,3> black{}, red{0x00ff00,0x00ff00,0x00ff00}, ramp{0x00ff00,0x007f80,0x0000ff}, green_ramp{0x00ff00,0x807f00,0xff0000};
struct Fixture {
    Parent budget{91,cap}; RuntimeDomain domain{6};Backend b;Native n;test::Verifier verifier;Auth auth;Allocator alloc{budget};
    Root root{b,n,verifier,auth,alloc,budget,domain};
    Status start(Root::Config c=cfg) noexcept {return root.start(c,model,{0,3000});}
    OwnerCommand cmd(ControlTransport t,LightPatch p,std::optional<std::uint64_t> rev={}) const noexcept {
        return {{t,1,10},CommandOperation::light,root.epoch(),b.now+90000,rev,p};
    }
    OwnerCommand mute(ControlTransport t) const noexcept {return {{t,1,10},CommandOperation::mic_mute,root.epoch(),b.now+90000,{}, {}};}
    bool finish() noexcept {
        for(unsigned i=0;i<2;++i) if(root.deliver({b.tx,NativeEventKind::refill,48})!=ok || root.step()!=ok) return false;
        b.ack=true;return root.deliver({b.tx,NativeEventKind::completion,0})==ok && root.step()==ok;
    }
    void proofs() noexcept {b.stopped=b.detached=b.released=n.stopped=n.released=n.readers_detached=n.quiet=true;}
};
int main() {
    // All byte encodings of the version and ID, independent contract oracle.
    for (unsigned id=0;id<256;++id) for(unsigned version=0;version<256;++version) {
        const auto e=EffectSelection{static_cast<EffectId>(id),static_cast<std::uint8_t>(version),{}};
        CHECK(validate_effect(e)==(version==1 && (id==1 || id==2)?ok:version==1 && (id==3 || id==4)?Status::invalid:Status::unsupported),1);
    }
    CHECK(validate_effect({EffectId::solid,1,{1,0,0}})==Status::invalid,2);
    Fixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish() && f.b.grb==black,3);
    auto rest_ep=f.root.endpoint({rest,1,10}), ws_ep=f.root.endpoint({ws,1,10}), ha_ep=f.root.endpoint({ha,1,10});
    CHECK(rest_ep && ws_ep && ha_ep,4);
    auto invalid=f.cmd(rest,gradient_patch,0);invalid.patch.effect->schema=2;
    CHECK(rest_ep->submit(invalid,1).status==Status::unsupported && f.root.intent()->stamp.revision==0,5);
    invalid=f.cmd(rest,solid_patch,0);invalid.patch.effect->end_color={1,0,0};
    CHECK(rest_ep->submit(invalid,1).status==Status::invalid,6);
    auto mute=f.mute(rest);mute.patch.effect=gradient;
    CHECK(rest_ep->submit(mute,1).status==Status::invalid && f.n.stops==0,7);
    auto select=f.cmd(rest,gradient_patch,0);
    CHECK(rest_ep->submit(select,1).recorded && !f.root.intent()->requested_on,8);
    auto replay=select;replay.peer.transport=ws;
    CHECK(ws_ep->submit(replay,1).duplicate,9);
    replay.patch.effect=green;CHECK(ws_ep->submit(replay,1).status==Status::conflict,10);
    replay.patch.effect=solid;CHECK(ws_ep->submit(replay,1).status==Status::conflict,11);
    CHECK(f.root.dispatch()==ok && f.root.intent()->effect==gradient && f.root.intent()->stamp.revision==1,12);
    CHECK(f.root.commit_scene(0)==ok && !f.root.live() && f.root.render_frame()==Status::conflict && f.n.starts==0,13);
    CHECK(ha_ep->submit(f.cmd(ha,on),0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(255)==ok,14);
    f.b.now=3;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish() && f.b.grb==ramp,15);
    const auto first=*f.root.live();
    // Rejected replacement is historical old scene, despite a newer intent.
    CHECK(ha_ep->submit(f.cmd(ha,green_patch),0).status==ok && f.root.dispatch()==ok && f.root.intent()->effect==green,16);
    f.auth.live=false;CHECK(f.root.commit_scene(255)==Status::unauthorized && f.root.live()==first,17);f.auth.live=true;
    f.b.now=16667;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish() && f.b.grb==ramp,18);
    // Retry at TX-free boundary, with same desired effect, no auto replay.
    f.b.now=33334;CHECK(f.root.render_frame()==ok && f.root.step()==ok,19);
    CHECK(ha_ep->submit(f.cmd(ha,green_patch),0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(255)==Status::busy,20);
    CHECK(f.finish() && f.b.grb==ramp && f.root.commit_scene(255)==ok && f.root.live()->scene!=first.scene,21);
    f.b.now=50000;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish() && f.b.grb==green_ramp,22);
    auto rev=f.root.intent()->stamp.revision;
    CHECK(ha_ep->submit(f.cmd(ha,green_patch),0).status==ok && f.root.dispatch()==ok && f.root.intent()->stamp.revision==rev && f.root.commit_scene(255)==ok,23);
    // OFF fences the queued effect patch and invalidates a READY frame.
    f.b.now=66667;CHECK(f.root.render_frame()==ok && ha_ep->submit(f.cmd(ha,solid_patch),0).status==ok,24);
    CHECK(ha_ep->submit(f.cmd(ha,off),0).status==ok && f.root.dispatch()==Status::conflict && !f.root.live(),25);
    CHECK(f.root.step()==ok && f.finish() && f.b.grb==black && f.root.intent()->effect==green,26);
    CHECK(ha_ep->submit(f.cmd(ha,solid_patch),0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok && !f.root.intent()->requested_on && !f.root.live(),27);
    CHECK(ha_ep->submit(f.cmd(ha,on),0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(255)==ok,28);
    f.b.now=83334;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish() && f.b.grb==red && f.n.starts==0,29);
    CHECK(f.alloc.allocs==1 && f.alloc.frees==0 && f.root.begin_retire(100000)==ok,30);f.proofs();CHECK(f.root.retire_step()==ok && f.alloc.held_on_free && f.budget.used()==ResourceCredits{},31);
    // Enough room for replacement intent, NOT old+new scene credits.
    Fixture peak;auto tight=cfg;auto cost=Root::resident(tight);CHECK(cost.ok(),32);
    tight.envelope={cost.get()->bytes+80U,100};
    CHECK(peak.start(tight)==ok && peak.root.step()==ok && peak.finish(),33);
    auto ep=peak.root.endpoint({ha,1,10});CHECK(ep && ep->submit(peak.cmd(ha,on),0).status==ok && peak.root.dispatch()==ok && peak.root.commit_scene(255)==ok,34);
    auto old=*peak.root.live();
    CHECK(ep->submit(peak.cmd(ha,gradient_patch),0).status==ok && peak.root.dispatch()==ok && peak.root.commit_scene(255)==Status::resource_limit && peak.root.live()==old,35);
    peak.b.now=3;CHECK(peak.root.render_frame()==ok && peak.root.step()==ok && peak.finish() && peak.b.grb==red,36);
    CHECK(peak.root.begin_retire(100000)==ok,37);peak.proofs();CHECK(peak.root.retire_step()==ok && peak.alloc.held_on_free && peak.budget.used()==ResourceCredits{},38);
    // Animations derive phase from the scheduled ticket and the committed
    // scene origin, not from render wall time, dispatch count or pending intent.
    Fixture anim;auto ac=cfg;ac.scene_ttl=1000000;
    CHECK(anim.start(ac)==ok && anim.root.step()==ok && anim.finish(),39);
    auto ar=anim.root.endpoint({rest,1,10}), aw=anim.root.endpoint({ws,1,10}), ah=anim.root.endpoint({ha,1,10});
    CHECK(ar && aw && ah,40);
    constexpr EffectSelection pulse{EffectId::pulse,1,{0,0,255},100,0}, noise{EffectId::noise,1,{0,0,255},100,7};
    constexpr LightPatch pulse_on{PowerIntent::on,{},{},pulse}, noise_patch{{},{},{},noise};
    anim.b.now=1000;
    auto request=anim.cmd(rest,pulse_on,0);
    CHECK(ar->submit(request,1).status==ok && anim.root.dispatch()==ok && anim.root.commit_scene(255)==ok,41);
    auto repeat=request;repeat.peer.transport=ws;
    CHECK(aw->submit(repeat,1).duplicate,42);
    repeat.patch.effect->period_ms=101;CHECK(aw->submit(repeat,1).status==Status::conflict,43);
    anim.b.now=5000;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && anim.b.grb==red,44);
    anim.b.now=51000;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && (anim.b.grb==std::array<std::uint32_t,3>{0x0005fa,0x0005fa,0x0005fa}),45);
    const auto animated_key=anim.root.live()->scene;
    anim.b.now=52000;CHECK(ah->submit(anim.cmd(ha,pulse_on),0).status==ok && anim.root.dispatch()==ok && anim.root.commit_scene(255)==ok && anim.root.live()->scene==animated_key,46);
    anim.b.now=67000;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && (anim.b.grb==std::array<std::uint32_t,3>{0x0050af,0x0050af,0x0050af}),47);
    anim.b.now=68000;CHECK(ah->submit(anim.cmd(ha,noise_patch),0).status==ok && anim.root.dispatch()==ok,48);
    anim.auth.live=false;CHECK(anim.root.commit_scene(255)==Status::unauthorized && anim.root.live()->scene==animated_key,49);anim.auth.live=true;
    anim.b.now=100500;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && (anim.b.grb==std::array<std::uint32_t,3>{0x00fa05,0x00fa05,0x00fa05}),50);
    anim.b.now=101000;auto noise_request=anim.cmd(rest,noise_patch,anim.root.intent()->stamp.revision);
    CHECK(ar->submit(noise_request,2).status==ok && anim.root.dispatch()==ok && anim.root.commit_scene(255)==ok && anim.root.live()->scene!=animated_key,51);
    auto noise_repeat=noise_request;noise_repeat.peer.transport=ws;
    CHECK(aw->submit(noise_repeat,2).duplicate,52);
    noise_repeat.patch.effect->seed=8;CHECK(aw->submit(noise_repeat,2).status==Status::conflict,53);
    anim.b.now=117000;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && (anim.b.grb==std::array<std::uint32_t,3>{0x007689,0x0056a9,0x00e11e}),54);
    anim.b.now=133334;CHECK(anim.root.render_frame()==ok && ah->submit(anim.cmd(ha,off),0).status==ok && !anim.root.live(),55);
    CHECK(anim.root.step()==ok && anim.finish() && anim.b.grb==black && anim.root.render_frame()==Status::conflict && anim.n.starts==0,56);
    CHECK(ah->submit(anim.cmd(ha,noise_patch),0).status==ok && anim.root.dispatch()==ok && anim.root.commit_scene(0)==ok && !anim.root.live(),57);
    anim.b.now=134000;CHECK(ah->submit(anim.cmd(ha,on),0).status==ok && anim.root.dispatch()==ok && anim.root.commit_scene(255)==ok,58);
    anim.b.now=150000;CHECK(anim.root.render_frame()==ok && anim.root.step()==ok && anim.finish() && anim.b.grb!=black && anim.n.starts==0 && anim.alloc.allocs==1,59);
    CHECK(anim.root.begin_retire(200000)==ok,60);anim.proofs();CHECK(anim.root.retire_step()==ok && anim.alloc.held_on_free && anim.budget.used()==ResourceCredits{},61);
    Fixture expiry;auto ec=cfg;ec.scene_ttl=30000;
    CHECK(expiry.start(ec)==ok && expiry.root.step()==ok && expiry.finish(),62);
    auto ee=expiry.root.endpoint({ha,1,10});CHECK(ee && ee->submit(expiry.cmd(ha,pulse_on),0).status==ok && expiry.root.dispatch()==ok && expiry.root.commit_scene(255)==ok,63);
    expiry.b.now=16667;CHECK(expiry.root.render_frame()==ok,64);
    expiry.b.now=30000;CHECK(expiry.root.step()==ok && expiry.finish() && expiry.b.grb==black && !expiry.root.live() && !expiry.root.intent()->requested_on,65);
    CHECK(expiry.root.render_frame()==Status::conflict && ee->submit(expiry.cmd(ha,noise_patch),0).status==ok && expiry.root.dispatch()==ok && expiry.root.commit_scene(0)==ok && !expiry.root.live() && expiry.n.starts==0,66);
    CHECK(expiry.root.begin_retire(100000)==ok,67);expiry.proofs();CHECK(expiry.root.retire_step()==ok && expiry.budget.used()==ResourceCredits{},68);
    // Explicit palette/ranges use the same admission, replay and scene path.
    Fixture seg;CHECK(seg.start()==ok && seg.root.step()==ok && seg.finish(),69);
    auto sr=seg.root.endpoint({rest,1,10}), sw=seg.root.endpoint({ws,1,10}), sh=seg.root.endpoint({ha,1,10});CHECK(sr && sw && sh,70);
    EffectSelection palette{EffectId::gradient,1,{}};
    palette.palette={3,{{{0,{255,0,0}},{32768,{0,255,0}},{65535,{0,0,255}},{}}}};
    palette.layout={Geometry::strip,1,{{{0,3,1,true,false},{}}}};
    auto bad_range=palette;bad_range.layout.ranges[0].count=4;
    CHECK(sr->submit(seg.cmd(rest,{{},{},{},bad_range},0),1).status==Status::invalid && seg.root.intent()->stamp.revision==0,71);
    CHECK(sh->submit(seg.cmd(ha,{{},{},{},bad_range}),0).status==Status::invalid && seg.root.dispatch()==Status::busy,72);
    seg.auth.live=false;CHECK(sr->submit(seg.cmd(rest,{{},{},{},bad_range},0),1).status==Status::unauthorized,73);seg.auth.live=true;
    auto bad_overlap=palette;bad_overlap.layout={Geometry::strip,2,{{{0,2,1,false,false},{1,2,1,false,false}}}};
    CHECK(sr->submit(seg.cmd(rest,{{},{},{},bad_overlap},0),1).status==Status::invalid,74);
    auto cmd=seg.cmd(rest,{PowerIntent::on,{},{},palette},0);
    CHECK(sr->submit(cmd,1).status==ok,75);
    auto retry_seg=cmd;retry_seg.peer.transport=ws;
    CHECK(sw->submit(retry_seg,1).duplicate,76);
    retry_seg.patch.effect->layout.ranges[0].reverse=false;CHECK(sw->submit(retry_seg,1).status==Status::conflict,77);
    retry_seg=cmd;retry_seg.peer.transport=ws;retry_seg.patch.effect->palette.stops[1].color={255,255,255};CHECK(sw->submit(retry_seg,1).status==Status::conflict,78);
    CHECK(seg.root.dispatch()==ok && seg.root.commit_scene(255)==ok,79);
    seg.b.now=3;CHECK(seg.root.render_frame()==ok && seg.root.step()==ok && seg.finish() && (seg.b.grb==std::array<std::uint32_t,3>{0x0000ff,0xff0000,0x00ff00}),80);
    auto separated=palette;separated.layout={Geometry::strip,2,{{{0,1,1,false,false},{2,1,1,false,false}}}};
    const auto old_key=seg.root.live();CHECK(sh->submit(seg.cmd(ha,{{},{},{},separated}),0).status==ok && seg.root.dispatch()==ok,81);
    seg.auth.live=false;CHECK(seg.root.commit_scene(255)==Status::unauthorized && seg.root.live()==old_key,82);seg.auth.live=true;
    seg.b.now=16667;CHECK(seg.root.render_frame()==ok && seg.root.step()==ok && seg.finish() && (seg.b.grb==std::array<std::uint32_t,3>{0x0000ff,0xff0000,0x00ff00}),83);
    CHECK(sh->submit(seg.cmd(ha,{{},{},{},separated}),0).status==ok && seg.root.dispatch()==ok && seg.root.commit_scene(255)==ok,84);
    seg.b.now=33334;CHECK(seg.root.render_frame()==ok && seg.root.step()==ok && seg.finish() && (seg.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0x00ff00}),85);
    auto partial=palette;partial.layout={Geometry::strip,1,{{{1,2,1,true,false},{}}}};
    CHECK(sh->submit(seg.cmd(ha,{{},{},{},partial}),0).status==ok && seg.root.dispatch()==ok && seg.root.commit_scene(255)==ok,86);
    seg.b.now=50000;CHECK(seg.root.render_frame()==ok && seg.root.step()==ok && seg.finish() && (seg.b.grb==std::array<std::uint32_t,3>{0,0x0000ff,0x00ff00}),87);
    auto grouped=palette;grouped.layout={Geometry::strip,1,{{{0,3,2,true,true},{}}}};
    CHECK(sh->submit(seg.cmd(ha,{{},{},{},grouped}),0).status==ok && seg.root.dispatch()==ok && seg.root.commit_scene(255)==ok,88);
    seg.b.now=66667;CHECK(seg.root.render_frame()==ok && seg.root.step()==ok && seg.finish() && seg.b.grb==red,89);
    seg.b.now=83334;CHECK(seg.root.render_frame()==ok && sh->submit(seg.cmd(ha,off),0).status==ok && seg.root.step()==ok && seg.finish() && seg.b.grb==black && !seg.root.live(),90);
    CHECK(sh->submit(seg.cmd(ha,{{},{},{},separated}),0).status==ok && seg.root.dispatch()==ok && seg.root.commit_scene(0)==ok && !seg.root.live() && seg.n.starts==0,91);
    CHECK(seg.alloc.allocs==1 && seg.root.begin_retire(100000)==ok,92);seg.proofs();CHECK(seg.root.retire_step()==ok && seg.alloc.held_on_free && seg.budget.used()==ResourceCredits{},93);
    // Independently styled ranges share one atomic scene and one clock origin.
    Fixture mixed;auto mc=cfg;mc.scene_ttl=500000;
    CHECK(mixed.start(mc)==ok && mixed.root.step()==ok && mixed.finish(),94);
    auto mr=mixed.root.endpoint({rest,1,10}), mw=mixed.root.endpoint({ws,1,10}), mh=mixed.root.endpoint({ha,1,10});CHECK(mr && mw && mh,95);
    EffectSelection styles{};styles.layout={Geometry::strip,2,{{{0,1,1,false,false},{2,1,1,false,false}}}};
    styles.second_style=SegmentStyle{EffectId::pulse,1,{0,255,0},{0,0,255},0,100,{}};
    auto invalid_style=styles;invalid_style.second_style->schema=2;
    CHECK(mr->submit(mixed.cmd(rest,{{},{},{},invalid_style},0),1).status==Status::unsupported && mixed.root.intent()->stamp.revision==0,96);
    invalid_style=styles;invalid_style.layout.size=1;invalid_style.layout.ranges[1]={};
    CHECK(mh->submit(mixed.cmd(ha,{{},{},{},invalid_style}),0).status==Status::invalid,97);
    mixed.b.now=1000;auto mixed_request=mixed.cmd(rest,{PowerIntent::on,{},{},styles},0);
    CHECK(mr->submit(mixed_request,1).status==ok,98);
    auto mixed_retry=mixed_request;mixed_retry.peer.transport=ws;CHECK(mw->submit(mixed_retry,1).duplicate,99);
    mixed_retry.patch.effect->second_style->period_ms=101;CHECK(mw->submit(mixed_retry,1).status==Status::conflict,100);
    mixed_retry=mixed_request;mixed_retry.peer.transport=ws;mixed_retry.patch.effect->second_style->primary={255,255,255};CHECK(mw->submit(mixed_retry,1).status==Status::conflict,101);
    CHECK(mixed.root.dispatch()==ok && mixed.root.commit_scene(255)==ok,102);
    mixed.b.now=5000;CHECK(mixed.root.render_frame()==ok && mixed.root.step()==ok && mixed.finish() && (mixed.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0xff0000}),103);
    mixed.b.now=51000;CHECK(mixed.root.render_frame()==ok && mixed.root.step()==ok && mixed.finish() && (mixed.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0x0500fa}),104);
    auto key=mixed.root.live()->scene;
    mixed.b.now=52000;CHECK(mh->submit(mixed.cmd(ha,{{},{},{},styles}),0).status==ok && mixed.root.dispatch()==ok && mixed.root.commit_scene(255)==ok && mixed.root.live()->scene==key,105);
    mixed.b.now=67000;CHECK(mixed.root.render_frame()==ok && mixed.root.step()==ok && mixed.finish() && (mixed.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0x5000af}),106);
    auto change=styles;change.second_style=SegmentStyle{EffectId::solid,1,{0,0,255},{},0,0,{}};
    mixed.b.now=68000;CHECK(mh->submit(mixed.cmd(ha,{{},{},{},change}),0).status==ok && mixed.root.dispatch()==ok,107);
    mixed.auth.live=false;CHECK(mixed.root.commit_scene(255)==Status::unauthorized && mixed.root.live()->scene==key,108);mixed.auth.live=true;
    mixed.b.now=100500;CHECK(mixed.root.render_frame()==ok && mixed.root.step()==ok && mixed.finish() && (mixed.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0xfa0005}),109);
    mixed.b.now=101000;CHECK(mh->submit(mixed.cmd(ha,{{},{},{},change}),0).status==ok && mixed.root.dispatch()==ok && mixed.root.commit_scene(255)==ok,110);
    mixed.b.now=117000;CHECK(mixed.root.render_frame()==ok && mixed.root.step()==ok && mixed.finish() && (mixed.b.grb==std::array<std::uint32_t,3>{0x00ff00,0,0x0000ff}),111);
    mixed.b.now=133334;CHECK(mixed.root.render_frame()==ok && mh->submit(mixed.cmd(ha,off),0).status==ok && mixed.root.step()==ok && mixed.finish() && mixed.b.grb==black && !mixed.root.live(),112);
    CHECK(mh->submit(mixed.cmd(ha,{{},{},{},styles}),0).status==ok && mixed.root.dispatch()==ok && mixed.root.commit_scene(0)==ok && !mixed.root.live() && mixed.n.starts==0,113);
    CHECK(mixed.alloc.allocs==1 && mixed.root.begin_retire(200000)==ok,114);mixed.proofs();CHECK(mixed.root.retire_step()==ok && mixed.alloc.held_on_free && mixed.budget.used()==ResourceCredits{},115);
    Fixture both;CHECK(both.start()==ok && both.root.step()==ok && both.finish(),116);
    auto br=both.root.endpoint({rest,1,10}),bw=both.root.endpoint({ws,1,10});CHECK(br && bw,117);
    auto duo=styles;duo.layout.ranges[1]={1,2,1,true,false};
    duo.second_style=SegmentStyle{EffectId::gradient,1,{},{},0,0,{2,{{{0,{0,255,0}},{65535,{0,0,255}},{},{}}}}};
    auto pr=both.cmd(rest,{PowerIntent::on,{},{},duo},0);
    CHECK(br->submit(pr,1).status==ok,118);
    auto dup=pr;dup.peer.transport=ws;dup.patch.effect->second_style->palette.stops[0].color={255,255,0};
    CHECK(bw->submit(dup,1).status==Status::conflict,119);
    CHECK(both.root.dispatch()==ok && both.root.commit_scene(255)==ok,120);
    both.b.now=3;CHECK(both.root.render_frame()==ok && both.root.step()==ok && both.finish() && (both.b.grb==std::array<std::uint32_t,3>{0x00ff00,0x0000ff,0xff0000}),121);
    duo.second_style=SegmentStyle{EffectId::noise,1,{0,255,0},{0,0,255},7,100,{}};
    auto nr=both.cmd(rest,{{},{},{},duo},both.root.intent()->stamp.revision);
    CHECK(br->submit(nr,2).status==ok,122);
    auto nd=nr;nd.peer.transport=ws;nd.patch.effect->second_style->seed=8;
    CHECK(bw->submit(nd,2).status==Status::conflict,123);
    CHECK(both.root.dispatch()==ok && both.root.commit_scene(255)==ok,124);
    both.b.now=16667;CHECK(both.root.render_frame()==ok && both.root.step()==ok && both.finish() && both.b.grb[0]==0x00ff00 && both.b.grb[1]!=both.b.grb[2],125);
    CHECK(both.root.begin_retire(100000)==ok,126);both.proofs();CHECK(both.root.retire_step()==ok && both.alloc.held_on_free && both.budget.used()==ResourceCredits{},127);
    Fixture scarce;auto limit=cfg;auto bytes=Root::resident(limit);CHECK(bytes.ok(),128);limit.envelope={bytes.get()->bytes+80U,100};
    CHECK(scarce.start(limit)==ok && scarce.root.step()==ok && scarce.finish(),129);
    auto se=scarce.root.endpoint({ha,1,10});CHECK(se && se->submit(scarce.cmd(ha,on),0).status==ok && scarce.root.dispatch()==ok && scarce.root.commit_scene(255)==ok,130);
    auto old_scene=scarce.root.live();CHECK(se->submit(scarce.cmd(ha,{{},{},{},duo}),0).status==ok && scarce.root.dispatch()==ok && scarce.root.commit_scene(255)==Status::resource_limit && scarce.root.live()==old_scene,131);
    scarce.b.now=3;CHECK(scarce.root.render_frame()==ok && scarce.root.step()==ok && scarce.finish() && scarce.b.grb==red,132);
    CHECK(scarce.root.begin_retire(100000)==ok,133);scarce.proofs();CHECK(scarce.root.retire_step()==ok && scarce.budget.used()==ResourceCredits{},134);
    // Data-only preset applies through the same authenticated owner path.
    Fixture pf;CHECK(pf.start()==ok && pf.root.step()==ok && pf.finish(),135);
    auto pe=pf.root.endpoint({rest,1,10}),pw=pf.root.endpoint({ws,1,10}),ph=pf.root.endpoint({ha,1,10});CHECK(pe && pw && ph,136);
    ScenePreset preset{255,{255,0,0},duo};preset.effect.second_style=SegmentStyle{EffectId::solid,1,{0,0,255},{},0,0,{}};
    auto saved=ScenePresetCodec::encode(preset,3);CHECK(saved.ok(),137);
    auto invalid_preset=*saved.get();invalid_preset[68]=2;
    CHECK(pe->submit_preset(invalid_preset,90000,0,1).status==Status::invalid && pf.root.intent()->stamp.revision==0,138);
    pf.auth.live=false;CHECK(pe->submit_preset(*saved.get(),90000,0,1).status==Status::unauthorized,139);pf.auth.live=true;
    CHECK(pe->submit_preset(*saved.get(),90000,0,1).status==ok && pw->submit_preset(*saved.get(),90000,0,1).duplicate,140);
    auto different=*saved.get();different[69]=1;CHECK(pw->submit_preset(different,90000,0,1).status==Status::conflict,141);
    CHECK(pf.root.dispatch()==ok && pf.root.commit_scene(0)==ok && !pf.root.intent()->requested_on && !pf.root.live() && pf.n.starts==0,142);
    CHECK(ph->submit(pf.cmd(ha,on),0).status==ok && pf.root.dispatch()==ok && pf.root.commit_scene(255)==ok,143);
    pf.b.now=3;CHECK(pf.root.render_frame()==ok && pf.root.step()==ok && pf.finish() && (pf.b.grb==std::array<std::uint32_t,3>{0x00ff00,0x0000ff,0x0000ff}),144);
    CHECK(ph->submit_preset(*saved.get(),90000,{},0).status==ok && ph->submit(pf.cmd(ha,off),0).status==ok && pf.root.dispatch()==Status::conflict && !pf.root.live(),145);
    CHECK(pf.root.step()==ok && pf.finish() && pf.b.grb==black && pf.n.starts==0,146);
    CHECK(pf.root.begin_retire(100000)==ok,147);pf.proofs();CHECK(pf.root.retire_step()==ok && pf.budget.used()==ResourceCredits{},148);
    Fixture pg;CHECK(pg.start()==ok && pg.root.step()==ok && pg.finish(),149);
    auto ga=pg.root.endpoint({rest,1,10}),gb=pg.root.endpoint({ws,1,10});CHECK(ga && gb,150);
    auto over=preset;over.effect.layout.ranges[1].count=3;auto large=ScenePresetCodec::encode(over,4);CHECK(large.ok(),151);
    pg.auth.live=false;CHECK(ga->submit_preset(*large.get(),90000,0,1).status==Status::unauthorized,152);pg.auth.live=true;
    CHECK(ga->submit_preset(*large.get(),90000,0,1).status==Status::invalid && pg.root.intent()->stamp.revision==0,153);
    ScenePreset shared{200,{255,0,0},{EffectId::gradient,1,{0,0,255}}};auto enc=ScenePresetCodec::encode(shared,3);CHECK(enc.ok(),154);
    auto legacy=*enc.get();legacy[2]=1;legacy[3]=68;
    CHECK(ga->submit_preset(std::span<const std::uint8_t>(legacy).first(68),90000,0,1).status==ok && gb->submit_preset(*enc.get(),90000,0,1).duplicate,155);
    CHECK(pg.root.dispatch()==ok && pg.root.commit_scene(0)==ok && !pg.root.live() && pg.n.starts==0,156);
    CHECK(pg.root.begin_retire(100000)==ok,157);pg.proofs();CHECK(pg.root.retire_step()==ok && pg.budget.used()==ResourceCredits{},158);
    // Live preset replacement follows the same dispatch reauthorization,
    // expiry and old/new scene reservation as any other light patch.
    Fixture pl;CHECK(pl.start()==ok && pl.root.step()==ok && pl.finish(),159);
    auto le=pl.root.endpoint({ha,1,10});CHECK(le && le->submit(pl.cmd(ha,on),0).status==ok && pl.root.dispatch()==ok && pl.root.commit_scene(255)==ok,160);
    auto live_old=pl.root.live();ScenePreset blue{255,{0,0,255},{}};auto blue_bytes=ScenePresetCodec::encode(blue,3);CHECK(blue_bytes.ok(),161);
    CHECK(le->submit_preset(*blue_bytes.get(),90000,{},0).status==ok,162);
    pl.auth.live=false;CHECK(pl.root.dispatch()==Status::unauthorized && pl.root.live()==live_old,163);pl.auth.live=true;
    pl.b.now=3;CHECK(pl.root.render_frame()==ok && pl.root.step()==ok && pl.finish() && pl.b.grb==red,164);
    CHECK(le->submit_preset(*blue_bytes.get(),4,{},0).status==ok,165);pl.b.now=4;
    CHECK(pl.root.dispatch()==Status::timeout && pl.root.live()==live_old,166);
    CHECK(le->submit_preset(*blue_bytes.get(),90000,{},0).status==ok && pl.root.dispatch()==ok && pl.root.commit_scene(255)==ok,167);
    pl.b.now=16667;CHECK(pl.root.render_frame()==ok && pl.root.step()==ok && pl.finish() && (pl.b.grb==std::array<std::uint32_t,3>{0x0000ff,0x0000ff,0x0000ff}),168);
    CHECK(pl.root.begin_retire(100000)==ok,169);pl.proofs();CHECK(pl.root.retire_step()==ok && pl.budget.used()==ResourceCredits{},170);
    Fixture prf;auto rc=cfg;auto required=Root::resident(rc);CHECK(required.ok(),171);rc.envelope={required.get()->bytes+80U,100};
    CHECK(prf.start(rc)==ok && prf.root.step()==ok && prf.finish(),172);
    auto re=prf.root.endpoint({ha,1,10});CHECK(re && re->submit(prf.cmd(ha,on),0).status==ok && prf.root.dispatch()==ok && prf.root.commit_scene(255)==ok,173);
    auto prev=prf.root.live();CHECK(re->submit_preset(*blue_bytes.get(),90000,{},0).status==ok && prf.root.dispatch()==ok && prf.root.commit_scene(255)==Status::resource_limit && prf.root.live()==prev,174);
    prf.b.now=3;CHECK(prf.root.render_frame()==ok && prf.root.step()==ok && prf.finish() && prf.b.grb==red,175);
    CHECK(prf.root.begin_retire(100000)==ok,176);prf.proofs();CHECK(prf.root.retire_step()==ok && prf.budget.used()==ResourceCredits{},177);
    std::printf("effect transaction: 65536 ID/schema cases, 177 groups; graph3=%zu B, selection=%zu B, patch=%zu B, prepared=%zu B\n",Root::graph_bytes(),sizeof(EffectSelection),sizeof(LightPatch),sizeof(luma::effects::PreparedBasicEffect));
}
