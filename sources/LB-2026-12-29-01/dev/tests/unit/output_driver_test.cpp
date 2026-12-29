#include "luma/platform/output_wire_driver.hpp"
#include "luma/render/output_coordinator.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::platform;
#define CHECK(c,n) do { if (!(c)) return n; } while (false)

// Synthetic native port, deliberately distinct from coordinator and wire.
// Records only a small test waveform; no actual physical ACK or ISR timing.
struct Port {
    TxToken token{}, stop_token{};
    std::array<WireSymbol,73> words{};
    std::size_t count{}, starts{}, stops{};
    std::uint64_t idle{350};
    std::uint32_t hz{20000000};
    bool resources{true}, final{}, partial{}, push_fail{}, start_fail{}, stop_fail{}, stop_ack{}, tx_ack{};
    bool resources_ready() const noexcept { return resources; }
    std::uint64_t idle_low_us() const noexcept { return idle; }
    std::uint32_t resolution_hz() const noexcept { return hz; }
    Status start(TxToken t) noexcept {
        token=t; ++starts; count=0; final=false; stop_ack=false; tx_ack=false; idle=0;
        return start_fail?Status::driver_fault:Status::ok;
    }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> s,bool last) noexcept {
        if (t!=token || final || s.size()>words.size()-count) return {Status::driver_fault,0};
        const auto n=partial?s.size()-1:s.size();
        for (std::size_t i=0;i<n;++i) words[count++]=s[i];
        final=last&&!partial; return {push_fail?Status::driver_fault:Status::ok,n};
    }
    Status request_stop(TxToken t) noexcept { stop_token=t; stop_ack=false; ++stops; return stop_fail?Status::driver_fault:Status::ok; }
    Status verify_completion(TxToken t) noexcept { return t==token&&final&&tx_ack?Status::ok:Status::busy; }
    Status verify_stop(TxToken t) noexcept { return t==stop_token&&stop_ack?Status::ok:Status::busy; }
};
// Actual coordinator + reusable platform adapter wired in a host-only fixture.
// This glue is not a production scheduler or a real native RMT backend.
template<std::size_t Pixels,std::size_t Chunk,class NativePort>
class HostComposition final {
    using Live=std::optional<OutputAdmission>;
    using R=Result<TxToken>;
    using Wire=OutputWireDriver<Pixels,Chunk,NativePort>;
public:
    HostComposition(NativePort& port,std::uint64_t epoch,std::uint32_t c,std::uint32_t w,std::uint32_t n,
                    std::uint64_t origin,std::uint32_t hz,std::size_t reserved) noexcept
        : coordinator_(epoch,c,origin),wire_(port,epoch,c,w,n,hz,Wire::storage_bytes()),reserved_(reserved) {}
    static constexpr std::size_t storage_bytes() noexcept { return sizeof(HostComposition); }
    auto phase() const noexcept { return coordinator_.phase(); }
    auto armed() const noexcept { return coordinator_.armed(); }
    auto blackout_pending() const noexcept { return coordinator_.blackout_pending(); }
    auto stats() const noexcept { return coordinator_.stats(); }
    auto tokens() const noexcept { return wire_.tokens(); }
    Status install_model(std::uint64_t g,std::span<const PortBudget> m,TotalBudget t,std::uint64_t now) noexcept {
        auto s=coordinator_.install_model(g,m,t,now); sync_fault(); return s;
    }
    Status arm(OutputAdmission a,std::uint64_t now) noexcept { auto s=coordinator_.arm(a,now); sync_fault(); return s; }
    void request_blackout(std::uint64_t now) noexcept { coordinator_.request_blackout(now); sync_fault(); }
    auto poll(Live a,std::uint64_t now) noexcept { auto r=coordinator_.poll(a,now); sync_fault(); return r; }
    Status prepare(FrameTicket t,OutputAdmission a,std::span<const DutyRgb8> c,Live live,std::uint64_t now) noexcept {
        auto s=coordinator_.prepare(t,a,c,live,now); sync_fault(); return s;
    }
    R dispatch(Live live,std::uint64_t now,std::uint64_t timeout) noexcept {
        if (wire_.tokens()) { (void)check_timeout(now); return R::failure(Status::busy); }
        auto s=reserved_<storage_bytes()?Status::resource_limit:wire_.preflight();
        if (s!=Status::ok) { request_blackout(now); return R::failure(s); }
        auto r=coordinator_.dispatch(live,now,timeout,[this](TxToken t,std::span<const DutyRgb8> codes) noexcept {
            return wire_.start(t,codes);
        });
        sync_fault();
        if (!r.ok()) return R::failure(r.status());
        return R::success(TxToken{wire_.tokens()->native});
    }
    Status refill(TxToken n,std::size_t cap,std::uint64_t now) noexcept {
        if (!matches(n) || phase()!=TxPhase::in_flight) return Status::conflict;
        auto t=check_timeout(now); if (t!=Status::busy) return t;
        auto s=wire_.refill(n,cap);
        if (wire_.phase()==TxPhase::quarantined) return fault(n,now);
        return s;
    }
    Status fault(TxToken n,std::uint64_t now) noexcept {
        if (!matches(n) || phase()!=TxPhase::in_flight) return Status::conflict;
        (void)wire_.quarantine(n);
        auto s=coordinator_.complete({wire_.tokens()->upstream,Status::driver_fault},std::nullopt,now);
        sync_fault(); return s;
    }
    Status check_timeout(std::uint64_t now) noexcept { auto s=coordinator_.check_timeout(now); sync_fault(); return s; }
    Status complete(TxToken n,Status status,Live live,std::uint64_t now) noexcept {
        if (!matches(n) || phase()!=TxPhase::in_flight) return Status::conflict;
        if (wire_.verify_completion(n,status)!=Status::ok) return fault(n,now);
        auto s=coordinator_.complete({wire_.tokens()->upstream,Status::ok},live,now);
        if (s!=Status::ok) { sync_fault(); return s; }
        return wire_.finish(n);
    }
    Status reclaim_after_stop(TxToken n) noexcept {
        if (!matches(n) || phase()!=TxPhase::quarantined) return Status::conflict;
        auto t=wire_.tokens()->upstream;
        auto s=wire_.reclaim_after_stop(n); if (s!=Status::ok) return s;
        return coordinator_.reclaim_after_quiescence(t);
    }
private:
    bool matches(TxToken n) const noexcept { auto t=wire_.tokens(); return t && t->native==n; }
    void sync_fault() noexcept { if (phase()==TxPhase::quarantined && wire_.tokens()) (void)wire_.quarantine(wire_.tokens()->native); }
    OutputCoordinator<Pixels,1> coordinator_;
    Wire wire_;
    const std::size_t reserved_;
};
using Driver=HostComposition<3,48,Port>;
static_assert(std::is_same_v<DutyRgb8,WireRgb8> && !std::is_same_v<DutyRgb8,Rgb8>);
static_assert(!std::is_copy_constructible_v<Driver>);
static bool feed(Driver& d,TxToken t,std::uint64_t now) {
    return d.refill(t,48,now)==Status::ok && d.refill(t,48,now)==Status::ok && d.refill(t,48,now)==Status::busy;
}
// Independent large-frame oracle without a full symbol capture array.
template<std::size_t Cap>
struct CountingPort {
    TxToken token{};
    std::size_t count{};
    std::uint64_t idle{350};
    bool lit{}, good{true}, final{}, ack{};
    bool resources_ready() const noexcept { return true; }
    std::uint64_t idle_low_us() const noexcept { return idle; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { token=t; count=0; final=false; ack=false; idle=0; return Status::ok; }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> words,bool last) noexcept {
        if(t!=token || final || words.empty() || words.size()>Cap || words.size()>7201-count) return {Status::driver_fault,0};
        for(auto w:words) {
            if(count==7200) good=good&&w==0x0dac0dacU;
            else {
                auto i=count/24, ch=(count/8)%3;
                auto code=lit?static_cast<std::uint8_t>(ch==0?i*3+1:(ch==1?i:255-i)):std::uint8_t{0};
                bool bit=((static_cast<unsigned>(code)>>(7-count%8))&1U)!=0;
                good=good&&w==(bit?0x000c800dU:0x00138006U);
            }
            ++count;
        }
        good=good&&(last==(count==7201)); final=last; return {Status::ok,words.size()};
    }
    Status request_stop(TxToken) noexcept { return Status::ok; }
    Status verify_completion(TxToken t) noexcept { return t==token&&final&&ack?Status::ok:Status::busy; }
    Status verify_stop(TxToken) noexcept { return Status::busy; }
};
template<std::size_t Cap>
static bool large_fixture() {
    using C=HostComposition<300,Cap,CountingPort<Cap>>;
    CountingPort<Cap> p; C d(p,11,1,2,3,0,20000000,C::storage_bytes());
    std::array<PortBudget,1> model{{{300,1,255,255,255,300000}}};
    if(d.install_model(1,model,{0,300000},0)!=Status::ok)return false;
    auto transmit=[&](TxToken t,std::uint64_t now) {
        for(std::size_t i=0;i<(7201+Cap-1)/Cap;++i) if(d.refill(t,Cap,now)!=Status::ok)return false;
        return p.good&&p.final&&p.count==7201&&d.refill(t,Cap,now)==Status::busy;
    };
    auto black=d.dispatch({},0,15000);
    if(!black.ok() || !transmit(*black.get(),1))return false;
    p.ack=true; if(d.complete(*black.get(),Status::ok,{},10000)!=Status::ok)return false;
    OutputAdmission a{{{11,1,0},1},1,1,100000};
    if(d.arm(a,10001)!=Status::ok)return false;
    auto tick=d.poll(a,16667);
    std::array<DutyRgb8,300> rgb{};
    for(std::size_t i=0;i<rgb.size();++i)rgb[i]={static_cast<std::uint8_t>(i),static_cast<std::uint8_t>(i*3+1),static_cast<std::uint8_t>(255-i)};
    if(!tick.ok() || d.prepare(*tick.get(),a,rgb,a,16667)!=Status::ok)return false;
    rgb.fill({}); p.lit=true; p.idle=350;
    auto lit=d.dispatch(a,16668,15000);
    if(!lit.ok() || !transmit(*lit.get(),16669))return false;
    p.ack=true;
    return d.complete(*lit.get(),Status::ok,a,26018)==Status::ok && d.stats().completed==1;
}
int main() {
    Port p; Driver d(p,7,1,2,3,0,20000000,Driver::storage_bytes());
    Driver insufficient(p,8,4,5,6,0,20000000,Driver::storage_bytes()-1);
    CHECK(insufficient.dispatch({},0,1000).status()==Status::resource_limit && p.starts==0,1);
    p.idle=349;
    CHECK(d.dispatch({},0,1000).status()==Status::busy && p.starts==0,2);
    p.idle=350; p.resources=false;
    CHECK(d.dispatch({},0,1000).status()==Status::resource_limit && p.starts==0,3);
    p.resources=true;
    auto boot=d.dispatch({},0,1000);
    CHECK(boot.ok() && d.phase()==TxPhase::in_flight && d.blackout_pending(),4);
    auto n=*boot.get(); auto ids=d.tokens();
    CHECK(ids && ids->native==n && ids->wire && ids->wire->slot==2 && ids->upstream.slot==1 && n.slot==3,5);
    auto stale=n; ++stale.sequence;
    CHECK(d.refill(stale,48,1)==Status::conflict && p.count==0,6);
    CHECK(d.refill(n,49,1)==Status::invalid && d.refill(n,0,1)==Status::invalid && p.count==0,7);
    CHECK(feed(d,n,1) && p.count==73 && p.final,8);
    for(std::size_t i=0;i<72;++i) CHECK(p.words[i]==0x00138006U,9);
    CHECK(p.words[72]==0x0dac0dacU,10);
    p.tx_ack=true;
    CHECK(d.complete(n,Status::ok,{},500)==Status::ok && !d.blackout_pending() && !d.armed(),11);
    CHECK(d.complete(n,Status::ok,{},500)==Status::conflict && !d.tokens(),12);
    std::array<PortBudget,1> model{{{3,1,255,255,255,3000}}};
    CHECK(d.install_model(1,model,{0,3000},501)==Status::ok,13);
    p.idle=350; auto black=d.dispatch({},501,1000);
    CHECK(black.ok() && feed(d,*black.get(),502),14);
    p.tx_ack=true; CHECK(d.complete(*black.get(),Status::ok,{},999)==Status::ok,15);
    OutputAdmission a{{{7,1,0},1},1,1,100000};
    CHECK(d.arm(a,1000)==Status::ok,16);
    auto tick=d.poll(a,1001);
    std::array<DutyRgb8,3> codes{{{1,128,165},{0,0,0},{255,255,255}}};
    CHECK(tick.ok() && d.prepare(*tick.get(),a,codes,a,1001)==Status::ok,17);
    codes.fill({0,0,0}); p.idle=350;
    auto lit=d.dispatch(a,1002,1000);
    CHECK(lit.ok() && feed(d,*lit.get(),1003),18);
    constexpr std::array<unsigned,3> golden{0x80,0x01,0xa5};
    for(std::size_t i=0;i<24;++i) CHECK(p.words[i]==(((golden[i/8]>>(7-i%8))&1U)?0x000c800dU:0x00138006U),19);
    p.tx_ack=true; CHECK(d.complete(*lit.get(),Status::ok,a,1500)==Status::ok && d.stats().completed==1,20);
    d.request_blackout(1501); p.idle=350; auto q=d.dispatch({},1501,1000);
    CHECK(q.ok(),21); p.partial=true;
    CHECK(d.refill(*q.get(),48,1502)==Status::driver_fault && d.phase()==TxPhase::quarantined && p.stops==1,22);
    CHECK(d.refill(*q.get(),48,1503)==Status::conflict && p.count==47,23);
    CHECK(d.complete(*q.get(),Status::ok,{},1503)==Status::conflict && d.reclaim_after_stop(*q.get())==Status::busy,24);
    p.stop_ack=true;
    CHECK(d.reclaim_after_stop(n)==Status::conflict && d.reclaim_after_stop(*q.get())==Status::ok && d.blackout_pending(),25);
    CHECK(d.dispatch({},1504,1000).status()==Status::busy,26);
    p.partial=false; p.idle=350; auto early=d.dispatch({},1505,1000);
    CHECK(early.ok(),27); p.final=true; p.tx_ack=true;
    CHECK(d.complete(*early.get(),Status::ok,{},1506)==Status::driver_fault && d.phase()==TxPhase::quarantined && p.stops==2,27);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*early.get())==Status::ok,28);
    p.idle=350; auto unverified=d.dispatch({},1507,1000);
    CHECK(unverified.ok() && feed(d,*unverified.get(),1508),29);
    CHECK(d.complete(*unverified.get(),Status::ok,{},1509)==Status::driver_fault && p.stops==3,30);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*unverified.get())==Status::ok,31);
    p.idle=350; auto late=d.dispatch({},1510,1000);
    CHECK(late.ok() && d.refill(*late.get(),48,2510)==Status::timeout && p.count==0 && p.stops==4,32);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*late.get())==Status::ok,33);
    p.idle=350; p.start_fail=true;
    CHECK(d.dispatch({},2511,1000).status()==Status::driver_fault && d.tokens() && p.stops==5,34);
    auto failed=d.tokens()->native; p.stop_ack=true;
    CHECK(d.reclaim_after_stop(failed)==Status::ok,35);
    p.start_fail=false; p.idle=350; auto starvation=d.dispatch({},2512,1000);
    CHECK(starvation.ok() && d.fault(*starvation.get(),2513)==Status::driver_fault && p.stops==6,36);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*starvation.get())==Status::ok && !d.armed(),37);
    p.idle=350; auto final=d.dispatch({},2514,1000);
    CHECK(final.ok() && feed(d,*final.get(),2515),38);
    p.tx_ack=true; CHECK(d.complete(*final.get(),Status::ok,{},3000)==Status::ok && !d.blackout_pending() && !d.armed(),39);
    d.request_blackout(3001); p.idle=350; p.hz=10000000;
    CHECK(d.dispatch({},3001,1000).status()==Status::invalid,40);
    p.hz=20000000; auto revoked=d.dispatch({},3002,1000);
    CHECK(revoked.ok(),41); p.resources=false;
    CHECK(d.refill(*revoked.get(),48,3003)==Status::driver_fault && p.count==0 && p.stops==7,42);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*revoked.get())==Status::ok,43);
    p.resources=true; p.idle=350; auto changed=d.dispatch({},3004,1000);
    CHECK(changed.ok(),44); p.hz=10000000;
    CHECK(d.refill(*changed.get(),48,3005)==Status::driver_fault && p.count==0 && p.stops==8,45);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*changed.get())==Status::ok,46);
    p.hz=20000000; p.idle=350; auto expired=d.dispatch({},3006,1000);
    CHECK(expired.ok() && feed(d,*expired.get(),3007),47);
    p.tx_ack=true;
    CHECK(d.complete(*expired.get(),Status::ok,{},4006)==Status::timeout && d.phase()==TxPhase::quarantined && p.stops==9,48);
    CHECK(d.reclaim_after_stop(*expired.get())==Status::busy,49);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*expired.get())==Status::ok,50);
    p.idle=350; auto regressed=d.dispatch({},4007,1000);
    CHECK(regressed.ok(),51);
    CHECK(d.refill(*regressed.get(),48,4006)==Status::driver_fault && d.phase()==TxPhase::quarantined && p.stops==10,52);
    p.stop_ack=true; CHECK(d.reclaim_after_stop(*regressed.get())==Status::ok,53);
    p.idle=350; CHECK(d.dispatch({},4008,1000).status()==Status::driver_fault && !d.armed(),54);
    using Adapter=OutputWireDriver<3,48,Port>;
    Port direct;
    Adapter too_small(direct,9,1,2,3,20000000,Adapter::storage_bytes()-1);
    CHECK(too_small.preflight()==Status::resource_limit,55);
    Adapter same_slot(direct,9,1,1,3,20000000,Adapter::storage_bytes());
    CHECK(same_slot.preflight()==Status::invalid,56);
    Adapter adapter(direct,9,1,2,3,20000000,Adapter::storage_bytes());
    std::array<FinalRgb8,3> pixels{};
    CHECK(adapter.start({8,1,1},pixels)==Status::conflict && !adapter.tokens(),57);
    CHECK(adapter.start({9,1,0},pixels)==Status::conflict && !adapter.tokens(),58);
    CHECK(adapter.start({9,1,1},std::span(pixels).first(2))==Status::driver_fault && direct.starts==0,59);
    auto attempt=adapter.tokens()->native;
    CHECK(adapter.phase()==TxPhase::quarantined && !adapter.tokens()->wire && adapter.reclaim_after_stop(attempt)==Status::busy,60);
    direct.stop_ack=true; CHECK(adapter.reclaim_after_stop(attempt)==Status::ok,61);
    CHECK(adapter.start({9,1,1},pixels)==Status::conflict && !adapter.tokens(),62);
    CHECK(adapter.start({9,1,2},pixels)==Status::ok,63);
    auto nt=adapter.tokens()->native; auto bad=nt; ++bad.sequence;
    CHECK(adapter.refill(bad,48)==Status::conflict && direct.count==0,64);
    CHECK(adapter.refill(nt,48)==Status::ok && adapter.refill(nt,48)==Status::ok,65);
    CHECK(adapter.finish(nt)==Status::conflict && adapter.phase()==TxPhase::in_flight,66);
    direct.tx_ack=true; CHECK(adapter.verify_completion(nt,Status::ok)==Status::ok,67);
    CHECK(adapter.finish(nt)==Status::ok && !adapter.tokens(),68);
    direct.idle=350; direct.stop_fail=true;
    CHECK(adapter.start({9,1,3},pixels)==Status::ok,69);
    auto abort=adapter.tokens()->native;
    CHECK(adapter.quarantine(abort)==Status::ok && adapter.quarantine(abort)==Status::conflict && adapter.phase()==TxPhase::quarantined && adapter.stop_request_status()==Status::driver_fault,70);
    CHECK(adapter.reclaim_after_stop(abort)==Status::busy && adapter.preflight()==Status::busy,71);
    direct.stop_ack=true; CHECK(adapter.reclaim_after_stop(abort)==Status::ok,72);
    CHECK(large_fixture<48>() && large_fixture<64>(),73);
    direct.idle=350; direct.stop_fail=false;
    CHECK(adapter.preflight()==Status::ok,74); direct.resources=false;
    CHECK(adapter.start({9,1,4},pixels)==Status::driver_fault && adapter.phase()==TxPhase::quarantined && !adapter.tokens()->wire,75);
    auto race=adapter.tokens()->native;
    CHECK(adapter.reclaim_after_stop(race)==Status::busy,76);
    direct.stop_ack=true; CHECK(adapter.reclaim_after_stop(race)==Status::ok,76);
    direct.resources=true; direct.idle=350; direct.push_fail=true;
    CHECK(adapter.start({9,1,5},pixels)==Status::ok,77);
    auto full_error=adapter.tokens()->native;
    CHECK(adapter.refill(full_error,48)==Status::driver_fault && direct.count==48 && adapter.phase()==TxPhase::quarantined,78);
    direct.stop_ack=true; CHECK(adapter.reclaim_after_stop(full_error)==Status::ok,79);
    // OFF during an already submitted normal transaction: completion is
    // historical only, the next transaction is a distinct blackout.
    Port off_port; Driver off(off_port,12,1,2,3,0,20000000,Driver::storage_bytes());
    CHECK(off.install_model(1,model,{0,3000},0)==Status::ok,80);
    auto ob=off.dispatch({},0,1000);
    CHECK(ob.ok() && feed(off,*ob.get(),1),81);
    off_port.tx_ack=true; CHECK(off.complete(*ob.get(),Status::ok,{},500)==Status::ok,82);
    OutputAdmission oa{{{12,1,0},1},1,1,100000};
    CHECK(off.arm(oa,501)==Status::ok,83);
    auto ot=off.poll(oa,502); codes.fill({255,255,255});
    CHECK(ot.ok() && off.prepare(*ot.get(),oa,codes,oa,502)==Status::ok,84);
    off_port.idle=350; auto ol=off.dispatch(oa,503,1000);
    CHECK(ol.ok() && off.refill(*ol.get(),48,504)==Status::ok,85);
    off.request_blackout(505);
    CHECK(!off.armed() && off.blackout_pending() && off.dispatch({},506,1000).status()==Status::busy,86);
    CHECK(off.refill(*ol.get(),48,507)==Status::ok,87);
    off_port.tx_ack=true; CHECK(off.complete(*ol.get(),Status::ok,{},1000)==Status::ok && off.stats().completed==0 && off.blackout_pending(),88);
    off_port.idle=350; auto ob2=off.dispatch({},1001,1000);
    CHECK(ob2.ok() && *ob2.get()!=*ol.get() && feed(off,*ob2.get(),1002),89);
    CHECK(off.complete(*ol.get(),Status::ok,{},1002)==Status::conflict,90);
    for(std::size_t i=0;i<72;++i) CHECK(off_port.words[i]==0x00138006U,91);
    off_port.tx_ack=true; CHECK(off.complete(*ob2.get(),Status::ok,{},1500)==Status::ok && !off.armed() && !off.blackout_pending(),92);
    std::printf("92 assertion groups; 28800 nominal data symbols + 4 reset words; adapter storage host bytes=%zu\n",Driver::storage_bytes());
}
