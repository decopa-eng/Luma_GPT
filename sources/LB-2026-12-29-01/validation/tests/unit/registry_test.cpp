#include "luma/effects/registry.hpp"
#include <cstdio>
#include <limits>

using namespace luma::contracts;
using namespace luma::effects;
// Synthetic IDs only; no production catalog or algorithms advertised.
inline constexpr std::array params{Parameter{"speed", "units", -10, 10, 0, 2},
    Parameter{"level", "units", 0, 255, 100, 1}};
inline constexpr std::array catalog{Descriptor{"fixture-a", "label-a", 1, 2, 2, 0, 0, params},
    Descriptor{"fixture-b", "label-b", 2, 1, 1, 16, 8, {}}};
using R = Registry<catalog>;
static_assert(valid_catalog(catalog));
static_assert(!valid_catalog(std::array{catalog[0], catalog[0]}));
static_assert(!in_range(Parameter{"x","units",0,10,0,0}, 0));
static_assert(in_range(Parameter{"x","units",INT32_MIN,INT32_MAX,0,1}, INT32_MAX));
// Cold host exporter: token grammar excludes quotes, backslashes and controls.
// The same constexpr descriptors drive validation and this metadata output.
static void emit_token(std::string_view s) {
    std::printf("\"%.*s\"", static_cast<int>(s.size()), s.data());
}
static void metadata() {
    std::printf("{\"fixture_only\":true,\"effects\":[");
    bool first = true;
    for (const auto& e : R::entries()) {
        if (!first) std::putchar(',');
        first = false;
        std::printf("{\"id\":"); emit_token(e.id);
        std::printf(",\"label_key\":"); emit_token(e.label_key);
        std::printf(",\"schema\":%u,\"algorithm\":%u,\"min_pixels\":%u,\"state_bytes\":%u,\"scratch_bytes\":%u,\"parameters\":[",
            e.schema,e.algorithm,e.min_pixels,e.state_bytes,e.scratch_bytes);
        bool first_param = true;
        for (const auto& p : e.parameters) {
            if (!first_param) std::putchar(',');
            first_param = false;
            std::printf("{\"id\":"); emit_token(p.id);
            std::printf(",\"unit\":"); emit_token(p.unit);
            std::printf(",\"min\":%d,\"max\":%d,\"default\":%d,\"step\":%d}",p.min,p.max,p.initial,p.step);
        }
        std::printf("]}");
    }
    std::puts("]}");
}
int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--metadata") { metadata(); return 0; }
    if (argc != 1) return 64;
    auto check = [](std::span<const Value> v, std::uint32_t schema = 1) {
        return R::validate("fixture-a",schema,Geometry::strip,300,0,300,v);
    };
    auto defaults = check({});
    if (!defaults.ok() || (*defaults.get())[0] != 0 || (*defaults.get())[1] != 100) return 1;
    for (int i=-20;i<=20;++i) {
        std::array v{Value{"speed",i}};
        auto r = check(v);
        if (r.ok() != (i>=-10 && i<=10 && i%2==0) || (r.ok() && (*r.get())[0]!=i)) return 2;
    }
    const std::array duplicate{Value{"speed",2},Value{"speed",4}};
    if (check(duplicate).status()!=Status::invalid) return 3;
    const std::array unknown{Value{"unknown",0}};
    if (check(unknown).status()!=Status::invalid || check({},2).status()!=Status::unsupported || R::find("missing")) return 4;
    const std::array high{Value{"level",std::numeric_limits<std::int64_t>::max()}};
    const std::array low{Value{"level",std::numeric_limits<std::int64_t>::min()}};
    if (check(high).status()!=Status::invalid || check(low).status()!=Status::invalid) return 5;
    for (unsigned g=0;g<256;++g) {
        auto r=R::validate("fixture-a",1,static_cast<Geometry>(g),300,0,300,{});
        if (r.status()!=(g==0?Status::ok:Status::unsupported)) return 6;
    }
    constexpr auto max=std::numeric_limits<std::uint32_t>::max();
    if (validate_segment(Geometry::strip,max,max-1,2)!=Status::invalid ||
        validate_segment(Geometry::strip,max,max-1,1)!=Status::ok ||
        validate_segment(Geometry::strip,300,0,0)!=Status::invalid ||
        R::validate("fixture-a",1,Geometry::strip,300,299,1,{}).status()!=Status::invalid) return 7;
    auto bad=catalog; bad[1].label_key=bad[0].label_key;
    if(valid_catalog(bad)) return 8;
    bad=catalog; bad[1].schema=0; if(valid_catalog(bad)) return 9;
    bad=catalog; bad[1].algorithm=0; if(valid_catalog(bad)) return 10;
    bad=catalog; bad[1].id="bad\"id"; if(valid_catalog(bad)) return 11;
    auto p=params; p[1].id=p[0].id; bad=catalog; bad[0].parameters=p;
    if(valid_catalog(bad)) return 12;
    p=params; p[0].initial=1; if(valid_catalog(bad)) return 13;
    p=params; p[0].step=0; if(valid_catalog(bad)) return 14;
    p=params; p[0].max=9; if(valid_catalog(bad)) return 15;
    const std::array ordered{Value{"level",255},Value{"speed",-10}};
    auto r=check(ordered); if(!r.ok() || (*r.get())[0]!=-10 || (*r.get())[1]!=255) return 16;
    std::puts("registry: 41 range cases, 256 geometry values, 14 further assertion groups PASS");
}
