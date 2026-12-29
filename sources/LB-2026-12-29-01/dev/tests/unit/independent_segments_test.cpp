#include "luma/effects/basic_effects.hpp"
#include <cstdio>
using namespace luma::contracts;
using namespace luma::domain;
using namespace luma::effects;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
constexpr SegmentStyle style(EffectId id,Rgb8 primary) noexcept {
    SegmentStyle s{};s.id=id;s.primary=primary;
    if(id!=EffectId::solid) s.end_color={0,0,255};
    if(id==EffectId::pulse || id==EffectId::noise) s.period_ms=100;
    if(id==EffectId::noise) s.seed=7;
    return s;
}
int main() {
    EffectSelection s{};s.second_style=style(EffectId::solid,{0,255,0});
    CHECK(validate_effect(s,8)==Status::invalid,1);
    s.layout={Geometry::strip,1,{{{0,3,1,false,false},{}}}};
    CHECK(validate_effect(s,8)==Status::invalid,2);
    s.layout={Geometry::strip,2,{{{0,3,1,false,false},{5,3,1,true,false}}}};
    CHECK(validate_effect(s,8)==ok && validate_effect(s,7)==Status::invalid,3);
    auto bad=s;bad.second_style->schema=2;CHECK(validate_effect(bad,8)==Status::unsupported,4);
    bad=s;bad.second_style->end_color={1,0,0};CHECK(validate_effect(bad,8)==Status::invalid,5);
    bad=s;bad.second_style->period_ms=100;CHECK(validate_effect(bad,8)==Status::invalid,6);
    bad=s;bad.second_style->seed=1;CHECK(validate_effect(bad,8)==Status::invalid,7);
    auto m=StripMapping::create(Geometry::strip,8,0,3,1,false,false);
    CHECK(PreparedBasicEffect::prepare_selection(s,*m.get(),{255,0,0}).status()==Status::invalid,8);
    auto prepared=PreparedBasicEffect::prepare_scene(s,8,{255,0,0});CHECK(prepared.ok(),9);
    std::array<LinearRgb16,8> out{};std::array<unsigned,8> writes{};
    auto sink=[&](std::size_t i,LinearRgb16 c) noexcept {out[i]=c;++writes[i];};
    s.second_style->primary={0,0,255};
    CHECK(prepared.get()->render_scene(8,sink)==ok,10);
    constexpr LinearRgb16 r{65535,0,0},g{0,65535,0},b{0,0,65535},z{};
    CHECK((out==std::array<LinearRgb16,8>{r,r,r,z,z,g,g,g}),11);
    for(auto n:writes) CHECK(n==1,12);
    // Literal palette endpoints and midpoint on the independently reversed range.
    s.second_style=style(EffectId::gradient,{});s.second_style->end_color={};
    s.second_style->palette={3,{{{0,{255,0,0}},{32768,{0,255,0}},{65535,{0,0,255}},{}}}};
    auto pal=PreparedBasicEffect::prepare_scene(s,8,{255,0,0});CHECK(pal.ok(),13);
    CHECK(pal.get()->render_scene(8,sink)==ok && (out==std::array<LinearRgb16,8>{r,r,r,z,z,b,g,r}),14);
    bad=s;bad.second_style->palette.stops[1].position=0;CHECK(PreparedBasicEffect::prepare_scene(bad,8,{}).status()==Status::invalid,15);
    // All pairs, against individually prepared segment inputs, at irregular and maximum times.
    unsigned pixels=0;
    for(unsigned a=1;a<=4;++a) for(unsigned c=1;c<=4;++c) {
        auto first=style(static_cast<EffectId>(a),{255,0,0});
        auto second=style(static_cast<EffectId>(c),{0,255,0});
        if(second.id==EffectId::pulse || second.id==EffectId::noise) second.period_ms=137;
        if(second.id==EffectId::noise) second.seed=19;
        EffectSelection e{first.id,first.schema,first.end_color,first.period_ms,first.seed,s.layout,first.palette,second};
        auto scene=PreparedBasicEffect::prepare_scene(e,8,first.primary);CHECK(scene.ok(),16);
        e.second_style.reset();auto f=PreparedBasicEffect::prepare_selection(e,*m.get(),first.primary);
        auto m2=StripMapping::create(Geometry::strip,8,5,3,1,true,false);
        EffectSelection local{second.id,second.schema,second.end_color,second.period_ms,second.seed,{},second.palette};
        auto q=PreparedBasicEffect::prepare_selection(local,*m2.get(),second.primary);CHECK(f.ok() && q.ok(),17);
        for(std::uint64_t t:std::array<std::uint64_t,5>{0,50000,137000,123456789,UINT64_MAX}) {
            std::array<LinearRgb16,8> expected{};writes.fill(0);
            CHECK(f.get()->render_each(3,[&](std::size_t i,LinearRgb16 v) noexcept {expected[i]=v;},t)==ok,18);
            CHECK(q.get()->render_each(3,[&](std::size_t i,LinearRgb16 v) noexcept {expected[5+i]=v;},t)==ok,19);
            CHECK(scene.get()->render_scene(8,sink,t)==ok && out==expected,20);
            for(auto n:writes) CHECK(n==1,21);
            pixels+=8;
        }
    }
    // Absent override is exactly shared legacy semantics.
    s.second_style.reset();auto legacy=PreparedBasicEffect::prepare_scene(s,8,{255,0,0});
    CHECK(legacy.ok() && legacy.get()->render_scene(8,sink)==ok && (out==std::array<LinearRgb16,8>{r,r,r,z,z,r,r,r}),22);
    std::printf("independent segments: 16 effect pairs, %u differential pixels, 22 groups; style=%zu selection=%zu prepared=%zu\n",pixels,sizeof(SegmentStyle),sizeof(EffectSelection),sizeof(PreparedBasicEffect));
}
