#include "qualification_core.hpp"
#include <cstdio>
using namespace luma::contracts;
namespace q=luma::app::qualification;
#define CHECK(x,n) do {if (!(x)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
int main() {
    constexpr auto targets=std::array{ReferenceTarget::esp32,ReferenceTarget::esp32c3};
    auto bytes=ScenePresetCodec::encode(q::reference_scene(),q::pixels);CHECK(bytes.ok(),1);
    auto a=q::run(targets[0],*bytes.get(),q::reference_elapsed_us),b=q::run(targets[1],*bytes.get(),q::reference_elapsed_us);
    CHECK(a.ok() && b.ok() && *a.get()==*b.get(),2);
    std::printf("fixture checksum=%016llx current=%llu factor=%u\n",static_cast<unsigned long long>(a.get()->checksum),static_cast<unsigned long long>(a.get()->estimated_uA),static_cast<unsigned>(a.get()->scale_unorm16));
    CHECK(*a.get()==q::reference_report,3);
    for(auto t:targets) {
        ScenePreset red{255,{255,0,0},{}};
        auto r=ScenePresetCodec::encode(red,300);CHECK(r.ok(),4);
        auto lit=q::run(t,*r.get(),0);CHECK(lit.ok(),5);
        std::uint64_t expected=14695981039346656037ULL;
        for(unsigned i=0;i<300;++i) for(unsigned byte:{36U,0U,0U}) expected=(expected^byte)*1099511628211ULL;
        CHECK(lit.get()->checksum==expected && lit.get()->estimated_uA==882059 && lit.get()->scale_unorm16==9447,6);
        auto broken=*bytes.get();broken[2]=99;CHECK(q::run(t,broken,0).status()==Status::unsupported,7);
        CHECK(q::run(t,std::span<const std::uint8_t>(*bytes.get()).first(3),0).status()==Status::invalid,8);
        broken=*bytes.get();broken[4]=0;CHECK(q::run(t,broken,0).status()==Status::invalid,9);
        auto end=q::run(t,*bytes.get(),UINT64_MAX);CHECK(end.ok(),10);
        auto repeat=q::run(t,*bytes.get(),q::reference_elapsed_us);CHECK(repeat.ok() && *repeat.get()==*a.get(),11);
    }
    CHECK(q::run(static_cast<ReferenceTarget>(99),*bytes.get(),0).status()==Status::invalid,12);
    std::puts("qualification core: both reference labels, exact limited red oracle, invalid inputs and deterministic frame PASS");
}
