#include "luma/domain/linear_color.hpp"
#include "luma/domain/strip_mapping.hpp"
#include <cmath>
#include <cstdio>
#include <limits>

using namespace luma::contracts;
using namespace luma::domain;
static_assert(sizeof(LinearRgb16) == 6);
int main() {
    for (unsigned i=0;i<256;++i) {
        const double s=static_cast<double>(i)/255.0;
        const auto exact=static_cast<std::uint16_t>(std::lround(65535.0*(s<=0.04045?s/12.92:std::pow((s+0.055)/1.055,2.4))));
        const auto code=static_cast<std::uint8_t>(i);
        if (decode_srgb({code,code,code})!=LinearRgb16{exact,exact,exact} ||
            (i!=0 && srgb_decode_lut[i]<=srgb_decode_lut[i-1])) return 1;
    }
    if (decode_srgb({255,0,128})!=LinearRgb16{65535,0,14146}) return 2;
    constexpr std::array<std::uint16_t,5> points{0,1,32768,65534,65535};
    for (unsigned i=0;i<=65535;++i) {
        const auto w=static_cast<std::uint16_t>(i);
        if (quantize_linear(w)!=static_cast<std::uint8_t>(std::lround(255.0*i/65535.0))) return 3;
        if (scale({65535,0,65535},w)!=LinearRgb16{w,0,w}) return 4;
        for (auto a:points) for(auto b:points) {
            const auto exact=static_cast<std::uint16_t>(std::lround(static_cast<double>(a)+(static_cast<double>(b)-a)*i/65535.0));
            if(mix_channel(a,b,w)!=exact) return 5;
        }
    }
    if(mix({0,65535,0},{65535,0,65535},32768)!=LinearRgb16{32768,32767,32768}) return 6;
    if(StripMapping::create(Geometry::matrix,10,0,10,1,false,false).status()!=Status::unsupported ||
       StripMapping::create(Geometry::strip,10,0,10,0,false,false).status()!=Status::invalid ||
       StripMapping::create(Geometry::strip,10,0,10,11,false,false).status()!=Status::invalid) return 7;
    unsigned cases=0;
    for(std::uint32_t n=1;n<=32;++n) for(std::uint32_t g=1;g<=n;++g) {
        // Independent group enumeration, not the production division formula.
        std::array<std::uint32_t,32> forward{};
        std::uint32_t groups=0;
        for(std::uint32_t p=0;p<n;) {
            for(std::uint32_t k=0;k<g && p<n;++k,++p) forward[p]=groups;
            ++groups;
        }
        for(bool reverse:{false,true}) for(bool mirror:{false,true}) {
            auto map=StripMapping::create(Geometry::strip,40,3,n,g,reverse,mirror);
            if(!map.ok() || map.get()->logical_count()!=(mirror?(groups+1)/2:groups)) return 8;
            std::array<bool,32> seen{};
            for(std::uint32_t p=0;p<n;++p) {
                auto index=forward[p];
                if(reverse) index=groups-1-index;
                if(mirror) {const auto reflected=groups-1-index; if(reflected<index) index=reflected;}
                auto r=map.get()->logical_at(p+3);
                if(!r.ok() || *r.get()!=index || *r.get()>=map.get()->logical_count()) return 9;
                seen[*r.get()]=true;
                ++cases;
            }
            for(std::uint32_t p=0;p<map.get()->logical_count();++p) if(!seen[p]) return 10;
            if(map.get()->logical_at(2).status()!=Status::invalid || map.get()->logical_at(n+3).status()!=Status::invalid) return 11;
        }
    }
    constexpr auto max=std::numeric_limits<std::uint32_t>::max();
    auto wide=StripMapping::create(Geometry::strip,max,0,max,1,true,false);
    if(!wide.ok() || wide.get()->logical_count()!=max) return 12;
    auto edge=wide.get()->logical_at(max-1);
    if(!edge.ok() || *edge.get()!=0 || wide.get()->logical_at(max).status()!=Status::invalid) return 13;
    auto folded=StripMapping::create(Geometry::strip,max,0,max,1,false,true);
    if(!folded.ok() || folded.get()->logical_count()!=2147483648U) return 14;
    std::printf("color mapping: 256 sRGB, 65536 quantize/scale, 1638400 mix, %u mapping cases PASS\n",cases);
}
