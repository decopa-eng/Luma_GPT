#include "unbound_install_fixture.hpp"
#include "luma/lifecycle/ota_install.hpp"
#include <cstdio>
using namespace luma::lifecycle;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
Digest d(std::uint8_t v) noexcept {Digest out{};out.fill(v);return out;}
OtaManifest manifest() noexcept {return {d(2),d(3),11,19,1,2,2,2,300,399,OtaTarget::esp32};}
using Installer=OtaInstaller<8>;
struct Source {
    std::array<std::uint8_t,19> bytes{};
    unsigned reads{};bool duplicate{},reverse{},short_read{};
    void (*hook)(void*) noexcept{};void* context{};
    Source() noexcept {for(std::size_t i=0;i<bytes.size();++i) bytes[i]=static_cast<std::uint8_t>(i+1);}
    Status read(std::uint32_t offset,std::span<std::uint8_t> out,std::uint64_t left) noexcept {
        ++reads;if(hook) hook(context);if(short_read || !left) return Status::timeout;
        if(offset>bytes.size() || out.size()>bytes.size()-offset) return Status::invalid;
        for(std::size_t i=0;i<out.size();++i) out[i]=bytes[reverse?bytes.size()-1-offset-i:(duplicate?0:offset)+i];
        return ok;
    }
};
// Synthetic signature/digest/header, byte writes and boot selector. NOT crypto or native flash.
struct Backend {
    InstallFacts f{};ManifestCodec::Bytes signed_bytes{};
    std::array<std::uint8_t,19> inactive{},active{};
    std::size_t budget=SIZE_MAX,reserved{};std::uint64_t now{10};
    unsigned claims{},releases{},erases{},writes{},reads{},verifies{},selects{},observes{};
    bool held{},deny{},false_write{},short_back{},bad_digest{},bad_header{},false_boot{},lose_boot{},revoke{},rewind{},expire{},mutate_after_verify{},wrong_partition{},wrong_size{},wrong_revision{},wrong_security{},late_boot{};
    Status claim_status{ok};
    Backend() noexcept {
        auto m=manifest();m.image=d(1);m.release=10;m.write_schema=1;auto raw=ManifestCodec::encode(m);
        f={{0x20000,0x1c0000,0},{0x1e0000,0x1c0000,1},{0x20000,0x1c0000,0},
           {{d(1),d(4),77,1,1,3},1},{77,1,1,3},{1,77,*raw.get()},d(3),d(1),1,1,4194304,1559756,2,301,OtaTarget::esp32,true,true,true,true};
        auto next=ManifestCodec::encode(manifest());signed_bytes=*next.get();active.fill(0x5a);inactive.fill(0x77);
    }
    Status claim(std::size_t bytes) noexcept {++claims;if(held) return Status::busy;if(claim_status!=ok) return claim_status;held=true;reserved=bytes;return ok;}
    void release() noexcept {held=false;++releases;}
    std::uint64_t now_us() const noexcept {return now;}
    Result<InstallFacts> observe_install() noexcept {++observes;return held?Result<InstallFacts>::success(InstallFacts{f}):Result<InstallFacts>::failure(Status::unauthorized);}
    Status verify_signature(const ManifestCodec::Bytes& raw,std::span<const std::uint8_t> sig) noexcept {
        now+=10;if(rewind) now=9;if(expire) now+=100;
        if(revoke) ++f.policy_epoch;
        return held && !deny && raw==signed_bytes && sig.size()==1 && sig[0]==42?ok:Status::unauthorized;
    }
    bool valid_write(const InstallFacts& expected,std::uint64_t left) const noexcept {return held && expected==f && f.boot==f.running && f.candidate.slot!=f.running.slot && left;}
    bool spend() noexcept {if(!budget) return false;--budget;return true;}
    Status erase_inactive(const InstallFacts& expected,std::uint64_t left) noexcept {
        if(!valid_write(expected,left)) return Status::conflict;
        ++erases;for(auto& v:inactive){if(!spend()) return Status::timeout;v=255;}return ok;
    }
    Status write_inactive(const InstallFacts& expected,std::uint32_t offset,std::span<const std::uint8_t> data,std::uint64_t left) noexcept {
        if(!valid_write(expected,left) || offset>inactive.size() || data.size()>inactive.size()-offset) return Status::conflict;
        ++writes;if(false_write) return ok;
        for(std::size_t i=0;i<data.size();++i) {if(!spend()) return Status::timeout;inactive[offset+i]=data[i];}return ok;
    }
    Status read_inactive(const InstallFacts& expected,std::uint32_t offset,std::span<std::uint8_t> data,std::uint64_t left) noexcept {
        if(!valid_write(expected,left) || offset>inactive.size() || data.size()>inactive.size()-offset) return Status::conflict;
        ++reads;for(std::size_t i=0;i<data.size()-(short_back?1U:0U);++i) data[i]=inactive[offset+i];return ok;
    }
    Result<OtaVerifiedImage> verify_inactive(const InstallFacts& expected,std::uint32_t bytes,std::uint64_t left) noexcept {
        using R=Result<OtaVerifiedImage>;if(!valid_write(expected,left)) return R::failure(Status::conflict);
        ++verifies;Source source;auto m=ManifestCodec::decode(signed_bytes);if(!m.ok()) return R::failure(m.status());
        if(mutate_after_verify) ++f.policy_epoch;
        return R::success(OtaVerifiedImage{bad_digest || inactive!=source.bytes?Digest{}:m.get()->image,wrong_partition?f.running:f.candidate,wrong_size?bytes-1:bytes,wrong_security?m.get()->security_version+1:m.get()->security_version,m.get()->rev_min,static_cast<std::uint16_t>(m.get()->rev_max+(wrong_revision?1U:0U)),bad_header?OtaTarget::esp32c3:m.get()->target});
    }
    Status select_boot(const InstallFacts& expected,const OtaVerifiedImage&,std::uint64_t left) noexcept {
        if(!valid_write(expected,left)) return Status::conflict;
        ++selects;if(!spend()) return Status::timeout;if(!false_boot) f.boot=f.candidate;if(late_boot) now+=100;return lose_boot?Status::timeout:ok;
    }
};
int main() {
    Backend base;Installer::Scratch scratch;Source source;constexpr std::array<std::uint8_t,1> sig{42};
    auto run=[&](Backend& b,Source& s) noexcept {return Installer::install(b,s,scratch,b.signed_bytes,sig,100,FixtureInstallIntent{});};
    auto b=base;CHECK(run(b,source)==ok && b.f.boot==b.f.candidate && b.inactive==source.bytes && b.active==base.active,1);
    CHECK(b.erases==1 && b.writes==3 && b.reads==3 && b.verifies==1 && b.selects==1 && b.reserved==sizeof(scratch) && b.claims==b.releases,2);
    CHECK(run(b,source)==Status::conflict && b.erases==1,3);
    b=base;b.f.candidate.slot=0;CHECK(run(b,source)==Status::conflict && !b.erases,4);
    b=base;b.f.candidate.offset=UINT32_MAX-1;CHECK(run(b,source)==Status::conflict && !b.erases,5);
    b=base;b.f.candidate.offset=b.f.running.offset;CHECK(run(b,source)==Status::conflict,6);
    b=base;b.f.image_limit=18;CHECK(run(b,source)==Status::resource_limit,7);
    b=base;b.f.candidate.size=18;CHECK(run(b,source)==Status::resource_limit,8);
    b=base;b.f.recyclable=false;CHECK(run(b,source)==Status::unauthorized && !b.erases,9);
    b=base;b.f.current_valid=false;CHECK(run(b,source)==Status::unauthorized,10);
    b=base;b.f.maintenance=false;CHECK(run(b,source)==Status::busy,11);
    b=base;b.f.revision=299;CHECK(run(b,source)==Status::conflict,12);
    b=base;b.f.target=OtaTarget::esp32c3;CHECK(run(b,source)==Status::conflict,13);
    b=base;b.f.profile=d(8);CHECK(run(b,source)==Status::conflict,14);
    b=base;b.f.running_image=d(9);CHECK(run(b,source)==Status::conflict,15);
    b=base;++b.f.floor.generation;CHECK(run(b,source)==Status::conflict,16);
    b=base;++b.f.release.lineage;CHECK(run(b,source)==Status::conflict,17);
    b=base;b.f.release.sequence=UINT64_MAX;CHECK(run(b,source)==Status::conflict,18);
    b=base;b.deny=true;CHECK(run(b,source)==Status::unauthorized && !b.erases && b.claims==b.releases,19);
    b=base;b.revoke=true;CHECK(run(b,source)==Status::conflict && !b.erases,20);
    b=base;b.rewind=true;CHECK(run(b,source)==Status::timeout && !b.erases,21);
    b=base;b.expire=true;CHECK(run(b,source)==Status::timeout && !b.erases,22);
    b=base;b.claim_status=Status::resource_limit;CHECK(run(b,source)==Status::resource_limit && !b.erases && !b.releases,23);
    b=base;b.false_write=true;CHECK(run(b,source)==Status::conflict && !b.selects && !b.verifies,24);
    b=base;b.short_back=true;CHECK(run(b,source)==Status::conflict && !b.selects && !b.verifies,25);
    b=base;b.bad_digest=true;CHECK(run(b,source)==Status::conflict && !b.selects,26);
    b=base;b.bad_header=true;CHECK(run(b,source)==Status::conflict && !b.selects,27);
    b=base;b.mutate_after_verify=true;CHECK(run(b,source)==Status::conflict && !b.selects,28);
    b=base;b.false_boot=true;CHECK(run(b,source)==Status::conflict && b.f.boot==b.f.running,29);
    b=base;b.lose_boot=true;CHECK(run(b,source)==Status::timeout && b.f.boot==b.f.candidate,30);
    CHECK(run(b,source)==Status::conflict && b.erases==1 && b.selects==1,31);
    b=base;source.duplicate=true;CHECK(run(b,source)==Status::conflict && !b.selects,32);source.duplicate=false;
    b=base;source.reverse=true;CHECK(run(b,source)==Status::conflict && !b.selects,33);source.reverse=false;
    b=base;source.short_read=true;CHECK(run(b,source)==Status::timeout && !b.writes && !b.selects,34);source.short_read=false;
    for(std::size_t cut=0;cut<39;++cut) {
        b=base;b.budget=cut;CHECK(run(b,source)==Status::timeout && b.f.boot==b.f.running && b.active==base.active && !b.held,35);
        b.budget=SIZE_MAX;b.deny=true;const auto erases=b.erases;CHECK(run(b,source)==Status::unauthorized && b.erases==erases,36);
        b.deny=false;CHECK(run(b,source)==ok && b.inactive==source.bytes && b.active==base.active,37);
    }
    b=base;auto m=manifest();m.release=10;auto raw=ManifestCodec::encode(m);b.signed_bytes=*raw.get();CHECK(run(b,source)==Status::conflict,38);
    b=base;m=manifest();m.security_version=1;auto down=ManifestCodec::encode(m);b.signed_bytes=*down.get();CHECK(run(b,source)==Status::conflict,39);
    b=base;m=manifest();m.read_min=2;auto schema=ManifestCodec::encode(m);b.signed_bytes=*schema.get();CHECK(run(b,source)==Status::conflict,40);
    b=base;CHECK(Installer::install(b,source,scratch,b.signed_bytes,{},100,FixtureInstallIntent{})==Status::invalid && !b.claims,41);
    b=base;auto invalid=b.signed_bytes;invalid[5]=1;CHECK(Installer::install(b,source,scratch,invalid,sig,100,FixtureInstallIntent{})==Status::invalid && !b.claims,42);
    b=base;m=manifest();m.target=OtaTarget::esp32c3;m.rev_min=m.rev_max=101;auto c3=ManifestCodec::encode(m);b.signed_bytes=*c3.get();
    auto old=ManifestCodec::decode(b.f.release.manifest);old.get()->target=m.target;old.get()->rev_min=old.get()->rev_max=101;auto old_c3=ManifestCodec::encode(*old.get());b.f.release.manifest=*old_c3.get();b.f.target=m.target;b.f.revision=101;
    CHECK(run(b,source)==ok,43);
    b=base;b.f.profile_qualified=false;CHECK(run(b,source)==Status::unauthorized && !b.erases,44);
    b=base;b.f.hardware_security_floor=3;CHECK(run(b,source)==Status::conflict && !b.erases,45);
    b=base;b.wrong_partition=true;CHECK(run(b,source)==Status::conflict && !b.selects,46);
    b=base;b.wrong_size=true;CHECK(run(b,source)==Status::conflict && !b.selects,47);
    b=base;b.wrong_revision=true;CHECK(run(b,source)==Status::conflict && !b.selects,48);
    b=base;b.wrong_security=true;CHECK(run(b,source)==Status::conflict && !b.selects,49);
    b=base;b.late_boot=true;CHECK(run(b,source)==Status::timeout && b.f.boot==b.f.candidate,50);
    CHECK(run(b,source)==Status::conflict && b.erases==1,51);
    b=base;source.context=&b;source.hook=[](void* raw2) noexcept {++static_cast<Backend*>(raw2)->f.policy_epoch;};
    CHECK(run(b,source)==Status::conflict && b.erases==1 && !b.writes && !b.selects,52);
    source.hook=nullptr;
    struct Reenter {Backend& other;Installer::Scratch& scratch;Status result{ok};};
    b=base;auto other=base;Reenter reenter{other,scratch};source.context=&reenter;
    source.hook=[](void* raw2) noexcept {
        auto& r=*static_cast<Reenter*>(raw2);Source nested;constexpr std::array<std::uint8_t,1> proof{42};
        r.result=Installer::install(r.other,nested,r.scratch,r.other.signed_bytes,proof,100,FixtureInstallIntent{});
    };
    CHECK(run(b,source)==ok && reenter.result==Status::busy && !other.claims,53);source.hook=nullptr;
    CHECK(run(other,source)==ok && other.claims==other.releases,54);
    b=base;b.f.boot_epoch=0;CHECK(run(b,source)==Status::unauthorized && !b.erases,55);
    b=base;b.f.policy_epoch=0;CHECK(run(b,source)==Status::unauthorized && !b.erases,56);
    b=base;CHECK(Installer::install(b,source,scratch,b.signed_bytes,sig,0,FixtureInstallIntent{})==Status::invalid && !b.claims,57);
    b=base;std::array<std::uint8_t,513> oversized{};CHECK(Installer::install(b,source,scratch,b.signed_bytes,oversized,100,FixtureInstallIntent{})==Status::invalid && !b.claims,58);
    b=base;source.context=&b;source.hook=[](void* raw2) noexcept {static_cast<Backend*>(raw2)->now+=100;};
    CHECK(run(b,source)==Status::timeout && !b.writes && !b.selects,59);source.hook=nullptr;
    std::printf("OTA installer: 59 groups, 39 byte/boot cuts, scratch8=%zu B scratch1024=%zu B facts=%zu B\n",sizeof(scratch),sizeof(OtaInstaller<>::Scratch),sizeof(InstallFacts));
}
