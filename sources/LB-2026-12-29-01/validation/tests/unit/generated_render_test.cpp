#include "luma/render/output_coordinator.hpp"
#include "luma/effects/basic_effects.hpp"
#include <cstdio>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::domain;
using namespace luma::effects;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
int main() {
    constexpr std::size_t pixels=300;
    OutputCoordinator<pixels,1> output(1,1,0);
    constexpr std::array model{PortBudget{pixels,1,255,255,255,300000}};
    constexpr OutputAdmission live{{{1,1,0},1},1,1,10000000};
    CHECK(output.install_model(1,model,{0,300000},0)==ok,1);
    auto black=output.dispatch({},0,1000,[](TxToken,std::span<const DutyRgb8> data) noexcept {
        for(auto p:data) if(p!=DutyRgb8{}) return Status::invalid;
        return ok;
    });
    CHECK(black.ok() && output.complete({*black.get(),ok},{},0)==ok && output.arm(live,0)==ok,2);
    constexpr std::array ramp{PaletteStop{0,{65535,0,0}},PaletteStop{65535,{0,0,65535}}};
    constexpr auto palette=Palette::create(ramp);
    constexpr auto mapping=StripMapping::create(Geometry::strip,pixels,0,pixels,1,false,false);
    auto effect=PreparedBasicEffect::prepare("candidate-gradient",1,*mapping.get(),*palette.get());
    CHECK(effect.ok(),3);
    unsigned writes{};
    CHECK(effect.get()->render_each(pixels-1,[&](std::size_t,LinearRgb16) noexcept {++writes;})==Status::invalid && writes==0,4);
    auto fill=[&](std::span<DutyRgb8> data) noexcept {
        return effect.get()->render_each(data.size(),[&](std::size_t i,LinearRgb16 c) noexcept {
            ++writes;data[i]={quantize_linear(c.r),quantize_linear(c.g),quantize_linear(c.b)};
        });
    };
    unsigned observed{};
    // Direct generated-slot path, independent rational final-byte golden.
    // No real-time or physical throughput assertion: timestamps are synthetic.
    for(std::uint64_t k=0;k<120;++k) {
        const auto now=(k*1000000U+59U)/60U;
        auto ticket=output.poll(live,now);
        CHECK(ticket.ok() && ticket.get()->index==k && output.prepare_generated(*ticket.get(),live,live,now,fill)==ok,5);
        auto tx=output.dispatch(live,now,1000,[&](TxToken,std::span<const DutyRgb8> data) noexcept {
            if(data.size()!=pixels) return Status::invalid;
            for(std::size_t i=0;i<pixels;++i) {
                const auto b=static_cast<std::uint8_t>((255U*i+149U)/299U);
                if(data[i]!=DutyRgb8{static_cast<std::uint8_t>(255U-b),0,b}) return Status::invalid;
                ++observed;
            }
            return ok;
        });
        CHECK(tx.ok() && output.phase()==TxPhase::in_flight,6);
        const auto before=writes;
        CHECK(output.prepare_generated(*ticket.get(),live,live,now,fill)==Status::busy && writes==before,7);
        CHECK(output.complete({*tx.get(),ok},live,now+1)==ok && output.phase()==TxPhase::free,8);
    }
    CHECK(writes==36000 && observed==36000 && output.stats().completed==120 && output.stats().missed==0,9);
    auto ticket=output.poll(live,2000000);CHECK(ticket.ok(),10);
    auto foreign=live;++foreign.scene.applied_revision;
    CHECK(output.prepare_generated(*ticket.get(),foreign,live,2000000,fill)==Status::conflict && writes==36000,11);
    CHECK(output.prepare_generated(*ticket.get(),live,live,2000000,[](std::span<DutyRgb8> data) noexcept {
        data.front()={255,255,255};return Status::invalid;
    })==Status::invalid && output.phase()==TxPhase::free && output.stats().missed==1,12);
    CHECK(output.dispatch(live,2000000,1000,[](TxToken,std::span<const DutyRgb8>) noexcept {return ok;}).status()==Status::busy,13);
    auto next=output.poll(live,2016667);CHECK(next.ok(),14);
    CHECK(output.prepare_generated(*next.get(),live,live,2016667,[](std::span<DutyRgb8> data) noexcept {
        data.front()={1,2,3};return ok;
    })==ok,15);
    auto short_tx=output.dispatch(live,2016667,1000,[](TxToken,std::span<const DutyRgb8> data) noexcept {
        if(data.front()!=DutyRgb8{1,2,3}) return Status::invalid;
        for(auto p:data.subspan(1)) if(p!=DutyRgb8{}) return Status::invalid;
        return ok;
    });
    CHECK(short_tx.ok() && output.complete({*short_tx.get(),ok},live,2016668)==ok,16);
    auto late=output.poll(live,2033334);CHECK(late.ok() && output.prepare_generated(*late.get(),live,live,2033334,fill)==ok,17);
    CHECK(output.dispatch(live,late.get()->deadline_us,1000,[](TxToken,std::span<const DutyRgb8>) noexcept {return ok;}).status()==Status::conflict && output.phase()==TxPhase::free,18);
    CHECK(output.stats().completed==121 && output.stats().missed==2,19);
    // Exact day-length clock arithmetic, not a real-time soak.
    FramePacer day(2,0);constexpr std::uint64_t ticks=5184000;
    for(std::uint64_t k=0;k<ticks;++k) {
        const auto now=(k*1000000U+59U)/60U;
        auto t=day.poll(now);
        CHECK(t.ok() && t.get()->index==k && t.get()->start_us==now && t.get()->deadline_us==((k+1U)*1000000U+59U)/60U && day.finish(*t.get(),now,ok)==ok,20);
    }
    CHECK(day.stats().completed==ticks && day.stats().missed==0,21);
    std::puts("generated render: 36000 gradient golden pixels, 120 synthetic frames, 5184000 synthetic ticks, 21 groups PASS");
}
