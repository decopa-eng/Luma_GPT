#include "output_owner.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::platform;
using namespace luma::app;
#define CHECK(c,n) do { if (!(c)) return n; } while (false)
using K=NativeEventKind;
struct Port {
    TxToken token{}, stop{};
    std::array<WireSymbol,73> words{};
    std::size_t count{}, starts{}, stops{}, detaches{};
    std::uint64_t now{}, generation{4}, idle{350};
    mutable unsigned generation_reads{};
    unsigned revoke_at{};
    bool final{}, ack{}, stopped{}, detached{}, partial{}, ready{true};
    std::uint64_t now_us() const noexcept { return now; }
    std::uint64_t resource_generation() const noexcept { return revoke_at && ++generation_reads>=revoke_at?generation+1:generation; }
    bool resources_ready() const noexcept { return ready; }
    std::uint64_t idle_low_us() const noexcept { return idle; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { token=t; ++starts; count=0; final=ack=stopped=false; return Status::ok; }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> s,bool last) noexcept {
        if (t!=token || final || s.size()>words.size()-count) return {Status::driver_fault,0};
        const auto n=partial?s.size()-1:s.size();
        for(std::size_t i=0;i<n;++i) words[count++]=s[i];
        final=last&&!partial; return {Status::ok,n};
    }
    Status request_stop(TxToken t) noexcept { stop=t; ++stops; stopped=false; return Status::ok; }
    Status verify_stop(TxToken t) noexcept { return t==stop&&stopped?Status::ok:Status::busy; }
    Status verify_completion(TxToken t) noexcept { return t==token&&final&&ack?Status::ok:Status::busy; }
    Status request_detach(std::uint64_t) noexcept { ++detaches; return Status::ok; }
    Status verify_detached(std::uint64_t e) noexcept { return e!=0&&detached?Status::ok:Status::busy; }
};
using Owner=OutputOwner<3,1,48,4,2,Port>;
constexpr OutputAdmission live{{{7,1,0},1},1,4,100000};
constexpr std::array<PortBudget,1> model{{{3,1,255,255,255,3000}}};
constexpr std::array<FinalRgb8,3> rgb{{{1,128,165},{0,0,0},{255,255,255}}};
int main() {
    static_assert(!std::is_copy_constructible_v<Owner> && !std::is_move_constructible_v<Owner>);
    Port p; Owner o(p,7,1,2,3,0,20000000,4,Owner::storage_bytes());
    CHECK(o.install_model(1,model,{0,3000})==Status::ok,1);
    auto b=o.dispatch(std::nullopt,10000);
    CHECK(b.ok() && o.tokens()->upstream.slot==1 && o.tokens()->wire->slot==2 && b.get()->slot==3,2);
    const auto n=*b.get();
    auto stale=n; ++stale.sequence;
    CHECK(o.publish({stale,K::refill,48})==Status::ok && o.publish({n,K::refill,48})==Status::ok && o.publish({n,K::refill,48})==Status::ok,3);
    CHECK(o.service(std::nullopt)==Status::ok && p.count==48 && !p.final,4);
    CHECK(o.service(std::nullopt)==Status::ok && p.count==73 && p.final,5);
    for(std::size_t i=0;i<72;++i) CHECK(p.words[i]==0x00138006U,6);
    CHECK(p.words[72]==0x0dac0dacU,7);
    p.ack=true;
    CHECK(o.publish({n,K::completion,0})==Status::ok && o.service(std::nullopt)==Status::ok,8);
    CHECK(o.phase()==TxPhase::free && o.driver_phase()==TxPhase::free && !o.blackout_pending() && !o.armed(),9);
    auto wrong=live; wrong.resource_generation=5;
    CHECK(o.arm(wrong)==Status::conflict && o.arm(live)==Status::ok,10);
    auto t=o.poll(live);
    CHECK(t.ok() && o.prepare(*t.get(),live,rgb,live)==Status::ok,11);
    auto tx=o.dispatch(live,10000);
    CHECK(tx.ok() && *tx.get()!=n,12);
    auto cur=*tx.get();
    CHECK(o.publish({n,K::completion,0})==Status::ok && o.publish({cur,K::refill,48})==Status::ok && o.service(live)==Status::ok && p.count==48,13);
    CHECK(o.publish({cur,K::refill,48})==Status::ok && o.service(live)==Status::ok && p.final,14);
    constexpr std::array<unsigned,9> bytes{128,1,165,0,0,0,255,255,255};
    for(std::size_t i=0;i<72;++i) CHECK(p.words[i]==(((bytes[i/8]>>(7-i%8))&1U)?0x000c800dU:0x00138006U),15);
    o.request_blackout(); p.ack=true;
    CHECK(o.publish({cur,K::completion,0})==Status::ok && o.service(std::nullopt)==Status::ok && o.blackout_pending() && !o.last_outcome()->counted,16);
    auto retry=o.dispatch(std::nullopt,10000);
    CHECK(retry.ok(),17);
    auto rn=*retry.get(); p.partial=true;
    CHECK(o.publish({rn,K::refill,48})==Status::ok && o.service(std::nullopt)==Status::driver_fault,18);
    CHECK(o.phase()==TxPhase::quarantined && o.driver_phase()==TxPhase::quarantined && p.stops==1,19);
    CHECK(o.publish({rn,K::stop_notice,0})==Status::ok && o.reclaim_after_stop()==Status::busy,20);
    p.stopped=true; p.partial=false;
    CHECK(o.reclaim_after_stop()==Status::ok && o.blackout_pending() && !o.armed(),21);
    auto deadline=o.dispatch(std::nullopt,100);
    CHECK(deadline.ok(),22);
    p.now=100;
    CHECK(o.service(std::nullopt)==Status::timeout && o.phase()==TxPhase::quarantined && o.driver_phase()==TxPhase::quarantined,23);
    p.stopped=true;
    CHECK(o.reclaim_after_stop()==Status::ok,24);
    auto early=o.dispatch(std::nullopt,1000);
    CHECK(early.ok() && o.publish({*early.get(),K::completion,0})==Status::ok && o.service(std::nullopt)==Status::driver_fault,25);
    p.stopped=true; CHECK(o.reclaim_after_stop()==Status::ok,26);
    auto fault=o.dispatch(std::nullopt,1000);
    CHECK(fault.ok() && o.publish({*fault.get(),K::fault,0})==Status::ok && o.service(std::nullopt)==Status::driver_fault && o.phase()==TxPhase::quarantined,27);
    p.stopped=true; CHECK(o.reclaim_after_stop()==Status::ok,28);
    auto active=o.dispatch(std::nullopt,1000); CHECK(active.ok(),29);
    for(unsigned i=0;i<4;++i) CHECK(o.publish({*active.get(),K::refill,1})==Status::ok,30);
    CHECK(o.publish({*active.get(),K::completion,0})==Status::resource_limit && o.service(std::nullopt)==Status::resource_limit,31);
    CHECK(o.terminal() && o.phase()==TxPhase::quarantined && o.driver_phase()==TxPhase::quarantined && o.close()==Status::busy && p.detaches==0,32);
    p.stopped=true; CHECK(o.reclaim_after_stop()==Status::ok && o.dispatch(std::nullopt,1000).status()==Status::resource_limit,33);
    CHECK(o.close()==Status::busy && p.detaches==1 && o.close()==Status::busy && p.detaches==1,34);
    p.detached=true; CHECK(o.close()==Status::ok,35);
    Port q; Owner idle(q,8,1,2,3,0,20000000,4,Owner::storage_bytes());
    CHECK(idle.publish({{8,3,1},K::refill,0})==Status::invalid && idle.service(std::nullopt)==Status::resource_limit && idle.terminal() && q.starts==0,36);
    q.detached=true; CHECK(idle.close()==Status::ok,37);
    Port x; Owner res(x,9,1,2,3,0,20000000,4,Owner::storage_bytes());
    auto rt=res.dispatch(std::nullopt,1000); CHECK(rt.ok(),38);
    x.generation=5;
    CHECK(res.service(std::nullopt)==Status::resource_limit && res.terminal() && res.phase()==TxPhase::quarantined && res.driver_phase()==TxPhase::quarantined,39);
    x.stopped=true; CHECK(res.reclaim_after_stop()==Status::ok,40);
    x.detached=true; CHECK(res.close()==Status::ok,41);
    Port y; Owner small(y,10,1,2,3,0,20000000,4,Owner::storage_bytes()-1);
    CHECK(small.dispatch(std::nullopt,1000).status()==Status::resource_limit && y.starts==0,42);
    y.detached=true; CHECK(small.close()==Status::ok,43);
    Port z; z.now=20; Owner clock(z,11,1,2,3,20,20000000,4,Owner::storage_bytes());
    auto ct=clock.dispatch(std::nullopt,1000); CHECK(ct.ok(),44);
    z.now=19; CHECK(clock.service(std::nullopt)==Status::driver_fault && clock.terminal() && clock.phase()==TxPhase::quarantined && clock.driver_phase()==TxPhase::quarantined,45);
    z.stopped=true; CHECK(clock.reclaim_after_stop()==Status::ok,46);
    z.detached=true; CHECK(clock.close()==Status::ok,47);
    // Resource revocation between owner admission and synchronous callback.
    // No native start; exact attempted token retained until absence proof.
    Port race; race.revoke_at=2;
    Owner denied(race,12,1,2,3,0,20000000,4,Owner::storage_bytes());
    CHECK(denied.dispatch(std::nullopt,1000).status()==Status::driver_fault && race.starts==0 && race.stops==1,48);
    CHECK(denied.terminal() && denied.phase()==TxPhase::quarantined && denied.driver_phase()==TxPhase::quarantined && denied.tokens() && !denied.tokens()->wire,49);
    CHECK(denied.tokens()->native==race.stop && denied.reclaim_after_stop()==Status::busy && denied.close()==Status::busy,50);
    race.stopped=true; CHECK(denied.reclaim_after_stop()==Status::ok,51);
    race.detached=true; CHECK(denied.close()==Status::ok,52);
    std::puts("52 assertion groups; bounded owner pump and golden waveform PASS");
}
