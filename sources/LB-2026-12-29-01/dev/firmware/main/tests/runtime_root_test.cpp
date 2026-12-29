#include "runtime_root.hpp"
#include "preset_catalog_access.hpp"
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
    std::uint32_t grb{};
    bool final{},ack{},stopped{},detached{},released{},fail_register{};
    unsigned registrations{};
    Status register_callbacks(std::uint64_t) noexcept {++registrations;return fail_register?Status::driver_fault:ok;}
    bool resources_ready() const noexcept {return true;}
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t idle_low_us() const noexcept {return 350;}
    std::uint32_t resolution_hz() const noexcept {return 20000000;}
    Status start(TxToken t) noexcept {tx=t;++starts;final=ack=false;grb=0;return ok;}
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> words,bool last) noexcept {
        if(t!=tx || words.size()!=25 || !last) return {Status::invalid,0};
        const auto timing=ws2812_v5_timing(20000000);
        for(std::size_t i=0;i<24;++i) grb=(grb<<1)|(words[i]==timing.get()->one?1U:0U);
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
using Root=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,Auth,Allocator,Parent>;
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
constexpr std::array<PortBudget,1> model{{{1,1,255,255,255,1000}}};
constexpr Root::Config cfg{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,100,{100,200,255}};
constexpr auto rest=ControlTransport::rest, ha=ControlTransport::home_assistant, ws=ControlTransport::websocket;
constexpr LightPatch on{PowerIntent::on,{},{}}, off{PowerIntent::off,{},{}};
struct Fixture {
    Parent budget{91,cap}; RuntimeDomain domain{6};Backend b;Native n;test::Verifier verifier;Auth auth;Allocator alloc{budget};
    Root root{b,n,verifier,auth,alloc,budget,domain};
    Status start(Root::Config c=cfg) noexcept {return root.start(c,model,{0,1000});}
    OwnerCommand cmd(ControlTransport t,LightPatch p,std::optional<std::uint64_t> rev={}) const noexcept {
        return {{t,1,10},CommandOperation::light,root.epoch(),b.now+90000,rev,p};
    }
    OwnerCommand mute(ControlTransport t) const noexcept {return {{t,1,10},CommandOperation::mic_mute,root.epoch(),b.now+90000,{}, {}};}
    bool finish() noexcept {
        if(root.deliver({b.tx,NativeEventKind::refill,48})!=ok || root.step()!=ok) return false;
        b.ack=true;return root.deliver({b.tx,NativeEventKind::completion,0})==ok && root.step()==ok;
    }
    void proofs() noexcept {b.stopped=b.detached=b.released=n.stopped=n.released=n.readers_detached=n.quiet=true;}
};
// Test-only exact byte medium and live catalog policy. RuntimeRoot, its
// real control/ledger/output/audio graph, and the PresetStore are production
// code. No physical driver, durable medium or network identity is qualified.
using Catalog=luma::contracts::PresetCatalog<3>;
struct CatalogGate {
    Backend& backend;
    std::uint64_t runtime{};
    bool allowed{true},manual_allowed{true},observe_allowed{true};
    unsigned reads_policy{},deny_read_at{},manual_checks{},deny_manual_at{};
    std::uint64_t now_us() const noexcept {return backend.now;}
    std::uint64_t epoch() const noexcept {return runtime;}
    bool permits(const CatalogRequest& r,CatalogAction action) noexcept {
        if (action==CatalogAction::observe && ++reads_policy==deny_read_at) return false;
        if (action==CatalogAction::manual && ++manual_checks==deny_manual_at) return false;
        return allowed && (action!=CatalogAction::manual || manual_allowed) && (action!=CatalogAction::observe || observe_allowed) && r.peer.principal==1 && r.peer.session==10;
    }
    bool write_ready(const CatalogRequest&) const noexcept {return true;}
};
struct CatalogMedium {
    Catalog::Bytes bytes{Catalog::empty()}; const void* owner{};
    std::uint64_t generation{1}; bool lost_ack{}; unsigned reads{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Catalog::Bytes& out,std::uint64_t& gen) noexcept {
        if(owner!=who) return Status::unauthorized;
        ++reads;out=bytes;gen=generation;return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Catalog::Bytes& next) noexcept {
        if(owner!=who || generation!=expected) return Status::conflict;
        bytes=next;++generation;return lost_ack?Status::timeout:ok;
    }
    Status matches(const void* who,std::uint64_t expected,const Catalog::Bytes& next) noexcept {
        return owner==who && generation==expected && bytes==next?ok:Status::conflict;
    }
};
using RefStore=luma::storage::PresetStore<3,CatalogMedium>;
using RefAccess=PresetCatalogAccess<RefStore,CatalogGate,8>;
struct RefAuth {
    RefAccess& access;
    bool live{true}; unsigned preset_checks{},signal_at{},ordinary_checks{},ordinary_signal_at{};
    void (*signal)(void*) noexcept {}; void* context{};
    bool permits(const OwnerCommand& c) noexcept {
        ++ordinary_checks;if (signal && ordinary_checks==ordinary_signal_at) signal(context);
        return live && c.peer.principal==1 && c.peer.session==10;
    }
    bool permits_preset(const OwnerCommand& c) noexcept {
        ++preset_checks;
        const auto allowed=access.permits_preset(c);
        if(signal && preset_checks==signal_at) signal(context);
        return allowed;
    }
};
using RefRoot=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,RefAuth,Allocator,Parent,true>;
constexpr RefRoot::Config ref_cfg{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,100,{100,200,255}};
struct RefFixture {
    Parent budget{91,cap};RuntimeDomain domain{6};Backend b;Native n;test::Verifier verifier;Allocator alloc{budget};
    CatalogGate gate{b};CatalogMedium medium;RefStore store{medium,11,1,1};RefAccess access{store,gate,100000};RefAuth auth{access};
    RefRoot root{b,n,verifier,auth,alloc,budget,domain};
    Status start() noexcept {
        if(auto s=store.recover();s!=ok) return s;
        const auto s=root.start(ref_cfg,model,{0,1000});gate.runtime=root.epoch();return s;
    }
    CatalogRequest request(std::uint32_t id) const noexcept {
        const auto stamp=store.stamp();
        return {{rest,1,10},root.epoch(),b.now+90000,*stamp.get(),id};
    }
    AdmissionReceipt select(std::uint32_t id,std::uint64_t request_id) noexcept {
        auto r=request(id);
        if (!request_id) r.peer.transport=ha;
        return access.select(root,r,request_id?std::optional{root.intent()->stamp.revision}:std::nullopt,request_id);
    }
    bool finish() noexcept {
        if(root.deliver({b.tx,NativeEventKind::refill,48})!=ok || root.step()!=ok) return false;
        b.ack=true;return root.deliver({b.tx,NativeEventKind::completion,0})==ok && root.step()==ok;
    }
    bool retire() noexcept {
        if(root.begin_retire(b.now+10000)!=ok) return false;
        b.stopped=b.detached=b.released=n.stopped=n.released=n.readers_detached=n.quiet=true;
        return root.retire_step()==ok && budget.used()==ResourceCredits{};
    }
};
#ifdef LUMA_MQTT_PRESET_ROOT_TEST
#include "mqtt_preset_root_cases.hpp"
#endif
static int reference_root() {
    RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),127);
    ScenePreset pulse{100,{255,0,0},{}};pulse.effect.id=EffectId::pulse;pulse.effect.period_ms=100;
    const auto data=ScenePresetCodec::encode(pulse,1);CHECK(data.ok(),128);
    CHECK(f.access.create(f.request(0),*data.get()).ok() && f.access.create(f.request(0),*data.get()).ok(),129);
    CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,130);
    CHECK(!f.root.intent()->requested_on && !f.root.live() && f.access.reported_selection(f.root).id==1,131);
    auto endpoint=f.root.endpoint({rest,1,10});CHECK(endpoint,132);
    auto on_cmd=OwnerCommand{{rest,1,10},CommandOperation::light,f.root.epoch(),90000,f.root.intent()->stamp.revision,on};
    CHECK(endpoint->submit(on_cmd,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok,133);
    CHECK(f.root.live() && f.access.reported_selection(f.root).id==1,134);
    const auto key=f.root.live()->scene;
    f.b.now=16667;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish(),135);
    f.b.now=20000;const auto req=f.request(2);const auto revision=f.root.intent()->stamp.revision;
    CHECK(f.access.select(f.root,req,revision,3).status==ok && f.access.reported_selection(f.root).id==1,136);
    CHECK(f.root.dispatch()==ok && f.access.reported_selection(f.root).id==1,137);
    CHECK(f.root.commit_scene(100)==ok && f.access.reported_selection(f.root).id==2 && f.root.live()->scene==key,138);
    CHECK(f.access.select(f.root,req,revision,3).duplicate && f.root.dispatch()==Status::busy,139);
    f.b.now=33334;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish(),140);
    // Verify animation origin against the actual reference effect at frame time,
    // not against elapsed time since identity-only selection.
    const auto prepared=luma::effects::PreparedBasicEffect::prepare_scene(pulse.effect,1,pulse.color);CHECK(prepared.ok(),141);
    FinalRgb8 expected{};CHECK(prepared.get()->render_scene(1,[&](std::size_t,luma::domain::LinearRgb16 p) noexcept {
        const auto scaled=luma::domain::scale(p,25700);expected={luma::domain::quantize_linear(scaled.r),luma::domain::quantize_linear(scaled.g),luma::domain::quantize_linear(scaled.b)};
    },33334)==ok,142);
    const auto wire=(std::uint32_t{expected.g}<<16)|(std::uint32_t{expected.r}<<8)|expected.b;
    CHECK(f.b.grb==wire,143);
    f.b.now=34000;CHECK(f.select(1,4).status==ok && f.root.dispatch()==ok,144);
    f.gate.allowed=false;CHECK(f.root.commit_scene(100)==Status::unauthorized && f.access.reported_selection(f.root).id==2,145);f.gate.allowed=true;
    CHECK(f.select(1,0).status==ok && f.root.dispatch()==ok,146);
    auto changed=pulse;changed.brightness=101;const auto changed_data=ScenePresetCodec::encode(changed,1);
    CHECK(changed_data.ok() && f.access.replace(f.request(1),*changed_data.get()).ok() && f.access.reported_selection(f.root).empty(),147);
    CHECK(f.root.commit_scene(100)==Status::unauthorized && f.root.live()->scene==key,148);
    CHECK(f.select(2,0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok && f.access.reported_selection(f.root).id==2,149);
    CHECK(f.select(1,0).status==ok && f.root.dispatch()==ok,150);
    auto off_cmd=on_cmd;off_cmd.patch=off;off_cmd.revision=f.root.intent()->stamp.revision;off_cmd.expires_us=f.b.now+90000;
    CHECK(endpoint->submit(off_cmd,8).status==ok && f.root.commit_scene(100)==Status::busy && !f.root.live(),151);
    CHECK(f.root.step()==ok && f.finish() && f.b.grb==0,152);
    // Unknown persistence outcome is not a ready catalog, even for a
    // previously applied ID. Recovery alone cannot resurrect a stale tag.
    CHECK(f.root.dispatch()==Status::busy && f.select(2,0).status==ok && f.root.dispatch()==ok,153);
    f.medium.lost_ack=true;
    CHECK(f.access.erase(f.request(1)).status()==Status::timeout && f.access.reported_selection(f.root).empty(),154);
    CHECK(f.root.commit_scene(0)==Status::unauthorized && !f.root.live(),155);
    f.medium.lost_ack=false;CHECK(f.store.recover()==ok && f.access.reported_selection(f.root).empty(),156);
    CHECK(f.select(2,0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok && f.access.reported_selection(f.root).id==2,157);
    auto manual=OwnerCommand{{ha,1,10},CommandOperation::light,f.root.epoch(),f.b.now+90000,{},{{},99,{}}};
    auto home=f.root.endpoint({ha,1,10});CHECK(home && home->submit(manual,0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,158);
    CHECK(f.access.reported_selection(f.root).empty() && !f.root.intent()->requested_on,159);
    CHECK(f.retire() && f.access.reported_selection(f.root).empty(),160);
    // The same capable live Auth is not sufficient to enable a default root.
    using Disabled=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,RefAuth,Allocator,Parent>;
    Disabled disabled(f.b,f.n,f.verifier,f.auth,f.alloc,f.budget,f.domain);
    constexpr Disabled::Config dc{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,100,{100,200,255}};
    CHECK(disabled.start(dc,model,{0,1000})==ok,161);f.gate.runtime=disabled.epoch();
    const auto current=f.store.stamp();CHECK(current.ok(),162);
    CatalogRequest request{{ha,1,10},disabled.epoch(),f.b.now+90000,*current.get(),2};
    CHECK(f.access.select(disabled,request,{},0).status==Status::unauthorized && f.access.reported_selection(disabled).empty(),163);
    CHECK(disabled.begin_retire(f.b.now+10000)==ok && disabled.retire_step()==ok && f.budget.used()==ResourceCredits{},164);
    // Fault quarantine deliberately retains native graph/envelope; a static
    // arena makes that retention explicit without an artificial free.
    struct RefArena {
        alignas(std::max_align_t) std::array<std::byte,8192> bytes{};
        unsigned allocs{},frees{};
        void* allocate(std::size_t n,std::size_t alignment) noexcept {
            if(n>bytes.size() || alignment>alignof(std::max_align_t) || allocs) return nullptr;
            ++allocs;return bytes.data();
        }
        void deallocate(void*,std::size_t,std::size_t) noexcept {++frees;}
    };
    using Fault=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,RefAuth,RefArena,Parent,true>;
    static Parent budget(92,cap);static RuntimeDomain domain(100);static Backend backend;static Native native;
    static test::Verifier verifier;static RefArena arena;static CatalogGate gate{backend};static CatalogMedium medium;
    static RefStore store(medium,12,1,1);static RefAccess access(store,gate,100000);static RefAuth auth{access};
    static Fault fault(backend,native,verifier,auth,arena,budget,domain);
    constexpr Fault::Config fc{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,100,{100,200,255}};
    CHECK(store.recover()==ok && fault.start(fc,model,{0,1000})==ok && fault.step()==ok,165);
    gate.runtime=fault.epoch();
    CHECK(fault.deliver({backend.tx,NativeEventKind::refill,48})==ok && fault.step()==ok,166);
    backend.ack=true;CHECK(fault.deliver({backend.tx,NativeEventKind::completion,0})==ok && fault.step()==ok,167);
    auto stamp=store.stamp();CHECK(stamp.ok(),168);
    CatalogRequest make{{rest,1,10},fault.epoch(),90000,*stamp.get(),0};
    auto created=access.create(make,*data.get());CHECK(created.ok(),169);
    make.catalog=created.get()->stamp;make.preset_id=1;
    CHECK(access.select(fault,make,0,1).status==ok && fault.dispatch()==ok,170);
    auth.context=&fault;auth.signal=[](void* p) noexcept {static_cast<Fault*>(p)->signal_protection();};
    auth.signal_at=auth.preset_checks+2;const auto starts=backend.starts;
    CHECK(fault.commit_scene(0)==Status::conflict && auth.preset_checks==auth.signal_at,171);
    CHECK(fault.intent()->protection_latched && !fault.live() && access.reported_selection(fault).empty() && native.cutoff && backend.starts==starts,172);
    CHECK(fault.occupied() && arena.frees==0 && budget.used()==cap,173);
    return 0;
}
static bool token_is(Result<PresetOptionToken> token,std::string_view expected) noexcept {
    return token.ok() && token.get()->view()==expected;
}
static bool selection_is(Result<RefAccess::SelectionSnapshot> snapshot,std::uint32_t expected) noexcept {
    return snapshot.ok() && snapshot.get()->selected==expected;
}
static int manual_reconcile_root() {
    RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),174);
    ScenePreset pulse{100,{255,0,0},{}};pulse.effect.id=EffectId::pulse;pulse.effect.period_ms=100;
    const auto data=ScenePresetCodec::encode(pulse,1);CHECK(data.ok(),175);
    CHECK(f.access.create(f.request(0),*data.get()).ok() && f.access.create(f.request(0),*data.get()).ok(),176);
    CHECK(f.select(1,1).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,177);
    auto ep=f.root.endpoint({rest,1,10});CHECK(ep,178);
    auto on_cmd=OwnerCommand{{rest,1,10},CommandOperation::light,f.root.epoch(),90000,f.root.intent()->stamp.revision,on};
    CHECK(ep->submit(on_cmd,2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok,179);
    const auto live=f.root.live();const auto rev=f.root.intent()->stamp.revision;
    CHECK(live && f.access.reported_selection(f.root).id==1,180);
    // Unrelated edit, then explicit cold re-resolution of exactly the same ID.
    auto changed=pulse;changed.brightness=101;const auto other=ScenePresetCodec::encode(changed,1);CHECK(other.ok(),181);
    CHECK(f.access.replace(f.request(2),*other.get()).ok() && f.access.reported_selection(f.root).empty(),182);
    auto r=f.request(1);auto wrong=r;wrong.preset_id=2;
    CHECK(f.root.reconcile_selection(f.access,wrong)==Status::conflict && f.access.reported_selection(f.root).empty(),183);
    f.auth.live=false;CHECK(f.root.reconcile_selection(f.access,r)==Status::unauthorized && f.access.reported_selection(f.root).empty(),184);f.auth.live=true;
    CHECK(f.root.reconcile_selection(f.access,r)==ok && f.access.reported_selection(f.root).id==1 && f.root.live()==live,185);
    CHECK(f.root.reconcile_selection(f.access,r)==Status::conflict && f.root.intent()->stamp.revision==rev,186);
    // Explicit Manual is a new typed command, not a preference patch or a
    // synthetic ID. Historical native replay must never clear a later selection.
    auto manual=f.request(0);manual.expires_us=90000;
    auto forged=OwnerCommand{manual.peer,CommandOperation::preset_manual,manual.runtime_epoch,manual.expires_us,rev,{}, {manual.catalog.epoch,manual.catalog.generation,0}};
    CHECK(ep->submit(forged,3).status==Status::unauthorized,187);
    f.gate.manual_allowed=false;CHECK(f.access.select_manual(f.root,manual,rev,3).status==Status::unauthorized,212);f.gate.manual_allowed=true;
    auto bad=forged;bad.patch.power=PowerIntent::off;
    CHECK(ep->submit(bad,3).status==Status::invalid && f.root.live()==live,188);
    CHECK(f.access.select_manual(f.root,manual,rev,3).recorded && f.access.reported_selection(f.root).id==1,189);
    CHECK(f.root.reconcile_selection(f.access,r)==Status::busy && f.root.dispatch()==ok && f.access.reported_selection(f.root).id==1,190);
    f.b.now=1000;CHECK(f.root.commit_scene(100)==ok && f.access.reported_selection(f.root).empty() && f.root.live()==live && f.root.intent()->stamp.revision==rev,191);
    CHECK(f.access.select_manual(f.root,manual,rev,3).duplicate && f.root.dispatch()==Status::busy,192);
    CHECK(f.select(1,0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok && f.access.reported_selection(f.root).id==1,193);
    CHECK(f.access.select_manual(f.root,manual,rev,3).duplicate && f.root.dispatch()==Status::busy && f.access.reported_selection(f.root).id==1,194);
    auto home=manual;home.peer.transport=ha;
    CHECK(f.access.select_manual(f.root,home,{},0).status==ok && f.root.dispatch()==ok,195);
    f.gate.deny_manual_at=f.gate.manual_checks+2;
    CHECK(f.root.commit_scene(100)==Status::unauthorized && f.access.reported_selection(f.root).id==1,239);f.gate.deny_manual_at=0;
    CHECK(f.access.select_manual(f.root,home,{},0).status==ok && f.root.dispatch()==ok,240);
    f.gate.allowed=false;CHECK(f.root.commit_scene(100)==Status::unauthorized && f.access.reported_selection(f.root).id==1,196);f.gate.allowed=true;
    home.expires_us=1001;CHECK(f.access.select_manual(f.root,home,{},0).status==ok && f.root.dispatch()==ok,197);
    f.b.now=1001;CHECK(f.root.commit_scene(100)==Status::timeout && f.access.reported_selection(f.root).id==1,198);
    home.expires_us=90000;
    CHECK(f.access.select_manual(f.root,home,{},0).status==ok && f.root.dispatch()==ok,199);
    f.b.now=16667;CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.root.commit_scene(100)==Status::busy,200);
    CHECK(f.finish() && f.root.commit_scene(100)==ok && f.access.reported_selection(f.root).empty(),201);
    CHECK(f.select(1,0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok,202);
    CHECK(f.access.replace(f.request(1),*other.get()).ok() && f.root.reconcile_selection(f.access,f.request(1))==Status::conflict,203);
    CHECK(f.access.replace(f.request(1),*data.get()).ok() && f.root.reconcile_selection(f.access,f.request(1))==ok,204);
    auto current=f.request(0);current.peer.transport=ha;
    CHECK(f.access.select_manual(f.root,current,{},0).status==ok && f.root.dispatch()==ok,205);
    auto off_cmd=on_cmd;off_cmd.patch=off;off_cmd.revision=f.root.intent()->stamp.revision;
    CHECK(ep->submit(off_cmd,9).status==ok && f.root.commit_scene(0)==Status::busy && !f.root.live(),206);
    CHECK(f.root.step()==ok && f.finish() && f.b.grb==0 && f.access.reported_selection(f.root).id==1,207);
    CHECK(f.access.select_manual(f.root,current,{},0).status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok && f.access.reported_selection(f.root).empty(),208);
    CHECK(!f.root.intent()->requested_on && f.root.intent()->preferred_brightness==100,209);
    CHECK(f.access.erase(f.request(2)).ok() && f.root.reconcile_selection(f.access,f.request(1))==Status::conflict,210);
    CHECK(f.retire() && f.root.reconcile_selection(f.access,r)==Status::conflict,211);
    // Separate HA fixture: actual stable wire command decoding and coherent
    // option/state snapshot from one cold ready-generation read.
    RefFixture h;CHECK(h.start()==ok && h.root.step()==ok && h.finish(),213);
    auto req=h.request(0);req.peer.transport=ha;
    auto empty=h.access.snapshot_selection(h.root,req);
    CHECK(empty.ok() && empty.get()->option_count()==1 && token_is(empty.get()->state(),"Manual"),214);
    CHECK(h.access.create(h.request(0),*data.get()).ok() && h.access.create(h.request(0),*other.get()).ok(),215);
    req=h.request(0);req.peer.transport=ha;
    const auto reads=h.medium.reads;
    auto snap=h.access.snapshot_selection(h.root,req);
    CHECK(snap.ok() && h.medium.reads==reads+1 && snap.get()->option_count()==3 && token_is(snap.get()->option(0),"Manual") && token_is(snap.get()->option(1),"preset-0001") && token_is(snap.get()->option(2),"preset-0002"),216);
    CHECK(snap.get()->option(3).status()==Status::invalid && token_is(snap.get()->state(),"Manual"),217);
    for(auto invalid:{"manual","preset-0","preset-0000","preset-00001","preset-4294967295","preset-9999999999","preset-0001 ","preset-+001"})
        CHECK(h.access.select_option(h.root,req,invalid).status==Status::invalid,218);
    auto max_id=PresetOptionToken::decode("preset-4294967294");
    CHECK(token_is(PresetOptionToken::encode(UINT32_MAX-1),"preset-4294967294") && max_id.ok() && *max_id.get()==UINT32_MAX-1,219);
    for (std::uint32_t id=0;id<65536;++id) {
        auto token=PresetOptionToken::encode(id);CHECK(token.ok(),241);
        auto decoded=PresetOptionToken::decode(token.get()->view());CHECK(decoded.ok() && *decoded.get()==id,242);
    }
    CHECK(h.access.select_option(h.root,req,"preset-0001").status==ok && h.root.dispatch()==ok && selection_is(h.access.snapshot_selection(h.root,req),0),220);
    CHECK(h.root.commit_scene(0)==ok && selection_is(h.access.snapshot_selection(h.root,req),1) && !h.root.intent()->requested_on,221);
    h.gate.observe_allowed=false;CHECK(h.access.snapshot_selection(h.root,req).status()==Status::unauthorized,222);h.gate.observe_allowed=true;
    h.gate.deny_read_at=h.gate.reads_policy+2;CHECK(h.access.snapshot_selection(h.root,req).status()==Status::unauthorized,223);h.gate.deny_read_at=0;
    CHECK(h.access.select_option(h.root,req,"Manual").status==ok && h.root.dispatch()==ok && h.root.commit_scene(0)==ok && selection_is(h.access.snapshot_selection(h.root,req),0),224);
    CHECK(h.access.select_option(h.root,req,"preset-0002").status==ok && h.root.dispatch()==ok && h.root.commit_scene(0)==ok,225);
    h.medium.lost_ack=true;CHECK(h.access.erase(h.request(2)).status()==Status::timeout && h.access.snapshot_selection(h.root,req).status()==Status::busy,226);
    h.medium.lost_ack=false;CHECK(h.store.recover()==ok && h.access.snapshot_selection(h.root,req).status()==Status::conflict,227);
    req=h.request(0);req.peer.transport=ha;
    auto after_delete=h.access.snapshot_selection(h.root,req);
    CHECK(after_delete.ok() && after_delete.get()->option_count()==2 && after_delete.get()->selected==0 && token_is(after_delete.get()->option(1),"preset-0001"),228);
    CHECK(h.root.reconcile_selection(h.access,h.request(2))==Status::invalid,229);
    CHECK(h.retire() && h.access.snapshot_selection(h.root,req).status()==Status::conflict,230);
    // Sticky final-policy protection must veto association-only operations.
    // Static fixtures intentionally retain quarantined graphs, not fake frees.
    static RefFixture m;CHECK(m.start()==ok && m.root.step()==ok && m.finish(),231);
    CHECK(m.access.create(m.request(0),*data.get()).ok() && m.select(1,0).status==ok && m.root.dispatch()==ok && m.root.commit_scene(0)==ok,232);
    auto mr=m.request(0);mr.peer.transport=ha;
    CHECK(m.access.select_manual(m.root,mr,{},0).status==ok && m.root.dispatch()==ok,233);
    m.auth.context=&m.root;m.auth.signal=[](void* p) noexcept {static_cast<RefRoot*>(p)->signal_protection();};m.auth.signal_at=m.auth.preset_checks+2;
    CHECK(m.root.commit_scene(0)==Status::conflict && m.root.intent()->protection_latched && m.n.cutoff && m.root.occupied() && m.alloc.frees==0,234);
    CHECK(m.access.snapshot_selection(m.root,mr).status()==Status::conflict,235);
    static RefFixture q;CHECK(q.start()==ok && q.root.step()==ok && q.finish(),236);
    CHECK(q.access.create(q.request(0),*data.get()).ok() && q.select(1,0).status==ok && q.root.dispatch()==ok && q.root.commit_scene(0)==ok && q.access.create(q.request(0),*other.get()).ok(),237);
    q.auth.context=&q.root;q.auth.signal=m.auth.signal;q.auth.ordinary_signal_at=q.auth.ordinary_checks+1;
    CHECK(q.root.reconcile_selection(q.access,q.request(1))==Status::conflict && q.root.intent()->protection_latched && q.n.cutoff && q.root.occupied() && q.alloc.frees==0,238);
    return 0;
}
int main() {
    Fixture f;
    auto invalid=cfg;invalid.mic_mask=1;
    CHECK(f.start(invalid)==Status::invalid && !f.root.occupied() && f.alloc.allocs==0,1);
    auto tiny=cfg;tiny.envelope.bytes=1;
    CHECK(f.start(tiny)==Status::resource_limit && f.b.registrations==0 && f.alloc.allocs==0,2);
    auto r=Root::resident(cfg);CHECK(r.ok() && r.get()->bytes==Root::graph_bytes()+cfg.external_bytes,3);
    f.alloc.fail=true;CHECK(f.start()==Status::resource_limit && f.budget.used()==ResourceCredits{} && !f.root.occupied() && f.alloc.frees==0,4);
    f.alloc.fail=false;CHECK(f.start()==ok && f.root.epoch()==8 && f.root.occupied() && f.budget.used()==cap,5);
    CHECK(f.start()==Status::conflict && f.alloc.allocs==2,6);
    auto a=f.root.endpoint({rest,1,10});auto h=f.root.endpoint({ha,1,10});CHECK(a && h && !f.root.endpoint({static_cast<ControlTransport>(99),1,10}),7);
    CHECK(a->submit(f.cmd(ha,on),0).status==Status::conflict && h->submit(f.cmd(rest,on,0),1).status==Status::conflict,8);
    auto denied=f.cmd(rest,on,0);denied.operation=CommandOperation::mic_enable;denied.patch={};
    CHECK(a->submit(denied,1).status==Status::unauthorized && f.n.starts==0,9);
    CHECK(!f.root.intent()->requested_on && f.root.step()==ok && f.finish() && f.b.grb==0,10);
    CHECK(a->submit(f.cmd(rest,on,0),2).status==ok && f.root.dispatch()==ok && f.root.commit_scene(100)==ok,11);
    f.b.now=3;
    CHECK(f.root.render_frame()==ok && f.root.step()==ok && f.finish() && f.b.grb==0x3a0d64U,12);
    // Exact local scope, rejected proof retains a claim until absence proof.
    auto local=f.root.local_endpoint(1);auto wrong_local=f.root.local_endpoint(2);
    CHECK(local && wrong_local && !f.root.local_endpoint(0) && !f.root.endpoint({rest,0,10}),56);
    f.auth.allow_all=true;auto foreign=f.cmd(rest,on,f.root.intent()->stamp.revision);
    foreign.peer.session=11;CHECK(a->submit(foreign,6).status==Status::conflict,57);
    foreign.peer.session=10;foreign.peer.principal=2;CHECK(a->submit(foreign,6).status==Status::conflict,58);
    f.auth.allow_all=false;
    auto g=local->prepare(1);CHECK(g.ok() && local->prepare(2).status()==Status::busy,13);
    CHECK(local->start(test::Proof{*g.get(),false})==Status::unauthorized && f.n.starts==0,14);
    CHECK(local->start(test::Proof{*g.get(),true})==Status::conflict && local->prepare(2).status()==Status::busy,15);
    f.n.absence=true;CHECK(f.root.step()==ok,16);
    auto next=local->prepare(2);CHECK(next.ok() && next.get()->token.capture_epoch>g.get()->token.capture_epoch,17);
    CHECK(wrong_local->start(test::Proof{*next.get(),true})==Status::conflict && f.n.starts==0,59);
    CHECK(local->start(test::Proof{*next.get(),true})==ok && f.n.starts==1 && f.n.context,18);
    CHECK(local->prepare(3).status()==Status::busy,19);
    auto m=f.mute(rest);CHECK(a->submit(m,3).status==ok && f.n.stops==1,20);
    f.n.stopped=f.n.released=true;CHECK(f.root.step()==ok && f.n.context && local->prepare(3).status()==Status::busy,21);
    f.n.readers_detached=true;CHECK(f.root.step()==ok && !f.n.context,22);
    auto again=local->prepare(3);CHECK(again.ok(),23);
    CHECK(a->submit(m,3).duplicate && local->start(test::Proof{*again.get(),true})==ok && f.n.starts==2,24);
    // Start retirement while TX and mic capture active; no early free.
    f.b.now=16667;CHECK(f.root.render_frame()==ok && f.root.step()==ok,25);
    const auto old=f.b.tx;CHECK(f.root.begin_retire(100000)==ok && !f.root.endpoint({rest,1,10}),26);
    CHECK(f.root.deliver({old,NativeEventKind::refill,48})==Status::conflict && f.root.retire_step()==Status::busy && f.alloc.frees==0 && f.budget.used()==cap,27);
    // A second real root cannot claim the same parent budget while first lives.
    Backend other_b;Native other_n;test::Verifier other_v;Auth other_a;Allocator other_alloc{f.budget};
    Root other(other_b,other_n,other_v,other_a,other_alloc,f.budget,f.domain);
    CHECK(other.start(cfg,model,{0,1000})==Status::conflict && other_alloc.allocs==0,28);
    // Even a distinct test domain with a distinct epoch seed cannot reuse
    // the charged envelope before actual graph destruction.
    RuntimeDomain another_domain(100); Root competitor(other_b,other_n,other_v,other_a,other_alloc,f.budget,another_domain);
    CHECK(competitor.start(cfg,model,{0,1000})==Status::resource_limit && other_alloc.allocs==0,49);
    f.b.stopped=f.b.detached=f.b.released=f.n.stopped=f.n.released=f.n.quiet=true;
    CHECK(f.root.retire_step()==Status::busy && f.n.context && f.budget.used()==cap,29);
    f.n.readers_detached=true;
    CHECK(f.root.retire_step()==ok && !f.root.occupied() && !f.root.epoch() && f.alloc.frees==1 && f.alloc.held_on_free && f.budget.used()==ResourceCredits{},30);
    CHECK(a->submit(f.cmd(rest,on,0),4).status==Status::conflict && f.root.deliver({old,NativeEventKind::completion,0})==Status::conflict,31);
    CHECK(f.start()==ok && f.root.epoch()>again.get()->token.capture_epoch && !f.root.intent()->requested_on && f.n.starts==2,32);
    auto new_a=f.root.endpoint({rest,1,10});CHECK(new_a && a->submit(f.cmd(rest,on,0),5).status==Status::conflict,33);
    auto stale=f.cmd(rest,on,0);stale.epoch=8;CHECK(a->submit(stale,5).status==Status::conflict && f.root.deliver({old,NativeEventKind::completion,0})==Status::conflict,34);
    CHECK(f.root.step()==ok && f.finish() && f.b.grb==0,35);
    CHECK(local->mute()==Status::conflict && local->prepare(4).status()==Status::conflict &&
        local->start(test::Proof{*again.get(),true})==Status::conflict,60);
    auto new_w=f.root.endpoint({ws,1,10});CHECK(new_w,76);
    auto request=f.cmd(rest,on,0);auto retry=request;retry.peer.transport=ws;
    CHECK(new_a->submit(request,10).status==ok && new_w->submit(retry,10).duplicate,77);
    CHECK(new_a->submit(f.cmd(rest,off,0),11).status==ok && f.root.dispatch()==Status::conflict && !f.root.intent()->requested_on,78);
    auto new_local=f.root.local_endpoint(1);CHECK(new_local,61);
    auto unused=new_local->prepare(1);CHECK(unused.ok(),36);
    f.n.absence=false;CHECK(f.root.begin_retire(100000)==ok,37);f.proofs();
    CHECK(f.root.retire_step()==Status::busy && f.budget.used()==cap && f.alloc.frees==1,38);
    f.n.absence=true;CHECK(f.root.retire_step()==ok && f.budget.used()==ResourceCredits{} && f.alloc.frees==2,39);
    // A separately constructed root may now consume returned envelope.
    CHECK(other.start(cfg,model,{0,1000})==ok && other.occupied() && other.epoch()>unused.get()->token.capture_epoch,40);
    CHECK(other.begin_retire(100000)==ok,41);
    other_b.stopped=other_b.detached=other_b.released=other_n.stopped=other_n.released=other_n.readers_detached=other_n.quiet=true;
    CHECK(other.retire_step()==ok && other_alloc.held_on_free && f.budget.used()==ResourceCredits{},42);
    // Cross-thread callback and protection notifications on stable root.
    // No graph pointer access from protection producer; no post-retire reuse.
    CHECK(f.start()==ok && f.root.step()==ok,43);
    Status delivered=Status::invalid;
    std::thread cb([&]{delivered=f.root.deliver({f.b.tx,NativeEventKind::refill,48});});cb.join();
    CHECK(delivered==ok && f.root.step()==ok,44);f.b.ack=true;
    CHECK(f.root.deliver({f.b.tx,NativeEventKind::completion,0})==ok && f.root.step()==ok,45);
    CHECK(f.root.begin_retire(100000)==ok,46);f.proofs();
    CHECK(f.root.retire_step()==ok && f.budget.used()==ResourceCredits{},47);
    std::thread protection([&]{f.root.signal_protection();});protection.join();
    CHECK(f.start()==Status::conflict && f.budget.used()==ResourceCredits{},48);
    CHECK(other.start(cfg,model,{0,1000})==Status::conflict,50);
    // One domain slot even when parent budget could accommodate two graphs.
    Parent roomy(92,{40000,200});RuntimeDomain domain(200);
    Backend b1,b2;Native n1,n2;test::Verifier v1,v2;Auth a1,a2;Allocator al1{roomy},al2{roomy};
    Root one(b1,n1,v1,a1,al1,roomy,domain), two(b2,n2,v2,a2,al2,roomy,domain);
    CHECK(one.start(cfg,model,{0,1000})==ok && two.start(cfg,model,{0,1000})==Status::conflict && al2.allocs==0,51);
    CHECK(one.begin_retire(100000)==ok,52);
    b1.detached=b1.released=n1.stopped=n1.released=n1.readers_detached=n1.quiet=true;
    CHECK(one.retire_step()==ok && two.start(cfg,model,{0,1000})==ok,53);
    CHECK(two.begin_retire(100000)==ok,54);
    b2.detached=b2.released=n2.stopped=n2.released=n2.readers_detached=n2.quiet=true;
    CHECK(two.retire_step()==ok && roomy.used()==ResourceCredits{},55);
    // A proof can be withdrawn after scheduler retirement but before graph
    // destruction. Parent credit remains held even after inner credit return.
    Fixture held;CHECK(held.start()==ok && held.root.begin_retire(100000)==ok,62);
    held.proofs();held.n.quiet_fail_at=6;
    CHECK(held.root.retire_step()==Status::busy && held.n.quiet_calls==6 && held.root.occupied() && held.alloc.frees==0 && held.budget.used()==cap,63);
    held.n.quiet_fail_at=0;
    CHECK(held.root.retire_step()==ok && held.alloc.held_on_free && held.budget.used()==ResourceCredits{},64);
    // Stable router permits rejected invocations during lifetime transition;
    // no graph pointer access after close. The raw native context still needs
    // all detach proofs; these calls intentionally exercise only the router.
    Fixture race;CHECK(race.start()==ok,65);
    const NativeOutputEvent stale_event{{race.root.epoch()-1,3,1},NativeEventKind::completion,0};
    std::atomic<bool> go{false},wrong_result{false};
    std::thread stale_cb([&]{while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
        for(unsigned i=0;i<10000;++i) if(race.root.deliver(stale_event)!=Status::conflict) wrong_result.store(true,std::memory_order_release);});
    go.store(true,std::memory_order_release);const auto retiring=race.root.begin_retire(100000);race.proofs();
    auto retired=race.root.retire_step();stale_cb.join();
    CHECK(retiring==ok && !wrong_result.load(std::memory_order_acquire) && (retired==ok || retired==Status::busy),66);
    if(retired==Status::busy) retired=race.root.retire_step();
    CHECK(retired==ok && race.budget.used()==ResourceCredits{},67);
    // Ambiguous native attach faults retain the graph and envelope. A static
    // arena models quarantine until reset, not an automatic recovery path.
    struct Arena {
        alignas(std::max_align_t) std::array<std::byte,8192> bytes{};
        unsigned allocs{},frees{};
        void* allocate(std::size_t n,std::size_t a) noexcept {
            if(n>bytes.size() || a>alignof(std::max_align_t) || allocs) return nullptr;
            ++allocs;return bytes.data();
        }
        void deallocate(void*,std::size_t,std::size_t) noexcept {++frees;}
    };
    using FaultRoot=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,Backend,Native,test::Verifier,Auth,Arena,Parent>;
    static Parent fault_budget(93,cap);static RuntimeDomain fault_domain(300);static Backend fb;static Native fn;
    static test::Verifier fv;static Auth fa;static Arena arena;static FaultRoot failed(fb,fn,fv,fa,arena,fault_budget,fault_domain);
    constexpr FaultRoot::Config fc{cap,{100,20},{20,5},{40,10},100,20,1,2,20000000,200000,1000,100000,100000,100000,1,100,{100,200,255}};
    fb.fail_register=true;
    CHECK(failed.start(fc,model,{0,1000})==Status::driver_fault && failed.occupied() && arena.allocs==1 && arena.frees==0 && fault_budget.used()==cap && fb.registrations==1 && fn.cutoff,68);
    CHECK(!failed.endpoint({rest,1,10}) && failed.deliver({{failed.epoch(),3,1},NativeEventKind::completion,0})==Status::conflict,69);
    fb.stopped=fb.detached=fb.released=fn.stopped=fn.released=fn.readers_detached=fn.quiet=true;
    CHECK(failed.retire_step()==Status::driver_fault && failed.occupied() && arena.frees==0 && fault_budget.used()==cap,70);
    CHECK(failed.start(fc,model,{0,1000})==Status::conflict,71);
    // Deadline includes the final graph destruction decision, not merely
    // the scheduler transition. Never re-use an expired held envelope.
    static Parent late_budget(94,cap);static RuntimeDomain late_domain(400);static Backend lb;static Native ln;
    static test::Verifier lv;static Auth la;static Arena late_arena;static FaultRoot late(lb,ln,lv,la,late_arena,late_budget,late_domain);
    CHECK(late.start(fc,model,{0,1000})==ok && late.begin_retire(100)==ok,72);
    lb.detached=lb.released=ln.stopped=ln.released=ln.readers_detached=ln.quiet=true;ln.quiet_fail_at=6;
    CHECK(late.retire_step()==Status::busy && late.occupied() && late_arena.frees==0,73);
    lb.now=100;ln.quiet_fail_at=0;
    CHECK(late.retire_step()==Status::timeout && late.occupied() && late_budget.used()==cap && late_arena.frees==0,74);
    CHECK(late.retire_step()==Status::conflict && late.start(fc,model,{0,1000})==Status::conflict,75);
    // Root-owned rendering and audio: no caller final-code array or consumer.
    Fixture music;auto mc=cfg;mc.modulation={AudioChannel::peak,256,0,32768,100,100};mc.audio_age_us=20000;
    auto bad_mc=mc;bad_mc.modulation.attack_us=0;
    CHECK(music.start(bad_mc)==Status::invalid && !music.root.occupied(),79);
    CHECK(music.start(mc)==ok && music.root.step()==ok && music.finish() && music.b.grb==0,80);
    auto me=music.root.endpoint({rest,1,10});auto ml=music.root.local_endpoint(1);CHECK(me && ml,81);
    auto ms=ml->prepare(1);CHECK(ms.ok() && ml->start(test::Proof{*ms.get(),true})==ok,82);
    const std::array<std::uint32_t,audio_hop> silence{};
    music.b.now=1;CHECK(music.n.context->publish(music.n.current,0,1,silence)==ok && music.root.step()==ok,83);
    music.b.now=2;CHECK(music.n.context->publish(music.n.current,256,2,silence)==ok && music.root.step()==ok && !music.root.intent()->requested_on && music.root.render_frame()==Status::conflict,84);
    CHECK(me->submit(music.cmd(rest,on,0),1).status==ok && music.root.dispatch()==ok && music.root.commit_scene(100)==ok,85);
    music.b.now=3;CHECK(music.root.render_frame()==ok && music.root.render_frame()==Status::busy && music.root.step()==ok && music.finish() && music.b.grb==0x3a0d64U,86);
    music.b.now=16667;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0,87);
    CHECK(music.root.render_frame()==Status::busy,88);
    music.b.now=33334;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x3a0d64U,89);
    auto stats=music.root.pacing_stats();CHECK(stats && stats->completed==3 && stats->opportunities==3 && stats->missed==0,90);
    music.b.now=33335;CHECK(music.n.context->publish(music.n.current,512,33335,silence)==ok && music.root.step()==ok,91);
    music.b.now=33336;CHECK(music.n.context->publish(music.n.current,768,33336,silence)==ok && music.root.step()==ok,92);
    music.b.now=50000;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x3a0d64U,93);
    music.b.now=50001;CHECK(music.n.context->publish(music.n.current,1024,50001,silence)==ok && music.root.step()==ok,94);
    music.b.now=66667;CHECK(music.root.render_frame()==ok,95);
    // Mute after candidate generation, before TX: only the unmodulated scene
    // is eligible, and native stop still waits for actual reader proof.
    CHECK(ml->mute()==ok && music.n.stops==1 && music.root.step()==ok && music.finish() && music.b.grb==0x3a0d64U && music.n.context,96);
    music.n.stopped=music.n.released=music.n.readers_detached=true;CHECK(music.root.step()==ok && !music.n.context,97);
    // Rejected scene commit must render old committed color, not new intent.
    LightPatch red{{},100,Rgb8{255,0,0}};
    CHECK(me->submit(music.cmd(rest,red,music.root.intent()->stamp.revision),2).status==ok && music.root.dispatch()==ok,98);
    music.auth.live=false;CHECK(music.root.commit_scene(100)==Status::unauthorized,99);music.auth.live=true;
    music.b.now=83334;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x3a0d64U,100);
    CHECK(music.alloc.allocs==1 && music.alloc.frees==0 && music.budget.used()==cap,101);
    music.b.now=83335;auto restarted=ml->prepare(2);CHECK(restarted.ok() && restarted.get()->token.capture_epoch>ms.get()->token.capture_epoch && ml->start(test::Proof{*restarted.get(),true})==ok,111);
    CHECK(music.n.context->publish(ms.get()->token,0,83335,silence)==Status::conflict,112);
    CHECK(me->submit(music.cmd(rest,{PowerIntent::on,100,Rgb8{255,0,0}},music.root.intent()->stamp.revision),3).status==ok && music.root.dispatch()==ok && music.root.commit_scene(100)==ok,113);
    music.b.now=100000;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x006400U,114);
    music.b.now=100001;CHECK(music.n.context->publish(music.n.current,0,100001,silence)==ok && music.root.step()==ok,115);
    music.b.now=100002;CHECK(music.n.context->publish(music.n.current,256,100002,silence)==ok && music.root.step()==ok,116);
    music.b.now=116667;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x006400U,117);
    music.b.now=116668;CHECK(music.n.context->publish(music.n.current,512,116668,silence)==ok && music.root.step()==ok,118);
    music.b.now=133334;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0,119);
    music.b.now=133335;CHECK(me->submit(music.cmd(rest,{{},100,Rgb8{0,255,0}},music.root.intent()->stamp.revision),4).status==ok && music.root.dispatch()==ok && music.root.commit_scene(100)==ok,120);
    music.b.now=150000;CHECK(music.root.render_frame()==ok && music.root.step()==ok && music.finish() && music.b.grb==0x640000U,121);
    CHECK(music.n.starts==2 && music.alloc.allocs==1 && music.alloc.frees==0,122);
    music.b.now=150001;CHECK(music.n.context->publish(music.n.current,768,150001,silence)==ok && music.root.step()==ok,123);
    music.b.now=166667;CHECK(music.root.render_frame()==ok,124);
    music.verifier.live=false;CHECK(music.root.step()==ok && music.finish() && music.b.grb==0x640000U && music.n.stops==2,125);
    music.verifier.live=true;music.n.stopped=music.n.released=music.n.readers_detached=true;
    CHECK(music.root.step()==ok && !music.n.context && music.n.starts==2,126);
    CHECK(music.root.begin_retire(180000)==ok,102);music.proofs();CHECK(music.root.retire_step()==ok && music.alloc.held_on_free && music.budget.used()==ResourceCredits{},103);
    // Independent power bound on the actual wire code, after generated fill.
    Fixture limited;constexpr std::array<PortBudget,1> low{{{1,1,255,255,255,50}}};
    CHECK(limited.root.start(cfg,low,{0,50})==ok && limited.root.step()==ok && limited.finish(),104);
    auto le=limited.root.endpoint({rest,1,10});CHECK(le && le->submit(limited.cmd(rest,on,0),1).status==ok && limited.root.dispatch()==ok && limited.root.commit_scene(100)==ok,105);
    limited.b.now=3;CHECK(limited.root.render_frame()==ok && limited.root.step()==ok && limited.finish(),106);
    auto wire=limited.b.grb;CHECK(wire!=0 && wire!=0x3a0d64U && 1+(wire&255U)+((wire>>8)&255U)+((wire>>16)&255U)<=50,107);
    CHECK(le->submit(limited.cmd(rest,off,limited.root.intent()->stamp.revision),2).status==ok && limited.root.render_frame()==Status::conflict && limited.root.step()==ok && limited.finish() && limited.b.grb==0,108);
    CHECK(limited.root.begin_retire(100000)==ok,109);limited.proofs();CHECK(limited.root.retire_step()==ok && limited.budget.used()==ResourceCredits{},110);
    if (const auto result=reference_root();result!=0) return result;
    if (const auto result=manual_reconcile_root();result!=0) return result;
#ifdef LUMA_MQTT_PRESET_ROOT_TEST
    if (const auto result=mqtt_preset_root_cases();result!=0) return result;
#endif
    std::printf("126 baseline + 47 reference + 69 manual/reconcile/HA-value groups; graph=%zu reference_graph=%zu bytes root=%zu bytes domain=%zu bytes\n",Root::graph_bytes(),RefRoot::graph_bytes(),sizeof(Root),sizeof(RuntimeDomain));
}
