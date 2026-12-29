#include "runtime_scheduler.hpp"
#include "audio_feature_consumer.hpp"
#include "local_consent_fixture.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::platform;
using namespace luma::render;
using namespace luma::resources;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
constexpr auto ok=Status::ok;
constexpr AudioCaptureToken token{7,8};
struct Native {
    AudioCaptureToken stop{};
    unsigned starts{},stops{};
    bool stopped{},released{},readers_detached{},cutoff{},quiet{};
    Status start_audio(AudioCaptureToken) noexcept {++starts;return ok;}
    Status request_audio_stop(AudioCaptureToken t) noexcept {stop=t;++stops;return ok;}
    Status verify_audio_stopped(AudioCaptureToken t) noexcept {return t==stop&&stopped?ok:Status::busy;}
    Status verify_audio_released(AudioCaptureToken t) noexcept {return t==stop&&released?ok:Status::busy;}
    Status verify_audio_readers_detached(AudioCaptureToken t) noexcept {return t==stop&&readers_detached?ok:Status::busy;}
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
using Ingress=AudioIngress<2>;
using AudioPort=AudioCapturePort<Ingress,Native>;
using Safety=MaintenanceInterlock<Issuer,AudioPort,test::Authority>;
static_assert(!test::RawBooleanStart<Safety> && !test::RawPortStart<AudioPort>);
using Port=LeasedOutputPort<Issuer,Backend>;
using Owner=OutputOwner<1,1,48,4,2,Port>;
using Scheduler=RuntimeScheduler<Owner,Port,Safety>;
using Consumer=AudioFeatureConsumer<AudioPort,Safety>;
constexpr std::uint32_t external=100+sizeof(Consumer)+sizeof(test::Authority)+sizeof(test::Verifier)+sizeof(Safety);
struct Fixture {
    Issuer issuer; Backend b; Native n; Ingress ingress;AudioPort audio{ingress,n,{100,20}};
    test::Verifier verifier; test::Authority authority; Safety safety;ResourceCredits cost;ReservationHandle led;
    Port port;Owner owner;Scheduler scheduler;ResourceCredits audio_cost;ReservationHandle mic;
    OutputAdmission live;Consumer consumer;
    static ResourceCredits credit() noexcept {auto r=Scheduler::credits(external,20);return *r.get();}
    static ResourceCredits audio_credit(const AudioPort& p) noexcept {auto r=p.minimum_audio_credits();return *r.get();}
    static ReservationHandle claim(Issuer& i,std::uint32_t mask,ResourceCredits c) noexcept {auto r=i.claim(mask,c,0,1);return *r.get();}
    explicit Fixture(AudioCaptureToken binding=token) noexcept : issuer(binding.runtime_epoch,{30000,300},3),ingress(binding),authority(verifier,binding.runtime_epoch,100000,0),safety(issuer,audio,binding.runtime_epoch,authority),
        cost(credit()),led(claim(issuer,1,cost)),port(issuer,b,led,binding.runtime_epoch,3),
        owner(port,binding.runtime_epoch,1,2,3,0,20000000,led.sequence,Owner::storage_bytes()),scheduler(owner,port,safety,binding.runtime_epoch,0,30000,1000),
        audio_cost(audio_credit(audio)),mic(claim(issuer,2,audio_cost)),live{{{binding.runtime_epoch,1,0},1},1,led.sequence,100000},
        consumer(audio,safety,binding,mic,live,{AudioChannel::peak,256,0,32768,100,100},50000) {}
    Status start() noexcept {return scheduler.activate(1,external,20);}
    Status start_mic(ReservationHandle h,std::uint32_t mask,ResourceCredits c,std::uint64_t cap,bool verified) noexcept {
        return test::start(authority,scheduler,{ingress.token().runtime_epoch,cap},h,mask,c,cap,b.now,verified);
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
    Fixture f;CHECK(f.start()==ok && f.scheduler.install_model(1,model,{0,1000})==ok,1);
    CHECK(f.step()==ok && f.b.starts==1 && f.finish() && f.b.grb==0 && !f.owner.armed(),2);
    CHECK(f.start_mic(f.mic,2,f.audio_cost,8,true)==ok && f.n.starts==1,3);
    std::array<std::uint32_t,256> words{};
    CHECK(f.ingress.publish(token,0,1,words)==ok && f.audio.service(f.safety,token)==ok &&
        f.ingress.publish(token,256,2,words)==ok && f.audio.service(f.safety,token)==ok,4);
    f.b.now=3;CHECK(f.scheduler.arm(f.live)==ok && f.prepare()==ok && f.step()==ok && f.finish(),5);
    CHECK(f.b.grb==0xc864ffU,6); // warm-up neutral; GRB order
    f.b.now=16667;CHECK(f.prepare()==ok && f.step()==ok && f.finish() && f.b.grb==0,7);
    // Ready frame remains base pixels. Mute before dispatch selects neutral.
    f.b.now=33334;CHECK(f.prepare()==ok,8);f.audio.privacy_veto();
    CHECK(f.step()==ok && f.finish() && f.b.grb==0xc864ffU && f.owner.armed(),9);
    CHECK(f.audio.service(f.safety,token)==Status::conflict && f.n.stops==1,10);
    f.n.stopped=true;CHECK(f.safety.verify_audio_stopped(7)==Status::busy,11);
    f.n.released=true;CHECK(f.safety.verify_audio_stopped(7)==Status::busy,29);
    f.n.readers_detached=true;CHECK(f.safety.verify_audio_stopped(7)==ok && f.issuer.used()==f.cost,12);
    f.scheduler.signal_protection();CHECK(f.step()==Status::driver_fault && f.scheduler.faulted() && f.n.cutoff && !f.owner.armed(),13);
    // Recheck a selected feature on each TX boundary. Denial before submit
    // must discard candidate, never send it via ordinary dispatch later.
    Fixture race;CHECK(race.start()==ok && race.scheduler.install_model(1,model,{0,1000})==ok && race.step()==ok && race.finish(),14);
    CHECK(race.start_mic(race.mic,2,race.audio_cost,8,true)==ok && race.ingress.publish(token,0,1,words)==ok && race.audio.service(race.safety,token)==ok &&
        race.ingress.publish(token,256,2,words)==ok && race.audio.service(race.safety,token)==ok,15);
    race.b.now=3;CHECK(race.scheduler.arm(race.live)==ok && race.prepare()==ok,16);
    unsigned checks=0;
    // Trusted dispatch-boundary injection, not a new runtime entry point.
    auto denied=race.owner.dispatch_modulated(race.live,1000,race.consumer,true,[&]() noexcept {
        if (++checks==2) race.audio.privacy_veto();
        return true;
    });
    CHECK(denied.status()==Status::conflict && race.b.starts==1 && race.owner.phase()==TxPhase::free,17);
    CHECK(race.owner.dispatch(race.live,1000).status()==Status::busy && race.b.starts==1,18);
    Fixture late;CHECK(late.start()==ok && late.scheduler.install_model(1,model,{0,1000})==ok && late.step()==ok && late.finish(),19);
    CHECK(late.start_mic(late.mic,2,late.audio_cost,8,true)==ok && late.ingress.publish(token,0,1,words)==ok && late.audio.service(late.safety,token)==ok &&
        late.ingress.publish(token,256,2,words)==ok && late.audio.service(late.safety,token)==ok,20);
    late.b.now=3;CHECK(late.scheduler.arm(late.live)==ok && late.prepare()==ok,21);
    checks=0;auto blocked=late.owner.dispatch_modulated(late.live,1000,late.consumer,true,[&]() noexcept {
        if (++checks==3) late.audio.privacy_veto();
        return true;
    });
    CHECK(!blocked.ok() && late.b.starts==1 && late.b.stops==1 && late.owner.phase()==TxPhase::quarantined,22);
    late.b.stopped=true;CHECK(late.owner.reclaim_after_stop()==ok && late.owner.blackout_pending(),23);
    // Clock crossing the frame deadline before submit discards without TX.
    Fixture expiry;CHECK(expiry.start()==ok && expiry.scheduler.install_model(1,model,{0,1000})==ok && expiry.step()==ok && expiry.finish(),24);
    expiry.b.now=3;CHECK(expiry.scheduler.arm(expiry.live)==ok && expiry.prepare()==ok,25);
    checks=0;auto timed=expiry.owner.dispatch_modulated(expiry.live,1000,expiry.consumer,true,[&]() noexcept {
        if (++checks==1) expiry.b.now=16667;
        return true;
    });
    CHECK(timed.status()==Status::conflict && expiry.b.starts==1 && expiry.owner.phase()==TxPhase::free,26);
    // Consent withdrawal is processed even without a ready LED frame.
    Fixture consent;CHECK(consent.start()==ok && consent.scheduler.install_model(1,model,{0,1000})==ok && consent.step()==ok && consent.finish() && consent.start_mic(consent.mic,2,consent.audio_cost,8,true)==ok,27);
    CHECK(consent.step(false)==ok && consent.n.stops==1 && !consent.ingress.healthy() && !consent.owner.armed(),28);
    CHECK(consent.scheduler.step_modulated(consent.live,race.consumer,false)==ok && race.n.stops==0,30);
    // Inject a protection signal during real selection, after the initial
    // scheduler check. The actual consumer still supplies the decision.
    Fixture protected_frame;CHECK(protected_frame.start()==ok && protected_frame.scheduler.install_model(1,model,{0,1000})==ok && protected_frame.step()==ok && protected_frame.finish(),31);
    protected_frame.b.now=3;CHECK(protected_frame.scheduler.arm(protected_frame.live)==ok && protected_frame.prepare()==ok,32);
    struct Probe {
        using Decision=Consumer::Decision;
        Consumer& actual;Scheduler& scheduler;
        bool matches(const Safety& s,std::uint64_t e) const noexcept {return actual.matches(s,e);}
        void withdraw_consent() noexcept {actual.withdraw_consent();}
        auto select(OutputAdmission a,bool armed,bool c,std::uint64_t now) noexcept {
            auto d=actual.select(a,armed,c,now);scheduler.signal_protection();return d;
        }
        bool verify(const Decision& d,std::optional<OutputAdmission> a,bool armed,bool c,std::uint64_t now) const noexcept {return actual.verify(d,a,armed,c,now);}
    } probe{protected_frame.consumer,protected_frame.scheduler};
    CHECK(protected_frame.scheduler.step_modulated(protected_frame.live,probe,true)==Status::driver_fault && protected_frame.b.starts==1 && protected_frame.n.cutoff,33);
    // Fresh composition only after actual old owner retirement and all
    // synthetic native producer/reader/release proofs. No automatic ON.
    Fixture old;CHECK(old.start()==ok && old.scheduler.install_model(1,model,{0,1000})==ok && old.step()==ok && old.finish() && old.start_mic(old.mic,2,old.audio_cost,8,true)==ok,34);
    CHECK(old.scheduler.request_maintenance(100,true)==ok,35);
    old.b.detached=old.b.released=old.n.stopped=old.n.released=old.n.quiet=true;
    CHECK(old.step()==Status::busy && old.scheduler.enter_maintenance()==Status::busy && old.issuer.used()==old.audio_cost,36);
    old.n.readers_detached=true;CHECK(old.step()==Status::busy && old.scheduler.enter_maintenance()==ok && old.scheduler.retire()==ok && old.issuer.quiescent(),37);
    EpochIssuer epochs(8);auto re=epochs.next(),ce=epochs.next();CHECK(re.ok() && ce.ok(),38);
    const AudioCaptureToken fresh_token{*re.get(),*ce.get()};Fixture fresh(fresh_token);
    CHECK(fresh.start()==ok && !fresh.owner.armed() && fresh.n.starts==0,39);
    CHECK(fresh.start_mic(fresh.mic,2,fresh.audio_cost,fresh_token.capture_epoch,false)==Status::unauthorized && fresh.n.starts==0,40);
    CHECK(fresh.start_mic(old.mic,2,fresh.audio_cost,fresh_token.capture_epoch,true)==Status::invalid,41);
    CHECK(fresh.start_mic(fresh.mic,2,fresh.audio_cost,fresh_token.capture_epoch,true)==ok && fresh.n.starts==1 && !fresh.owner.armed(),42);
    CHECK(fresh.ingress.publish(token,0,1,words)==Status::conflict && fresh.ingress.publish(fresh_token,0,1,words)==ok,43);
    std::puts("43 assertion groups; real scheduler/output wire/audio dispatch, mute and protection PASS");
}
