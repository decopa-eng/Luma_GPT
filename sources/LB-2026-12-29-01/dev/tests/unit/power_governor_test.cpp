#include "luma/render/power_governor.hpp"
#include "luma/domain/linear_color.hpp"
#include "luma/effects/basic_effects.hpp"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace luma::contracts;
using namespace luma::render;
using namespace luma::domain;
using luma::effects::PreparedBasicEffect;
using Governor = PowerGovernor<1000, 2>;

// Independent numerator oracle, small fixtures only; no production coefficients.
static std::uint64_t oracle(std::span<const DutyRgb8> frame, PortBudget p) {
    double sum = static_cast<double>(p.idle_uA) * static_cast<double>(frame.size());
    // Accumulate the exact integral numerator to avoid floating ceil noise.
    std::uint64_t dynamic = 0;
    for (auto c : frame) dynamic += std::uint64_t{p.red_uA}*c.r +
        std::uint64_t{p.green_uA}*c.g + std::uint64_t{p.blue_uA}*c.b;
    return static_cast<std::uint64_t>(std::ceil(sum + static_cast<double>(dynamic)/255.0));
}
static int fault_probe() {
    std::array<DutyRgb8,1> frame{{{255,255,255}}};
    const std::array ports{PortBudget{1,100,1000,1000,1000,1000}};
    auto r=Governor::limit(frame,ports,{0,1000});
    // Under a deliberately broken scaler, actual-byte recheck must fail closed.
    return r.status()==Status::driver_fault && frame[0]==DutyRgb8{} ? 0 : 80;
}
int main(int argc, char** argv) {
    if (argc==2 && std::string_view(argv[1])=="--fault-probe") return fault_probe();
    if (argc!=1) return 64;
    std::array<DutyRgb8,2> frame{{{255,128,1},{0,0,0}}};
    std::array ports{PortBudget{1,100,1000,2000,3000,10000},PortBudget{1,50,100,200,300,10000}};
    auto e=Governor::estimate(frame,ports,{20,10000});
    if (!e.ok() || e.get()->total_uA!=2186 || e.get()->port_uA[0]!=2116 ||
        e.get()->port_uA[1]!=50 || !e.get()->within_limits || e.get()->ports!=2) return 1;
    const auto original=frame;
    auto unchanged=Governor::limit(frame,ports,{20,10000});
    if (!unchanged.ok() || unchanged.get()->scale_unorm16!=65535 || frame!=original) return 2;
    // A single port forces the global uniform scale, even with ample total cap.
    ports[0].limit_uA=1000;
    auto limited=Governor::limit(frame,ports,{20,10000});
    if (!limited.ok() || limited.get()->scale_unorm16!=29261 || frame[0]!=DutyRgb8{113,57,0} ||
        limited.get()->after.port_uA[0]!=991 || !limited.get()->after.within_limits) return 3;
    frame=original; ports[0].limit_uA=10000;
    auto total=Governor::limit(frame,ports,{20,1000});
    if (!total.ok() || total.get()->scale_unorm16>=limited.get()->scale_unorm16 ||
        total.get()->after.total_uA>1000 || !total.get()->after.within_limits) return 4;
    frame=original;
    if (Governor::limit(frame,ports,{20,169}).status()!=Status::resource_limit || frame!=original) return 5;
    ports[1].limit_uA=49;
    if (Governor::limit(frame,ports,{20,10000}).status()!=Status::resource_limit || frame!=original) return 6;
    ports[1].limit_uA=10000;
    auto zero=Governor::limit(frame,ports,{20,170});
    if (!zero.ok() || zero.get()->scale_unorm16!=0 || zero.get()->after.total_uA!=170 ||
        frame!=std::array<DutyRgb8,2>{}) return 7;
    frame=original;
    if (Governor::blackout_codes(frame)!=Status::ok || frame!=std::array<DutyRgb8,2>{} ||
        Governor::limit(frame,ports,{20,0}).status()!=Status::resource_limit) return 8;
    frame=original;
    auto bad=ports; bad[0].pixels=UINT32_MAX;
    if (Governor::limit(frame,bad,{20,10000}).status()!=Status::invalid || frame!=original) return 9;
    bad=ports; bad[0].red_uA=0;
    if (Governor::limit(frame,bad,{20,10000}).status()!=Status::invalid || frame!=original) return 10;
    bad=ports; bad[0].idle_uA=0;
    if (Governor::limit(frame,bad,{20,10000}).status()!=Status::invalid || frame!=original ||
        Governor::limit(frame,std::span<const PortBudget>(ports).first(1),{20,10000}).status()!=Status::invalid ||
        Governor::estimate({},ports,{0,0}).status()!=Status::invalid ||
        Governor::estimate(frame,{}, {0,0}).status()!=Status::invalid ||
        Governor::blackout_codes({})!=Status::invalid) return 11;
    // Exact fractional rounding: a fractional microamp must not be truncated.
    const std::array tiny{PortBudget{1,1,1,1,1,1}};
    const std::array<DutyRgb8,1> one{{{1,0,0}}};
    auto fraction=Governor::estimate(one,tiny,{0,1});
    if(!fraction.ok() || fraction.get()->total_uA!=2 || fraction.get()->port_uA[0]!=2 || fraction.get()->within_limits) return 12;
    // Exhaust all 8-bit inputs and 256 monotonically increasing cap values.
    unsigned cases=0;
    for(unsigned code=0;code<256;++code) {
        std::uint8_t last=0;
        for(unsigned cap=0;cap<256;++cap) {
            std::array<DutyRgb8,1> sample{{{static_cast<std::uint8_t>(code),0,0}}};
            const std::array model{PortBudget{1,1,255,255,255,cap+1}};
            auto r=Governor::limit(sample,model,{0,cap+1});
            const auto expected=code<=cap?65535U:static_cast<unsigned>(std::floor(65535.0*cap/code));
            const auto expected_code=static_cast<unsigned>(std::floor(static_cast<double>(code)*expected/65535.0));
            if(!r.ok() || r.get()->scale_unorm16!=expected || sample[0].r!=expected_code ||
                sample[0].r<last || sample[0].r>code || r.get()->after.total_uA!=1U+sample[0].r ||
                !r.get()->after.within_limits || sample[0].g || sample[0].b) return 13;
            last=sample[0].r; ++cases;
        }
    }
    // Actual basic gradient -> nominal quantization -> limiter; per-port
    // layout counts the physical pixels, including fanout from grouping.
    std::array<LinearRgb16,1000> linear{};
    std::array<DutyRgb8,1000> output{};
    const std::array stops{PaletteStop{0,{65535,20000,0}},PaletteStop{65535,{0,30000,65535}}};
    auto palette=Palette::create(stops);
    unsigned pixels=0;
    for(std::uint32_t n:{1U,30U,150U,300U,1000U}) {
        auto mapping=StripMapping::create(Geometry::strip,n,0,n,n==1?1U:3U,true,false);
        auto effect=PreparedBasicEffect::prepare("candidate-gradient",1,*mapping.get(),*palette.get());
        if(!effect.ok() || effect.get()->render(std::span(linear).first(n))!=Status::ok) return 14;
        for(std::size_t i=0;i<n;++i) output[i]={quantize_linear(linear[i].r),quantize_linear(linear[i].g),quantize_linear(linear[i].b)};
        const auto old=output;
        std::array models{PortBudget{n==1?n:n/2,100,1000,2000,3000,n*700},
            PortBudget{n-n/2,200,3000,2000,1000,n*800}};
        const auto active=std::span(models).first(n==1?1U:2U);
        auto r=Governor::limit(std::span(output).first(n),active,{100,n*900+100});
        if(!r.ok() || !r.get()->after.within_limits) return 15;
        for(std::size_t i=0;i<n;++i) {
            if(output[i].r>old[i].r || output[i].g>old[i].g || output[i].b>old[i].b) return 16;
            ++pixels;
        }
        std::size_t offset=0;
        std::uint64_t rounded=100;
        for(std::size_t i=0;i<active.size();++i) {
            const auto expected=oracle(std::span<const DutyRgb8>(output).subspan(offset,active[i].pixels),active[i]);
            if(r.get()->after.port_uA[i]!=expected || expected>active[i].limit_uA) return 17;
            rounded+=expected; offset+=active[i].pixels;
        }
        if(r.get()->after.total_uA>rounded || r.get()->after.total_uA+active.size()-1<rounded ||
            r.get()->after.total_uA>n*900+100 || (n<1000 && output[n]!=old[n])) return 18;
    }
    // Extreme coefficients exercise widened sums and cap ratio without overflow.
    std::array<DutyRgb8,1> wide{{{255,255,255}}};
    const std::array huge{PortBudget{1,1,UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX}};
    auto big=Governor::limit(wide,huge,{1,UINT32_MAX});
    if(!big.ok() || big.get()->before.total_uA!=3ULL*UINT32_MAX+2 || !big.get()->after.within_limits) return 19;
    // Host-only ~51 MB fixture: exercise the checked idle-numerator overflow
    // with a valid span, not fabricated pointers or an ESP32 resource claim.
    constexpr auto overflow_count=static_cast<std::uint32_t>(UINT64_MAX/(std::uint64_t{UINT32_MAX}*255U)+1U);
    std::vector<DutyRgb8> oversized(overflow_count);
    const std::array overflow_model{PortBudget{overflow_count,UINT32_MAX,1,1,1,UINT32_MAX}};
    if(PowerGovernor<overflow_count,1>::estimate(oversized,overflow_model,{0,UINT32_MAX}).status()!=Status::resource_limit) return 20;
    std::printf("power governor: %u code/cap combinations, %u effect pixels, 19 further assertion groups PASS\n",cases,pixels);
}
