#include "luma/platform/ws2812_wire.hpp"
#include <algorithm>
#include <array>
#include <cstdio>
#include <type_traits>

using namespace luma::platform;
using namespace luma::contracts;
#define CHECK(c,n) do { if (!(c)) return n; } while (false)

// Independent decoder: compare unpacked physical levels/durations with
// literal golden bytes and source datasheet windows, not encoder helpers.
static bool data_matches(WireSymbol w, bool bit, std::uint32_t hz) {
    const auto high=w&0x7fffU, low=(w>>16)&0x7fffU;
    const auto h=std::uint64_t{high}*1000000000ULL;
    const auto l=std::uint64_t{low}*1000000000ULL;
    return (w&0x80008000U)==0x8000U && high && low &&
        h>=std::uint64_t{bit?580U:220U}*hz && h<=std::uint64_t{bit?1000U:380U}*hz &&
        l>=580ULL*hz && l<=1000ULL*hz;
}
static bool reset_matches(WireSymbol w,std::uint32_t hz) {
    const auto a=w&0x7fffU,b=(w>>16)&0x7fffU;
    return (w&0x80008000U)==0 && a && b && std::uint64_t{a+b}*1000000000ULL>=350000ULL*hz;
}
int main() {
    static_assert(!std::is_copy_constructible_v<Ws2812Wire<300>>);
    constexpr std::uint32_t hz=20000000;
    constexpr WireSymbol z=0x00138006U,o=0x000c800dU,r=0x0dac0dacU;
    const auto t=ws2812_v5_timing(hz);
    CHECK(t.ok() && t.get()->zero==z && t.get()->one==o && t.get()->reset==r,1);
    CHECK(ws2812_v5_timing(0).status()==Status::invalid && ws2812_v5_timing(UINT32_MAX).status()==Status::invalid,2);
    CHECK(ws2812_v5_timing(1000000).status()==Status::unsupported,3);
    unsigned accepted=0;
    for (std::uint32_t f=1;f<=80000000;f+=7919) {
        auto a=ws2812_v5_timing(f);
        if (a.ok()) {
            CHECK(data_matches(a.get()->zero,false,f) && data_matches(a.get()->one,true,f) && reset_matches(a.get()->reset,f),4);
            ++accepted;
        } else CHECK(a.status()==Status::unsupported,5);
    }
    CHECK(accepted==8990,6);
    Ws2812Wire<300> wire(1,0);
    std::array<WireRgb8,300> source{};
    CHECK(wire.begin({},hz).status()==Status::invalid,7);
    std::array<WireRgb8,301> too_many{};
    CHECK(wire.begin(too_many,hz).status()==Status::invalid,8);
    std::array<WireSymbol,65> out{};
    for (std::size_t chunk=1;chunk<=64;++chunk) {
        for (std::size_t i=0;i<source.size();++i) source[i]={static_cast<std::uint8_t>(i),static_cast<std::uint8_t>(i*3+1),static_cast<std::uint8_t>(255-i)};
        auto begin=wire.begin(source,hz);
        CHECK(begin.ok(),9);
        auto token=*begin.get();
        source.fill({0,0,0}); // caller storage may be reused immediately
        CHECK(wire.begin(source,hz).status()==Status::busy,10);
        out.fill(0xdeadbeefU);
        CHECK(wire.refill(token,out).status()==Status::invalid && out[0]==0xdeadbeefU,11);
        auto empty=wire.refill(token,{});
        CHECK(empty.ok() && empty.get()->written==0 && !empty.get()->encoded,12);
        auto wrong=token; ++wrong.sequence;
        CHECK(wire.refill(wrong,std::span(out).first(chunk)).status()==Status::conflict,13);
        std::size_t pos=0;
        while (pos<7201) {
            out.fill(0xdeadbeefU);
            auto c=wire.refill(token,std::span(out).first(chunk));
            const auto count=std::min(chunk,7201-pos);
            CHECK(c.ok() && c.get()->written==count && c.get()->encoded==(pos+count==7201),14);
            for (std::size_t k=0;k<count;++k,++pos) {
                if (pos==7200) { CHECK(out[k]==r,15); continue; }
                const auto i=pos/24, channel=(pos/8)%3;
                const auto value=static_cast<std::uint8_t>(channel==0?i*3+1:(channel==1?i:255-i));
                const bool bit=((static_cast<unsigned>(value)>>(7-pos%8))&1U)!=0;
                CHECK(out[k]==(bit?o:z) && data_matches(out[k],bit,hz),16);
            }
            CHECK(out[count]==0xdeadbeefU,17);
        }
        auto done=wire.refill(token,std::span(out).first(1));
        CHECK(done.ok() && done.get()->encoded && done.get()->written==0 && wire.phase()==TxPhase::in_flight,18);
        CHECK(wire.complete({wrong,Status::ok})==Status::conflict,19);
        CHECK(wire.reclaim_after_verified_stop(token)==Status::conflict,20);
        CHECK(wire.complete({token,Status::ok})==Status::ok && wire.phase()==TxPhase::free,21);
        CHECK(wire.complete({token,Status::ok})==Status::conflict,22);
    }
    auto early=wire.begin(std::span(source).first(1),hz);
    CHECK(early.ok() && wire.complete({*early.get(),Status::ok})==Status::driver_fault && wire.phase()==TxPhase::quarantined,23);
    CHECK(wire.begin(source,hz).status()==Status::busy && wire.refill(*early.get(),{}).status()==Status::conflict,24);
    CHECK(wire.complete({*early.get(),Status::ok})==Status::conflict,25);
    CHECK(wire.reclaim_after_verified_stop(*early.get())==Status::ok,26);
    auto next=wire.begin(source,hz);
    CHECK(next.ok() && *next.get()!=*early.get() && wire.quarantine(*early.get())==Status::conflict,27);
    CHECK(wire.quarantine(*next.get())==Status::ok && wire.reclaim_after_verified_stop(*early.get())==Status::conflict,28);
    CHECK(wire.reclaim_after_verified_stop(*next.get())==Status::ok,29);
    auto failure=wire.begin(source,hz);
    CHECK(failure.ok() && wire.complete({*failure.get(),Status::driver_fault})==Status::driver_fault,30);
    CHECK(wire.reclaim_after_verified_stop(*failure.get())==Status::ok,31);
    Ws2812Wire<1,48> c3(2,1);
    auto c3tx=c3.begin(std::span(source).first(1),hz);
    CHECK(c3tx.ok() && c3.refill(*c3tx.get(),std::span(out).first(49)).status()==Status::invalid,32);
    auto c3chunk=c3.refill(*c3tx.get(),std::span(out).first(48));
    CHECK(c3chunk.ok() && c3chunk.get()->written==25 && c3chunk.get()->encoded,33);
    CHECK(c3.complete({*c3tx.get(),Status::ok})==Status::ok,34);
    const auto max_t=ws2812_v5_timing(80000000);
    CHECK(max_t.ok() && data_matches(max_t.get()->zero,false,80000000) &&
          data_matches(max_t.get()->one,true,80000000) && reset_matches(max_t.get()->reset,80000000),35);
    std::array<WireRgb8,1> literal{{{0x01,0x80,0xa5}}};
    auto lit=c3.begin(literal,hz);
    CHECK(lit.ok(),36);
    auto golden=c3.refill(*lit.get(),std::span(out).first(48));
    constexpr std::array<WireSymbol,25> expected{o,z,z,z,z,z,z,z, z,z,z,z,z,z,z,o, o,z,o,z,z,o,z,o,r};
    CHECK(golden.ok() && golden.get()->encoded && golden.get()->written==expected.size() &&
          std::equal(expected.begin(),expected.end(),out.begin()),37);
    CHECK(c3.complete({*lit.get(),Status::driver_fault})==Status::driver_fault &&
          c3.phase()==TxPhase::quarantined,38);
    CHECK(c3.reclaim_after_verified_stop(*lit.get())==Status::ok,39);
    Ws2812Wire<1> invalid_epoch(0,0);
    CHECK(invalid_epoch.begin(literal,hz).status()==Status::invalid,40);
    CHECK(ws2812_v5_timing(80000001).status()==Status::invalid,41);
    std::printf("41 assertion groups; 460800 data symbols; 64 reset symbols; %u accepted sampled resolutions\n",accepted);
}
