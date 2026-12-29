#include "luma/lifecycle/retired_ready.hpp"
#include <cstdio>
using namespace luma::lifecycle;
constexpr auto ok=Status::ok;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}} while(false)
struct Backend {
    RetiredReadyFacts f{};
    OtaVerifiedImage image{};
    ManifestCodec::Bytes trusted{};
    OtaSelection verified_data{};
    ReleaseState retired_release{};
    OtaSelection retired_selection{};
    unsigned claims{},releases{},reads{},checks{},change_at{},late_at{},rewind_at{},fail_read_at{},late_read_at{};
    std::uint64_t now=10;
    bool held{},retired=true,data_ok=true,health_ok=true,deny=false;
    Status claim() noexcept {if(deny || held) return Status::busy;held=true;++claims;return ok;}
    void release() noexcept {held=false;++releases;}
    std::uint64_t now_us() const noexcept {return now;}
    Result<RetiredReadyFacts> observe_ready() noexcept {
        using R=Result<RetiredReadyFacts>;if(!held) return R::failure(Status::unauthorized);
        ++reads;if(reads==late_read_at) now+=100;
        if(reads==fail_read_at) return R::failure(Status::driver_fault);
        return R::success(RetiredReadyFacts{f});
    }
    void advance() noexcept {++checks;if(checks==change_at) ++f.policy_epoch;if(checks==late_at) now+=100;if(checks==rewind_at) --now;}
    Status verify_signature(const ManifestCodec::Bytes& raw,std::span<const std::uint8_t> s) noexcept {
        advance();return held && raw==trusted && s.size()==1 && s[0]==7?ok:Status::unauthorized;
    }
    Status verify_retirement(const RetiredReadyFacts& x,std::uint64_t left) noexcept {
        const bool match=x==f;advance();return held && left && match && retired && x.release==retired_release &&
            x.media.selected==retired_selection?ok:Status::conflict;
    }
    Result<OtaVerifiedImage> verify_running(const RetiredReadyFacts& x,std::uint32_t n,std::uint64_t left) noexcept {
        using R=Result<OtaVerifiedImage>;const bool match=x==f;advance();
        return held && left && match && n==image.bytes?R::success(OtaVerifiedImage{image}):R::failure(Status::conflict);
    }
    Status verify_current_data(const RetiredReadyFacts& x,std::uint64_t left) noexcept {
        const bool match=x==f;advance();return held && left && match && data_ok && x.media.selected==verified_data?ok:Status::conflict;
    }
    Status health_current(const RetiredReadyFacts& x,std::uint64_t left) noexcept {
        const bool match=x==f;advance();return held && left && match && health_ok?ok:Status::driver_fault;
    }
};
int main() {
    Backend b;auto& f=b.f;OtaManifest m{};m.image[0]=1;m.profile[0]=2;m.release=3;m.bytes=1559756;
    m.read_min=1;m.read_max=m.write_schema=2;m.security_version=4;m.rev_min=101;m.rev_max=199;m.target=OtaTarget::esp32c3;
    auto encoded=ManifestCodec::encode(m);CHECK(encoded.ok());b.trusted=*encoded.get();
    f.release={8,9,b.trusted};f.media.selected.binding={m.image,{},9,5,2,17};f.media.selected.binding.data[0]=3;
    f.media.selected.sequence=6;f.media.floor=floor_of(f.media.selected);f.media.running=m.image;f.media.state=ImageState::valid;
    f.running=f.boot={0x20000,0x1c0000,0};f.profile=m.profile;f.boot_epoch=1;f.policy_epoch=2;f.release_floor=3;
    f.flash_bytes=4194304;f.image_limit=m.bytes;f.security_floor=4;f.hardware_security_floor=4;f.revision=101;f.target=m.target;
    f.profile_qualified=f.maintenance=true;b.image={m.image,f.running,m.bytes,4,101,199,m.target};
    b.retired_release=f.release;b.retired_selection=b.verified_data=f.media.selected;
    const auto base=b;const auto expected=f.release;const auto selected=f.media.selected;const std::array<std::uint8_t,1> sig{7},bad_sig{8};
    auto run=[&]() noexcept {return RetiredReady::observe(b,expected,selected,sig,100);};
    auto clean=[&]() noexcept {return !b.held && b.claims==b.releases;};
    for(unsigned n=0;n<16;++n){auto r=run();CHECK(r.ok() && r.get()->release==expected && r.get()->selected==selected && r.get()->floor==f.media.floor && r.get()->running==f.running && r.get()->boot_epoch==1 && r.get()->policy_epoch==2 && clean());}
    CHECK(b.checks==80 && b.reads==96);
    b=base;CHECK(RetiredReady::observe(b,expected,selected,bad_sig,100).status()==Status::unauthorized && clean());
    b=base;CHECK(RetiredReady::observe(b,expected,selected,sig,0).status()==Status::invalid && b.claims==0);
    b=base;b.deny=true;CHECK(run().status()==Status::busy && b.claims==0);
    b=base;b.retired=false;CHECK(run().status()==Status::conflict && b.checks==2 && clean());
    b=base;++b.retired_release.sequence;CHECK(run().status()==Status::conflict && clean());
    b=base;++b.retired_selection.binding.next_id;CHECK(run().status()==Status::conflict && clean());
    b=base;b.data_ok=false;CHECK(run().status()==Status::conflict && b.checks==4 && clean());
    b=base;b.health_ok=false;CHECK(run().status()==Status::driver_fault && clean());
    for(unsigned phase=1;phase<=5;++phase){
        b=base;b.change_at=phase;CHECK(run().status()==Status::conflict && b.checks==phase && clean());
        b=base;b.late_at=phase;CHECK(run().status()==Status::timeout && b.checks==phase && clean());
        b=base;b.rewind_at=phase;CHECK(run().status()==Status::timeout && b.checks==phase && clean());
    }
    for(unsigned phase=1;phase<=6;++phase){b=base;b.fail_read_at=phase;CHECK(run().status()==Status::driver_fault && clean());}
    for(unsigned phase=1;phase<=6;++phase){b=base;b.late_read_at=phase;CHECK(run().status()==Status::timeout && clean());}
    for(std::size_t i=0;i<f.media.ticket.size();++i){b=base;f.media.ticket[i]=1;CHECK(run().status()==Status::conflict && b.checks==0 && clean());}
    b=base;f.media.state=ImageState::pending;CHECK(run().status()==Status::conflict && clean());
    b=base;f.media.floor.next_id--;CHECK(run().status()==Status::conflict && clean());
    b=base;f.media.selected.binding.data[0]++;CHECK(run().status()==Status::conflict && clean());
    b=base;++f.release.sequence;CHECK(run().status()==Status::conflict && clean());
    b=base;++f.release_floor;CHECK(run().status()==Status::conflict && clean());
    b=base;++f.security_floor;CHECK(run().status()==Status::conflict && clean());
    b=base;++f.hardware_security_floor;CHECK(run().status()==Status::conflict && clean());
    b=base;f.boot.slot=1;CHECK(run().status()==Status::conflict && clean());
    b=base;f.running.offset=f.boot.offset=UINT32_MAX;CHECK(run().status()==Status::invalid && clean());
    b=base;f.revision=100;CHECK(run().status()==Status::conflict && clean());
    b=base;f.image_limit--;CHECK(run().status()==Status::resource_limit && clean());
    b=base;f.maintenance=false;CHECK(run().status()==Status::busy && clean());
    b=base;f.profile_qualified=false;CHECK(run().status()==Status::unauthorized && clean());
    b=base;f.boot_epoch=0;CHECK(run().status()==Status::unauthorized && clean());
    b=base;f.policy_epoch=0;CHECK(run().status()==Status::unauthorized && clean());
    b=base;b.image.image[0]++;CHECK(run().status()==Status::conflict && clean());
    b=base;b.image.partition.slot=1;CHECK(run().status()==Status::conflict && clean());
    b=base;b.image.security_version++;CHECK(run().status()==Status::conflict && clean());
    b=base;b.image.rev_max++;CHECK(run().status()==Status::conflict && clean());
    b=base;b.image.target=OtaTarget::esp32;CHECK(run().status()==Status::conflict && clean());
    // Simulate fresh boot: no cached grant and no dependency on retired data.
    b=base;++f.boot_epoch;auto fresh=run();CHECK(fresh.ok() && fresh.get()->boot_epoch==2 && clean());
    b.retired=false;CHECK(run().status()==Status::conflict && clean());
    // Independent classic fixture, second slot; this is not a second OTA install.
    b=base;m.target=OtaTarget::esp32;m.rev_min=300;m.rev_max=399;
    auto classic=ManifestCodec::encode(m);CHECK(classic.ok());
    f.target=m.target;f.revision=301;f.running=f.boot={0x1e0000,0x1c0000,1};
    f.release.manifest=b.trusted=*classic.get();b.retired_release=f.release;
    b.image={m.image,f.running,m.bytes,4,300,399,m.target};
    auto classic_ready=RetiredReady::observe(b,f.release,selected,sig,100);
    CHECK(classic_ready.ok() && classic_ready.get()->running.slot==1 && clean());
    CHECK(run().status()==Status::conflict && clean()); // stale prior release
    std::printf("retired ready: 16 repeated observations + two fresh boot/target observations, 205 nonempty-ticket positions, 15 phase faults, 12 read faults; facts=%zu observation=%zu B\n",sizeof(RetiredReadyFacts),sizeof(RetiredReadyObservation));
}
