#pragma once
#include "luma/lifecycle/ota_handoff.hpp"

namespace luma::lifecycle {
// Candidate signed bytes, not an ESP image header or a production wire format.
// Native verifier owns algorithm/key policy, digest calculation and trust.
enum class OtaTarget : std::uint8_t { esp32=1, esp32c3=2 };
struct OtaManifest {
    Digest image{},profile{};
    std::uint64_t release{};
    std::uint32_t bytes{},read_min{},read_max{},write_schema{},security_version{};
    std::uint16_t rev_min{},rev_max{};
    OtaTarget target{};
    constexpr bool operator==(const OtaManifest&) const noexcept = default;
};
class ManifestCodec final {
    template<class B> static constexpr void put(B& b,std::size_t o,std::uint64_t v,unsigned n) noexcept {
        for(unsigned i=0;i<n;++i) b[o+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    template<class B> static constexpr std::uint64_t get(const B& b,std::size_t o,unsigned n) noexcept {
        std::uint64_t v=0;for(unsigned i=0;i<n;++i) v|=std::uint64_t{b[o+i]}<<(8U*i);return v;
    }
public:
    using Bytes=std::array<std::uint8_t,104>;
    static constexpr bool shape(const OtaManifest& m) noexcept {
        return (m.target==OtaTarget::esp32 || m.target==OtaTarget::esp32c3) &&
            m.image!=Digest{} && m.profile!=Digest{} && m.release && m.bytes &&
            m.rev_min<=m.rev_max && m.read_min && m.read_min<=m.read_max &&
            m.write_schema>=m.read_min && m.write_schema<=m.read_max;
    }
    static constexpr Result<Bytes> encode(const OtaManifest& m) noexcept {
        if(!shape(m)) return Result<Bytes>::failure(Status::invalid);
        Bytes b{};b[0]='L';b[1]='O';b[2]='M';b[3]=1;b[4]=static_cast<std::uint8_t>(m.target);
        put(b,8,m.rev_min,2);put(b,10,m.rev_max,2);put(b,12,m.bytes,4);
        put(b,16,m.release,8);put(b,24,m.read_min,4);put(b,28,m.read_max,4);
        put(b,32,m.write_schema,4);put(b,36,m.security_version,4);
        for(std::size_t i=0;i<32;++i) {b[40+i]=m.image[i];b[72+i]=m.profile[i];}
        return Result<Bytes>::success(std::move(b));
    }
    static constexpr Result<OtaManifest> decode(std::span<const std::uint8_t> b) noexcept {
        using R=Result<OtaManifest>;
        if(b.size()!=Bytes{}.size() || b[0]!='L' || b[1]!='O' || b[2]!='M' || b[3]!=1 || b[5] || b[6] || b[7])
            return R::failure(Status::invalid);
        OtaManifest m{};m.target=static_cast<OtaTarget>(b[4]);
        m.rev_min=static_cast<std::uint16_t>(get(b,8,2));m.rev_max=static_cast<std::uint16_t>(get(b,10,2));
        m.bytes=static_cast<std::uint32_t>(get(b,12,4));m.release=get(b,16,8);
        m.read_min=static_cast<std::uint32_t>(get(b,24,4));m.read_max=static_cast<std::uint32_t>(get(b,28,4));
        m.write_schema=static_cast<std::uint32_t>(get(b,32,4));m.security_version=static_cast<std::uint32_t>(get(b,36,4));
        for(std::size_t i=0;i<32;++i) {m.image[i]=b[40+i];m.profile[i]=b[72+i];}
        return shape(m)?R::success(std::move(m)):R::failure(Status::invalid);
    }
};
// Exact canonical signed manifest and device lineage in a separate journal.
// Sequence orders journal writes, not firmware releases or data generations.
struct ReleaseState {
    std::uint64_t sequence{},lineage{};
    ManifestCodec::Bytes manifest{};
    constexpr bool operator==(const ReleaseState&) const noexcept = default;
};
constexpr bool release_valid(const ReleaseState& r) noexcept {
    return r.sequence && r.lineage && ManifestCodec::decode(r.manifest).ok();
}
constexpr bool release_advances(const ReleaseState& a,const ReleaseState& b) noexcept {
    if(!release_valid(a) || !release_valid(b) || a.lineage!=b.lineage ||
       a.sequence==UINT64_MAX || b.sequence!=a.sequence+1) return false;
    auto old=ManifestCodec::decode(a.manifest);auto next=ManifestCodec::decode(b.manifest);
    return next.get()->release>old.get()->release && next.get()->security_version>=old.get()->security_version &&
        next.get()->image!=old.get()->image && next.get()->target==old.get()->target && next.get()->profile==old.get()->profile;
}
struct OtaPartition {
    std::uint32_t offset{},size{};
    std::uint8_t slot{};
    constexpr bool operator==(const OtaPartition&) const noexcept = default;
};
struct OtaAdmissionFacts {
    Digest profile{},previous_image{};
    OtaPartition previous{},candidate{};
    OtaSelection selected{};
    OtaFloor floor{};
    std::uint64_t boot_epoch{},policy_epoch{},release_floor{};
    std::uint32_t flash_bytes{},image_limit{},security_floor{};
    std::uint16_t revision{};
    OtaTarget target{};
    bool profile_qualified{},pending_boot{},previous_eligible{},maintenance{};
    constexpr bool operator==(const OtaAdmissionFacts&) const noexcept = default;
};
struct OtaVerifiedImage {
    Digest image{};
    OtaPartition partition{};
    std::uint32_t bytes{},security_version{};
    std::uint16_t rev_min{},rev_max{};
    OtaTarget target{};
};
// Read-only pending-boot admission observation. Not a persistent grant or
// app-valid/selector operation. Backend claim covers immutable image bytes,
// live native boot/partition facts, trust/key policy, maintenance and resources.
// Backend methods must be bounded/noexcept; caller input spans immutable for
// the synchronous call. Health checks must be local, no optional mic/WAN.
// Revalidate under the actual handoff owner's lease before any mutation.
class SignedHandoffPolicy;
class OtaAdmission final {
    friend class SignedHandoffPolicy;
    static constexpr bool fits(const OtaPartition& p,std::uint32_t flash) noexcept {
        return p.slot<2 && p.offset && p.size && p.offset<=flash && p.size<=flash-p.offset;
    }
    static constexpr Status compatible(const OtaManifest& m,const OtaTicket& t,const OtaAdmissionFacts& f,const OtaFacts* recovery,const ReleaseState* committed) noexcept {
        if(!f.boot_epoch || !f.policy_epoch || !f.profile_qualified || (!recovery && !f.pending_boot) || !f.previous_eligible)
            return Status::unauthorized;
        if(!f.maintenance) return Status::busy;
        if(m.target!=f.target || m.profile!=f.profile || f.revision<m.rev_min || f.revision>m.rev_max ||
           m.release<f.release_floor || m.security_version<f.security_floor) return Status::conflict;
        if(recovery) {
            const bool old=recovery->selected==t.before, next=recovery->selected==t.after;
            const bool low=recovery->floor==floor_of(t.before), high=recovery->floor==floor_of(t.after);
            if(recovery->running!=t.after.binding.image ||
               (recovery->state!=ImageState::pending && recovery->state!=ImageState::valid) ||
               f.pending_boot!=(recovery->state==ImageState::pending) ||
               (!old && !next) || (!low && !high) || (old && high) ||
               (f.pending_boot && (!old || !low)) || f.selected!=recovery->selected || f.floor!=recovery->floor)
                return Status::conflict;
        } else if(f.selected!=t.before || f.floor!=floor_of(t.before)) return Status::conflict;
        if(committed) {
            if(!release_valid(*committed) || committed->lineage!=t.after.binding.lineage) return Status::conflict;
            auto prior=ManifestCodec::decode(committed->manifest);
            auto bytes=ManifestCodec::encode(m);if(!bytes.ok()) return bytes.status();
            if(prior.get()->release!=f.release_floor || prior.get()->security_version!=f.security_floor ||
               prior.get()->profile!=m.profile || prior.get()->target!=m.target) return Status::conflict;
            if(m.release==f.release_floor) {
                if(!recovery || recovery->state!=ImageState::valid || recovery->selected!=t.after ||
                   recovery->floor!=floor_of(t.after) || *bytes.get()!=committed->manifest) return Status::conflict;
            } else if(prior.get()->image!=t.before.binding.image || committed->sequence==UINT64_MAX) return Status::conflict;
        } else if(m.release==f.release_floor) return Status::conflict;
        if(!valid(t) || t.before.binding.image!=f.previous_image || t.after.binding.image!=m.image ||
           t.before.binding.schema<m.read_min || t.before.binding.schema>m.read_max || t.after.binding.schema!=m.write_schema)
            return Status::conflict;
        if(!fits(f.previous,f.flash_bytes) || !fits(f.candidate,f.flash_bytes) || f.previous.slot==f.candidate.slot ||
           !(f.previous.offset+f.previous.size<=f.candidate.offset || f.candidate.offset+f.candidate.size<=f.previous.offset))
            return Status::invalid;
        if(!f.image_limit || m.bytes>f.image_limit || m.bytes>f.candidate.size) return Status::resource_limit;
        return Status::ok;
    }
public:
    template<class Backend>
    [[nodiscard]] static Status verify(Backend& b,std::span<const std::uint8_t> raw,
            std::span<const std::uint8_t> signature,const OtaTicket& ticket,std::uint64_t budget_us) noexcept {
        static_assert(noexcept(b.claim()) && noexcept(b.release()) && noexcept(b.now_us()) &&
            noexcept(b.observe()) && noexcept(b.verify_signature(ManifestCodec::Bytes{},signature)) &&
            noexcept(b.verify_image(OtaPartition{},std::uint32_t{})) && noexcept(b.health(ticket,std::uint64_t{})));
        if(signature.empty() || signature.size()>512 || !budget_us) return Status::invalid;
        auto decoded=ManifestCodec::decode(raw);if(!decoded.ok()) return decoded.status();
        const auto& m=*decoded.get();auto canonical=ManifestCodec::encode(m);
        if(!canonical.ok()) return canonical.status();
        if(auto s=b.claim();s!=Status::ok) return s;
        struct Release {Backend& b;~Release(){b.release();}} release{b};
        return verify_claimed(b,m,*canonical.get(),signature,ticket,budget_us,nullptr,nullptr);
    }
private:
    // Only the signed handoff policy can enter this path with a held lease.
    template<class Backend>
    static Status verify_claimed(Backend& b,const OtaManifest& m,const ManifestCodec::Bytes& canonical,
            std::span<const std::uint8_t> signature,const OtaTicket& ticket,std::uint64_t budget_us,
            const OtaFacts* recovery,ReleaseState* verified) noexcept {
        const auto start=b.now_us();auto last=start;
        const auto remaining=[&]() noexcept -> std::uint64_t {
            const auto now=b.now_us();
            if(now<last || now-start>=budget_us) return 0;
            last=now;return budget_us-(now-start);
        };
        auto before=b.observe();if(!before.ok()) return before.status();
        const auto& f=*before.get();
        ReleaseState committed{};
        if(recovery) {
            if constexpr (requires { b.observe_release(); }) {
                static_assert(noexcept(b.observe_release()));
                auto r=b.observe_release();if(!r.ok()) return r.status();committed=*r.get();
            } else return Status::unauthorized;
        }
        if(auto s=compatible(m,ticket,f,recovery,recovery?&committed:nullptr);s!=Status::ok) return s;
        if(!remaining()) return Status::timeout;
        if(auto s=b.verify_signature(canonical,signature);s!=Status::ok) return s;
        if(!remaining()) return Status::timeout;
        auto image=b.verify_image(f.candidate,m.bytes);if(!image.ok()) return image.status();
        const auto& v=*image.get();
        if(v.image!=m.image || v.partition!=f.candidate || v.bytes!=m.bytes || v.target!=m.target ||
           v.rev_min!=m.rev_min || v.rev_max!=m.rev_max || v.security_version!=m.security_version) return Status::conflict;
        const auto left=remaining();if(!left) return Status::timeout;
        if(auto s=b.health(ticket,left);s!=Status::ok) return s;
        auto after=b.observe();if(!after.ok()) return after.status();
        if(*after.get()!=f) return Status::conflict;
        if(recovery) {
            if constexpr (requires(OtaFacts& live) { b.observe(live); }) {
                static_assert(noexcept(b.observe(std::declval<OtaFacts&>())));
                OtaFacts live{};if(auto s=b.observe(live);s!=Status::ok) return s;
                if(live!=*recovery) return Status::conflict;
                if constexpr (requires { b.observe_release(); }) {
                    auto r=b.observe_release();if(!r.ok()) return r.status();
                    if(*r.get()!=committed) return Status::conflict;
                } else return Status::unauthorized;
            } else return Status::invalid;
        }
        if(!remaining()) return Status::timeout;
        if(verified) *verified=committed;
        return Status::ok;
    }
};
} // namespace luma::lifecycle
