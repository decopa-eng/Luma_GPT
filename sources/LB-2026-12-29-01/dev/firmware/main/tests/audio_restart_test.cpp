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
using Issuer=ExclusiveLeaseTable<2>;
using AudioPort=RestartableAudioPort<Ingress,Native>;
// Test-only identity/physical proof fixture, not a native authentication adapter.
struct Proof { LocalConsentScope scope; bool verified; };
struct Verifier {
    bool live{true};
    bool verify_local_consent(const Proof& p,LocalConsentScope s) noexcept {
        const auto& a=p.scope;
        return live && p.verified && a.local_session==s.local_session && a.event_sequence==s.event_sequence &&
            a.expected_generation==s.expected_generation && a.token==s.token && same_lease(a.lease,s.lease) &&
            a.mask==s.mask && a.minimum==s.minimum && a.expires_us==s.expires_us;
    }
    bool still_authorized(LocalConsentScope) noexcept {return live;}
};
using Authority=LocalConsentAuthority<Verifier>;
using Safety=MaintenanceInterlock<Issuer,AudioPort,Authority>;
using Port=LeasedOutputPort<Issuer,Backend>;
using Owner=OutputOwner<1,1,48,4,2,Port>;
using Scheduler=RuntimeScheduler<Owner,Port,Safety>;
using Consumer=AudioFeatureConsumer<AudioPort,Safety>;
constexpr std::uint32_t external=100+sizeof(Consumer)+sizeof(Safety)+sizeof(Authority)+sizeof(Verifier);
struct Fixture {
    Issuer issuer; Backend b; Native n; AudioPort audio{n,7,{100,20}};
    Verifier verifier;Authority authority;Safety safety;ResourceCredits cost;ReservationHandle led;
    Port port;Owner owner;Scheduler scheduler;ResourceCredits audio_cost;ReservationHandle mic;
    OutputAdmission live;Consumer consumer;
    static ResourceCredits credit() noexcept {auto r=Scheduler::credits(external,20);return *r.get();}
    static ResourceCredits audio_credit(const AudioPort& p) noexcept {auto r=p.minimum_audio_credits();return *r.get();}
    static ReservationHandle claim(Issuer& i,std::uint32_t mask,ResourceCredits c) noexcept {auto r=i.claim(mask,c,0,1);return *r.get();}
    explicit Fixture(AudioCaptureToken binding=token) noexcept : issuer(binding.runtime_epoch,{30000,300},3),authority(verifier,binding.runtime_epoch,100000,0),safety(issuer,audio,binding.runtime_epoch,authority),
        cost(credit()),led(claim(issuer,1,cost)),port(issuer,b,led,binding.runtime_epoch,3),
        owner(port,binding.runtime_epoch,1,2,3,0,20000000,led.sequence,Owner::storage_bytes()),scheduler(owner,port,safety,binding.runtime_epoch,0,30000,1000),
        audio_cost(audio_credit(audio)),mic(claim(issuer,2,audio_cost)),live{{{binding.runtime_epoch,1,0},1},1,led.sequence,100000},
        consumer(audio,safety,binding,mic,live,{AudioChannel::peak,256,0,32768,100,100},50000) {}
    Status start() noexcept {return scheduler.activate(1,external,20);}
    LocalConsentScope grant(std::uint64_t e,std::uint64_t event,ReservationHandle h,std::uint64_t expiry=100000) const noexcept {
        return {1,event,authority.generation(),{7,e},h,2,audio_cost,expiry};
    }
    Status start_mic(LocalConsentScope s,bool verified=true) noexcept {
        auto g=authority.issue(Proof{s,verified},s,b.now);
        if (!g.ok()) return g.status();
        return authority.start_capture(scheduler,*g.get(),s.mask,s.minimum,b.now);
    }
    Status rollback(LocalConsentScope s) noexcept {return safety.rollback_audio_claim({s.token,s.lease,0,s.expires_us});}
    void proof() noexcept {n.stopped=n.released=n.readers_detached=true;}
    Status hop(AudioCaptureToken t,std::uint64_t sample,std::uint64_t end,std::uint32_t word=0) noexcept {
        if(!n.context) return Status::conflict;
        std::array<std::uint32_t,256> words{};words.fill(word);
        return n.context->publish(t,sample,end,words);
    }
    Status step(bool consent=true) noexcept {return scheduler.step_modulated(live,consumer,consent);}
    Status send(NativeOutputEvent e) noexcept {return port.deliver(e,[&](NativeOutputEvent v) noexcept {return owner.publish(v);});}
    bool finish() noexcept {
        if(send({b.tx,NativeEventKind::refill,48})!=ok || step()!=ok) return false;
        b.ack=true; return send({b.tx,NativeEventKind::completion,0})==ok && step()==ok;
    }
    Status prepare() noexcept {
        auto t=scheduler.poll(live);if(!t.ok()) return t.status();
        constexpr std::array<FinalRgb8,1> codes{{{100,200,255}}};
        return scheduler.prepare(*t.get(),live,codes,live);
    }
};
int main() {
    constexpr std::array<PortBudget,1> model{{{1,1,255,255,255,1000}}};
    Fixture f;
    CHECK(f.cost.bytes==sizeof(Owner)+sizeof(Port)+sizeof(Scheduler)+external+sizeof(AudioPort),1);
    CHECK(f.audio_cost==(ResourceCredits{100,20}) && !Scheduler::credits(UINT32_MAX,20).ok(),2);
    CHECK(f.start()==ok && f.scheduler.install_model(1,model,{0,1000})==ok && f.step()==ok && f.finish(),3);
    const auto first=f.grant(8,1,f.mic);
    CHECK(!f.safety.accepts_audio(token) && f.n.starts==0,4);
    CHECK(f.start_mic(first,false)==Status::unauthorized && f.n.starts==0,5);
    CHECK(f.start_mic(f.grant(8,1,f.mic,0))==Status::invalid,6);
    CHECK(f.start_mic(first)==ok && f.n.starts==1 && !f.owner.armed(),7);
    CHECK(f.start_mic(first)==Status::conflict,8);
    CHECK(f.hop(token,0,1)==ok && f.step()==ok && f.hop(token,256,2)==ok && f.step()==ok,9);
    f.b.now=3;CHECK(f.scheduler.arm(f.live)==ok && f.prepare()==ok && f.step()==ok && f.finish(),10);
    auto old=f.consumer.select(f.live,true,true,3);CHECK(old.ok() && old.get()->modulation.active,11);
    auto* address=f.n.context;
    CHECK(f.scheduler.stop_capture(AudioCaptureToken{7,9})==Status::conflict,12);
    CHECK(f.scheduler.stop_capture(token)==ok && !f.audio.capture_healthy() && f.n.stops==1 && f.owner.armed(),13);
    CHECK(f.step()==ok && f.issuer.used()==(ResourceCredits{f.cost.bytes+100,f.cost.cycles+20}) && f.n.context==address,14);
    CHECK(!f.consumer.verify(*old.get(),f.live,true,true,3),15);
    f.n.stopped=true;CHECK(f.step()==ok && f.n.context==address,16);
    f.n.released=true;CHECK(f.step()==ok && f.n.context==address && f.issuer.used()==(ResourceCredits{f.cost.bytes+100,f.cost.cycles+20}),17);
    CHECK(f.start_mic(f.grant(9,2,f.mic))==Status::conflict && f.n.starts==1,18);
    f.n.readers_detached=true;CHECK(f.step()==ok && !f.n.context && f.issuer.used()==f.cost && f.owner.armed(),19);
    auto h=Fixture::claim(f.issuer,2,f.audio_cost);
    CHECK(f.start_mic(f.grant(8,3,h))==Status::conflict && f.n.starts==1,20);
    CHECK(f.start_mic(f.grant(10,1,h))==Status::conflict,21);
    // Recheck held proof; a failed attempt consumes its consent generation.
    f.n.readers_detached=false;CHECK(f.start_mic(f.grant(10,3,h))==Status::busy && f.n.starts==1,22);
    f.n.readers_detached=true;CHECK(f.start_mic(f.grant(10,3,h))==Status::conflict,23);
    CHECK(f.start_mic(f.grant(11,4,h))==ok && f.n.starts==2 && f.n.context==address && f.owner.armed(),24);
    constexpr AudioCaptureToken fresh{7,11};
    CHECK(f.hop(token,0,4)==Status::conflict && f.hop(fresh,0,4)==ok && f.step()==ok,25);
    CHECK(f.audio.stream_snapshot(f.safety,fresh,4,100).status()==Status::conflict,26);
    f.consumer.withdraw_consent();CHECK(f.n.stops==1 && f.audio.capture_healthy(),27);
    CHECK(f.hop(fresh,256,5)==ok && f.step()==ok,28);
    auto value=f.audio.stream_snapshot(f.safety,fresh,5,100);CHECK(value.ok() && value.get()->stamp.epoch==11 && value.get()->stamp.first_sample==0,29);
    Consumer next(f.audio,f.safety,fresh,h,f.live,{AudioChannel::peak,256,0,32768,100,100},50000);
    f.b.now=16667;CHECK(f.prepare()==ok && f.scheduler.step_modulated(f.live,next,true)==ok && f.finish(),30);
    CHECK(f.owner.armed() && f.b.grb==0xc864ffU,31);
    // Capture-scoped producer may post mute; owner pump requests stop.
    std::thread mute([&]{f.n.context->mute();});mute.join();
    CHECK(f.step()==ok && f.n.stops==2 && !f.audio.capture_healthy(),32);
    f.proof();CHECK(f.step()==ok && f.issuer.used()==f.cost,33);
    // Repeat in same fixed address; no previous PCM/history or generation.
    for(std::uint64_t e=12;e<44;++e) {
        auto l=Fixture::claim(f.issuer,2,f.audio_cost);
        CHECK(f.start_mic(f.grant(e,e,l))==ok && f.n.context==address,34);
        CHECK(f.hop({7,e},0,e)==ok && f.step()==ok && f.audio.stream_snapshot(f.safety,{7,e},e,100).status()==Status::conflict,35);
        CHECK(f.scheduler.stop_capture(AudioCaptureToken{7,e})==ok,36);f.proof();
        CHECK(f.step()==ok && f.issuer.used()==f.cost && f.owner.armed(),37);
    }
    // Failed unbound admission freezes claim pending independent absence proof.
    auto l=Fixture::claim(f.issuer,2,f.audio_cost);auto g=f.grant(44,44,l);g.minimum={99,20};
    CHECK(f.start_mic(g)==Status::resource_limit,38);
    CHECK(f.start_mic(g)==Status::conflict && f.rollback(g)==Status::busy,39);
    f.n.absence=true;CHECK(f.rollback(g)==ok && f.issuer.used()==f.cost,40);
    // Maintenance cannot be reopened, even with a fresh consent grant.
    auto lm=Fixture::claim(f.issuer,2,f.audio_cost);
    CHECK(f.scheduler.request_maintenance(20000,true)==ok && f.start_mic(f.grant(45,45,lm))==Status::conflict,41);
    CHECK(f.rollback(f.grant(45,45,lm))==ok,42);
    // Ambiguous attach retains context and both leases until actual proofs.
    Fixture fail;CHECK(fail.start()==ok,43);fail.n.fail=true;
    CHECK(fail.start_mic(fail.grant(8,1,fail.mic))==Status::driver_fault && fail.n.context && fail.n.stops==1 && fail.scheduler.faulted(),44);
    CHECK(fail.safety.verify_audio_stopped(7)==Status::busy && !fail.audio.capture_healthy(),45);
    fail.n.stopped=fail.n.released=true;CHECK(fail.safety.verify_audio_stopped(7)==Status::busy && fail.n.context,46);
    fail.n.readers_detached=true;CHECK(fail.safety.verify_audio_stopped(7)==ok && !fail.n.context && fail.issuer.used()==fail.cost,47);
    // Protection injected synchronously at native attach boundary.
    Fixture protect;CHECK(protect.start()==ok,48);
    protect.n.arg=&protect.scheduler;protect.n.during_start=[](void* p) noexcept {static_cast<Scheduler*>(p)->signal_protection();};
    CHECK(protect.start_mic(protect.grant(8,1,protect.mic))==Status::driver_fault && protect.n.cutoff && protect.n.stops==1 && !protect.owner.armed(),49);
    protect.proof();CHECK(protect.safety.verify_audio_stopped(7)==ok,50);
    // Expired during attach: no ON and immediate stop; no faulted LED runtime.
    Fixture expire;CHECK(expire.start()==ok,51);expire.n.arg=&expire.b;
    expire.n.during_start=[](void* p) noexcept {static_cast<Backend*>(p)->now=10;};
    CHECK(expire.start_mic(expire.grant(8,1,expire.mic,10))==Status::timeout && expire.n.stops==1 && !expire.scheduler.faulted(),52);
    expire.proof();CHECK(expire.step()==ok && expire.issuer.used()==expire.cost,53);
    Fixture veto;CHECK(veto.start()==ok,54);veto.n.arg=&veto.n;
    veto.n.during_start=[](void* p) noexcept {static_cast<Native*>(p)->context->mute();};
    CHECK(veto.start_mic(veto.grant(8,1,veto.mic))==Status::conflict && veto.n.stops==1 && !veto.audio.capture_healthy(),55);
    veto.proof();CHECK(veto.step()==ok && veto.issuer.used()==veto.cost,56);
    Fixture cutoff;CHECK(cutoff.start()==ok && cutoff.start_mic(cutoff.grant(8,1,cutoff.mic))==ok,57);
    CHECK(cutoff.safety.request_cutoff(7)==ok && !cutoff.safety.accepts_audio(token),58);
    CHECK(cutoff.step()==ok && cutoff.n.stops==1,59);
    cutoff.proof();CHECK(cutoff.step()==ok && cutoff.start_mic(cutoff.grant(9,2,Fixture::claim(cutoff.issuer,2,cutoff.audio_cost)))==Status::conflict,60);
    // Old callback and reader invocations may still hold the capture-scoped
    // address after mute. Do not destroy it until both have actually joined.
    Fixture held;CHECK(held.start()==ok && held.start_mic(held.grant(8,1,held.mic))==ok,61);
    auto* borrowed=held.n.context;
    std::atomic<unsigned> entered{0};std::atomic<bool> proceed{false};
    Status producer_status=Status::invalid,reader_status=Status::invalid;
    std::thread producer([&]{entered.fetch_add(1,std::memory_order_release);
        while(!proceed.load(std::memory_order_acquire)) std::this_thread::yield();
        const std::array<std::uint32_t,256> words{};
        producer_status=borrowed->publish(token,0,1,words);
    });
    std::thread reader([&]{entered.fetch_add(1,std::memory_order_release);
        while(!proceed.load(std::memory_order_acquire)) std::this_thread::yield();
        reader_status=borrowed->stream_snapshot(token,1,100).status();
    });
    while(entered.load(std::memory_order_acquire)!=2) std::this_thread::yield();
    const auto stop=held.scheduler.stop_capture(token);
    held.n.stopped=held.n.released=true;
    const bool retained=held.step()==ok && held.n.context==borrowed && held.issuer.used()!=held.cost;
    proceed.store(true,std::memory_order_release);producer.join();reader.join();
    CHECK(stop==ok && retained && producer_status==Status::conflict && reader_status==Status::conflict,62);
    held.n.readers_detached=true;CHECK(held.step()==ok && !held.n.context && held.issuer.used()==held.cost,63);
    const auto renewed=Fixture::claim(held.issuer,2,held.audio_cost);
    CHECK(held.start_mic(held.grant(9,2,renewed))==ok && held.n.context==borrowed && held.hop(token,0,2)==Status::conflict,64);
    CHECK(held.scheduler.stop_capture(AudioCaptureToken{7,9})==ok,65);held.proof();CHECK(held.step()==ok,66);
    // Production stable path has no constructible raw-start permission.
    static_assert(!std::is_constructible_v<Safety,Issuer&,AudioPort&,std::uint64_t>);
    static_assert(!test::RawBooleanStart<Safety> && !test::RawPortStart<AudioPort>);
    static_assert(!std::is_copy_constructible_v<AudioStartPermit> && !std::is_move_constructible_v<AudioStartPermit>);
    Fixture idle;CHECK(idle.start()==ok && idle.scheduler.install_model(1,model,{0,1000})==ok && idle.step()==ok && idle.finish(),67);
    CHECK(idle.start_mic(idle.grant(8,1,idle.mic))==ok && !idle.owner.armed(),68);
    CHECK(idle.hop(token,0,1)==ok && idle.scheduler.step(idle.live)==ok && idle.hop(token,256,2)==ok && idle.scheduler.step(idle.live)==ok,69);
    idle.b.now=3;CHECK(idle.scheduler.arm(idle.live)==ok,70);
    auto selection=idle.consumer.select(idle.live,true,true,3);CHECK(selection.ok() && selection.get()->modulation.active,71);
    idle.verifier.live=false;
    CHECK(!idle.consumer.verify(*selection.get(),idle.live,true,true,3) && !idle.safety.accepts_audio(token) && idle.n.stops==0,72);
    idle.verifier.live=true;CHECK(!idle.consumer.verify(*selection.get(),idle.live,true,true,3) && !idle.safety.accepts_audio(token),80);
    const auto before=idle.b.starts;
    CHECK(idle.scheduler.step(idle.live)==ok && idle.n.stops==1 && idle.owner.armed() && idle.b.starts==before && !idle.audio.capture_healthy(),73);
    CHECK(idle.issuer.used()==(ResourceCredits{idle.cost.bytes+100,idle.cost.cycles+20}),74);
    idle.proof();CHECK(idle.scheduler.step(idle.live)==ok && idle.issuer.used()==idle.cost && idle.owner.armed(),75);
    idle.verifier.live=true;CHECK(idle.scheduler.step(idle.live)==ok && idle.n.starts==1 && !idle.safety.accepts_audio(token),76);
    Fixture revoking;CHECK(revoking.start()==ok,77);
    revoking.n.arg=&revoking.verifier;revoking.n.during_start=[](void* p) noexcept {static_cast<Verifier*>(p)->live=false;};
    CHECK(revoking.start_mic(revoking.grant(8,1,revoking.mic))==Status::unauthorized && revoking.n.stops==1 && !revoking.owner.armed() && !revoking.scheduler.faulted(),78);
    revoking.proof();CHECK(revoking.scheduler.step(revoking.live)==ok && revoking.issuer.used()==revoking.cost,79);
    std::printf("80 groups; 34 capture lifetimes; resident=%zu ingress=%zu interlock=%zu B\n",sizeof(AudioPort),sizeof(Ingress),sizeof(Safety));
}
