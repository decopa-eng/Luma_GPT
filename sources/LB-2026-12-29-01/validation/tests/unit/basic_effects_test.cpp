#include "luma/effects/basic_effects.hpp"
#include <cmath>
#include <cstdio>

using namespace luma::contracts;
using namespace luma::domain;
using namespace luma::effects;

int main() {
    std::array stops{PaletteStop{0,{0,65535,0}},PaletteStop{10000,{65535,0,12345}},
        PaletteStop{32768,{12345,23456,65535}},PaletteStop{65535,{65535,65535,0}}};
    auto p=Palette::create(stops);
    if(!p.ok()) return 1;
    for (unsigned pos=0;pos<=65535;++pos) {
        std::size_t hi=1;
        while(pos>stops[hi].position) ++hi;
        const auto& a=stops[hi-1]; const auto& b=stops[hi];
        const auto oracle=[&](std::uint16_t x,std::uint16_t y) {
            return static_cast<std::uint16_t>(std::lround((static_cast<double>(x)*(b.position-pos)+
                static_cast<double>(y)*(pos-a.position))/(b.position-a.position)));
        };
        if(p.get()->sample(static_cast<std::uint16_t>(pos))!=LinearRgb16{
                oracle(a.color.r,b.color.r),oracle(a.color.g,b.color.g),oracle(a.color.b,b.color.b)}) return 2;
    }
    auto bad=stops; bad[1].position=0;
    if(Palette::create(bad).status()!=Status::invalid) return 3;
    bad=stops; bad[1].position=40000;
    if(Palette::create(bad).status()!=Status::invalid) return 4;
    bad=stops; bad[3].position=65534;
    if(Palette::create(bad).status()!=Status::invalid || Palette::create({}).status()!=Status::invalid ||
        Palette::create(std::span<const PaletteStop>(stops).first(1)).status()!=Status::invalid) return 5;
    std::array<PaletteStop,9> big{};
    if(Palette::create(big).status()!=Status::invalid) return 6;
    stops[0].color={1,2,3};
    if(p.get()->sample(0)!=LinearRgb16{0,65535,0}) return 7;
    const std::array ramp{PaletteStop{0,{0,65535,0}},PaletteStop{65535,{65535,0,65535}}};
    auto gradient=Palette::create(ramp);
    if(!gradient.ok()) return 8;
    std::array<LinearRgb16,1000> frame{};
    unsigned positions=0;
    for(std::uint32_t n:{1U,30U,150U,300U,1000U}) {
        for(bool reverse:{false,true}) for(bool mirror:{false,true}) {
            const auto g=n==1?1U:3U;
            auto mapping=StripMapping::create(Geometry::strip,n+5,5,n,g,reverse,mirror);
            if(!mapping.ok()) return 9;
            auto prepared=PreparedBasicEffect::prepare("candidate-gradient",1,*mapping.get(),*gradient.get());
            if(!prepared.ok()) return 10;
            auto pixels=std::span<LinearRgb16>(frame).first(n);
            frame.fill({17,18,19});
            if(prepared.get()->render(pixels)!=Status::ok) return 11;
            const auto groups=(n+g-1)/g; const auto count=mirror?(groups+1)/2:groups;
            for(std::uint32_t i=0;i<n;++i) {
                auto index=i/g;
                if(reverse) index=groups-1-index;
                if(mirror && index>groups-1-index) index=groups-1-index;
                const auto w=static_cast<std::uint16_t>(count==1?0:std::lround(65535.0*index/(count-1)));
                if(frame[i]!=LinearRgb16{w,static_cast<std::uint16_t>(65535U-w),w}) return 12;
                ++positions;
            }
            if(n<frame.size() && frame[n]!=LinearRgb16{17,18,19}) return 13;
            const auto previous=frame;
            if(prepared.get()->render(pixels.first(n-1))!=Status::invalid || frame!=previous) return 14;
            if(prepared.get()->render(pixels)!=Status::ok || frame!=previous) return 15;
            auto solid=PreparedBasicEffect::prepare("candidate-solid",1,*mapping.get(),LinearRgb16{5,6,7});
            if(!solid.ok() || solid.get()->render(pixels)!=Status::ok) return 16;
            for(auto c:pixels) if(c!=LinearRgb16{5,6,7}) return 17;
            if(PreparedBasicEffect::prepare("candidate-solid",1,*mapping.get(),*gradient.get()).status()!=Status::invalid ||
                PreparedBasicEffect::prepare("candidate-gradient",1,*mapping.get(),LinearRgb16{}).status()!=Status::invalid ||
                PreparedBasicEffect::prepare("missing",1,*mapping.get(),LinearRgb16{}).status()!=Status::unsupported ||
                PreparedBasicEffect::prepare("candidate-solid",2,*mapping.get(),LinearRgb16{}).status()!=Status::unsupported) return 18;
        }
    }
    const std::array flat{PaletteStop{0,{32768,65535,123}},PaletteStop{65535,{32768,65535,123}}};
    auto same=Palette::create(flat);
    if(!same.ok() || same.get()->sample(32123)!=flat[0].color) return 19;
    // Independently fixed 3-pixel golden, including exact endpoint behavior.
    auto map=StripMapping::create(Geometry::strip,3,0,3,1,false,false);
    auto three=PreparedBasicEffect::prepare("candidate-gradient",1,*map.get(),*gradient.get());
    std::array<LinearRgb16,3> golden{};
    if(!three.ok() || three.get()->render(golden)!=Status::ok || golden!=std::array<LinearRgb16,3>{{
        {0,65535,0},{32768,32767,32768},{65535,0,65535}}}) return 20;
    if(BasicRegistry::entries().size()!=4 || BasicRegistry::find("candidate-solid")->algorithm!=1) return 21;
    std::printf("basic effects: 65536 palette positions, %u gradient and %u solid pixels, golden PASS\n",positions,positions);
}
