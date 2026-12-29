#include "runtime_scheduler.hpp"
#include <cstdio>
#include <thread>

using namespace luma::contracts;
using namespace luma::resources;
using namespace luma::platform;
using namespace luma::app;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
struct Backend {
    TxToken tx{},stop{};
    unsigned starts{},detaches{},stops{},pushes{};
    std::uint64_t now{};
    bool stopped{},detached{},released{},final{},ack{},ready{true};
    Status register_callbacks(std::uint64_t) noexcept { return Status::ok; }
    bool resources_ready() const noexcept { return ready; }
    std::uint64_t now_us() const noexcept { return now; }
    std::uint64_t idle_low_us() const noexcept { return 350; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { tx=t; ++starts; final=ack=false; return Status::ok; }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> w,bool last) noexcept {
        if(t!=tx) return {Status::conflict,0};
        ++pushes; final=last; return {Status::ok,w.size()};
    }
    Status request_stop(TxToken t) noexcept { stop=t; ++stops; stopped=false; return Status::ok; }
    Status verify_stop(TxToken t) noexcept { return stopped&&t==stop?Status::ok:Status::busy; }
    Status verify_completion(TxToken t) noexcept { return t==tx&&final&&ack?Status::ok:Status::busy; }
    Status request_detach(std::uint64_t) noexcept { ++detaches; return Status::ok; }
    Status verify_detached(std::uint64_t) noexcept { return detached?Status::ok:Status::busy; }
    Status verify_unbound(ReservationHandle,std::uint64_t) noexcept { return Status::busy; }
    Status verify_released(std::uint64_t) noexcept { return released?Status::ok:Status::busy; }
};
struct Safety {
    template<class P> bool matches(std::uint64_t,const P&) const noexcept { return true; }
    bool healthy() const noexcept { return true; }
    Status activate_scope(std::uint64_t) noexcept { return Status::ok; }
    Status enter_scope(std::uint64_t) noexcept { return Status::ok; }
    Status finish_scope(std::uint64_t) noexcept { return Status::ok; }
    std::uint64_t epoch{};
    unsigned order{},cut{},block{},audio{};
    bool cutoff{},audio_off{},quiescent{},fail{};
    Status request_cutoff(std::uint64_t e) noexcept { epoch=e; cut=++order; return fail?Status::driver_fault:Status::ok; }
    Status block_new_leases(std::uint64_t e) noexcept { block=++order; return e==epoch?Status::ok:Status::conflict; }
    Status request_audio_stop(std::uint64_t e) noexcept { audio=++order; return e==epoch?Status::ok:Status::conflict; }
    Status verify_cutoff(std::uint64_t e) noexcept { return e==epoch&&cutoff?Status::ok:Status::busy; }
    Status verify_audio_stopped(std::uint64_t e) noexcept { return e==epoch&&audio_off?Status::ok:Status::busy; }
    Status verify_quiescent(std::uint64_t e) noexcept { return e==epoch&&quiescent?Status::ok:Status::busy; }
};
using Issuer=ExclusiveLeaseTable<1>;
using Port=LeasedOutputPort<Issuer,Backend>;
using Owner=OutputOwner<1,1,48,4,2,Port>;
using Scheduler=RuntimeScheduler<Owner,Port,Safety>;
struct Fixture {
    Issuer issuer{77,{20000,200},1};
    Backend b;
    Safety safe;
    ResourceCredits cost;
    ReservationHandle h;
    Port port;
    Owner owner;
    Scheduler scheduler;
    static ResourceCredits calc() noexcept { auto r=Scheduler::credits(100,20); return *r.get(); }
    static ReservationHandle claim(Issuer& i,ResourceCredits c) noexcept { auto r=i.claim(1,c,0,1); return *r.get(); }
    explicit Fixture(std::uint64_t epoch=7,bool short_credit=false) noexcept
        : cost(calc()),h(claim(issuer,short_credit?ResourceCredits{cost.bytes-1,cost.cycles}:cost)),port(issuer,b,h,epoch,3),
          owner(port,epoch,1,2,3,0,20000000,h.sequence,Owner::storage_bytes()),scheduler(owner,port,safe,epoch,0,50,1000) {}
    Status start() noexcept {return scheduler.activate(1,100,20);}
    Status step() noexcept {return scheduler.step(std::nullopt);}
    Status send(NativeOutputEvent e) noexcept {return port.deliver(e,[&](NativeOutputEvent v) noexcept {return owner.publish(v);});}
};
int main() {
    EpochIssuer epochs(6); auto first=epochs.next(); auto second=epochs.next();
    CHECK(first.ok() && *first.get()==7 && second.ok() && *second.get()==8,1);
    EpochIssuer edge(UINT64_MAX-1); auto end=edge.next(); CHECK(end.ok() && *end.get()==UINT64_MAX && edge.next().status()==Status::resource_limit,2);
    auto credits=Scheduler::credits(100,20);
    CHECK(credits.ok() && credits.get()->bytes==sizeof(Owner)+sizeof(Port)+sizeof(Scheduler)+100 && credits.get()->cycles==20,3);
    CHECK(Scheduler::credits(UINT32_MAX,20).status()==Status::resource_limit && Scheduler::credits(0,20).status()==Status::resource_limit && Scheduler::credits(100,0).status()==Status::resource_limit,4);
    Fixture f; CHECK(f.start()==Status::ok && f.scheduler.phase()==RuntimePhase::running && !f.owner.armed(),5);
    CHECK(f.scheduler.request_maintenance(100,false)==Status::unauthorized && f.safe.order==0,6);
    CHECK(f.scheduler.request_maintenance(0,true)==Status::invalid && f.scheduler.phase()==RuntimePhase::running,7);
    CHECK(f.step()==Status::ok && f.b.starts==1 && f.owner.phase()==TxPhase::in_flight,8);
    auto tx=f.b.tx;
    CHECK(f.send({tx,NativeEventKind::refill,48})==Status::ok && f.step()==Status::ok && f.b.final,9);
    f.b.ack=true;
    CHECK(f.send({tx,NativeEventKind::completion,0})==Status::ok && f.step()==Status::ok && f.owner.phase()==TxPhase::free && !f.owner.armed(),10);
    f.owner.request_blackout(); CHECK(f.step()==Status::ok && f.b.starts==2,11);
    CHECK(f.scheduler.request_maintenance(100,true)==Status::ok && f.safe.cut==1 && f.safe.block==2 && f.safe.audio==3 && f.b.stops==1,12);
    CHECK(f.scheduler.phase()==RuntimePhase::draining && f.owner.terminal() && f.scheduler.enter_maintenance()==Status::busy,13);
    CHECK(f.step()==Status::busy && f.b.detaches==0 && f.issuer.used()==f.cost,14);
    f.b.stopped=true; CHECK(f.step()==Status::busy && f.b.detaches==1 && f.issuer.used()==f.cost,15);
    f.b.detached=f.b.released=true;
    CHECK(f.step()==Status::busy && !f.scheduler.released() && f.issuer.used()==f.cost,16);
    f.safe.cutoff=true; CHECK(f.step()==Status::busy && f.scheduler.released() && f.issuer.used()==ResourceCredits{},17);
    CHECK(f.scheduler.enter_maintenance()==Status::busy,18);
    f.safe.quiescent=true; CHECK(f.scheduler.enter_maintenance()==Status::busy,63);
    f.safe.quiescent=false; f.safe.audio_off=true; CHECK(f.scheduler.enter_maintenance()==Status::busy,19);
    f.safe.quiescent=true; f.safe.cutoff=false; CHECK(f.scheduler.enter_maintenance()==Status::busy,20);
    f.safe.cutoff=true; CHECK(f.scheduler.enter_maintenance()==Status::ok && f.scheduler.phase()==RuntimePhase::maintenance,21);
    CHECK(f.scheduler.enter_maintenance()==Status::conflict && f.step()==Status::ok && f.b.starts==2,22);
    CHECK(f.scheduler.retire()==Status::ok && f.scheduler.phase()==RuntimePhase::retired && f.start()==Status::conflict && f.step()==Status::conflict,23);
    Fixture deadline(8); CHECK(deadline.start()==Status::ok && deadline.scheduler.request_maintenance(10,true)==Status::ok,24);
    deadline.b.detached=deadline.b.released=deadline.safe.cutoff=deadline.safe.audio_off=deadline.safe.quiescent=true;
    deadline.b.now=10; CHECK(deadline.step()==Status::driver_fault && deadline.scheduler.faulted() && deadline.scheduler.enter_maintenance()==Status::conflict,25);
    CHECK(deadline.scheduler.released() && deadline.issuer.used()==ResourceCredits{},26);
    Fixture gap(9); CHECK(gap.start()==Status::ok,27); gap.b.now=51;
    CHECK(gap.step()==Status::timeout && gap.scheduler.faulted() && gap.safe.cut==1 && gap.b.starts==0,28);
    Fixture clock(10); CHECK(clock.start()==Status::ok,29); clock.b.now=30; CHECK(clock.step()==Status::ok,30); clock.b.now=29;
    CHECK(clock.step()==Status::timeout && clock.scheduler.faulted() && clock.b.stops==1,31);
    Fixture request(11); CHECK(request.start()==Status::ok,32); request.safe.fail=true;
    CHECK(request.scheduler.request_maintenance(100,true)==Status::driver_fault && request.safe.order==3 && request.scheduler.faulted(),33);
    Fixture protect(12); CHECK(protect.start()==Status::ok && protect.step()==Status::ok,34); protect.scheduler.protect();
    CHECK(protect.scheduler.faulted() && protect.safe.order==3 && protect.b.stops==1 && protect.scheduler.enter_maintenance()==Status::conflict,35);
    protect.scheduler.protect(); CHECK(protect.safe.order==3,36);
    Fixture short_credit(13,true); CHECK(short_credit.start()==Status::resource_limit && short_credit.scheduler.faulted() && short_credit.b.starts==0,37);
    Fixture lost(14); CHECK(lost.start()==Status::ok && lost.step()==Status::ok,38);
    for(unsigned i=0;i<4;++i) CHECK(lost.send({lost.b.tx,NativeEventKind::refill,1})==Status::ok,39);
    CHECK(lost.send({lost.b.tx,NativeEventKind::completion,0})==Status::resource_limit && lost.step()==Status::resource_limit && lost.scheduler.faulted() && lost.b.stops==1,40);
    Fixture revoked(15); CHECK(revoked.start()==Status::ok && revoked.issuer.revoke(revoked.h)==Status::ok && revoked.step()==Status::resource_limit && revoked.scheduler.faulted(),41);
    Fixture proof(16); CHECK(proof.start()==Status::ok && proof.scheduler.request_maintenance(100,true)==Status::ok,42);
    proof.b.detached=proof.b.released=proof.safe.cutoff=proof.safe.audio_off=proof.safe.quiescent=true;
    CHECK(proof.step()==Status::busy && proof.scheduler.enter_maintenance()==Status::ok,43);
    proof.safe.audio_off=false; CHECK(proof.step()==Status::driver_fault && proof.scheduler.faulted() && proof.scheduler.retire()==Status::conflict,44);
    constexpr std::array<luma::render::PortBudget,1> model{{{1,1,255,255,255,1000}}};
    Fixture normal(17); CHECK(normal.start()==Status::ok && normal.scheduler.install_model(1,model,{0,1000})==Status::ok && normal.step()==Status::ok,45);
    CHECK(normal.send({normal.b.tx,NativeEventKind::refill,48})==Status::ok && normal.step()==Status::ok,46);
    normal.b.ack=true; CHECK(normal.send({normal.b.tx,NativeEventKind::completion,0})==Status::ok && normal.step()==Status::ok,47);
    const luma::render::OutputAdmission live{{{17,1,0},1},1,normal.h.sequence,100000};
    CHECK(normal.scheduler.arm(live)==Status::ok,48);
    auto ticket=normal.scheduler.poll(live); CHECK(ticket.ok(),49);
    constexpr std::array<FinalRgb8,1> rgb{{{1,128,165}}};
    CHECK(normal.scheduler.prepare(*ticket.get(),live,rgb,live)==Status::ok && normal.scheduler.step(live)==Status::ok && normal.b.starts==2,50);
    std::thread safety([&]{normal.scheduler.signal_protection();}); safety.join();
    CHECK(normal.scheduler.arm(live)==Status::conflict && normal.scheduler.faulted() && normal.b.stops==1,51);
    CHECK(normal.scheduler.poll(live).status()==Status::conflict && normal.scheduler.prepare(*ticket.get(),live,rgb,live)==Status::conflict,52);
    Fixture watchdog(18); CHECK(watchdog.start()==Status::ok,53);
    watchdog.b.now=30; CHECK(watchdog.scheduler.install_model(1,model,{0,1000})==Status::ok,54);
    watchdog.b.now=51; CHECK(watchdog.step()==Status::timeout && watchdog.scheduler.faulted() && watchdog.b.starts==0,55);
    Fixture retirement(19); CHECK(retirement.start()==Status::ok && retirement.scheduler.request_maintenance(100,true)==Status::ok,56);
    retirement.b.detached=retirement.b.released=retirement.safe.cutoff=retirement.safe.audio_off=retirement.safe.quiescent=true;
    CHECK(retirement.step()==Status::busy && retirement.scheduler.enter_maintenance()==Status::ok,57);
    retirement.safe.cutoff=false; CHECK(retirement.scheduler.retire()==Status::driver_fault && retirement.scheduler.faulted(),58);
    retirement.safe.cutoff=true; CHECK(retirement.scheduler.retire()==Status::conflict,59);
    Fixture posted(20); CHECK(posted.start()==Status::ok && posted.scheduler.request_maintenance(100,true)==Status::ok,60);
    posted.b.detached=posted.b.released=posted.safe.cutoff=posted.safe.audio_off=posted.safe.quiescent=true;
    CHECK(posted.step()==Status::busy,61); posted.scheduler.signal_protection();
    CHECK(posted.scheduler.enter_maintenance()==Status::conflict && posted.scheduler.faulted(),62);
    std::puts("63 assertion groups; runtime bounded service and maintenance proof sequence PASS");
}
