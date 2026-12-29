#include "luma/platform/native_output_inbox.hpp"
#include "luma/platform/output_wire_driver.hpp"
#include <cstdio>
#include <thread>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::platform;
#define CHECK(c,n) do { if (!(c)) return n; } while (false)
constexpr TxToken active{7,3,9}, stale{7,3,8};
using Kind=NativeEventKind;
struct Port {
    TxToken token{}, stopped{};
    std::size_t words{};
    bool final{}, ack{}, stop_ack{};
    bool resources_ready() const noexcept { return true; }
    std::uint64_t idle_low_us() const noexcept { return 350; }
    std::uint32_t resolution_hz() const noexcept { return 20000000; }
    Status start(TxToken t) noexcept { token=t; return Status::ok; }
    ChunkHandoff push(TxToken t,std::span<const WireSymbol> s,bool last) noexcept {
        if(t!=token || final) return {Status::driver_fault,0};
        words+=s.size(); final=last; return {Status::ok,s.size()};
    }
    Status request_stop(TxToken t) noexcept { stopped=t; return Status::ok; }
    Status verify_completion(TxToken t) noexcept { return t==token&&final&&ack?Status::ok:Status::busy; }
    Status verify_stop(TxToken t) noexcept { return t==stopped&&stop_ack?Status::ok:Status::busy; }
};
int main() {
    using Inbox=NativeOutputInbox<3,48>;
    static_assert(!std::is_copy_constructible_v<Inbox> && !std::is_move_constructible_v<Inbox>);
    Inbox q;
    CHECK(q.take_for(active).status()==Status::busy && !q.lost(),1);
    CHECK(q.publish({stale,Kind::completion,0})==Status::ok,2);
    CHECK(q.publish({active,Kind::refill,48})==Status::ok,3);
    CHECK(q.take_for({0,3,9}).status()==Status::invalid,4);
    CHECK(q.take_for(active).status()==Status::conflict,5);
    auto r=q.take_for(active);
    CHECK(r.ok() && r.get()->kind==Kind::refill && r.get()->capacity==48 && r.get()->token==active,6);
    for(unsigned i=0;i<10000;++i) {
        CHECK(q.publish({active,Kind::refill,1})==Status::ok && q.publish({active,Kind::completion,0})==Status::ok && q.publish({active,Kind::stop_notice,0})==Status::ok,7);
        auto a=q.take_for(active), b=q.take_for(active), c=q.take_for(active);
        CHECK(a.ok() && b.ok() && c.ok() && a.get()->kind==Kind::refill && b.get()->kind==Kind::completion && c.get()->kind==Kind::stop_notice,8);
        CHECK(q.take_for(active).status()==Status::busy,9);
    }
    CHECK(q.publish({active,Kind::completion,0})==Status::ok && q.publish({active,Kind::fault,0})==Status::ok && q.publish({active,Kind::stop_notice,0})==Status::ok,10);
    CHECK(q.publish({active,Kind::refill,1})==Status::resource_limit && q.lost(),11);
    CHECK(q.take_for(active).status()==Status::resource_limit && q.publish({active,Kind::stop_notice,0})==Status::resource_limit,12);
    for(auto bad:std::array<NativeOutputEvent,6>{{{{0,3,9},Kind::completion,0},{{7,3,0},Kind::fault,0},{active,Kind::refill,0},{active,Kind::refill,49},{active,Kind::completion,1},{active,static_cast<Kind>(255),0}}}) {
        Inbox invalid;
        CHECK(invalid.publish(bad)==Status::invalid && invalid.lost(),13);
        CHECK(invalid.take_for(active).status()==Status::resource_limit,14);
    }
    // Actual adapter, synthetic port observations. Notices never grant ACK.
    using Driver=OutputWireDriver<1,48,Port>;
    Port port; Driver d(port,7,1,2,3,20000000,Driver::storage_bytes());
    std::array<FinalRgb8,1> rgb{{{1,128,165}}};
    CHECK(d.start({7,1,1},rgb)==Status::ok,15);
    auto n=d.tokens()->native; Inbox events;
    CHECK(events.publish({n,Kind::refill,48})==Status::ok,16);
    auto request=events.take_for(n);
    CHECK(request.ok() && d.refill(n,request.get()->capacity)==Status::ok && port.words==25 && port.final,17);
    CHECK(events.publish({n,Kind::completion,0})==Status::ok && events.take_for(n).ok(),18);
    CHECK(d.verify_completion(n,Status::ok)==Status::driver_fault && d.phase()==TxPhase::quarantined,19);
    CHECK(events.publish({n,Kind::stop_notice,0})==Status::ok && events.take_for(n).ok(),20);
    CHECK(d.reclaim_after_stop(n)==Status::busy,21);
    port.stop_ack=true;
    CHECK(d.reclaim_after_stop(n)==Status::ok,22);
    Port p2; Driver d2(p2,8,1,2,3,20000000,Driver::storage_bytes());
    CHECK(d2.start({8,1,1},rgb)==Status::ok,23);
    auto n2=d2.tokens()->native; NativeOutputInbox<1,48> one;
    CHECK(one.publish({n2,Kind::completion,0})==Status::ok && one.publish({n2,Kind::fault,0})==Status::resource_limit,24);
    CHECK(one.take_for(n2).status()==Status::resource_limit && d2.quarantine(n2)==Status::ok && p2.stopped==n2,25);
    CHECK(d2.reclaim_after_stop(n2)==Status::busy && d2.verify_completion(n2,Status::ok)==Status::conflict,26);
    p2.stop_ack=true;
    CHECK(d2.reclaim_after_stop(n2)==Status::ok && one.lost(),27);
    // Concurrent SPSC publication with test-only acknowledgements to avoid
    // intentional overflow; sequence carries changing 64-bit token values.
    NativeOutputInbox<8,64> concurrent;
    std::atomic<unsigned> consumed{0}, error{0};
    constexpr unsigned count=50000;
    std::thread producer([&] {
        for(unsigned i=1;i<=count;++i) {
            while(consumed.load(std::memory_order_acquire)!=i-1 && !error.load()) std::this_thread::yield();
            if(error.load()) return;
            if(concurrent.publish({{0xabcdef0123456789ULL,3,0x100000000ULL+i},Kind::refill,static_cast<std::uint16_t>(i%64+1)})!=Status::ok) {error.store(1); return;}
        }
    });
    for(unsigned i=1;i<=count;++i) {
        const TxToken token{0xabcdef0123456789ULL,3,0x100000000ULL+i};
        for(;;) {
            auto e=concurrent.take_for(token);
            if(e.ok()) { if(e.get()->capacity!=i%64+1 || e.get()->kind!=Kind::refill || e.get()->token!=token) error.store(2); break; }
            if(e.status()!=Status::busy || error.load()) {error.store(3); break;}
            std::this_thread::yield();
        }
        if(error.load()) break;
        consumed.store(i,std::memory_order_release);
    }
    producer.join();
    CHECK(!error.load() && consumed.load()==count && !concurrent.lost(),28);
    std::puts("28 assertion groups; 30000 wraparound events; 50000 threaded publications PASS");
}
