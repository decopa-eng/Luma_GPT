#include "luma/effects/basic_effects.hpp"
#include <cstdio>
#include <limits>
using namespace luma::contracts;
using namespace luma::domain;
using namespace luma::effects;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
// Widened independent oracle: explicitly mask after multiplication.
constexpr std::uint16_t oracle_hash(std::uint32_t seed,std::uint32_t i,std::uint64_t k) noexcept {
    constexpr std::uint64_t mask=0xffffffffULL;
    auto x=(seed ^ (std::uint64_t{i}*0x9e3779b9ULL) ^ ((k&mask)*0x85ebca6bULL) ^ ((k>>32)*0xc2b2ae35ULL))&mask;
    x=((x^(x>>16))*0x7feb352dULL)&mask;x=((x^(x>>15))*0x846ca68bULL)&mask;
    return static_cast<std::uint16_t>((x^(x>>16))>>16);
}
constexpr std::uint16_t oracle_noise(std::uint32_t seed,std::uint32_t i,std::uint64_t t,std::uint64_t p) noexcept {
    const auto k=t/p;const auto f=(t%p)*65535U/p;
    return static_cast<std::uint16_t>((std::uint64_t{oracle_hash(seed,i,k)}*(65535U-f)+std::uint64_t{oracle_hash(seed,i,k+1)}*f+32767U)/65535U);
}
int main() {
    constexpr EffectSelection pulse{EffectId::pulse,1,{0,0,255},100,0}, noise{EffectId::noise,1,{0,0,255},100,7};
    for (unsigned ms=0;ms<=65535;++ms) {
        const auto period=static_cast<std::uint16_t>(ms);
        const auto expect=ms>=100 && ms<=60000?ok:Status::invalid;
        CHECK(validate_effect({EffectId::pulse,1,{},period,0})==expect && validate_effect({EffectId::noise,1,{},period,0})==expect,1);
        CHECK(validate_effect({EffectId::solid,1,{},period,0})==(ms==0?ok:Status::invalid) && validate_effect({EffectId::gradient,1,{},period,0})==(ms==0?ok:Status::invalid),2);
    }
    CHECK(validate_effect({EffectId::noise,1,{},100,2147483647U})==ok && validate_effect({EffectId::noise,1,{},100,2147483648U})==Status::invalid && validate_effect({EffectId::pulse,1,{},100,1})==Status::invalid && validate_effect({EffectId::gradient,1,{},0,1})==Status::invalid,3);
    constexpr auto map=StripMapping::create(Geometry::strip,3,0,3,1,false,false);
    auto p=PreparedBasicEffect::prepare_selection(pulse,*map.get(),{255,0,0});
    auto n=PreparedBasicEffect::prepare_selection(noise,*map.get(),{255,0,0});
    CHECK(p.ok() && n.ok() && BasicRegistry::entries().size()==4,4);
    CHECK(PreparedBasicEffect::prepare("candidate-pulse",1,*map.get(),AnimatedInput{noise,{}}).status()==Status::invalid && PreparedBasicEffect::prepare("candidate-noise",1,*map.get(),LinearRgb16{}).status()==Status::invalid,5);
    constexpr std::array values{Value{"period-ms",100},Value{"seed",2147483647}};
    CHECK(BasicRegistry::validate("candidate-noise",1,Geometry::strip,3,0,3,values).ok() && BasicRegistry::validate("candidate-pulse",1,Geometry::strip,3,0,3,values).status()==Status::invalid,6);
    std::array<LinearRgb16,3> frame{};
    const auto sink=[&](std::size_t i,LinearRgb16 c) noexcept {frame[i]=c;};
    constexpr std::array<std::uint64_t,6> ts{0,25000,50000,75000,100000,125000};
    constexpr std::array<std::uint16_t,6> weights{0,32767,65535,32767,0,32767};
    for (std::size_t j=0;j<ts.size();++j) {
        CHECK(p.get()->render_each(3,sink,ts[j])==ok,7);
        for(auto c:frame) CHECK((c==LinearRgb16{static_cast<std::uint16_t>(65535U-weights[j]),0,weights[j]}),8);
    }
    constexpr auto max=std::numeric_limits<std::uint64_t>::max();
    constexpr std::array<std::uint64_t,6> nt{0,25000,50000,100000,429496729600000ULL,max};
    constexpr std::array<std::array<std::uint16_t,3>,6> golden{{{38027,42773,3015},{33516,43738,10635},{29004,44704,18255},{19981,46635,33496},{2465,42433,29642},{22170,15443,21375}}};
    for(std::size_t j=0;j<nt.size();++j) {
        CHECK(n.get()->render_each(3,sink,nt[j])==ok,9);
        for(std::size_t i=0;i<3;++i) CHECK((frame[i]==LinearRgb16{static_cast<std::uint16_t>(65535U-golden[j][i]),0,golden[j][i]}),10);
    }
    const auto last=frame;CHECK(n.get()->render_each(2,sink,max)==Status::invalid && frame==last,11);
    // Mapping semantics and irregular/backward pure render calls, including
    // maximum timestamps. Same elapsed time always yields the same result.
    std::array<LinearRgb16,300> pixels{};
    std::uint64_t checked=0;
    for(bool mirror:{false,true}) for(bool reverse:{false,true}) {
        auto m=StripMapping::create(Geometry::strip,310,5,300,3,reverse,mirror);
        auto effect=PreparedBasicEffect::prepare_selection(noise,*m.get(),{255,0,0});
        CHECK(effect.ok(),12);
        for(std::uint64_t j=0;j<64;++j) {
            const auto time=j==63?max:((j*37U)%64U)*1234567890123ULL;
            CHECK(effect.get()->render_each(pixels.size(),[&](std::size_t i,LinearRgb16 c) noexcept {pixels[i]=c;},time)==ok,13);
            for(std::uint32_t i=0;i<300;++i) {
                auto idx=i/3U;if(reverse) idx=99U-idx;if(mirror && idx>99U-idx) idx=99U-idx;
                const auto w=oracle_noise(7,idx,time,100000);
                CHECK((pixels[i]==LinearRgb16{static_cast<std::uint16_t>(65535U-w),0,w}),14);++checked;
            }
        }
    }
    auto other=noise;other.seed=8;auto seeded=PreparedBasicEffect::prepare_selection(other,*map.get(),{255,0,0});
    CHECK(seeded.ok() && seeded.get()->render_each(3,sink,0)==ok && frame[0].b==oracle_noise(8,0,0,100000) && frame[0].b!=golden[0][0],15);
    std::printf("animation: 262144 period checks, 76800 mapped oracle pixels (%llu), 15 groups PASS\n",static_cast<unsigned long long>(checked));
}
