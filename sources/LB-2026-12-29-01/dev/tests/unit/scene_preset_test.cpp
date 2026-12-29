#include "luma/contracts/scene_preset.hpp"
#include <cstdio>
using namespace luma::contracts;
using Codec=ScenePresetCodec;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
constexpr auto ok=Status::ok;
constexpr std::uint32_t next(std::uint32_t& x) noexcept {x=x*1664525U+1013904223U;return x;}
int main() {
    constexpr ScenePreset simple{123,{1,2,3},{}};
    auto encoded=Codec::encode(simple,300);CHECK(encoded.ok(),1);
    Codec::Bytes golden{};golden[0]=0x4c;golden[1]=0x50;golden[2]=2;golden[3]=104;golden[4]=123;golden[5]=1;golden[6]=2;golden[7]=3;golden[8]=1;golden[9]=1;
    CHECK(*encoded.get()==golden,2);
    auto old=golden;old[2]=1;old[3]=68;
    auto migrated=Codec::decode(std::span<const std::uint8_t>(old).first(68),300);
    CHECK(migrated.ok() && *migrated.get()==simple,3);
    auto upgraded=Codec::encode(*migrated.get(),300);CHECK(upgraded.ok() && *upgraded.get()==golden,4);
    for(std::size_t n=0;n<golden.size();++n) CHECK(!Codec::decode(std::span<const std::uint8_t>(golden).first(n),300).ok(),5);
    std::array<std::uint8_t,105> trailing{};for(std::size_t i=0;i<104;++i) trailing[i]=golden[i];
    CHECK(Codec::decode(trailing,300).status()==Status::invalid,6);
    auto bad=golden;bad[2]=3;CHECK(Codec::decode(bad,300).status()==Status::unsupported,7);
    bad=golden;bad[3]=68;CHECK(Codec::decode(bad,300).status()==Status::invalid,8);
    bad=golden;bad[4]=0;CHECK(Codec::decode(bad,300).status()==Status::invalid && Codec::encode({0,{},{}},300).status()==Status::invalid,9);
    bad=golden;bad[68]=2;CHECK(Codec::decode(bad,300).status()==Status::invalid,10);
    bad=golden;bad[103]=1;CHECK(Codec::decode(bad,300).status()==Status::invalid,11);
    bad=golden;bad[54]=4;CHECK(Codec::decode(bad,300).status()==Status::invalid,12);
    bad=golden;bad[40]=1;CHECK(Codec::decode(bad,300).status()==Status::unsupported,13);
    bad=golden;bad[41]=3;CHECK(Codec::decode(bad,300).status()==Status::invalid,14);
    ScenePreset mixed{255,{255,0,0},{}};
    mixed.effect.layout={Geometry::strip,2,{{{0,1,1,false,false},{2,1,1,true,false}}}};
    mixed.effect.second_style=SegmentStyle{EffectId::noise,1,{0,255,0},{0,0,255},0x12345678,100,{}};
    auto m=Codec::encode(mixed,3);CHECK(m.ok(),15);
    const auto& mb=*m.get();CHECK(mb[68]==1 && mb[70]==255 && mb[72]==4 && mb[77]==100 && mb[79]==0x78 && mb[80]==0x56 && mb[81]==0x34 && mb[82]==0x12,16);
    bad=mb;bad[68]=2;CHECK(Codec::decode(bad,3).status()==Status::invalid,30);
    auto decoded=Codec::decode(mb,3);CHECK(decoded.ok() && *decoded.get()==mixed && !decoded.get()->patch().power && decoded.get()->patch().brightness==255,17);
    CHECK(Codec::decode(mb,2).status()==Status::invalid,18);
    bad=mb;bad[55]=0;CHECK(Codec::decode(bad,3).status()==Status::invalid,19);
    bad=mb;bad[82]=0xff;CHECK(Codec::decode(bad,3).status()==Status::invalid,20);
    bad=mb;bad[42]=0xff;bad[43]=0xff;bad[44]=0xff;bad[45]=0xff;CHECK(Codec::decode(bad,UINT32_MAX).status()==Status::invalid,21);
    // Staged import leaves old data unchanged on any rejection.
    auto active=simple;auto import=[&](std::span<const std::uint8_t> b) noexcept {auto p=Codec::decode(b,3);if(!p.ok()) return p.status();active=*p.get();return ok;};
    CHECK(import(bad)==Status::invalid && active==simple && import(mb)==ok && active==mixed,22);
    std::uint32_t rng=17;unsigned accepted=0;
    for(unsigned n=0;n<65536;++n) {
        auto candidate=mb;
        const auto pos=next(rng)%candidate.size();candidate[pos]=static_cast<std::uint8_t>(next(rng)>>24);
        auto p=Codec::decode(candidate,3);
        if(p.ok()) {auto round=Codec::encode(*p.get(),3);CHECK(round.ok() && *round.get()==candidate,23);++accepted;}
        auto valid=mixed;valid.brightness=static_cast<std::uint8_t>(1U+next(rng)%255U);valid.effect.second_style->seed=next(rng)&0x7fffffffU;valid.effect.second_style->period_ms=static_cast<std::uint16_t>(100U+next(rng)%59901U);
        auto v=Codec::encode(valid,3);CHECK(v.ok(),24);auto q=Codec::decode(*v.get(),3);CHECK(q.ok() && *q.get()==valid,25);
    }
    // All effect pairs including explicit palettes, at full-width coordinates.
    for(unsigned a=1;a<=4;++a) for(unsigned b=1;b<=4;++b) {
        ScenePreset v{1,{1,2,3},{}};v.effect.id=static_cast<EffectId>(a);
        v.effect.layout={Geometry::strip,2,{{{0,65536,1,true,false},{UINT32_MAX-2,2,1,false,true}}}};
        if(a==2) v.effect.palette={4,{{{0,{1,2,3}},{1,{4,5,6}},{65534,{7,8,9}},{65535,{10,11,12}}}}};
        if(a>=3) {v.effect.period_ms=60000;v.effect.end_color={1,2,3};}
        if(a==4) v.effect.seed=2147483647U;
        SegmentStyle t{};t.id=static_cast<EffectId>(b);t.primary={4,5,6};
        if(b==2) t.palette={2,{{{0,{255,0,0}},{65535,{0,255,0}},{},{}}}};
        if(b>=3) {t.period_ms=100;t.end_color={7,8,9};}
        if(b==4) t.seed=123456;
        v.effect.second_style=t;auto bytes=Codec::encode(v,UINT32_MAX);CHECK(bytes.ok(),26);
        auto decoded_v=Codec::decode(*bytes.get(),UINT32_MAX);CHECK(decoded_v.ok() && *decoded_v.get()==v,27);
        v.effect.second_style.reset();auto shared=Codec::encode(v,UINT32_MAX);CHECK(shared.ok(),28);
        auto legacy=*shared.get();legacy[2]=1;legacy[3]=68;
        auto canonical=Codec::canonicalize(std::span<const std::uint8_t>(legacy).first(68),UINT32_MAX);
        CHECK(canonical.ok() && *canonical.get()==*shared.get(),29);
    }
    std::printf("scene preset: 65536 single-byte fuzz + 65536 valid round trips, %u accepted mutations, 30 groups; preset=%zu bytes, encoded=%zu bytes\n",accepted,sizeof(ScenePreset),sizeof(Codec::Bytes));
}
