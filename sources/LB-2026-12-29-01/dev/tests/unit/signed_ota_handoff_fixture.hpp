#pragma once
#include "ota_handoff_fixture.hpp"
#include "luma/lifecycle/signed_ota_handoff.hpp"
#include "luma/lifecycle/release_journal.hpp"

Digest profile() noexcept {Digest p{};p[0]=42;return p;}
OtaManifest manifest() noexcept {return {t.after.binding.image,profile(),11,1559756,1,2,2,2,300,399,OtaTarget::esp32};}
constexpr std::array<std::uint8_t,1> sig{42};
struct SignedBackend : Backend {
    using J=ReleaseJournal;
    J::Medium releases_journal{};
    unsigned release_writes{};
    bool release_substitute{},release_changed{};
    unsigned release_reads{};
    static ReleaseState initial_release() noexcept {
        auto m=manifest();m.image=t.before.binding.image;m.release=10;m.write_schema=1;
        auto raw=ManifestCodec::encode(m);return {1,77,*raw.get()};
    }
    bool seed() noexcept {
        if(!Backend::seed()) return false;
        auto p=J::initialize(releases_journal,initial_release());
        return p.ok() && write<J::Record>(releases_journal[p.get()->slot],p.get()->bytes)==ok;
    }
    Result<ReleaseState> observe_release() noexcept {
        using R=Result<ReleaseState>;
        if(!claimed) return R::failure(Status::unauthorized);
        auto r=J::recover(releases_journal,77);if(!r.ok()) return R::failure(r.status());
        auto result=r.get()->state;
        ++release_reads;
        if(release_changed && release_reads==2) ++result.sequence;
        return R::success(std::move(result));
    }
    Status commit_release(const OtaFacts& f,const ReleaseState& expected,const ReleaseState& next) noexcept {
        if(!same(f)) return Status::conflict;
        auto p=J::prepare(releases_journal,expected,next);if(!p.ok()) return p.status();
        ++release_writes;
        if(bad_ack) return ok;
        auto result=write<J::Record>(releases_journal[p.get()->slot],p.get()->bytes);
        if(result==ok && release_substitute) {
            auto altered=next;auto m=ManifestCodec::decode(altered.manifest);++m.get()->bytes;
            auto raw=ManifestCodec::encode(*m.get());altered.manifest=*raw.get();
            auto& record=releases_journal[p.get()->slot];if(J::encode(record,altered)!=ok) return Status::invalid;
            record[J::Record::marker_offset]=J::Record::committed;
        }
        return result;
    }
    Status observe(OtaFacts& f) noexcept {
        if(final_delay && fact_reads>=2) now+=100;
        return Backend::observe(f);
    }
    using Backend::health;
    ManifestCodec::Bytes signed_bytes{};
    unsigned claims{},signatures{},image_checks{},health_checks{},fact_reads{};
    std::uint64_t now{10},epoch{1},release_floor{};
    bool final_delay{},denied{},wrong_profile{},wrong_image{},wrong_selector{},wrong_floor{},stale{},rewind{},expire{},media_change{};
    Status claim() noexcept {++claims;release_reads=0;return Backend::claim();}
    std::uint64_t now_us() const noexcept {return now;}
    Result<OtaAdmissionFacts> observe() noexcept {
        using R=Result<OtaAdmissionFacts>;
        ++fact_reads;OtaFacts f{};if(auto s=Backend::observe(f);s!=ok) return R::failure(s);
        auto r=J::recover(releases_journal,77);if(!r.ok()) return R::failure(r.status());
        auto prior=ManifestCodec::decode(r.get()->state.manifest);if(!prior.ok()) return R::failure(prior.status());
        OtaAdmissionFacts a{profile(),t.before.binding.image,{0x20000,0x1c0000,0},{0x1e0000,0x1c0000,1},
            f.selected,f.floor,1,epoch,release_floor?release_floor:prior.get()->release,4194304,1559756,prior.get()->security_version,301,OtaTarget::esp32,true,f.state==ImageState::pending,true,true};
        if(wrong_profile) a.profile={};
        if(wrong_selector) ++a.selected.sequence;
        if(wrong_floor) ++a.floor.generation;
        return R::success(std::move(a));
    }
    Status verify_signature(const ManifestCodec::Bytes& b,std::span<const std::uint8_t> s) noexcept {
        ++signatures;now+=10;
        return claimed && !denied && b==signed_bytes && s.size()==1 && s[0]==42?ok:Status::unauthorized;
    }
    Result<OtaVerifiedImage> verify_image(OtaPartition p,std::uint32_t bytes) noexcept {
        using R=Result<OtaVerifiedImage>;if(!claimed) return R::failure(Status::unauthorized);
        ++image_checks;return R::success(OtaVerifiedImage{wrong_image?Digest{}:running,p,bytes,2,300,399,OtaTarget::esp32});
    }
    Status health(const OtaTicket& requested,std::uint64_t left) noexcept {
        ++health_checks;
        if(stale) ++epoch;
        if(rewind) --now;
        if(expire) now+=left;
        if(media_change) ticket[0]^=1;
        return claimed && requested==t && left && healthy?ok:Status::driver_fault;
    }
};
