#include "luma/lifecycle/ota_admission.hpp"
#include <cstdio>
using namespace luma::lifecycle;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
Digest digest(std::uint8_t n) noexcept {Digest d{};d.fill(n);return d;}
// Synthetic exact verifier and trusted boot facts; no cryptographic proof.
struct Backend {
    OtaAdmissionFacts facts{digest(3),digest(1),{0x20000,0x1c0000,0},{0x1e0000,0x1c0000,1},
        {{digest(1),digest(4),77,1,1,3},1},{77,1,1,3},
        1,1,10,4194304,1559756,2,301,OtaTarget::esp32,true,true,true,true};
    OtaVerifiedImage image{digest(2),facts.candidate,1559756,2,300,399,OtaTarget::esp32};
    ManifestCodec::Bytes signed_bytes{};
    std::uint64_t now{10},health_budget{};
    unsigned claims{},releases{},observes{},signatures{},images{},healths{};
    bool leased{},stale{},rewind{};
    Status claim_result{ok},observe_result{ok},signature_result{ok},image_result{ok},health_result{ok};
    unsigned delay{};
    Status claim() noexcept {++claims;if(leased) return Status::busy;if(claim_result==ok) leased=true;return claim_result;}
    void release() noexcept {leased=false;++releases;}
    std::uint64_t now_us() const noexcept {return now;}
    Result<OtaAdmissionFacts> observe() noexcept {
        ++observes;if(!leased || observe_result!=ok) return Result<OtaAdmissionFacts>::failure(leased?observe_result:Status::unauthorized);
        return Result<OtaAdmissionFacts>::success(OtaAdmissionFacts{facts});
    }
    Status verify_signature(const ManifestCodec::Bytes& b,std::span<const std::uint8_t> sig) noexcept {
        ++signatures;now+=delay;
        if(!leased || b!=signed_bytes || sig.size()!=1 || sig[0]!=42) return Status::unauthorized;
        return signature_result;
    }
    Result<OtaVerifiedImage> verify_image(OtaPartition,std::uint32_t) noexcept {
        ++images;if(!leased || image_result!=ok) return Result<OtaVerifiedImage>::failure(leased?image_result:Status::unauthorized);
        return Result<OtaVerifiedImage>::success(OtaVerifiedImage{image});
    }
    Status health(const OtaTicket&,std::uint64_t budget) noexcept {
        ++healths;health_budget=budget;if(stale) ++facts.policy_epoch;if(rewind) now=11;
        return leased?health_result:Status::unauthorized;
    }
};
int main() {
    OtaManifest m{digest(2),digest(3),11,1559756,1,2,2,2,300,399,OtaTarget::esp32};
    OtaTicket t{{{digest(1),digest(4),77,1,1,3},1},{{digest(2),digest(5),77,2,2,3},2}};
    auto encoded=ManifestCodec::encode(m);CHECK(encoded.ok(),1);
    auto decoded=ManifestCodec::decode(*encoded.get());CHECK(decoded.ok() && *decoded.get()==m,2);
    Backend base;base.signed_bytes=*encoded.get();std::array<std::uint8_t,1> sig{42};
    auto run=[&](Backend& b,const OtaManifest& candidate,const OtaTicket& ticket) noexcept {
        auto bytes=ManifestCodec::encode(candidate);if(!bytes.ok()) return bytes.status();
        return OtaAdmission::verify(b,*bytes.get(),sig,ticket,100);
    };
    CHECK(run(base,m,t)==ok && base.claims==1 && base.releases==1 && !base.leased && base.observes==2 && base.health_budget==100,3);
    auto clean=Backend{};clean.signed_bytes=*encoded.get();
    auto b=clean;b.facts.target=OtaTarget::esp32c3;CHECK(run(b,m,t)==Status::conflict && b.images==0,4);
    b=clean;b.facts.revision=299;CHECK(run(b,m,t)==Status::conflict,5);
    b=clean;b.facts.revision=400;CHECK(run(b,m,t)==Status::conflict,6);
    b=clean;b.facts.profile=digest(9);CHECK(run(b,m,t)==Status::conflict,7);
    b=clean;b.facts.profile_qualified=false;CHECK(run(b,m,t)==Status::unauthorized,8);
    b=clean;b.facts.pending_boot=false;CHECK(run(b,m,t)==Status::unauthorized,9);
    b=clean;b.facts.previous_eligible=false;CHECK(run(b,m,t)==Status::unauthorized,10);
    b=clean;b.facts.maintenance=false;CHECK(run(b,m,t)==Status::busy,11);
    b=clean;b.facts.release_floor=11;CHECK(run(b,m,t)==Status::conflict,12);
    b=clean;b.facts.security_floor=3;CHECK(run(b,m,t)==Status::conflict,13);
    b=clean;b.facts.candidate.slot=0;CHECK(run(b,m,t)==Status::invalid,14);
    b=clean;b.facts.candidate.offset=UINT32_MAX-1;CHECK(run(b,m,t)==Status::invalid,15);
    b=clean;b.facts.candidate.offset=b.facts.previous.offset;CHECK(run(b,m,t)==Status::invalid,16);
    b=clean;b.facts.image_limit=m.bytes-1;CHECK(run(b,m,t)==Status::resource_limit,17);
    b=clean;b.facts.candidate.size=m.bytes-1;CHECK(run(b,m,t)==Status::resource_limit,18);
    b=clean;auto ticket=t;ticket.after.binding.schema=1;CHECK(run(b,m,ticket)==Status::conflict,19);
    b=clean;ticket=t;ticket.before.binding.schema=3;CHECK(run(b,m,ticket)==Status::conflict,20);
    b=clean;ticket=t;ticket.after.binding.image=digest(8);CHECK(run(b,m,ticket)==Status::conflict,21);
    b=clean;ticket=t;ticket.after.binding.lineage=78;CHECK(run(b,m,ticket)==Status::conflict,22);
    b=clean;ticket=t;ticket.after.binding.next_id=2;CHECK(run(b,m,ticket)==Status::conflict,23);
    b=clean;b.signature_result=Status::unauthorized;CHECK(run(b,m,t)==Status::unauthorized && b.images==0 && b.releases==1,24);
    b=clean;b.image.image=digest(8);CHECK(run(b,m,t)==Status::conflict && b.healths==0,25);
    b=clean;b.image.partition.slot=0;CHECK(run(b,m,t)==Status::conflict,26);
    b=clean;--b.image.bytes;CHECK(run(b,m,t)==Status::conflict,27);
    b=clean;b.image.target=OtaTarget::esp32c3;CHECK(run(b,m,t)==Status::conflict,28);
    b=clean;--b.image.rev_min;CHECK(run(b,m,t)==Status::conflict,29);
    b=clean;++b.image.security_version;CHECK(run(b,m,t)==Status::conflict,30);
    b=clean;b.health_result=Status::driver_fault;CHECK(run(b,m,t)==Status::driver_fault && b.releases==1,31);
    b=clean;b.stale=true;CHECK(run(b,m,t)==Status::conflict,32);
    b=clean;b.rewind=true;b.delay=50;CHECK(run(b,m,t)==Status::timeout,33);
    b=clean;b.delay=100;CHECK(run(b,m,t)==Status::timeout && b.images==0,34);
    b=clean;b.delay=99;CHECK(run(b,m,t)==ok && b.health_budget==1,35);
    b=clean;b.claim_result=Status::resource_limit;CHECK(run(b,m,t)==Status::resource_limit && b.observes==0 && b.releases==0,36);
    b=clean;b.observe_result=Status::timeout;CHECK(run(b,m,t)==Status::timeout && b.releases==1,37);
    b=clean;b.image_result=Status::timeout;CHECK(run(b,m,t)==Status::timeout && b.healths==0,38);
    b=clean;CHECK(OtaAdmission::verify(b,*encoded.get(),{},t,100)==Status::invalid && b.claims==0,39);
    std::array<std::uint8_t,513> large{};CHECK(OtaAdmission::verify(b,*encoded.get(),large,t,100)==Status::invalid,40);
    // Exact signed bytes: every single-bit mutation either fails shape/policy
    // or signature, never passes with the original signature proof.
    for(std::size_t i=0;i<encoded.get()->size();++i) for(unsigned bit=0;bit<8;++bit) {
        auto raw=*encoded.get();raw[i]^=static_cast<std::uint8_t>(1U<<bit);b=clean;
        CHECK(OtaAdmission::verify(b,raw,sig,t,100)!=ok && b.healths==0 && !b.leased,41);
    }
    for(std::size_t n=0;n<encoded.get()->size();++n) CHECK(!ManifestCodec::decode(std::span<const std::uint8_t>(*encoded.get()).first(n)).ok(),42);
    auto c3=m;c3.target=OtaTarget::esp32c3;c3.rev_min=101;c3.rev_max=101;c3.profile=digest(6);
    auto c3bytes=ManifestCodec::encode(c3);CHECK(c3bytes.ok(),43);
    b=clean;b.signed_bytes=*c3bytes.get();b.facts.target=c3.target;b.facts.revision=101;b.facts.profile=c3.profile;
    b.image.target=c3.target;b.image.rev_min=101;b.image.rev_max=101;
    CHECK(run(b,c3,t)==ok,44);b.facts.revision=100;CHECK(run(b,c3,t)==Status::conflict,45);
    b=clean;auto changed=m;changed.release=12;CHECK(run(b,changed,t)==Status::unauthorized && b.images==0,46);
    b=clean;b.facts.boot_epoch=0;CHECK(run(b,m,t)==Status::unauthorized,47);
    b=clean;b.facts.policy_epoch=0;CHECK(run(b,m,t)==Status::unauthorized,48);
    b=clean;b.facts.previous_image=digest(8);CHECK(run(b,m,t)==Status::conflict,49);
    b=clean;b.image.rev_max=400;CHECK(run(b,m,t)==Status::conflict,50);
    b=clean;CHECK(OtaAdmission::verify(b,*encoded.get(),sig,t,0)==Status::invalid && b.claims==0,51);
    b=clean;++b.facts.selected.sequence;CHECK(run(b,m,t)==Status::conflict && b.signatures==0,52);
    b=clean;++b.facts.floor.generation;CHECK(run(b,m,t)==Status::conflict && b.signatures==0,53);
    b=clean;b.facts.previous.offset=0;CHECK(run(b,m,t)==Status::invalid,54);
    b=clean;b.facts.candidate.slot=2;CHECK(run(b,m,t)==Status::invalid,55);
    b=clean;b.facts.image_limit=0;CHECK(run(b,m,t)==Status::resource_limit,56);
    b=clean;b.leased=true;CHECK(run(b,m,t)==Status::busy && b.releases==0,57);
    b=clean;for(unsigned i=0;i<64;++i) CHECK(run(b,m,t)==ok && !b.leased,58);
    CHECK(b.claims==64 && b.releases==64 && b.observes==128,59);
    std::printf("OTA admission: 59 groups, 832 bit substitutions, 104 truncations; manifest=%zu facts=%zu image=%zu B\n",sizeof(OtaManifest),sizeof(OtaAdmissionFacts),sizeof(OtaVerifiedImage));
}
