#include "luma/effects/basic_effects.hpp"
#include "luma/contracts/preset_catalog.hpp"
#include <chrono>
#include <cstdio>
#include <string_view>

using namespace luma::contracts;
using namespace luma::domain;
using namespace luma::effects;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Independent physical-to-logical oracle. Deliberately not the run iterator.
constexpr std::uint32_t reference_index(std::uint32_t offset,std::uint32_t count,
        std::uint32_t group,bool reverse,bool mirror) noexcept {
    const auto groups=(std::uint64_t{count}+group-1U)/group;
    auto index=std::uint64_t{offset}/group;
    if (reverse) index=groups-1U-index;
    if (mirror && index>groups-1U-index) index=groups-1U-index;
    return static_cast<std::uint32_t>(index);
}
constexpr std::uint32_t reference_count(std::uint32_t count,std::uint32_t group,bool mirror) noexcept {
    const auto groups=(std::uint64_t{count}+group-1U)/group;
    return static_cast<std::uint32_t>(mirror?(groups+1U)/2U:groups);
}
constexpr Rgb8 primary{14,93,213},secondary{244,33,7};
constexpr std::array<PalettePoint,4> stops{{{0,{2,255,11}},{17,{255,1,99}},{32769,{2,10,250}},{65535,{123,45,6}}}};
constexpr std::array<PaletteStop,4> linear_stops{{{0,decode_srgb(stops[0].color)},
    {17,decode_srgb(stops[1].color)},{32769,decode_srgb(stops[2].color)},{65535,decode_srgb(stops[3].color)}}};
constexpr auto palette=Palette::create(linear_stops);
static_assert(palette.ok());
constexpr std::array<std::uint64_t,7> times{0,99999,100000,100001,123456789,429496729600123ULL,UINT64_MAX};

LinearRgb16 reference_pixel(EffectId id,std::uint32_t index,std::uint32_t count,std::uint64_t elapsed) noexcept {
    if(id==EffectId::gradient) {
        const auto position=count==1?std::uint16_t{0}:static_cast<std::uint16_t>(
            (std::uint64_t{index}*65535U+(count-1U)/2U)/(count-1U));
        return palette.get()->sample(position);
    }
    const auto tick=elapsed/100000U;
    const auto rem=elapsed%100000U;
    const auto blend=static_cast<std::uint16_t>((rem*65535U)/100000U);
    const auto w=mix_channel(noise_weight(42,index,tick),noise_weight(42,index,tick+1U),blend);
    return mix(decode_srgb(primary),decode_srgb(secondary),w);
}
EffectSelection selection(EffectId id) noexcept {
    EffectSelection s{};s.id=id;
    if(id==EffectId::gradient) s.palette={4,stops};
    else {s.end_color=secondary;s.period_ms=100;s.seed=42;}
    return s;
}
std::uint64_t append(std::uint64_t hash,LinearRgb16 c) noexcept {
    return (hash*1099511628211ULL)^((std::uint64_t{c.r}<<32)|(std::uint64_t{c.g}<<16)|c.b);
}
#ifndef LUMA_BASELINE
// The admitted maximum is exercised without allocating/iterating billions of LEDs.
constexpr bool wide_runs() noexcept {
    auto m=StripMapping::create(Geometry::strip,UINT32_MAX,0,UINT32_MAX,UINT32_MAX-1U,true,false);
    if(!m.ok()) return false;
    unsigned visits=0;bool exact=true;
    m.get()->for_each_run([&](std::uint32_t offset,std::uint32_t length,std::uint32_t index) noexcept {
        if(visits==0) exact=exact && offset==0 && length==UINT32_MAX-1U && index==1;
        else if(visits==1) exact=exact && offset==UINT32_MAX-1U && length==1 && index==0;
        else exact=false;
        ++visits;
    });
    return exact && visits==2;
}
#ifndef LUMA_MUTATION
static_assert(wide_runs());
#endif
#endif

int test() {
    std::uint64_t pixels=0,hash=0,groups_checked=0;
    for(std::uint32_t n=1;n<=64;++n) for(std::uint32_t group=1;group<=n;++group)
        for(unsigned flags=0;flags<4;++flags) {
            const bool reverse=(flags&1U)!=0,mirror=(flags&2U)!=0;
            const auto m=StripMapping::create(Geometry::strip,n+7U,7,n,group,reverse,mirror);
            CHECK(m.ok(),1);
            const auto& map=*m.get();
            const auto logical=reference_count(n,group,mirror);
            CHECK(map.logical_count()==logical,2);
#ifndef LUMA_BASELINE
            std::uint32_t offset=0;bool good=true;
            map.for_each_run([&](std::uint32_t start,std::uint32_t length,std::uint32_t index) noexcept {
                if(start!=offset || offset>=n || length==0 || length>n-offset || length!=(group<n-offset?group:n-offset)) {good=false;return;}
                for(std::uint32_t k=0;k<length;++k) {
                    const auto scalar=map.logical_at(7U+offset+k);
                    if(index!=reference_index(offset+k,n,group,reverse,mirror) || !scalar.ok() || *scalar.get()!=index) good=false;
                }
                offset+=length;++groups_checked;
            });
            CHECK(good && offset==n,3);
#endif
            for(auto id:{EffectId::gradient,EffectId::noise}) {
                const auto effect=PreparedBasicEffect::prepare_selection(selection(id),map,primary);
                CHECK(effect.ok(),4);
                for(auto elapsed:times) {
                    std::size_t next=0;bool exact=true;
                    const auto status=effect.get()->render_each(n,[&](std::size_t i,LinearRgb16 c) noexcept {
                        if(i!=next || i>=n) {exact=false;return;}
                        const auto index=reference_index(static_cast<std::uint32_t>(i),n,group,reverse,mirror);
                        if(c!=reference_pixel(id,index,logical,elapsed)) exact=false;
                        hash=append(hash,c);++next;
                    },elapsed);
                    CHECK(status==ok && exact && next==n,5);
                    pixels+=next;
                }
                unsigned called=0;
                CHECK(effect.get()->render_each(n+1U,[&](std::size_t,LinearRgb16) noexcept {++called;})==Status::invalid && called==0,6);
            }
        }
#ifndef LUMA_BASELINE
    CHECK(wide_runs(),14);
#endif
    // Actual catalog/LP codec path into the same prepared whole-scene renderer.
    ScenePreset scene{231,primary,selection(EffectId::gradient)};
    scene.effect.layout={Geometry::strip,2,{{{3,117,7,true,true},{141,159,8,true,false}}}};
    scene.effect.second_style=SegmentStyle{EffectId::noise,1,primary,secondary,42,100,{}};
    using Cat=PresetCatalog<3>;
    auto catalog=Cat::empty();const auto encoded=ScenePresetCodec::encode(scene,300);CHECK(encoded.ok(),7);
    auto id=Cat::create(catalog,*encoded.get(),300);CHECK(id.ok() && *id.get()==1,8);
    auto owned=Cat::lookup_encoded(catalog,1,300);CHECK(owned.ok(),9);
    auto decoded=ScenePresetCodec::decode(*owned.get(),300);CHECK(decoded.ok() && *decoded.get()==scene,10);
    auto prepared=PreparedBasicEffect::prepare_scene(decoded.get()->effect,300,decoded.get()->color);CHECK(prepared.ok(),11);
    for(auto elapsed:times) {
        std::size_t next=0;bool exact=true;
        CHECK(prepared.get()->render_scene(300,[&](std::size_t i,LinearRgb16 c) noexcept {
            if(i!=next || i>=300) {exact=false;return;}
            LinearRgb16 expected{};
            if(i>=3 && i<120) expected=reference_pixel(EffectId::gradient,reference_index(static_cast<std::uint32_t>(i)-3U,117,7,true,true),reference_count(117,7,true),elapsed);
            if(i>=141) expected=reference_pixel(EffectId::noise,reference_index(static_cast<std::uint32_t>(i)-141U,159,8,true,false),reference_count(159,8,false),elapsed);
            if(c!=expected) exact=false;
            hash=append(hash,c);++next;
        },elapsed)==ok && exact && next==300,12);
        pixels+=next;
    }
    unsigned called=0;
    CHECK(prepared.get()->render_scene(299,[&](std::size_t,LinearRgb16) noexcept {++called;})==Status::invalid && called==0,13);
    std::printf("grouped renderer: %llu pixels, %llu runs, hash=%016llx, mapping=%zu prepared=%zu\n",
        static_cast<unsigned long long>(pixels),static_cast<unsigned long long>(groups_checked),
        static_cast<unsigned long long>(hash),sizeof(StripMapping),sizeof(PreparedBasicEffect));
    return 0;
}

// Host-only relative microbenchmark, same TU/flags/sink for baseline and new.
int bench() {
    constexpr unsigned frames=4000;
    for(auto id:{EffectId::gradient,EffectId::noise}) for(auto group:{1U,4U,8U,32U,300U}) {
        auto map=StripMapping::create(Geometry::strip,300,0,300,group,true,false);CHECK(map.ok(),20);
        auto effect=PreparedBasicEffect::prepare_selection(selection(id),*map.get(),primary);CHECK(effect.ok(),21);
        std::uint64_t hash=0;
        const auto begin=std::chrono::steady_clock::now();
        for(unsigned i=0;i<frames;++i) {
            const auto result=effect.get()->render_each(300,[&](std::size_t index,LinearRgb16 c) noexcept {
                hash=append(hash,c)^index;
            },std::uint64_t{i}*16667U);
            CHECK(result==ok,22);
        }
        const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-begin).count();
        std::printf("%s group=%u ns/frame=%lld hash=%016llx\n",id==EffectId::gradient?"gradient":"noise",group,
            static_cast<long long>(ns/frames),static_cast<unsigned long long>(hash));
    }
    return 0;
}
int main(int argc,char** argv) {return argc==2 && std::string_view(argv[1])=="--benchmark"?bench():test();}
