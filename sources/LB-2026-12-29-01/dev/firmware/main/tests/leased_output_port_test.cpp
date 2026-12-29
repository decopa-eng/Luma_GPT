#include "leased_output_port.hpp"
#include "output_owner.hpp"
#include <cstdio>
#include <thread>

using namespace luma::contracts;
using namespace luma::resources;
using namespace luma::platform;
using namespace luma::app;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
using Issuer=ExclusiveLeaseTable<2,std::uint8_t>;
struct Backend {
    TxToken tx{}, stop{};
    unsigned starts{}, pushes{}, registrations{}, detaches{};
    bool ready{true}, registered{}, detached{}, stopped{}, final{}, ack{}, released{}, safe{};
    bool registration_fail{};
    std::uint64_t now{};
    Status register_callbacks(std::uint64_t) noexcept { ++registrations; registered=true; return registration_fail?Status::driver_fault:Status::ok; }
    bool resources_ready() const noexcept { return ready; }
    std::uint64_t now_us() const noexcept { return now; }
    std::uint64_t idle_low_us() const noexcept { return 350; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { tx=t; ++starts; final=ack=stopped=false; return Status::ok; }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> w,bool last) noexcept {
        if(t!=tx) return {Status::conflict,0};
        ++pushes; final=last; return {Status::ok,w.size()};
    }
    Status request_stop(TxToken t) noexcept { stop=t; stopped=false; return Status::ok; }
    Status verify_stop(TxToken t) noexcept { return stopped&&t==stop?Status::ok:Status::busy; }
    Status verify_completion(TxToken t) noexcept { return t==tx&&final&&ack?Status::ok:Status::busy; }
    Status request_detach(std::uint64_t) noexcept { ++detaches; return Status::ok; }
    Status verify_detached(std::uint64_t) noexcept { return detached?Status::ok:Status::busy; }
    Status verify_released(std::uint64_t) noexcept { return released&&safe?Status::ok:Status::busy; }
};
using Port=LeasedOutputPort<Issuer,Backend>;
using Owner=OutputOwner<1,1,48,4,2,Port>;
int main() {
    Issuer a(7,{8192,100},7);
    constexpr ResourceCredits cost{4096,40};
    auto r=a.claim(3,cost,0,10); CHECK(r.ok() && a.used()==cost,1);
    auto h=*r.get();
    CHECK(a.claim(2,cost,0,10).status()==Status::busy && a.claim(8,cost,0,10).status()==Status::invalid,2);
    CHECK(a.claim(4,{4097,1},0,10).status()==Status::resource_limit && a.used()==cost,3);
    auto second=a.claim(4,cost,0,10); CHECK(second.ok(),4);
    CHECK(a.use(h,[]() noexcept { return Status::ok; })==Status::conflict,5);
    CHECK(a.bind(*second.get(),4,{4097,0},6)==Status::resource_limit,6);
    CHECK(a.bind(*second.get(),4,cost,6)==Status::ok,7);
    CHECK(a.use(*second.get(),[&]() noexcept {
        return a.revoke(*second.get())==Status::busy && a.release(*second.get(),[]() noexcept {return Status::ok;})==Status::busy?Status::ok:Status::driver_fault;
    })==Status::ok,8);
    CHECK(a.revoke(*second.get())==Status::ok && !a.usable(*second.get()) && a.claim(4,cost,20,21).status()==Status::busy,9);
    CHECK(a.release(*second.get(),[]() noexcept {return Status::busy;})==Status::busy && (a.used()==ResourceCredits{8192,80}),10);
    CHECK(a.release(*second.get(),[]() noexcept {return Status::ok;})==Status::ok && a.used()==cost,11);
    Backend b; Port p(a,b,h,7,3);
    CHECK(!p.resources_ready() && p.start({7,3,1})==Status::conflict && b.starts==0,12);
    Owner owner(p,7,1,2,3,0,20000000,h.sequence,Owner::storage_bytes());
    CHECK(p.attach(3,cost)==Status::ok && p.resource_generation()==h.sequence && b.registrations==1,13);
    Backend other; Port duplicate(a,other,h,8,3);
    CHECK(duplicate.attach(3,cost)==Status::conflict && other.registrations==0,14);
    auto send=[&](NativeOutputEvent e) noexcept { return p.deliver(e,[&](NativeOutputEvent v) noexcept {return owner.publish(v);}); };
    auto tx=owner.dispatch(std::nullopt,1000); CHECK(tx.ok() && b.starts==1,15);
    auto t=*tx.get(); auto stale=t; ++stale.epoch;
    CHECK(send({stale,NativeEventKind::refill,48})==Status::conflict && b.pushes==0,16);
    CHECK(send({t,NativeEventKind::refill,48})==Status::ok && owner.service(std::nullopt)==Status::ok && b.final,17);
    b.ack=true;
    CHECK(send({t,NativeEventKind::completion,0})==Status::ok && owner.service(std::nullopt)==Status::ok && owner.phase()==TxPhase::free,18);
    owner.request_blackout(); auto tx2=owner.dispatch(std::nullopt,1000); CHECK(tx2.ok() && *tx2.get()!=t,19);
    CHECK(a.revoke(h)==Status::ok && p.resource_generation()==0 && owner.service(std::nullopt)==Status::resource_limit && owner.phase()==TxPhase::quarantined,20);
    CHECK(a.claim(1,cost,20,21).status()==Status::busy && owner.reclaim_after_stop()==Status::busy && owner.close()==Status::busy,21);
    CHECK(p.verify_stop(t)==Status::conflict,22);
    b.stopped=true; CHECK(owner.reclaim_after_stop()==Status::ok && p.verify_stop(*tx2.get())==Status::ok,23);
    CHECK(owner.close()==Status::busy && b.detaches==1 && send({*tx2.get(),NativeEventKind::completion,0})==Status::conflict,24);
    CHECK(p.release()==Status::busy && a.used()==cost,25);
    b.detached=true; CHECK(owner.close()==Status::ok && p.release()==Status::busy,26);
    b.released=true; CHECK(p.release()==Status::busy,27);
    b.safe=true; CHECK(p.release()==Status::ok && a.used()==ResourceCredits{},28);
    auto next=a.claim(3,cost,30,31); CHECK(next.ok() && next.get()->sequence!=h.sequence && a.revoke(h)==Status::conflict,29);
    Backend bad; bad.registration_fail=true; Port failed(a,bad,*next.get(),8,3);
    CHECK(failed.attach(3,cost)==Status::driver_fault && !failed.resources_ready() && a.used()==cost,30);
    CHECK(failed.request_detach(7)==Status::conflict && failed.request_detach(8)==Status::ok && failed.release()==Status::busy,31);
    bad.detached=bad.released=bad.safe=true; CHECK(failed.release()==Status::ok,32);
    // Vetoed attempt still requires exact independent absence proof.
    auto last=a.claim(3,cost,40,41); CHECK(last.ok(),33);
    Backend veto; Port vp(a,veto,*last.get(),9,3); CHECK(vp.attach(3,cost)==Status::ok,34);
    const TxToken attempt{9,3,1}; CHECK(a.revoke(*last.get())==Status::ok && vp.start(attempt)==Status::conflict && veto.starts==0,35);
    CHECK(vp.request_stop(attempt)==Status::ok && vp.verify_stop(attempt)==Status::busy,36);
    veto.stopped=true; CHECK(vp.verify_stop(attempt)==Status::ok && vp.request_detach(9)==Status::ok,37);
    veto.detached=veto.released=veto.safe=true; CHECK(vp.release()==Status::ok,38);
    // Controlled overlap: close while callback owns the slot; reject late
    // callback and wait for the admitted invocation to leave.
    CallbackFence f; CHECK(!f.healthy() && f.open()==Status::ok,39);
    std::atomic<bool> entered{false}, leave{false}; Status result=Status::invalid;
    std::thread thread([&] { result=f.deliver([&]() noexcept {
        entered.store(true,std::memory_order_release);
        while(!leave.load(std::memory_order_acquire)) std::this_thread::yield();
        return Status::ok;
    }); });
    while(!entered.load(std::memory_order_acquire)) std::this_thread::yield();
    const bool overlap=f.deliver([]() noexcept {return Status::ok;})==Status::driver_fault && !f.healthy();
    f.close(); const bool closing=!f.drained() && f.deliver([]() noexcept {return Status::ok;})==Status::conflict;
    leave.store(true,std::memory_order_release); thread.join();
    CHECK(overlap,40); CHECK(closing && f.drained() && result==Status::ok && f.open()==Status::conflict,41);
    CallbackFence loss; CHECK(loss.open()==Status::ok && loss.deliver([]() noexcept {return Status::resource_limit;})==Status::resource_limit && !loss.healthy(),42);
    loss.close(); CHECK(loss.drained(),43);
    // Sequence exhaustion and stale lease ABA regression.
    ExclusiveLeaseTable<1,std::uint8_t> short_table(9,{1,1},1);
    for(unsigned i=1;i<=255;++i) {
        auto v=short_table.claim(1,{1,1},0,1);
        CHECK(v.ok() && v.get()->sequence==i && short_table.revoke(*v.get())==Status::ok && short_table.release(*v.get(),[]() noexcept {return Status::ok;})==Status::ok,44);
    }
    CHECK(short_table.claim(1,{1,1},0,1).status()==Status::resource_limit && short_table.used()==ResourceCredits{},45);
    // Old epoch cannot bind a new lease even after complete release.
    auto fresh=a.claim(3,cost,50,51); CHECK(fresh.ok(),46);
    Backend late; Port old_epoch(a,late,*fresh.get(),9,3);
    CHECK(old_epoch.attach(3,cost)==Status::conflict && late.registrations==0,47);
    Port racing(a,late,*fresh.get(),10,3);
    Owner idle(racing,10,1,2,3,0,20000000,fresh.get()->sequence,Owner::storage_bytes());
    CHECK(racing.attach(3,cost)==Status::ok,48);
    entered.store(false); leave.store(false);
    std::thread callback([&] { result=racing.deliver({{10,3,1},NativeEventKind::stop_notice,0},[&](NativeOutputEvent e) noexcept {
        entered.store(true,std::memory_order_release);
        while(!leave.load(std::memory_order_acquire)) std::this_thread::yield();
        return idle.publish(e);
    }); });
    while(!entered.load(std::memory_order_acquire)) std::this_thread::yield();
    late.detached=late.released=late.safe=true; // deliberately premature backend proof
    const bool retained=idle.close()==Status::busy && racing.release()==Status::busy && a.used()==cost;
    leave.store(true,std::memory_order_release); callback.join();
    CHECK(retained && result==Status::ok,49);
    CHECK(idle.close()==Status::ok && racing.release()==Status::ok && a.used()==ResourceCredits{},50);
    auto extra=a.claim(3,cost,60,61); CHECK(extra.ok(),51);
    Backend again; Port ap(a,again,*extra.get(),11,3);
    CHECK(ap.attach(3,cost)==Status::ok && ap.request_stop({11,3,1})==Status::ok,52);
    again.stopped=true; CHECK(ap.verify_stop({11,3,1})==Status::ok && ap.request_stop({11,3,2})==Status::ok,53);
    CHECK(ap.verify_stop({11,3,1})==Status::conflict && ap.verify_stop({11,3,2})==Status::busy,54);
    again.stopped=true; CHECK(ap.verify_stop({11,3,2})==Status::ok,55);
    CHECK(ap.deliver({{11,3,0},NativeEventKind::completion,0},[](NativeOutputEvent) noexcept {return Status::ok;})==Status::invalid && !ap.resources_ready(),56);
    CHECK(ap.request_detach(11)==Status::ok && ap.request_stop({11,3,3})==Status::conflict,57);
    again.detached=again.released=again.safe=true; CHECK(ap.release()==Status::ok && a.used()==ResourceCredits{},58);
    std::puts("58 assertion groups; 255 exclusive generations; threaded overlap and detach PASS");
}
