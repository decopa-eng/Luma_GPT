#include "maintenance_interlock.hpp"
#include "runtime_scheduler.hpp"
#include "local_consent_fixture.hpp"
#include <cstdio>
#include <thread>

using namespace luma::contracts;
using namespace luma::resources;
using namespace luma::platform;
using namespace luma::app;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
struct Backend {
    TxToken tx{},stop{};
    unsigned starts{},registrations{},detaches{};
    std::uint64_t now{};
    bool fail_register{},stopped{},detached{},released{},absent{};
    Status register_callbacks(std::uint64_t) noexcept { ++registrations; return fail_register?Status::driver_fault:Status::ok; }
    bool resources_ready() const noexcept { return true; }
    std::uint64_t now_us() const noexcept { return now; }
    std::uint64_t idle_low_us() const noexcept { return 350; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { tx=t; ++starts; return Status::ok; }
    ChunkHandoff push(TxToken,std::span<const WireSymbol> w,bool) noexcept { return {Status::ok,w.size()}; }
    Status request_stop(TxToken t) noexcept { stop=t; return Status::ok; }
    Status verify_stop(TxToken t) noexcept { return stopped&&t==stop?Status::ok:Status::busy; }
    Status verify_completion(TxToken) noexcept { return Status::busy; }
    Status request_detach(std::uint64_t) noexcept { ++detaches; return Status::ok; }
    Status verify_detached(std::uint64_t) noexcept { return detached?Status::ok:Status::busy; }
    Status verify_released(std::uint64_t) noexcept { return released?Status::ok:Status::busy; }
    Status verify_unbound(ReservationHandle h,std::uint64_t e) noexcept { return absent&&h.sequence&&e?Status::ok:Status::busy; }
};
struct Native {
    Result<ResourceCredits> minimum_audio_credits() const noexcept { return Result<ResourceCredits>::success(ResourceCredits{1,1}); }
    AudioCaptureToken started{},stop{};
    std::uint64_t epoch{};
    unsigned starts{},stops{},cuts{};
    bool fail_audio{},cutoff{},audio_stopped{},audio_released{},quiet{},worker_idle{};
    Status start_audio(AudioCaptureToken t) noexcept { started=t; ++starts; return fail_audio?Status::driver_fault:Status::ok; }
    bool capture_healthy() const noexcept {return !fail_audio;}
    template<class I> Status service(I&,AudioCaptureToken) noexcept {return Status::ok;}
    Status request_audio_stop(AudioCaptureToken t) noexcept { stop=t; ++stops; return Status::ok; }
    Status verify_audio_stopped(AudioCaptureToken t) noexcept { return audio_stopped&&t==stop?Status::ok:Status::busy; }
    Status verify_audio_released(AudioCaptureToken t) noexcept { return audio_released&&t==stop?Status::ok:Status::busy; }
    Status request_cutoff(std::uint64_t e) noexcept { epoch=e; ++cuts; return Status::ok; }
    Status verify_cutoff(std::uint64_t e) noexcept { return cutoff&&epoch==e?Status::ok:Status::busy; }
    Status verify_quiescent(std::uint64_t e) noexcept { return quiet&&epoch==e?Status::ok:Status::busy; }
    Status verify_worker_idle(std::uint64_t e) noexcept { return worker_idle&&epoch==e?Status::ok:Status::busy; }
};
using Issuer=ExclusiveLeaseTable<3>;
using Port=LeasedOutputPort<Issuer,Backend>;
using Owner=OutputOwner<1,1,48,4,2,Port>;
using Safety=MaintenanceInterlock<Issuer,Native,test::Authority>;
static_assert(!test::RawBooleanStart<Safety>);
using Scheduler=RuntimeScheduler<Owner,Port,Safety>;
struct Fixture {
    Issuer issuer{7,{30000,300},7}; Backend b; Native n;
    test::Verifier verifier; test::Authority authority{verifier,7,100000,0};
    ResourceCredits cost; ReservationHandle h; Port port; Owner owner; Safety safety; Scheduler scheduler;
    static ResourceCredits calc() noexcept { auto r=Scheduler::credits(500,20); return *r.get(); }
    static ReservationHandle claim(Issuer& i,ResourceCredits c) noexcept { auto r=i.claim(1,c,0,1); return *r.get(); }
    explicit Fixture(bool short_credit=false,std::uint64_t scheduler_epoch=7,std::uint64_t owner_generation=1) noexcept
        : cost(calc()),h(claim(issuer,short_credit?ResourceCredits{cost.bytes-1,cost.cycles}:cost)),port(issuer,b,h,7,3),
          owner(port,7,1,2,3,0,20000000,owner_generation,Owner::storage_bytes()),safety(issuer,n,7,authority),scheduler(owner,port,safety,scheduler_epoch,0,50,1000) {}
    Status start() noexcept { return scheduler.activate(1,500,20); }
    Status start_mic(ReservationHandle h2,std::uint32_t mask,ResourceCredits c,std::uint64_t cap,bool verified) noexcept {
        return test::start(authority,scheduler,{7,cap},h2,mask,c,cap,b.now,verified);
    }
    Status step() noexcept { return scheduler.step(std::nullopt); }
    void proof() noexcept { b.stopped=b.detached=b.released=n.cutoff=n.audio_stopped=n.audio_released=n.quiet=true; }
};
int main() {
    constexpr ResourceCredits audio_cost{100,10};
    Fixture dormant;
    test::Bridge dormant_bridge{dormant.safety,0};
    CHECK(test::start(dormant.authority,dormant_bridge,{7,8},dormant.h,1,audio_cost,8,0)==Status::conflict && dormant.n.starts==0,49);
    Fixture f;
    CHECK(f.start()==Status::ok,1);
    auto a=f.issuer.claim(2,audio_cost,0,1), extra=f.issuer.claim(4,audio_cost,0,1);
    CHECK(a.ok() && extra.ok(),2);
    const AudioCaptureToken token{7,8};
    CHECK(f.start_mic(*a.get(),2,audio_cost,8,false)==Status::unauthorized && f.n.starts==0,3);
    CHECK(f.start_mic(*a.get(),2,audio_cost,7,true)==Status::invalid,4);
    CHECK(f.start_mic(*a.get(),2,audio_cost,8,true)==Status::ok && f.n.started==token && f.safety.accepts_audio(token),5);
    CHECK(!f.safety.accepts_audio({7,9}) && !f.safety.accepts_audio({8,8}),6);
    CHECK(f.issuer.use(*a.get(),[&]() noexcept {return f.issuer.seal();})==Status::busy && !f.issuer.sealed(),7);
    CHECK(f.step()==Status::ok && f.b.starts==1,8);
    CHECK(f.scheduler.request_maintenance(100,true)==Status::ok && f.issuer.sealed() && f.n.stop==token && !f.safety.accepts_audio(token),9);
    CHECK(f.issuer.claim(4,audio_cost,0,1).status()==Status::busy && f.issuer.bind(*extra.get(),4,audio_cost,9)==Status::conflict,10);
    CHECK(f.issuer.use(*a.get(),[]() noexcept {return Status::ok;})==Status::conflict && !f.issuer.quiescent(),11);
    CHECK(f.issuer.use(f.h,[]() noexcept {return Status::ok;})==Status::conflict,64);
    CHECK(f.issuer.rollback_unbound(*a.get(),[]() noexcept {return Status::ok;})==Status::conflict,12);
    CHECK(f.safety.request_audio_stop(8)==Status::conflict && f.safety.request_audio_stop(7)==Status::ok && f.n.stops==1,13);
    f.b.stopped=f.b.detached=f.b.released=f.n.cutoff=true;
    CHECK(f.step()==Status::busy && f.scheduler.released() && (f.issuer.used()==ResourceCredits{200,20}),14);
    f.n.audio_stopped=true;
    CHECK(f.step()==Status::busy && (f.issuer.used()==ResourceCredits{200,20}),15);
    f.n.audio_released=true; f.n.quiet=true;
    CHECK(f.step()==Status::busy && f.issuer.used()==audio_cost && f.scheduler.enter_maintenance()==Status::busy,16);
    CHECK(f.issuer.rollback_unbound(*extra.get(),[]() noexcept {return Status::busy;})==Status::busy && f.issuer.used()==audio_cost,17);
    CHECK(f.issuer.rollback_unbound(*extra.get(),[]() noexcept {return Status::ok;})==Status::ok && f.issuer.quiescent(),18);
    CHECK(f.scheduler.run_worker([]() noexcept {return Status::ok;})==Status::conflict,19);
    CHECK(f.scheduler.enter_maintenance()==Status::ok,20);
    unsigned runs=0; f.n.worker_idle=true;
    CHECK(f.scheduler.run_worker([&]() noexcept {
        ++runs;
        if (f.safety.run_worker(7,[]() noexcept {return Status::ok;})!=Status::conflict || f.safety.finish_scope(7)!=Status::conflict) return Status::driver_fault;
        return f.issuer.claim(1,audio_cost,0,1).status()==Status::busy?Status::ok:Status::driver_fault;
    })==Status::ok && runs==1,21);
    f.n.worker_idle=false;
    CHECK(f.scheduler.retire()==Status::busy && f.scheduler.phase()==RuntimePhase::maintenance,22);
    f.n.worker_idle=true; CHECK(f.scheduler.retire()==Status::ok && f.issuer.sealed() && f.start()==Status::conflict,23);
    CHECK(f.scheduler.run_worker([&]() noexcept {++runs; return Status::ok;})==Status::conflict && runs==1,24);
    Fixture absent; CHECK(absent.start()==Status::ok && absent.scheduler.request_maintenance(100,true)==Status::ok && absent.n.stop==(AudioCaptureToken{7,0}),25);
    absent.proof(); absent.n.audio_released=false;
    CHECK(absent.step()==Status::busy && absent.scheduler.enter_maintenance()==Status::busy,26);
    absent.n.audio_released=true; CHECK(absent.scheduler.enter_maintenance()==Status::ok,27);
    absent.n.worker_idle=true;
    CHECK(absent.scheduler.run_worker([&]() noexcept {absent.n.quiet=false; return Status::ok;})==Status::driver_fault && absent.scheduler.faulted(),28);
    absent.n.quiet=true; CHECK(absent.scheduler.retire()==Status::conflict && absent.issuer.sealed(),29);
    Fixture fail; CHECK(fail.start()==Status::ok,30);
    auto fa=fail.issuer.claim(2,audio_cost,0,1); CHECK(fa.ok(),31);
    fail.n.fail_audio=true;
    CHECK(fail.start_mic(*fa.get(),2,audio_cost,8,true)==Status::driver_fault && fail.n.stops==1 && !fail.safety.accepts_audio(token),32);
    CHECK(fail.step()==Status::driver_fault && fail.scheduler.faulted() && fail.issuer.sealed(),33);
    fail.proof(); CHECK(fail.step()==Status::driver_fault && fail.issuer.quiescent() && fail.scheduler.enter_maintenance()==Status::conflict,34);
    Fixture under(true); CHECK(under.start()==Status::resource_limit && under.b.registrations==0 && under.issuer.sealed(),35);
    under.proof(); CHECK(under.step()==Status::driver_fault && !under.scheduler.released() && under.issuer.used().bytes!=0,36);
    under.b.absent=true; CHECK(under.step()==Status::driver_fault && under.scheduler.released() && under.issuer.quiescent(),37);
    Fixture ambiguous; ambiguous.b.fail_register=true;
    CHECK(ambiguous.start()==Status::driver_fault && ambiguous.b.registrations==1 && ambiguous.port.bound(),38);
    ambiguous.n.cutoff=ambiguous.b.absent=true;
    CHECK(ambiguous.step()==Status::driver_fault && !ambiguous.scheduler.released(),39);
    ambiguous.proof(); CHECK(ambiguous.step()==Status::driver_fault && ambiguous.scheduler.released() && ambiguous.issuer.quiescent(),40);
    Fixture wrong(false,8); CHECK(wrong.start()==Status::conflict && wrong.scheduler.faulted() && wrong.b.registrations==0 && wrong.n.cuts==0,41);
    Fixture wrong_generation(false,7,2); CHECK(wrong_generation.start()==Status::conflict && wrong_generation.b.registrations==0,42);
    Fixture deadline; CHECK(deadline.start()==Status::ok && deadline.scheduler.request_maintenance(100,true)==Status::ok,43);
    deadline.proof(); CHECK(deadline.step()==Status::busy && deadline.scheduler.enter_maintenance()==Status::ok,44);
    deadline.n.worker_idle=true;
    CHECK(deadline.scheduler.run_worker([&]() noexcept {deadline.b.now=100; return Status::ok;})==Status::driver_fault && deadline.scheduler.faulted(),45);
    Fixture protection; CHECK(protection.start()==Status::ok && protection.scheduler.request_maintenance(100,true)==Status::ok,46);
    protection.proof(); CHECK(protection.step()==Status::busy && protection.scheduler.enter_maintenance()==Status::ok,47);
    protection.n.worker_idle=true;
    CHECK(protection.scheduler.run_worker([&]() noexcept {std::thread sender([&]{protection.scheduler.signal_protection();}); sender.join(); return Status::ok;})==Status::driver_fault && protection.scheduler.faulted(),48);
    Fixture mismatch(false,8); mismatch.scheduler.signal_protection();
    CHECK(mismatch.step()==Status::conflict && mismatch.scheduler.faulted() && mismatch.n.cuts==0 && mismatch.b.detaches==0,50);
    Fixture expiration; CHECK(expiration.start()==Status::ok && expiration.scheduler.request_maintenance(100,true)==Status::ok,51);
    expiration.proof(); CHECK(expiration.step()==Status::busy && expiration.scheduler.enter_maintenance()==Status::ok,52);
    expiration.b.now=100; CHECK(expiration.step()==Status::driver_fault && expiration.scheduler.faulted(),53);
    Fixture wrong_issuer; Issuer unrelated(91,{30000,300},7); Native native;
    test::Verifier other_verifier; test::Authority other_authority(other_verifier,7,100000,0);
    Safety misbound(unrelated,native,7,other_authority); Scheduler mismatched(wrong_issuer.owner,wrong_issuer.port,misbound,7,0,50,1000);
    CHECK(mismatched.activate(1,500,20)==Status::conflict && wrong_issuer.b.registrations==0 && native.cuts==0,54);
    Fixture worker_error; CHECK(worker_error.start()==Status::ok && worker_error.scheduler.request_maintenance(100,true)==Status::ok,55);
    worker_error.proof(); CHECK(worker_error.step()==Status::busy && worker_error.scheduler.enter_maintenance()==Status::ok,56);
    worker_error.n.worker_idle=true;
    CHECK(worker_error.scheduler.run_worker([]() noexcept {return Status::busy;})==Status::driver_fault && worker_error.scheduler.faulted(),57);
    Fixture async; CHECK(async.start()==Status::ok && async.scheduler.request_maintenance(100,true)==Status::ok,58);
    async.proof(); CHECK(async.step()==Status::busy && async.scheduler.enter_maintenance()==Status::ok,59);
    async.n.worker_idle=true;
    CHECK(async.scheduler.run_worker([&]() noexcept {async.n.worker_idle=false; return Status::ok;})==Status::driver_fault && async.scheduler.faulted(),60);
    Fixture busy_worker; CHECK(busy_worker.start()==Status::ok && busy_worker.scheduler.request_maintenance(100,true)==Status::ok,61);
    busy_worker.proof(); CHECK(busy_worker.step()==Status::busy && busy_worker.scheduler.enter_maintenance()==Status::ok,62);
    CHECK(busy_worker.scheduler.run_worker([&]() noexcept {++runs; return Status::ok;})==Status::driver_fault && runs==1,63);
    Fixture one; CHECK(one.start()==Status::ok,65);
    auto first=one.issuer.claim(2,audio_cost,0,1); CHECK(first.ok(),66);
    CHECK(one.start_mic(*first.get(),2,audio_cost,8,true)==Status::ok && one.safety.accepts_audio(token),67);
    CHECK(one.scheduler.stop_capture(AudioCaptureToken{7,9})==Status::conflict && one.n.stops==0,75);
    one.verifier.live=false;
    CHECK(!one.safety.accepts_audio(token),68);
    one.verifier.live=true;
    CHECK(!one.safety.accepts_audio(token),69);
    CHECK(one.step()==Status::ok && one.n.stops==1 && !one.safety.accepts_audio(token) && one.issuer.used().bytes==one.cost.bytes+audio_cost.bytes,70);
    one.n.audio_stopped=one.n.audio_released=true;
    CHECK(one.step()==Status::ok && one.issuer.used()==one.cost,71);
    auto second=one.issuer.claim(2,audio_cost,0,1); CHECK(second.ok(),72);
    CHECK(one.start_mic(*second.get(),2,audio_cost,9,true)==Status::conflict && one.n.starts==1,73);
    CHECK(one.issuer.rollback_unbound(*second.get(),[]() noexcept {return Status::ok;})==Status::ok && one.issuer.used()==one.cost,74);
    std::puts("75 assertion groups; held maintenance, audio lease, worker and rollback PASS");
}
