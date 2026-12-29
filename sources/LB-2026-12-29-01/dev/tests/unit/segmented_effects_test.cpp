#include "luma/effects/basic_effects.hpp"
#include <cstdio>
using namespace luma::contracts;
using namespace luma::domain;
using namespace luma::effects;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
int main() {
    SegmentLayout l{};
    CHECK(validate_layout(l,300)==ok && validate_layout(l,0)==Status::invalid,1);
    l.geometry=Geometry::matrix;CHECK(validate_layout(l,300)==Status::unsupported,2);
    l={};l.size=3;CHECK(validate_layout(l,300)==Status::invalid,3);
    l={};l.ranges[1]={0,1,1,false,false};CHECK(validate_layout(l,300)==Status::invalid,4);
    l={};l.size=1;l.ranges[0]={UINT32_MAX-1,2,1,false,false};CHECK(validate_layout(l,UINT32_MAX)==Status::invalid,5);
    l.ranges[0].count=1;CHECK(validate_layout(l,UINT32_MAX)==ok && validate_layout(l,300)==Status::invalid,6);
    // Exhaustive two-range order/overlap/capacity oracle on a small strip.
    unsigned layouts=0;
    for(std::uint32_t a=0;a<=8;++a) for(std::uint32_t n=0;n<=9;++n)
        for(std::uint32_t b=0;b<=8;++b) for(std::uint32_t m=0;m<=9;++m) {
            SegmentLayout test{Geometry::strip,2,{{{a,n,1,false,false},{b,m,1,false,false}}}};
            const bool valid=n>0 && m>0 && a+n<=8 && b+m<=8 && b>=a+n;
            CHECK(validate_layout(test,8)==(valid?ok:Status::invalid),7);++layouts;
        }
    l={};l.size=1;l.ranges[0]={0,3,0,false,false};CHECK(validate_layout(l,3)==Status::invalid,8);
    l.ranges[0].group=4;CHECK(validate_layout(l,3)==Status::invalid,9);
    EffectSelection select{EffectId::gradient,1,{}};
    select.palette={3,{{{0,{255,0,0}},{32768,{0,255,0}},{65535,{0,0,255}},{}}}};
    CHECK(validate_effect(select)==ok,10);
    auto bad=select;bad.palette.size=5;CHECK(validate_effect(bad)==Status::invalid,11);
    bad=select;bad.palette.stops[1].position=0;CHECK(validate_effect(bad)==Status::invalid,12);
    bad=select;bad.palette.stops[3].color={1,0,0};CHECK(validate_effect(bad)==Status::invalid,13);
    bad=select;bad.id=EffectId::solid;CHECK(validate_effect(bad)==Status::invalid,14);
    bad=select;bad.end_color={1,0,0};CHECK(validate_effect(bad)==Status::invalid,15);
    bad=select;bad.palette.stops[2].position=65534;CHECK(validate_effect(bad)==Status::invalid,16);
    // Independent exact interpolation oracle for three primary-color stops.
    const auto oracle=[](std::uint16_t p) noexcept -> LinearRgb16 {
        const auto lerp=[](std::uint32_t w,std::uint32_t d) noexcept {
            return static_cast<std::uint16_t>((std::uint64_t{w}*65535U+d/2U)/d);
        };
        if(p<=32768) return {lerp(32768U-p,32768),lerp(p,32768),0};
        return {0,lerp(65535U-p,32767),lerp(std::uint32_t{p}-32768U,32767)};
    };
    std::array<LinearRgb16,300> pixels{};std::array<unsigned,300> writes{};
    const auto sink=[&](std::size_t i,LinearRgb16 c) noexcept {pixels[i]=c;++writes[i];};
    unsigned observed=0;
    for(bool reverse:{false,true}) for(bool mirror:{false,true}) {
        select.layout={Geometry::strip,2,{{{5,91,3,reverse,mirror},{120,177,4,!reverse,mirror}}}};
        auto effect=PreparedBasicEffect::prepare_scene(select,300,{17,18,19});CHECK(effect.ok(),17);
        auto saved=select;select.palette.stops[1].color={255,255,255}; // preparation owns value
        pixels.fill({1,2,3});writes.fill(0);
        CHECK(effect.get()->render_scene(299,sink)==Status::invalid && writes[0]==0 && writes[299]==0,18);
        CHECK(effect.get()->render_scene(300,sink)==ok,19);
        for(std::uint32_t i=0;i<300;++i) {
            LinearRgb16 expected{};
            for(const auto& r:saved.layout.ranges) if(i>=r.start && i-r.start<r.count) {
                const auto groups=(r.count+r.group-1)/r.group;
                auto index=(i-r.start)/r.group;if(r.reverse) index=groups-1-index;
                if(r.mirror && index>groups-1-index) index=groups-1-index;
                const auto count=r.mirror?(groups+1)/2:groups;
                const auto pos=static_cast<std::uint16_t>(count==1?0:(std::uint64_t{index}*65535U+(count-1)/2)/(count-1));
                expected=oracle(pos);
            }
            CHECK(pixels[i]==expected && writes[i]==1,20);++observed;
        }
        select=saved;
    }
    select.layout.ranges[1].start=90;CHECK(PreparedBasicEffect::prepare_scene(select,300,{}).status()==Status::invalid,21);
    select.layout={};auto all=PreparedBasicEffect::prepare_scene(select,3,{});CHECK(all.ok(),22);
    writes.fill(0);CHECK(all.get()->render_scene(3,sink)==ok && pixels[0]==oracle(0) && pixels[1]==oracle(32768) && pixels[2]==oracle(65535),23);
    auto map=StripMapping::create(Geometry::strip,3,0,3,1,false,false);
    auto local=PreparedBasicEffect::prepare_selection(select,*map.get(),{});
    CHECK(local.ok() && local.get()->render_scene(3,sink)==Status::invalid,24);
    // One shared animation input with independent segment-local coordinates.
    EffectSelection noise{EffectId::noise,1,{0,0,255},100,7};
    noise.layout={Geometry::strip,2,{{{0,3,1,false,false},{5,3,1,true,false}}}};
    auto animated=PreparedBasicEffect::prepare_scene(noise,8,{255,0,0});CHECK(animated.ok(),25);
    CHECK(animated.get()->render_scene(8,sink,UINT64_MAX)==ok && pixels[0]==pixels[7] && pixels[1]==pixels[6] && pixels[2]==pixels[5] && pixels[3]==LinearRgb16{} && pixels[4]==LinearRgb16{},26);
    // Invalid original selection cannot be laundered through compact input.
    auto invalid=noise;invalid.layout.size=3;
    CHECK(PreparedBasicEffect::prepare("candidate-noise",1,*map.get(),AnimatedInput{invalid,{}}).status()==Status::invalid,27);
    std::printf("segment/palette: %u layout cases, %u mapped golden pixels, 27 groups PASS\n",layouts,observed);
}
