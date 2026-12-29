#include "audio_ingress.hpp"
#include "local_consent_fixture.hpp"
#include <cstdio>
#include <thread>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::resources;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
constexpr AudioCaptureToken token{7,8};
using Words=std::array<std::uint32_t,audio_hop>;
struct Native {
    AudioCaptureToken active{},stop{};
    unsigned starts{},stops{};
    bool stopped{},released{},fail{};
    Status start_audio(AudioCaptureToken t) noexcept { active=t; ++starts; return fail?Status::driver_fault:Status::ok; }
    Status request_audio_stop(AudioCaptureToken t) noexcept { stop=t; ++stops; return Status::ok; }
    Status verify_audio_stopped(AudioCaptureToken t) noexcept { return stopped&&t==stop?Status::ok:Status::busy; }
    Status verify_audio_released(AudioCaptureToken t) noexcept { return released&&t==stop?Status::ok:Status::busy; }
    Status verify_audio_readers_detached(AudioCaptureToken t) noexcept {return t==stop?Status::ok:Status::conflict;}
    Status request_cutoff(std::uint64_t) noexcept { return Status::ok; }
    Status verify_cutoff(std::uint64_t) noexcept { return Status::ok; }
    Status verify_quiescent(std::uint64_t) noexcept { return Status::ok; }
    Status verify_worker_idle(std::uint64_t) noexcept { return Status::ok; }
};
int main() {
    CHECK(decode_s24(0x800000ffU)==-8388608 && decode_s24(0x7fffff00U)==8388607,1);
    CHECK(decode_s24(0xffffffabU)==-1 && decode_s24(0x000001ffU)==1 && decode_s24(0x000000ffU)==0,2);
    CHECK(decode_q15(0x800000ffU)==-32768 && decode_q15(0x7fffffffU)==32767 && decode_q15(0xffffff00U)==-1,3);
    for(std::uint32_t u=0;u<65536;++u) {
        const auto expected=static_cast<std::int32_t>(u)-(u>=32768?65536:0);
        CHECK(decode_q15((u<<16)|0xabcdU)==expected,4);
    }
    Words words{}; words.fill(0x800000ffU);
    AudioIngress<2> ring(token);
    CHECK(ring.publish(token,0,100,words)==Status::conflict,5);
    CHECK(ring.open(token,false)==Status::unauthorized && ring.open({7,9},true)==Status::conflict,6);
    CHECK(ring.open(token,true)==Status::ok && ring.open(token,true)==Status::conflict,7);
    CHECK(ring.snapshot(token,100,100).status()==Status::conflict && ring.service(token)==Status::busy,8);
    CHECK(ring.publish({7,9},0,100,words)==Status::conflict && ring.healthy(),9);
    CHECK(ring.publish(token,0,100,words)==Status::ok,10);
    words.fill(0x40000000U);
    CHECK(ring.publish(token,256,200,words)==Status::ok,11);
    words.fill(0);
    CHECK(ring.service(token)==Status::ok,12);
    auto a=ring.snapshot(token,100,100);
    CHECK(a.ok() && a.get()->rms==32768 && a.get()->peak==32768 && a.get()->stamp==(AudioStamp{8,0,100}),13);
    CHECK(ring.snapshot(token,99,100).status()==Status::timeout && ring.snapshot(token,200,100).status()==Status::timeout,14);
    CHECK(ring.service(token)==Status::ok,15);
    auto b=ring.snapshot(token,200,100);
    CHECK(b.ok() && b.get()->rms==16384 && b.get()->peak==16384 && b.get()->stamp.first_sample==256,16);
    CHECK(a.get()->peak==32768 && ring.snapshot({7,9},200,100).status()==Status::conflict,17);
    CHECK(ring.publish(token,512,300,words)==Status::ok && ring.service(token)==Status::ok,18);
    auto zero=ring.snapshot(token,300,100); CHECK(zero.ok() && zero.get()->rms==0,51);
    CHECK(ring.publish(token,768,400,words)==Status::ok && ring.publish(token,1024,500,words)==Status::ok,19);
    CHECK(ring.publish(token,1280,600,words)==Status::resource_limit && !ring.healthy(),20);
    CHECK(ring.service(token)==Status::conflict && ring.snapshot(token,300,100).status()==Status::conflict,21);
    CHECK(ring.purge(token,[]() noexcept {return Status::ok;})==Status::busy,22);
    ring.mute();
    CHECK(ring.purge(token,[]() noexcept {return Status::busy;})==Status::busy,23);
    CHECK(ring.purge(token,[]() noexcept {return Status::ok;})==Status::ok && ring.open(token,true)==Status::conflict,24);
    AudioIngress<1> gap(token); CHECK(gap.open(token,true)==Status::ok && gap.publish(token,256,100,words)==Status::invalid && !gap.healthy(),25);
    AudioIngress<1> length(token); CHECK(length.open(token,true)==Status::ok && length.publish(token,0,100,std::span<const std::uint32_t>{words}.first(255))==Status::invalid,26);
    AudioIngress<1> time(token); CHECK(time.open(token,true)==Status::ok && time.publish(token,0,100,words)==Status::ok && time.service(token)==Status::ok,27);
    CHECK(time.publish(token,256,100,words)==Status::invalid && !time.healthy(),28);
    AudioIngress<1> muted(token); CHECK(muted.open(token,true)==Status::ok && muted.publish(token,0,100,words)==Status::ok && muted.service(token)==Status::ok,29);
    muted.mute(); CHECK(muted.snapshot(token,100,100).status()==Status::conflict && muted.publish(token,256,200,words)==Status::conflict,30);
    // Real cross-thread producer/consumer publication, controlled backpressure.
    AudioIngress<2> threaded(token); CHECK(threaded.open(token,true)==Status::ok,31);
    std::atomic<unsigned> consumed{0}; std::atomic<bool> failed{false};
    std::thread producer([&]{
        Words local{}; local.fill(0x20000000U);
        for(unsigned i=0;i<10000;++i) {
            while(consumed.load(std::memory_order_acquire)!=i && !failed.load()) std::this_thread::yield();
            if(failed.load()) return;
            if(threaded.publish(token,std::uint64_t{i}*256,std::uint64_t{i}+1,local)!=Status::ok) {failed.store(true); return;}
        }
    });
    for(unsigned i=0;i<10000 && !failed.load();++i) {
        Status s; do {s=threaded.service(token); if(s==Status::busy) std::this_thread::yield();} while(s==Status::busy&&!failed.load());
        auto f=threaded.snapshot(token,std::uint64_t{i}+1,1);
        if(s!=Status::ok || !f.ok() || f.get()->peak!=8192 || f.get()->stamp.first_sample!=std::uint64_t{i}*256) {failed.store(true); break;}
        consumed.store(i+1,std::memory_order_release);
    }
    producer.join(); CHECK(!failed.load() && consumed.load()==10000,32);
    std::thread veto([&]{threaded.mute();}); veto.join();
    CHECK(threaded.snapshot(token,10000,1).status()==Status::conflict && threaded.purge(token,[]() noexcept {return Status::ok;})==Status::ok,33);
    // Real MaintenanceInterlock integrates separate capture lease and ingress.
    using Issuer=ExclusiveLeaseTable<2>; using Ingress=AudioIngress<2>; using Port=AudioCapturePort<Ingress,Native>;
    Issuer issuer(7,{10000,100},3); Native native; Ingress in(token); Port port(in,native,{100,10});
    using Control=MaintenanceInterlock<Issuer,Port,test::Authority>;
    test::Verifier verifier; test::Authority authority(verifier,7,100000,0);
    Control safety(issuer,port,7,authority); test::Bridge bridge{safety,0};
    constexpr ResourceCredits credits{4096,20}; auto lease=issuer.claim(2,credits,0,1); CHECK(lease.ok(),34);
    CHECK(safety.activate_scope(7)==Status::ok && test::start(authority,bridge,token,*lease.get(),2,credits,1,0,false)==Status::unauthorized && native.starts==0,35);
    auto required=port.minimum_audio_credits();
    CHECK(required.ok() && required.get()->bytes==sizeof(Ingress)+sizeof(Port)+100 && required.get()->cycles==10,52);
    Issuer short_issuer(7,{10000,100},3); Native short_native; Ingress short_in(token); Port short_port(short_in,short_native,{100,10});
    test::Verifier short_verifier; test::Authority short_authority(short_verifier,7,100000,0);
    Control short_safety(short_issuer,short_port,7,short_authority); test::Bridge short_bridge{short_safety,0};
    auto short_lease=short_issuer.claim(2,credits,0,1); CHECK(short_lease.ok() && short_safety.activate_scope(7)==Status::ok,68);
    CHECK(test::start(short_authority,short_bridge,token,*short_lease.get(),2,{required.get()->bytes-1,20},1,0)==Status::resource_limit && short_native.starts==0,53);
    CHECK(test::start(short_authority,short_bridge,token,*short_lease.get(),2,credits,2,0)!=Status::ok && short_native.starts==0 && short_issuer.used()==credits,69);
    CHECK(short_issuer.rollback_unbound(*short_lease.get(),[]() noexcept {return Status::ok;})==Status::ok && short_issuer.used()==ResourceCredits{},70);
    CHECK(test::start(authority,bridge,token,*lease.get(),2,credits,1,0)==Status::ok && native.starts==1 && in.healthy(),36);
    words.fill(0x10000000U);
    CHECK(in.publish(token,0,100,words)==Status::ok && port.service(safety,token)==Status::ok,37);
    auto level=port.snapshot(safety,token,100,100); CHECK(level.ok() && level.get()->peak==4096,38);
    CHECK(port.stream_snapshot(safety,token,100,100).status()==Status::conflict,64);
    CHECK(in.publish(token,256,200,words)==Status::ok && port.service(safety,token)==Status::ok,65);
    auto window=port.stream_snapshot(safety,token,200,100);
    CHECK(window.ok() && window.get()->dc==4096 && window.get()->peak==0,66);
    CHECK(port.verify_audio_released({7,0})==Status::conflict,39);
    CHECK(safety.request_audio_stop(7)==Status::ok && !in.healthy() && !safety.accepts_audio(token) && native.stop==token,40);
    CHECK(port.snapshot(safety,token,100,100).status()==Status::conflict && port.service(safety,token)==Status::conflict,41);
    CHECK(port.stream_snapshot(safety,token,200,100).status()==Status::conflict,67);
    native.stopped=true; CHECK(safety.verify_audio_stopped(7)==Status::busy && issuer.used()==credits,42);
    native.released=true; CHECK(safety.verify_audio_stopped(7)==Status::ok && issuer.used()==ResourceCredits{},43);
    CHECK(test::start(authority,bridge,AudioCaptureToken{7,9},*lease.get(),2,credits,2,0)==Status::conflict && native.starts==1,44);
    Issuer missing(7,{10000,100},3); Native none; Ingress unused(token); Port absent(unused,none,{100,10}); test::Verifier v2; test::Authority a2(v2,7,100000,0); Control s2(missing,absent,7,a2);
    CHECK(s2.activate_scope(7)==Status::ok && s2.request_audio_stop(7)==Status::ok && none.stop==(AudioCaptureToken{7,0}),45);
    CHECK(s2.verify_audio_stopped(7)==Status::busy,46); none.stopped=none.released=true;
    CHECK(s2.verify_audio_stopped(7)==Status::ok && unused.open(token,true)==Status::conflict,47);
    Issuer loss(7,{10000,100},3); Native lost; Ingress bad(token); Port bp(bad,lost,{100,10}); test::Verifier v3; test::Authority a3(v3,7,100000,0); Control s3(loss,bp,7,a3); test::Bridge b3{s3,0};
    auto l=loss.claim(2,credits,0,1); CHECK(l.ok() && s3.activate_scope(7)==Status::ok && test::start(a3,b3,token,*l.get(),2,credits,1,0)==Status::ok,48);
    CHECK(bad.publish(token,256,100,words)==Status::invalid && bp.service(s3,token)==Status::conflict && lost.stops==1 && loss.used()==credits,49);
    lost.stopped=lost.released=true; CHECK(s3.verify_audio_stopped(7)==Status::ok && loss.used()==ResourceCredits{},50);
    Issuer revoke(7,{10000,100},3); Native rev; Ingress rv(token); Port rp(rv,rev,{100,10}); test::Verifier v4; test::Authority a4(v4,7,100000,0); Control s4(revoke,rp,7,a4); test::Bridge b4{s4,0};
    auto rl=revoke.claim(2,credits,0,1); CHECK(rl.ok() && s4.activate_scope(7)==Status::ok && test::start(a4,b4,token,*rl.get(),2,credits,1,0)==Status::ok,54);
    CHECK(revoke.revoke(*rl.get())==Status::ok && rp.service(s4,token)==Status::conflict && rev.stops==1 && !rv.healthy(),55);
    rev.stopped=rev.released=true; CHECK(s4.verify_audio_stopped(7)==Status::ok && revoke.used()==ResourceCredits{},56);
    Ingress overflow(token); Port ov(overflow,rev,{UINT32_MAX,10}); CHECK(ov.minimum_audio_credits().status()==Status::resource_limit,57);
    Issuer failure(7,{10000,100},3); Native fail; fail.fail=true; Ingress fi(token); Port fp(fi,fail,{100,10}); test::Verifier v5; test::Authority a5(v5,7,100000,0); Control s5(failure,fp,7,a5); test::Bridge b5{s5,0};
    auto fl=failure.claim(2,credits,0,1); CHECK(fl.ok() && s5.activate_scope(7)==Status::ok && test::start(a5,b5,token,*fl.get(),2,credits,1,0)==Status::driver_fault && fail.stops==1 && !fi.healthy(),58);
    fail.stopped=fail.released=true; CHECK(s5.verify_audio_stopped(7)==Status::ok && failure.used()==ResourceCredits{},59);
    // Race mute against a producer, never reuse or expose a post-mute hop.
    for (unsigned i=0;i<200;++i) {
        AudioIngress<1> race(token); CHECK(race.open(token,true)==Status::ok,60);
        Status published=Status::invalid;
        std::thread p([&]{published=race.publish(token,0,100,words);});
        race.mute(); p.join();
        CHECK(published==Status::ok || published==Status::conflict,61);
        CHECK(race.service(token)==Status::conflict && race.snapshot(token,100,100).status()==Status::conflict,62);
        CHECK(race.purge(token,[]() noexcept {return Status::ok;})==Status::ok,63);
    }
    std::puts("70 assertion groups; 65536 Q15 codes; 10000 threaded hops PASS");
}
