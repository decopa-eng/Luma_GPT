#include "runtime_control.hpp"
#include "preset_catalog_access.hpp"
#include "runtime_scheduler.hpp"
#include "local_consent_authority.hpp"
#include "audio_feature_consumer.hpp"
#include "restartable_audio_port.hpp"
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
constexpr AudioCaptureToken token{7,8};
using Ingress=AudioIngress<2>;
struct Native {
    Ingress* context{};
    AudioCaptureToken current{};
    bool fail{},absence{};
    void (*during_start)(void*) noexcept {}; void* arg{};
    AudioCaptureToken stop{};
    unsigned starts{},stops{};
    bool stopped{},released{},readers_detached{},cutoff{},quiet{};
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
    Status verify_quiescent(std::uint64_t) noexcept {return quiet?ok:Status::busy;}
    Status verify_worker_idle(std::uint64_t) noexcept {return ok;}
};
struct Backend {
    TxToken tx{},stop{};
    std::uint64_t now{};
    unsigned starts{},stops{},detaches{};
    std::uint32_t grb{};
    bool final{},ack{},stopped{},detached{},released{};
    Status register_callbacks(std::uint64_t) noexcept {return ok;}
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
using Issuer=ExclusiveLeaseTable<6,std::uint64_t,true>;
using AudioPort=RestartableAudioPort<Ingress,Native>;
using Authority=test::Authority;
using Interlock=MaintenanceInterlock<Issuer,AudioPort,Authority>;
using Port=LeasedOutputPort<Issuer,Backend>;
using Output=OutputOwner<1,1,48,4,2,Port>;
using Scheduler=RuntimeScheduler<Output,Port,Interlock>;
using Consumer=AudioFeatureConsumer<AudioPort,Interlock>;
using Ledger=ReservationLedger<6>;
// Actual catalog store/access with modeled persistent medium and shared runtime clock.
using Cat=PresetCatalog<3>;
struct CatalogGate {
    Backend& b;
    bool allow{true};
    unsigned checks{},deny_at{},signal_at{};
    Scheduler* scheduler{};
    std::uint64_t now_us() const noexcept {return b.now;}
    std::uint64_t epoch() const noexcept {return 7;}
    bool permits(const CatalogRequest& r,CatalogAction) noexcept {
        ++checks;
        if (scheduler && checks==signal_at) scheduler->signal_protection();
        return allow && checks!=deny_at && r.peer.principal==1 && r.peer.session==10;
    }
    bool write_ready(const CatalogRequest&) noexcept {return true;}
};
struct Medium {
    CatalogGate& gate;Cat::Bytes bytes{Cat::empty()};const void* owner{};
    std::uint64_t generation{1};unsigned reads{},writes{};
    bool deny_on_read{},lost_ack{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Cat::Bytes& out,std::uint64_t& g) noexcept {
        if(owner!=who) return Status::unauthorized;
        ++reads;out=bytes;g=generation;
        if(deny_on_read) gate.allow=false;
        return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        if(owner!=who || generation!=expected) return Status::conflict;
        bytes=next;++generation;++writes;return lost_ack?Status::timeout:ok;
    }
    Status matches(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        return owner==who && expected==generation && next==bytes?ok:Status::conflict;
    }
};
using Store=luma::storage::PresetStore<3,Medium>;
using Access=PresetCatalogAccess<Store,CatalogGate,8>;
struct Auth {
    bool live{true};
    Access* access{};
    bool permits(const OwnerCommand& c) noexcept {return live && c.peer.principal==1 && c.peer.session==10;}
    bool permits_preset(const OwnerCommand& c) noexcept {return access && access->permits_preset(c);}
};
using Control=RuntimeControl<2,4,2,Output,Port,Interlock,Authority,Auth,Ledger>;
constexpr ResourceCredits intent_cost{20,5}, scene_cost{40,10};
constexpr auto rest=ControlTransport::rest, ws=ControlTransport::websocket, mqtt=ControlTransport::mqtt, ha=ControlTransport::home_assistant;
constexpr LightPatch on{PowerIntent::on,{},{}}, off{PowerIntent::off,{},{}}, blue{{},{},Rgb8{0,0,255}}, dim{{},40,{}};
template<bool Tagged=false>
struct FixtureT {
    using Runtime=RuntimeControl<2,4,2,Output,Port,Interlock,Authority,Auth,Ledger,Tagged>;
    static constexpr std::uint32_t external=100+sizeof(Consumer)+sizeof(Interlock)+sizeof(Authority)+sizeof(test::Verifier)+sizeof(Runtime)+sizeof(Ledger)+sizeof(Issuer)+sizeof(Auth);
    Ledger ledger; Issuer issuer{ledger,3}; Backend b; Native n; AudioPort audio{n,7,{100,20}};
    test::Verifier verifier; Authority authority{verifier,7,100000,0}; Interlock safety{issuer,audio,7,authority};
    Auth auth; ResourceCredits cost; ReservationHandle led; Port port; Output output; Scheduler scheduler; Runtime control;
    ResourceCredits audio_cost; ReservationHandle mic;
    static ResourceCredits credit() noexcept {auto r=Scheduler::credits(external,20);return *r.get();}
    static ReservationHandle claim(Issuer& i,std::uint32_t mask,ResourceCredits c) noexcept {auto r=i.claim(mask,c,0,1);return *r.get();}
    static constexpr ResourceCredits capture_cost{100,20};
    static ResourceCredits total(ResourceCredits a,ResourceCredits b) noexcept {return {a.bytes+b.bytes,a.cycles+b.cycles};}
    ResourceCredits base(ResourceCredits metadata={},bool mic_held=true) const noexcept {return total(total(cost,mic_held?audio_cost:ResourceCredits{}),metadata);}
    static ResourceCredits audio_credit(const AudioPort& p) noexcept {auto r=p.minimum_audio_credits();return *r.get();}
    explicit FixtureT(ResourceCredits cap={140,35},std::uint64_t scene_ttl=100000) noexcept
        : ledger(7,total(total(credit(),capture_cost),cap)),cost(credit()),led(claim(issuer,1,cost)),port(issuer,b,led,7,3),
          output(port,7,1,2,3,0,20000000,led.sequence,Output::storage_bytes()),scheduler(output,port,safety,7,0,200000,1000),
          control(output,port,safety,authority,scheduler,auth,ledger,7,0,100000,scene_ttl,1,intent_cost,scene_cost,100,{100,200,255}),
          audio_cost(audio_credit(audio)),mic(claim(issuer,2,audio_cost)) {}
    bool start() noexcept {
        constexpr std::array<PortBudget,1> model{{{1,1,255,255,255,1000}}};
        return control.bound() && scheduler.activate(1,external,20)==ok && scheduler.install_model(1,model,{0,1000})==ok && control.step()==ok && finish();
    }
    OwnerCommand cmd(ControlTransport t,LightPatch p,std::optional<std::uint64_t> rev={},std::uint64_t expires=90000) const noexcept {
        return {{t,1,10},CommandOperation::light,7,expires,rev,p};
    }
    LocalConsentScope grant(std::uint64_t e,std::uint64_t event,ReservationHandle h) const noexcept {
        return {1,event,authority.generation(),{7,e},h,2,audio_cost,b.now+100000};
    }
    Status send(NativeOutputEvent e) noexcept {return port.deliver(e,[&](NativeOutputEvent v) noexcept {return output.publish(v);});}
    bool finish() noexcept {
        if(send({b.tx,NativeEventKind::refill,48})!=ok || control.step()!=ok) return false;
        b.ack=true;return send({b.tx,NativeEventKind::completion,0})==ok && control.step()==ok;
    }
    Status prepare(FinalRgb8 code={100,200,255}) noexcept {
        auto live=control.live();if (!live) return Status::conflict;
        auto t=control.poll();if (!t.ok()) return t.status();
        const std::array<FinalRgb8,1> codes{{code}};
        return control.prepare(*t.get(),*live,codes);
    }
    bool turn_on() noexcept {
        auto c=cmd(rest,on,control.intent().stamp.revision);
        return control.submit(c,1).status==ok && control.dispatch()==ok && control.commit_scene(100)==ok;
    }
};
using Fixture=FixtureT<>;
// Adapter binds exact peer and runtime epoch; no optimistic publication.
template<bool Tagged>
struct CatalogEndpoint {
    FixtureT<Tagged>& fixture;
    OwnerCommand observed{};
    struct Endpoint {
        CatalogEndpoint& root;CommandPeer peer;
        AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) const noexcept {
            if (c.epoch!=root.fixture.control.intent().stamp.epoch || c.peer.transport!=peer.transport ||
                c.peer.principal!=peer.principal || c.peer.session!=peer.session) return {Status::conflict};
            root.observed=c;return root.fixture.control.submit(c,id);
        }
    };
    std::optional<Endpoint> endpoint(CommandPeer p) noexcept {return Endpoint{*this,p};}
    auto intent() const noexcept {return std::optional{fixture.control.intent()};}
};
int tagged_runtime_cases() {
    FixtureT<true> f;
    CatalogGate gate{f.b};Medium medium{gate};Store store(medium,11,1,1);Access access(store,gate,100000);
    f.auth.access=&access;gate.scheduler=&f.scheduler;CatalogEndpoint<true> endpoint{f};
    CHECK(f.start() && store.recover()==ok,111);
    const ScenePreset preset{100,{100,200,255},{}};
    auto encoded=ScenePresetCodec::encode(preset,1);CHECK(encoded.ok(),112);
    auto stamp=store.stamp();CHECK(stamp.ok(),113);
    CatalogRequest r{{rest,1,10},7,90000,*stamp.get(),0};
    auto first=access.create(r,*encoded.get());CHECK(first.ok(),114);r.catalog=first.get()->stamp;
    auto second=access.create(r,*encoded.get());CHECK(second.ok(),115);r.catalog=second.get()->stamp;r.preset_id=1;
    const auto submit=[&](std::uint64_t id) noexcept {return access.select(endpoint,r,f.control.intent().stamp.revision,id);};
    CHECK(submit(1).status==ok && f.control.dispatch()==ok && f.control.commit_scene(0)==ok,116);
    CHECK(!f.control.intent().requested_on && !f.output.armed() && access.reported_selection(f.control).id==1,117);
    const auto initial=f.control.last_scene();CHECK(initial.has_value(),118);
    r.preset_id=2;CHECK(submit(2).status==ok && f.control.dispatch()==ok && f.control.commit_scene(0)==ok,119);
    CHECK(access.reported_selection(f.control).id==2 && f.control.last_scene()->applied_revision==initial->applied_revision,120);
    CHECK(submit(2).duplicate && f.control.queued()==0 && f.control.commit_scene(0)==Status::busy,121);
    // Explicit ordinary ON preserves association; real TX fixture returns wire bytes.
    CHECK(f.control.submit(f.cmd(rest,on,f.control.intent().stamp.revision),3).status==ok && f.control.dispatch()==ok && f.control.commit_scene(100)==ok,122);
    CHECK(access.reported_selection(f.control).id==2 && f.output.armed() && f.control.live(),123);
    f.b.now=3;CHECK(f.prepare()==ok && f.control.step()==ok && f.output.phase()==TxPhase::in_flight,124);
    // HA selection is still one bounded pending command, busy until TX free.
    r.peer.transport=ha;r.preset_id=1;CHECK(submit(0).status==ok && f.control.dispatch()==ok,125);
    CHECK(f.control.commit_scene(100)==Status::busy && access.reported_selection(f.control).id==2,126);
    CHECK(f.finish() && f.b.grb==0xc864ffU && f.control.commit_scene(100)==ok && access.reported_selection(f.control).id==1,127);
    const auto old=f.control.last_scene();const auto used=f.ledger.used();
    r.preset_id=2;CHECK(submit(0).status==ok && f.control.dispatch()==ok,128);
    bool published=false,discarded=false;
    auto publish=[&](luma::control::AppliedLightScene) noexcept {published=true;};
    auto discard=[&]() noexcept {discarded=true;};
    auto revoke=[&](luma::control::LightIntentSnapshot) noexcept {gate.allow=false;return ok;};
    CHECK(f.control.commit_scene_with(100,revoke,publish,discard)==Status::unauthorized && discarded && !published && f.ledger.used()==used,129);
    CHECK(access.reported_selection(f.control).id==1 && f.control.last_scene()->applied_revision==old->applied_revision && f.control.commit_scene(100)==Status::busy,130);
    gate.allow=true;CHECK(submit(0).status==ok && f.control.dispatch()==ok,131);
    discarded=false;auto reenter=[&](luma::control::LightIntentSnapshot) noexcept {
        return f.control.dispatch()==Status::busy && f.control.commit_scene(100)==Status::busy && f.control.step()==Status::busy?ok:Status::invalid;
    };
    CHECK(f.control.commit_scene_with(100,reenter,publish,discard)==ok && published && !discarded && access.reported_selection(f.control).id==2,132);
    // A live generation change after logical dispatch cannot publish a stale tag.
    CHECK(submit(0).status==ok && f.control.dispatch()==ok,133);
    auto replacement=preset;replacement.color={4,5,6};auto changed=ScenePresetCodec::encode(replacement,1);CHECK(changed.ok(),134);
    auto edit=store.replace(r.catalog,1,*changed.get());CHECK(edit.ok(),135);
    bool prepared_stale=false;
    auto stale_prepare=[&](luma::control::LightIntentSnapshot) noexcept {prepared_stale=true;return ok;};
    CHECK(f.control.commit_scene_with(100,stale_prepare,publish,discard)==Status::unauthorized && !prepared_stale && access.reported_selection(f.control).empty() && f.ledger.used()==used,136);
    r.catalog=edit.get()->stamp;r.preset_id=2;
    CHECK(submit(0).status==ok,145);
    gate.deny_at=gate.checks+2;CHECK(f.control.dispatch()==Status::unauthorized && f.control.commit_scene(100)==Status::busy,146);gate.deny_at=0;
    CHECK(submit(0).status==ok && f.control.dispatch()==ok,147);
    gate.deny_at=gate.checks+2;discarded=published=false;
    CHECK(f.control.commit_scene_with(100,[](luma::control::LightIntentSnapshot) noexcept {return ok;},publish,discard)==Status::unauthorized && discarded && !published && f.ledger.used()==used,148);
    gate.deny_at=0;
    CHECK(submit(0).status==ok && f.control.dispatch()==ok,149);
    auto blocker=f.ledger.reserve({41,1},f.b.now,90000);CHECK(blocker.ok() && f.ledger.commit(*blocker.get(),f.b.now)==ok,150);
    CHECK(f.control.commit_scene(100)==Status::resource_limit && f.control.commit_scene(100)==Status::busy && f.ledger.release(*blocker.get())==ok && f.ledger.used()==used,151);
    r.expires_us=10;CHECK(submit(0).status==ok && f.control.dispatch()==ok,152);
    discarded=published=false;
    auto late=[&](luma::control::LightIntentSnapshot) noexcept {f.b.now=10;return ok;};
    CHECK(f.control.commit_scene_with(100,late,publish,discard)==Status::timeout && discarded && !published && f.ledger.used()==used,153);
    r.expires_us=90000;
    CHECK(submit(0).status==ok && f.control.dispatch()==ok,137);
    discarded=published=false;
    auto off_during_prepare=[&](luma::control::LightIntentSnapshot) noexcept {
        return f.control.submit(f.cmd(rest,off,f.control.intent().stamp.revision),4).status;
    };
    CHECK(f.control.commit_scene_with(100,off_during_prepare,publish,discard)==Status::conflict && discarded && !published && !f.control.intent().requested_on && !f.control.live(),138);
    // Default composition cannot accept tagged requests even with real authority.
    Fixture disabled;CHECK(disabled.start(),139);
    disabled.auth.access=&access;
    CHECK(disabled.control.submit(endpoint.observed,0).status==Status::unauthorized,140);
    // Fresh final authorization samples protection after policy before publish.
    FixtureT<true> safety;CatalogGate sg{safety.b};Medium sm{sg};Store ss(sm,21,1,1);Access sa(ss,sg,100000);
    safety.auth.access=&sa;sg.scheduler=&safety.scheduler;CatalogEndpoint<true> se{safety};
    CHECK(safety.start() && ss.recover()==ok,141);
    auto ss_stamp=ss.stamp();CHECK(ss_stamp.ok(),142);CatalogRequest sr{{ha,1,10},7,90000,*ss_stamp.get(),0};auto created=ss.create(sr.catalog,*encoded.get());CHECK(created.ok(),142);
    sr.catalog=created.get()->stamp;sr.preset_id=1;
    CHECK(sa.select(se,sr,std::nullopt,0).status==ok && safety.control.dispatch()==ok,143);
    sg.signal_at=sg.checks+2;discarded=published=false;
    CHECK(safety.control.commit_scene_with(0,[](luma::control::LightIntentSnapshot) noexcept {return ok;},publish,discard)==Status::conflict && discarded && !published && safety.control.intent().protection_latched,144);
    FixtureT<true> publication;CHECK(publication.start() && publication.turn_on(),154);
    CHECK(publication.control.submit(publication.cmd(ha,dim),0).status==ok && publication.control.dispatch()==ok,155);
    auto stop_publish=[&](luma::control::AppliedLightScene) noexcept {
        published=publication.control.submit(publication.cmd(rest,off,publication.control.intent().stamp.revision),2).status==ok;
    };
    published=false;
    CHECK(publication.control.commit_scene_with(40,[](luma::control::LightIntentSnapshot) noexcept {return ok;},stop_publish,[]() noexcept {})==Status::conflict && published && !publication.control.live() && !publication.output.armed() && !publication.control.intent().requested_on,156);
    std::printf("46 tagged/runtime boundary groups; control=%zu bytes\n",sizeof(FixtureT<true>::Runtime));
    return 0;
}
int main() {
    Fixture f;
    CHECK(f.control.bound() && !f.control.intent().requested_on && f.control.submit(f.cmd(rest,on,0),1).status==Status::conflict,1);
    CHECK(f.start() && !f.output.armed() && f.b.grb==0 && !f.control.live(),2);
    Control second(f.output,f.port,f.safety,f.authority,f.scheduler,f.auth,f.ledger,7,0,100000,100000,1,intent_cost,scene_cost,100,{});
    CHECK(!second.bound() && second.poll().status()==Status::conflict && second.step()==Status::conflict && second.mute_local()==Status::conflict,3);
    for (const auto t:{rest,ws,mqtt,ha}) {
        auto enable=f.cmd(t,{});enable.operation=CommandOperation::mic_enable;
        CHECK(f.control.submit(enable,t==rest||t==ws?1:0).status==Status::unauthorized && f.n.starts==0,4);
    }
    auto c=f.cmd(rest,on,0);CHECK(f.control.submit(c,1).recorded && f.control.queued()==1 && !f.control.intent().requested_on,5);
    c.peer.transport=ws;CHECK(f.control.submit(c,1).duplicate && f.control.queued()==1,6);
    f.auth.live=false;CHECK(f.control.submit(c,1).status==Status::unauthorized && f.control.dispatch()==Status::unauthorized && !f.control.intent().requested_on,7);
    f.auth.live=true;CHECK(f.control.submit(c,2).status==ok && f.control.dispatch()==ok && f.control.intent().requested_on && !f.output.armed() && f.ledger.used()==f.base(intent_cost),8);
    CHECK(f.control.commit_scene(100)==ok && f.output.armed() && f.control.live() && f.ledger.used()==f.base({60,15}),9);
    const auto first=*f.control.live();
    f.b.now=3;CHECK(f.prepare()==ok && f.control.step()==ok && f.output.phase()==TxPhase::in_flight,10);
    CHECK(f.control.submit(f.cmd(ha,blue),0).status==ok && f.control.dispatch()==ok && f.control.intent().color==Rgb8(0,0,255),11);
    CHECK(f.control.commit_scene(100)==Status::busy && f.control.live()==first && f.ledger.used()==f.base({60,15}),12);
    CHECK(f.finish() && f.b.grb==0xc864ffU && f.output.phase()==TxPhase::free,13);
    // Failed old+new scene peak leaves the prior admitted scene and credits.
    auto held=f.ledger.reserve({81,1},3,90000);CHECK(!held.ok(),14);
    auto blocker=f.ledger.reserve({41,1},3,90000);CHECK(blocker.ok() && f.ledger.commit(*blocker.get(),3)==ok,15);
    CHECK(f.control.commit_scene(100)==Status::resource_limit && f.control.live()==first && f.control.last_scene()->color==Rgb8(100,200,255) && f.ledger.used()==f.base({101,16}),16);
    CHECK(f.ledger.release(*blocker.get())==ok && f.control.commit_scene(100)==Status::busy,17);
    CHECK(f.control.submit(f.cmd(ha,blue),0).status==ok && f.control.dispatch()==ok && f.control.commit_scene(100)==ok,18);
    CHECK(f.control.live()!=first && f.control.last_scene()->color==Rgb8(0,0,255) && f.ledger.used()==f.base({60,15}),19);
    // Auth is checked at scene commit as well as queue admission/dispatch.
    CHECK(f.control.submit(f.cmd(mqtt,dim),0).status==ok && f.control.dispatch()==ok,20);
    const auto second_scene=*f.control.live();f.auth.live=false;
    CHECK(f.control.commit_scene(40)==Status::unauthorized && f.control.live()==second_scene && f.ledger.used()==f.base({60,15}),21);
    f.auth.live=true;CHECK(f.control.submit(f.cmd(ha,dim),0).status==ok && f.control.dispatch()==ok && f.control.commit_scene(40)==ok,22);
    CHECK(f.control.last_scene()->effective_brightness==40,23);
    // Mic capture authorized independently of renderer, exact proof only.
    const auto grant=f.grant(8,1,f.mic);
    CHECK(f.control.start_local(test::Proof{grant,false},grant)==Status::unauthorized && f.n.starts==0,24);
    CHECK(f.control.start_local(test::Proof{grant,true},grant)==ok && f.n.starts==1 && f.safety.accepts_audio(token),25);
    std::array<std::uint32_t,256> words{};
    CHECK(f.n.context->publish(token,0,1,words)==ok && f.control.step()==ok && f.n.context->publish(token,256,2,words)==ok && f.control.step()==ok,26);
    Consumer consumer(f.audio,f.safety,token,f.mic,*f.control.live(),{AudioChannel::peak,256,0,32768,100,100},50000);
    auto decision=consumer.select(f.control.live(),true,true,3);CHECK(decision.ok() && decision.get()->modulation.active,27);
    // Queue full must not block OFF or mute. OFF must retain old scene
    // credits across the current in-flight TX and the subsequent blackout.
    f.b.now=16667;CHECK(f.prepare({0,0,40})==ok && f.control.step_modulated(consumer)==ok && f.output.phase()==TxPhase::in_flight,28);
    CHECK(f.finish() && f.b.grb==0,56); // actual modulated wire fixture
    f.b.now=33334;CHECK(f.prepare({0,0,40})==ok && f.control.step_modulated(consumer)==ok && f.output.phase()==TxPhase::in_flight,57);
    CHECK(f.control.submit(f.cmd(mqtt,on),0).status==ok && f.control.submit(f.cmd(ha,dim),0).status==ok && f.control.queued()==2,29);
    auto mute=f.cmd(ws,{});mute.operation=CommandOperation::mic_mute;
    CHECK(f.control.submit(mute,3).status==ok && f.n.stops==1 && !f.safety.accepts_audio(token) && !consumer.verify(*decision.get(),f.control.live(),true,true,33334),30);
    CHECK(f.control.submit(f.cmd(rest,off,f.control.intent().stamp.revision),4).status==ok && !f.control.intent().requested_on && !f.output.armed() && !f.control.live(),31);
    CHECK(f.ledger.used()==f.base({60,15}) && f.control.commit_scene(0)==Status::busy && f.control.dispatch()==Status::conflict && f.control.dispatch()==Status::conflict,32);
    f.n.stopped=f.n.released=true;CHECK(f.finish() && f.output.blackout_pending() && f.output.phase()==TxPhase::in_flight && f.n.context!=nullptr && f.ledger.used()==f.base({60,15}),33);
    CHECK(f.finish() && f.b.grb==0 && !f.output.blackout_pending() && f.ledger.used()==f.base(intent_cost) && f.n.context!=nullptr,34);
    f.n.readers_detached=true;CHECK(f.control.step()==ok && !f.n.context && f.issuer.used()==f.base(intent_cost,false) && f.n.starts==1,35);
    CHECK(f.control.submit(f.cmd(ha,blue),0).status==ok && f.control.dispatch()==ok && f.control.commit_scene(0)==ok && !f.output.armed(),36);
    CHECK(f.control.step()==ok && f.ledger.used()==f.base(intent_cost,false) && f.n.starts==1,37);
    // Scene expiry advances the fence before processing a new normal command.
    Fixture expired({140,35},100);CHECK(expired.start() && expired.turn_on(),38);
    const auto fence=expired.control.intent().stamp.off_fence;
    CHECK(expired.control.submit(expired.cmd(ha,on),0).status==ok,39);
    expired.b.now=100;CHECK(expired.control.dispatch()==Status::conflict && !expired.control.intent().requested_on && expired.control.intent().stamp.off_fence==fence+1 && !expired.output.armed(),40);
    CHECK(expired.control.step()==ok && expired.finish() && expired.b.grb==0,41);
    CHECK(expired.control.submit(expired.cmd(ha,blue),0).status==ok && expired.control.dispatch()==ok && expired.control.commit_scene(0)==ok && !expired.output.armed(),42);
    // A scene whose pending command expired cannot arm even after credits
    // become available; another explicit ON is required.
    Fixture deadline;CHECK(deadline.start(),43);
    CHECK(deadline.control.submit(deadline.cmd(rest,on,0,10),1).status==ok && deadline.control.dispatch()==ok,44);
    deadline.b.now=10;CHECK(deadline.control.commit_scene(100)==Status::timeout && !deadline.output.armed() && deadline.ledger.used()==deadline.base(intent_cost),45);
    CHECK(deadline.control.submit(deadline.cmd(ha,blue),0).status==ok && deadline.control.dispatch()==ok && deadline.control.commit_scene(100)==Status::conflict && !deadline.output.armed(),46);
    CHECK(deadline.control.submit(deadline.cmd(rest,on,deadline.control.intent().stamp.revision),2).status==ok && deadline.control.dispatch()==ok && deadline.control.commit_scene(100)==ok,47);
    // Protection closes intent and queue and requests native cutoff; no
    // command resurrects a faulted runtime or starts a mic remotely.
    CHECK(deadline.control.submit(deadline.cmd(mqtt,dim),0).status==ok,48);
    std::thread signal([&]{deadline.scheduler.signal_protection();});signal.join();CHECK(deadline.control.dispatch()==Status::conflict && deadline.n.cutoff && deadline.control.intent().protection_latched && !deadline.control.intent().requested_on && deadline.control.queued()==0,49);
    CHECK(deadline.control.submit(deadline.cmd(ha,on),0).status==Status::conflict && !deadline.control.live(),50);
    CHECK(deadline.control.mute_local()==ok && deadline.n.starts==0,51);
    Fixture revoke;CHECK(revoke.start(),52);
    const auto local=revoke.grant(8,1,revoke.mic);
    CHECK(revoke.control.start_local(test::Proof{local,true},local)==ok && !revoke.output.armed(),53);
    revoke.verifier.live=false;CHECK(revoke.control.step()==ok && revoke.n.stops==1 && !revoke.safety.accepts_audio(token),54);
    revoke.verifier.live=true;CHECK(revoke.control.step()==ok && revoke.n.starts==1 && !revoke.safety.accepts_audio(token),55);
    Fixture stale;CHECK(stale.start() && stale.turn_on(),58);
    stale.b.now=3;CHECK(stale.prepare()==ok && stale.output.phase()==TxPhase::ready,59);
    CHECK(stale.control.submit(stale.cmd(rest,off,stale.control.intent().stamp.revision),2).status==ok && stale.output.phase()==TxPhase::free,60);
    CHECK(stale.control.step()==ok && stale.finish() && stale.b.grb==0 && stale.b.starts==2 && stale.ledger.used()==stale.base(intent_cost),61);
    // Wrong runtime/authority/owner composition cannot mutate an unrelated output.
    Control wrong(stale.output,revoke.port,revoke.safety,revoke.authority,revoke.scheduler,revoke.auth,revoke.ledger,7,0,100000,100000,1,intent_cost,scene_cost,100,{});
    CHECK(!wrong.bound() && wrong.submit(revoke.cmd(ha,off),0).status==Status::conflict && wrong.start_local(test::Proof{local,true},local)==Status::conflict,62);
    // Local mute remains available after owner clock failure; no renderer required.
    Fixture clock;CHECK(clock.start(),63);
    const auto clock_grant=clock.grant(8,1,clock.mic);
    CHECK(clock.control.start_local(test::Proof{clock_grant,true},clock_grant)==ok,64);
    clock.b.now=5;CHECK(clock.control.step()==ok,65);
    clock.b.now=4;CHECK(clock.control.mute_local()==ok && clock.n.stops==1 && !clock.safety.accepts_audio(token),66);
    CHECK(clock.control.step()==Status::timeout && clock.control.intent().protection_latched && clock.n.cutoff,67);
    Fixture retire;CHECK(retire.start() && retire.turn_on(),68);
    CHECK(retire.control.retire_after_runtime()==Status::busy && retire.ledger.used()==retire.base({60,15}),69);
    retire.n.absence=true;const auto unused=retire.grant(8,1,retire.mic);
    CHECK(retire.safety.rollback_audio_claim({unused.token,unused.lease,0,unused.expires_us})==ok,70);
    CHECK(retire.scheduler.request_maintenance(100000,true)==ok && retire.control.step()==Status::busy && retire.control.intent().protection_latched,71);
    CHECK(retire.control.retire_after_runtime()==Status::busy && retire.ledger.used()==retire.base({60,15},false),72);
    retire.b.detached=retire.b.released=retire.n.stopped=retire.n.released=retire.n.readers_detached=retire.n.quiet=true;
    CHECK(retire.control.step()==Status::busy && retire.scheduler.enter_maintenance()==ok && retire.control.retire_after_runtime()==Status::busy,73);
    CHECK(retire.scheduler.retire()==ok && retire.control.retire_after_runtime()==ok && retire.ledger.used()==ResourceCredits{},74);
    CHECK(retire.control.retire_after_runtime()==ok && retire.control.submit(retire.cmd(ha,on),0).status==Status::conflict && !retire.control.live(),75);
    // Shared ledger identity, single issuer and domain isolation.
    Ledger budget(12,{100,100}); Issuer main_issuer(budget,3), duplicate(budget,3);
    CHECK(main_issuer.matches_ledger(budget) && !duplicate.matches_ledger(budget) && duplicate.sealed() && duplicate.claim(1,{1,1},0,1).status()==Status::conflict,76);
    auto metadata=budget.reserve({30,30},0,1);CHECK(metadata.ok() && budget.commit(*metadata.get(),0)==ok,77);
    auto native=main_issuer.claim(1,{60,60},0,1);CHECK(native.ok() && native.get()->slot!=metadata.get()->slot && budget.used()==(ResourceCredits{90,90}),78);
    CHECK(budget.release(*native.get())==Status::conflict && budget.cancel(*native.get())==Status::conflict && budget.commit(*native.get(),0)==Status::conflict && budget.used()==(ResourceCredits{90,90}),79);
    CHECK(main_issuer.revoke(*metadata.get())==Status::conflict && main_issuer.rollback_unbound(*metadata.get(),[]() noexcept {return ok;})==Status::conflict,80);
    CHECK(main_issuer.claim(2,{11,1},0,1).status()==Status::resource_limit && budget.reserve({1,11},0,1).status()==Status::resource_limit,81);
    CHECK(main_issuer.bind(*native.get(),1,{60,60},12)==ok && main_issuer.revoke(*native.get())==ok && main_issuer.release(*native.get(),[]() noexcept {return Status::busy;})==Status::busy && budget.used()==(ResourceCredits{90,90}),82);
    CHECK(main_issuer.release(*native.get(),[]() noexcept {return ok;})==ok && budget.used()==(ResourceCredits{30,30}),83);
    auto replacement=main_issuer.claim(1,{70,70},1,2);CHECK(replacement.ok() && replacement.get()->slot==native.get()->slot && replacement.get()->sequence!=native.get()->sequence && !main_issuer.usable(*native.get()) && budget.used()==(ResourceCredits{100,100}),84);
    CHECK(main_issuer.seal()==ok && main_issuer.rollback_unbound(*replacement.get(),[]() noexcept {return Status::busy;})==Status::busy && !main_issuer.quiescent(),85);
    CHECK(main_issuer.rollback_unbound(*replacement.get(),[]() noexcept {return ok;})==ok && main_issuer.quiescent() && budget.used()==(ResourceCredits{30,30}) && budget.release(*metadata.get())==ok,86);
    Issuer again(budget,3);CHECK(!again.matches_ledger(budget) && again.claim(1,{1,1},0,1).status()==Status::conflict,87);
    // Same numeric runtime epoch is not the same ledger object. Use a fresh
    // scheduler so the existing one-facade rule cannot hide the wrong-budget veto.
    Fixture isolated; Ledger foreign(7,{30000,300});
    Scheduler fresh(isolated.output,isolated.port,isolated.safety,7,0,200000,1000);
    Control bad(isolated.output,isolated.port,isolated.safety,isolated.authority,fresh,isolated.auth,foreign,7,0,100000,100000,1,intent_cost,scene_cost,100,{});
    CHECK(!bad.bound() && bad.submit(isolated.cmd(ha,on),0).status==Status::conflict && foreign.used()==ResourceCredits{},88);
    // Competing mic and scene claims draw from the same available headroom.
    Fixture peak({65,16});CHECK(peak.start() && peak.turn_on(),89);
    CHECK(peak.control.submit(peak.cmd(ha,blue),0).status==ok && peak.control.dispatch()==Status::resource_limit && peak.control.live() && peak.ledger.used()==peak.base({60,15}),90);
    peak.n.absence=true;const auto unused_peak=peak.grant(8,1,peak.mic);
    CHECK(peak.safety.rollback_audio_claim({unused_peak.token,unused_peak.lease,0,unused_peak.expires_us})==ok && peak.ledger.used()==peak.base({60,15},false),91);
    CHECK(peak.control.submit(peak.cmd(ha,blue),0).status==ok && peak.control.dispatch()==ok && peak.control.commit_scene(100)==ok && peak.ledger.used()==peak.base({60,15},false),92);
    CHECK(peak.issuer.claim(2,peak.audio_cost,0,1).ok() && peak.ledger.used()==peak.base({60,15}),93);
    // Maintenance seals both domains, including already reserved metadata;
    // cancel/release remain legal. A rejected second issuer cannot seal it.
    Ledger closing(14,{100,100}); Issuer primary(closing,3), rejected(closing,3);
    CHECK(rejected.seal()==Status::conflict && !primary.sealed(),94);
    auto staged=closing.reserve({20,20},0,10);CHECK(staged.ok(),95);
    CHECK(primary.seal()==ok && closing.reserve({1,1},0,10).status()==Status::busy && closing.commit(*staged.get(),0)==Status::conflict && closing.used()==(ResourceCredits{20,20}),96);
    CHECK(closing.cancel(*staged.get())==ok && closing.used()==ResourceCredits{} && primary.quiescent(),97);
    // A pure prepared-state hook observes held old+new scene credits and
    // destroys staged state before cancellation; publication precedes old release.
    constexpr EffectSelection gradient{EffectId::gradient,1,{0,0,255}};
    constexpr LightPatch select{{},{},{},gradient};
    Fixture effect;CHECK(effect.start() && effect.turn_on(),98);
    const auto old_scene=effect.control.last_scene();const auto old_live=effect.control.live();
    CHECK(effect.control.submit(effect.cmd(ha,select),0).status==ok && effect.control.dispatch()==ok && effect.control.intent().effect==gradient,99);
    bool staged_state=false,published=false,discard_held=false,prepare_held=false;
    auto prepare=[&](luma::control::LightIntentSnapshot state) noexcept {
        prepare_held=state.effect==gradient && effect.ledger.used()==effect.base({100,25});
        staged_state=true;return Status::invalid;
    };
    auto publish=[&](luma::control::AppliedLightScene) noexcept {published=true;};
    auto discard=[&]() noexcept {discard_held=staged_state && effect.ledger.used()==effect.base({100,25});staged_state=false;};
    CHECK(effect.control.commit_scene_with(100,prepare,publish,discard)==Status::invalid && prepare_held && discard_held && !staged_state && !published && effect.ledger.used()==effect.base({60,15}) && effect.control.live()==old_live,100);
    CHECK(effect.control.last_scene()->effect==old_scene->effect && effect.control.last_scene()->applied_revision==old_scene->applied_revision,101);
    CHECK(effect.control.submit(effect.cmd(ha,select),0).status==ok && effect.control.dispatch()==ok,102);
    auto revoke_after_prepare=[&](luma::control::LightIntentSnapshot) noexcept {staged_state=true;effect.auth.live=false;return ok;};
    discard_held=false;CHECK(effect.control.commit_scene_with(100,revoke_after_prepare,publish,discard)==Status::unauthorized && discard_held && !published && !staged_state && effect.control.live()==old_live,103);
    effect.auth.live=true;CHECK(effect.control.submit(effect.cmd(ha,select),0).status==ok && effect.control.dispatch()==ok,104);
    auto staged_ok=[&](luma::control::LightIntentSnapshot) noexcept {staged_state=true;return ok;};
    auto publish_ok=[&](luma::control::AppliedLightScene scene) noexcept {
        published=staged_state && scene.effect==gradient && effect.ledger.used()==effect.base({100,25});staged_state=false;
    };
    CHECK(effect.control.commit_scene_with(100,staged_ok,publish_ok,discard)==ok && published && !staged_state && effect.control.last_scene()->effect==gradient && effect.ledger.used()==effect.base({60,15}),105);
    Fixture constrained({65,16});CHECK(constrained.start() && constrained.turn_on(),106);
    CHECK(constrained.control.submit(constrained.cmd(ha,select),0).status==ok && constrained.control.dispatch()==Status::resource_limit && constrained.control.intent().effect==EffectSelection{} && constrained.control.live(),107);
    // Timed publish receives the ledger commit sample after preparation,
    // not the initial admission or prepare timestamp.
    Fixture timed;CHECK(timed.start() && timed.turn_on(),108);
    CHECK(timed.control.submit(timed.cmd(ha,select),0).status==ok && timed.control.dispatch()==ok,109);
    std::uint64_t at=0;
    auto delayed=[&](luma::control::LightIntentSnapshot) noexcept {timed.b.now=123;return ok;};
    auto timed_publish=[&](luma::control::AppliedLightScene scene,std::uint64_t t) noexcept {if(scene.effect==gradient) at=t;};
    CHECK(timed.control.commit_scene_with(100,delayed,timed_publish,[]() noexcept {})==ok && at==123,110);
    if (auto result=tagged_runtime_cases();result!=0) return result;
    std::printf("110 assertion groups; runtime control=%zu bytes, scheduler=%zu bytes, shared issuer=%zu bytes, ledger=%zu bytes\n",sizeof(Control),sizeof(Scheduler),sizeof(Issuer),sizeof(Ledger));
}
