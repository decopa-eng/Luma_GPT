#pragma once
#include "signed_ota_handoff_fixture.hpp"
#include "luma/lifecycle/ota_install.hpp"

// Shared host byte medium; exact byte oracle, NOT a cryptographic digest.
constexpr std::uint32_t image_bytes=1559756;
constexpr OtaPartition slot0{0x20000,0x1c0000,0},slot1{0x1e0000,0x1c0000,1};
constexpr std::uint8_t pattern(std::uint32_t offset) noexcept {
    return static_cast<std::uint8_t>((offset*131U+(offset>>8U))%251U);
}
struct ImageSource {
    std::uint32_t offset{};
    Status read(std::uint32_t start,std::span<std::uint8_t> out,std::uint64_t left) noexcept {
        if(!left || start!=offset || start>image_bytes || out.size()>image_bytes-start) return Status::invalid;
        for(std::size_t i=0;i<out.size();++i) out[i]=pattern(start+static_cast<std::uint32_t>(i));
        offset+=static_cast<std::uint32_t>(out.size());return ok;
    }
};
struct CombinedBackend : SignedBackend {
    std::array<std::uint8_t,image_bytes> inactive{};
    OtaPartition boot=slot0;
    unsigned erases{},chunks{},backs{},boots{},checks{};
    std::uint32_t written{};
    bool boot_lost{},boot_ineligible{},corrupt_proof{},late{},revoke{};
    using SignedBackend::claim;
    Status claim(std::size_t) noexcept {return SignedBackend::claim();}
    bool seed_install() noexcept {
        running=t.before.binding.image;state=ImageState::valid;
        auto raw=ManifestCodec::encode(manifest());if(!raw.ok()) return false;signed_bytes=*raw.get();
        return seed();
    }
    Result<InstallFacts> observe_install() noexcept {
        using R=Result<InstallFacts>;
        OtaFacts f{};if(auto s=Backend::observe(f);s!=ok) return R::failure(s);
        auto r=J::recover(releases_journal,77);if(!r.ok()) return R::failure(r.status());
        return R::success(InstallFacts{slot0,slot1,boot,f.selected,f.floor,r.get()->state,
            profile(),running,1,epoch,4194304,image_bytes,2,301,OtaTarget::esp32,
            state==ImageState::valid,true,true,true});
    }
    bool same_install(const InstallFacts& expected) noexcept {
        auto live=observe_install();return live.ok() && *live.get()==expected;
    }
    Status erase_inactive(const InstallFacts& f,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || boot!=slot0) return Status::conflict;
        inactive.fill(255);written=0;++erases;return ok;
    }
    Status write_inactive(const InstallFacts& f,std::uint32_t offset,std::span<const std::uint8_t> in,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || boot!=slot0 || offset!=written || offset>image_bytes || in.size()>image_bytes-offset)
            return Status::conflict;
        for(std::size_t i=0;i<in.size();++i) inactive[offset+i]=in[i];
        written+=static_cast<std::uint32_t>(in.size());++chunks;return ok;
    }
    Status read_inactive(const InstallFacts& f,std::uint32_t offset,std::span<std::uint8_t> out,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || offset>written || out.size()>written-offset) return Status::conflict;
        for(std::size_t i=0;i<out.size();++i) out[i]=inactive[offset+i];
        ++backs;return ok;
    }
    bool exact_image() const noexcept {
        if(written!=image_bytes) return false;
        for(std::uint32_t i=0;i<image_bytes;++i) if(inactive[i]!=pattern(i)) return false;
        return true;
    }
    Result<OtaVerifiedImage> verify_inactive(const InstallFacts& f,std::uint32_t size,std::uint64_t left) noexcept {
        using R=Result<OtaVerifiedImage>;
        if(!left || !same_install(f) || size!=image_bytes || !exact_image()) return R::failure(Status::conflict);
        return R::success(OtaVerifiedImage{t.after.binding.image,slot1,size,2,300,399,OtaTarget::esp32});
    }
    Result<OtaVerifiedImage> verify_selected_boot(const InstallFacts& f,std::uint32_t size,std::uint64_t left) noexcept {
        using R=Result<OtaVerifiedImage>;
        ++checks;if(boot!=slot1 || boot_ineligible) return R::failure(Status::unauthorized);
        auto v=verify_inactive(f,size,left);if(!v.ok()) return v;
        if(corrupt_proof) v.get()->image={};
        if(late) now+=100;
        if(revoke) ++epoch;
        return v;
    }
    Status select_boot(const InstallFacts& f,const OtaVerifiedImage& v,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || boot!=slot0 || v.partition!=slot1) return Status::conflict;
        ++boots;boot=slot1;return boot_lost?Status::timeout:ok;
    }
    // Explicit simulated reset, not a production boot authorization.
    bool reboot() noexcept {
        if(claimed || boot!=slot1 || boot_ineligible || !exact_image()) return false;
        running=t.after.binding.image;state=ImageState::pending;return true;
    }
    Result<OtaVerifiedImage> verify_image(OtaPartition p,std::uint32_t size) noexcept {
        using R=Result<OtaVerifiedImage>;
        if(boot!=slot1 || p!=slot1 || size!=image_bytes || !exact_image()) return R::failure(Status::conflict);
        return SignedBackend::verify_image(p,size);
    }
};
