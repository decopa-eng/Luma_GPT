#pragma once
#include "luma/lifecycle/ota_admission.hpp"

namespace luma::lifecycle {
// Trusted cold-path observation, never supplied by a request. The backend
// must recover independent durable release/data floors and native boot facts.
struct RetiredReadyFacts {
    OtaFacts media{};
    ReleaseState release{};
    OtaPartition running{},boot{};
    Digest profile{};
    std::uint64_t boot_epoch{},policy_epoch{},release_floor{};
    std::uint32_t flash_bytes{},image_limit{},security_floor{},hardware_security_floor{};
    std::uint16_t revision{};
    OtaTarget target{};
    bool profile_qualified{},maintenance{};
    constexpr bool operator==(const RetiredReadyFacts&) const noexcept=default;
};
// Observation only: not a mount/control lease or cached authorization.
struct RetiredReadyObservation {
    ReleaseState release;
    OtaSelection selected;
    OtaFloor floor;
    OtaPartition running;
    std::uint64_t boot_epoch,policy_epoch;
};
// Does not clear a ticket, release retained firmware/data, lower floors or
// authorize a new install. In particular, marker zero is NOT retirement.
// The trusted backend must independently prove the exact completed original
// intent was durably retired, no active replacement exists, and the live
// facts/authority/bytes remain stable throughout the same claim. It must
// verify the current selected data, image and signature independently.
// Old slot/data eligibility is deliberately not a ready-path prerequisite.
// All backend methods are bounded/noexcept; timeout checks cannot interrupt
// an unbounded native driver. No production backend is qualified here.
class RetiredReady final {
    static Status compatible(const RetiredReadyFacts& f,const ReleaseState& expected,
            const OtaSelection& selected,const OtaManifest& m) noexcept {
        if(!f.boot_epoch || !f.policy_epoch || !f.profile_qualified) return Status::unauthorized;
        if(!f.maintenance) return Status::busy;
        if(f.release!=expected || f.media.selected!=selected || f.media.floor!=floor_of(selected) ||
           f.media.state!=ImageState::valid || f.media.running!=m.image || selected.binding.image!=m.image ||
           selected.binding.lineage!=expected.lineage || selected.binding.schema!=m.write_schema ||
           f.media.ticket!=OtaCodec::Ticket::Bytes{} || f.boot!=f.running ||
           m.target!=f.target || m.profile!=f.profile || f.revision<m.rev_min || f.revision>m.rev_max ||
           m.release!=f.release_floor || m.security_version!=f.security_floor ||
           m.security_version<f.hardware_security_floor) return Status::conflict;
        const auto p=f.running;
        if(p.slot>=2 || !p.offset || !p.size || p.offset>f.flash_bytes || p.size>f.flash_bytes-p.offset)
            return Status::invalid;
        if(!f.image_limit || m.bytes>f.image_limit || m.bytes>p.size) return Status::resource_limit;
        return Status::ok;
    }
public:
    template<class B> [[nodiscard]] static Result<RetiredReadyObservation> observe(B& b,
            const ReleaseState& expected,const OtaSelection& selected,
            std::span<const std::uint8_t> signature,std::uint64_t budget) noexcept {
        using R=Result<RetiredReadyObservation>;
        static_assert(noexcept(b.claim()) && noexcept(b.release()) && noexcept(b.now_us()) &&
            noexcept(b.observe_ready()) && noexcept(b.verify_signature(expected.manifest,signature)) &&
            noexcept(b.verify_retirement(std::declval<const RetiredReadyFacts&>(),std::uint64_t{})) &&
            noexcept(b.verify_running(std::declval<const RetiredReadyFacts&>(),std::uint32_t{},std::uint64_t{})) &&
            noexcept(b.verify_current_data(std::declval<const RetiredReadyFacts&>(),std::uint64_t{})) &&
            noexcept(b.health_current(std::declval<const RetiredReadyFacts&>(),std::uint64_t{})));
        if(!budget || signature.empty() || signature.size()>512 || !expected.sequence || !expected.lineage || !valid(selected))
            return R::failure(Status::invalid);
        auto manifest=ManifestCodec::decode(expected.manifest);if(!manifest.ok()) return R::failure(manifest.status());
        const auto& m=*manifest.get();
        if(auto s=b.claim();s!=Status::ok) return R::failure(s);
        struct Lease {B& b;~Lease(){b.release();}} lease{b};
        const auto start=b.now_us();auto last=start;
        auto remaining=[&]() noexcept -> std::uint64_t {
            const auto now=b.now_us();if(now<last || now-start>=budget) return 0;
            last=now;return budget-(now-start);
        };
        auto first=b.observe_ready();if(!first.ok()) return R::failure(first.status());
        const auto& f=*first.get();
        if(auto s=compatible(f,expected,selected,m);s!=Status::ok) return R::failure(s);
        auto fresh=[&]() noexcept {
            if(!remaining()) return Status::timeout;
            auto next=b.observe_ready();if(!next.ok()) return next.status();
            if(*next.get()!=f) return Status::conflict;
            return remaining()?Status::ok:Status::timeout;
        };
        auto left=remaining();if(!left) return R::failure(Status::timeout);
        if(auto s=b.verify_signature(expected.manifest,signature);s!=Status::ok) return R::failure(s);
        if(auto s=fresh();s!=Status::ok) return R::failure(s);
        left=remaining();if(!left) return R::failure(Status::timeout);
        if(auto s=b.verify_retirement(f,left);s!=Status::ok) return R::failure(s);
        if(auto s=fresh();s!=Status::ok) return R::failure(s);
        left=remaining();if(!left) return R::failure(Status::timeout);
        auto image=b.verify_running(f,m.bytes,left);if(!image.ok()) return R::failure(image.status());
        const auto& v=*image.get();
        if(v.image!=m.image || v.partition!=f.running || v.bytes!=m.bytes || v.target!=m.target ||
           v.security_version!=m.security_version || v.rev_min!=m.rev_min || v.rev_max!=m.rev_max)
            return R::failure(Status::conflict);
        if(auto s=fresh();s!=Status::ok) return R::failure(s);
        left=remaining();if(!left) return R::failure(Status::timeout);
        if(auto s=b.verify_current_data(f,left);s!=Status::ok) return R::failure(s);
        if(auto s=fresh();s!=Status::ok) return R::failure(s);
        left=remaining();if(!left) return R::failure(Status::timeout);
        if(auto s=b.health_current(f,left);s!=Status::ok) return R::failure(s);
        if(auto s=fresh();s!=Status::ok) return R::failure(s);
        return R::success(RetiredReadyObservation{f.release,f.media.selected,f.media.floor,f.running,f.boot_epoch,f.policy_epoch});
    }
};
} // namespace luma::lifecycle
