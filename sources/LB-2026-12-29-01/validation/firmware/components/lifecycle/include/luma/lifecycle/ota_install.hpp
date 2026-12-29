#pragma once
#include "luma/lifecycle/ota_admission.hpp"

namespace luma::lifecycle {
// Trusted snapshot, not request-supplied metadata. Boot is the actual selected
// next-boot partition. Recyclable excludes every rollback-protected slot.
struct InstallFacts {
    OtaPartition running{},candidate{},boot{};
    OtaSelection selected{};
    OtaFloor floor{};
    ReleaseState release{};
    Digest profile{},running_image{};
    std::uint64_t boot_epoch{},policy_epoch{};
    std::uint32_t flash_bytes{},image_limit{},hardware_security_floor{};
    std::uint16_t revision{};
    OtaTarget target{};
    bool current_valid{},profile_qualified{},recyclable{},maintenance{};
    constexpr bool operator==(const InstallFacts&) const noexcept = default;
};
// Synchronous cold-path transaction. Backend claim must exclusively cover
// native partition/boot state, immutable verified bytes, trust, maintenance,
// admitted scratch and all IO until release. Mutators compare the expected
// facts atomically and enforce their own bounded timeouts. No resumable grant.
// Caller serializes Scratch users on one task; this is not a thread-safe pool.
// Source is immutable for the call; read returns success only for a full span.
// All source and backend calls must enforce bounded timeouts; the portable
// clock check detects overruns but cannot interrupt an unbounded native call.
// A reset/ambiguous write requires a fresh explicitly authorized full restart;
// if boot already changed, do not erase or retry. Never select before digest
// and actual image-header verification. No actual native flash driver here.
// Lower-level writer retained for existing portable fixtures. The explicit
// intent-bound composition supplies a policy; no native composition qualified.
struct DenyUnboundInstallIntent {
    template<class B> Status prepare(B&,const InstallFacts&,const ManifestCodec::Bytes&,std::uint64_t) const noexcept {return Status::unauthorized;}
    template<class B> Status check(B&,const InstallFacts&,const ManifestCodec::Bytes&) const noexcept {return Status::unauthorized;}
    constexpr std::size_t workspace_bytes() const noexcept {return 0;}
};
template<std::size_t Chunk=1024> class OtaInstaller final {
    static_assert(Chunk>0 && Chunk<=1024);
    static constexpr bool fits(OtaPartition p,std::uint32_t flash) noexcept {
        return p.slot<2 && p.offset && p.size && p.offset<=flash && p.size<=flash-p.offset;
    }
    static Status compatible(const OtaManifest& m,const ManifestCodec::Bytes& raw,const InstallFacts& f,bool selected_boot=false) noexcept {
        if(!f.current_valid || !f.profile_qualified || !f.recyclable || !f.boot_epoch || !f.policy_epoch)
            return Status::unauthorized;
        if(!f.maintenance) return Status::busy;
        if(f.boot!=(selected_boot?f.candidate:f.running) || !fits(f.running,f.flash_bytes) || !fits(f.candidate,f.flash_bytes) ||
           f.running.slot==f.candidate.slot ||
           !(f.running.offset+f.running.size<=f.candidate.offset || f.candidate.offset+f.candidate.size<=f.running.offset))
            return Status::conflict;
        if(!f.image_limit || m.bytes>f.image_limit || m.bytes>f.candidate.size) return Status::resource_limit;
        if(!valid(f.selected) || f.floor!=floor_of(f.selected) || !release_valid(f.release) ||
           f.release.lineage!=f.selected.binding.lineage || f.release.sequence==UINT64_MAX ||
           f.selected.sequence==UINT64_MAX || f.selected.binding.generation==UINT64_MAX)
            return Status::conflict;
        auto old=ManifestCodec::decode(f.release.manifest);if(!old.ok()) return old.status();
        if(old.get()->image!=f.selected.binding.image || old.get()->image!=f.running_image || old.get()->target!=f.target || old.get()->profile!=f.profile ||
           f.revision<old.get()->rev_min || f.revision>old.get()->rev_max || old.get()->bytes>f.running.size ||
           old.get()->security_version<f.hardware_security_floor || old.get()->write_schema!=f.selected.binding.schema ||
           m.target!=f.target || m.profile!=f.profile || f.revision<m.rev_min || f.revision>m.rev_max ||
           m.security_version<f.hardware_security_floor || f.selected.binding.schema<m.read_min || f.selected.binding.schema>m.read_max)
            return Status::conflict;
        const ReleaseState next{f.release.sequence+1,f.release.lineage,raw};
        return release_advances(f.release,next)?Status::ok:Status::conflict;
    }
public:
    class Scratch final {
        friend class OtaInstaller;
        std::array<std::uint8_t,Chunk> data_{},readback_{};
        bool busy_{};
    public:
        Scratch() noexcept=default;
        Scratch(const Scratch&)=delete;
        Scratch& operator=(const Scratch&)=delete;
    };
    // Read-only reconciliation before reboot. Expected ticket, predecessor
    // release and candidate slot identify the operation, not an authorization.
    // Staged data and migration are independently verified by SignedOtaHandoff.
    // Native boot eligibility must be verified under this claim. No writes.
    template<class Backend,class Intent=DenyUnboundInstallIntent>
    [[nodiscard]] static Status reconcile(Backend& b,std::span<const std::uint8_t> raw,
            std::span<const std::uint8_t> signature,const OtaTicket& ticket,
            const ReleaseState& predecessor,OtaPartition candidate,std::uint64_t budget,Intent intent={}) noexcept {
        static_assert(noexcept(b.claim(std::size_t{})) && noexcept(b.release()) && noexcept(b.observe_install()) &&
            noexcept(b.now_us()) && noexcept(b.verify_signature(ManifestCodec::Bytes{},signature)) &&
            noexcept(b.verify_selected_boot(InstallFacts{},std::uint32_t{},std::uint64_t{})));
        if(signature.empty() || signature.size()>512 || !budget || !valid(ticket)) return Status::invalid;
        auto decoded=ManifestCodec::decode(raw);if(!decoded.ok()) return decoded.status();
        const auto& m=*decoded.get();auto canonical=ManifestCodec::encode(m);if(!canonical.ok()) return canonical.status();
        if(auto st=b.claim(intent.workspace_bytes());st!=Status::ok) return st;
        struct Release {Backend& b;~Release(){b.release();}} release{b};
        const auto start=b.now_us();auto last=start;
        auto remaining=[&]() noexcept -> std::uint64_t {
            const auto now=b.now_us();if(now<last || now-start>=budget) return 0;
            last=now;return budget-(now-start);
        };
        auto initial=b.observe_install();if(!initial.ok()) return initial.status();
        const auto& f=*initial.get();
        if(f.selected!=ticket.before || f.release!=predecessor || f.candidate!=candidate ||
           m.image!=ticket.after.binding.image || m.write_schema!=ticket.after.binding.schema) return Status::conflict;
        if(auto st=compatible(m,*canonical.get(),f,true);st!=Status::ok) return st;
        if(!remaining()) return Status::timeout;
        const auto signature_status=b.verify_signature(*canonical.get(),signature);
        if(signature_status!=Status::ok) return signature_status;
        auto fresh=[&]() noexcept {
            auto live=b.observe_install();if(!live.ok()) return live.status();
            if(*live.get()!=f) return Status::conflict;
            return intent.check(b,f,*canonical.get());
        };
        if(auto st=fresh();st!=Status::ok) return st;
        const auto left=remaining();if(!left) return Status::timeout;
        auto verified=b.verify_selected_boot(f,m.bytes,left);if(!verified.ok()) return verified.status();
        const auto& v=*verified.get();
        if(!(v.image==m.image && v.partition==candidate && v.bytes==m.bytes && v.target==m.target &&
             v.rev_min==m.rev_min && v.rev_max==m.rev_max && v.security_version==m.security_version)) return Status::conflict;
        if(auto st=fresh();st!=Status::ok) return st;
        return remaining()!=0?Status::ok:Status::timeout;
    }
    template<class Backend,class Source,class Intent=DenyUnboundInstallIntent>
    [[nodiscard]] static Status install(Backend& b,Source& source,Scratch& scratch,
            std::span<const std::uint8_t> raw,std::span<const std::uint8_t> signature,std::uint64_t budget,Intent intent={}) noexcept {
        static_assert(noexcept(b.claim(sizeof(Scratch))) && noexcept(b.release()) && noexcept(b.observe_install()) &&
            noexcept(b.now_us()) && noexcept(b.verify_signature(ManifestCodec::Bytes{},signature)) &&
            noexcept(source.read(std::uint32_t{},std::span<std::uint8_t>{},std::uint64_t{})) &&
            noexcept(b.erase_inactive(InstallFacts{},std::uint64_t{})) &&
            noexcept(b.write_inactive(InstallFacts{},std::uint32_t{},std::span<const std::uint8_t>{},std::uint64_t{})) &&
            noexcept(b.read_inactive(InstallFacts{},std::uint32_t{},std::span<std::uint8_t>{},std::uint64_t{})) &&
            noexcept(b.verify_inactive(InstallFacts{},std::uint32_t{},std::uint64_t{})) &&
            noexcept(b.select_boot(InstallFacts{},OtaVerifiedImage{},std::uint64_t{})));
        if(signature.empty() || signature.size()>512 || !budget) return Status::invalid;
        auto decoded=ManifestCodec::decode(raw);if(!decoded.ok()) return decoded.status();
        const auto& m=*decoded.get();auto canonical=ManifestCodec::encode(m);if(!canonical.ok()) return canonical.status();
        if(scratch.busy_) return Status::busy;
        scratch.busy_=true;
        struct Clear {Scratch& s;~Clear(){s.busy_=false;}} clear{scratch};
        if(intent.workspace_bytes()>SIZE_MAX-sizeof(Scratch)) return Status::resource_limit;
        if(auto st=b.claim(sizeof(Scratch)+intent.workspace_bytes());st!=Status::ok) return st;
        struct Release {Backend& b;~Release(){b.release();}} release{b};
        const auto start=b.now_us();auto last=start;
        auto remaining=[&]() noexcept -> std::uint64_t {
            const auto now=b.now_us();if(now<last || now-start>=budget) return 0;
            last=now;return budget-(now-start);
        };
        auto initial=b.observe_install();if(!initial.ok()) return initial.status();
        const auto& f=*initial.get();
        if(auto st=compatible(m,*canonical.get(),f);st!=Status::ok) return st;
        if(!remaining()) return Status::timeout;
        if(auto st=b.verify_signature(*canonical.get(),signature);st!=Status::ok) return st;
        auto fresh=[&]() noexcept {
            auto actual=b.observe_install();if(!actual.ok()) return actual.status();
            if(*actual.get()!=f) return Status::conflict;
            return intent.check(b,f,*canonical.get());
        };
        auto prior=b.observe_install();if(!prior.ok()) return prior.status();
        if(*prior.get()!=f) return Status::conflict;
        auto left=remaining();if(!left) return Status::timeout;
        if(auto st=intent.prepare(b,f,*canonical.get(),left);st!=Status::ok) return st;
        if(auto st=fresh();st!=Status::ok) return st;
        left=remaining();if(!left) return Status::timeout;
        if(auto st=b.erase_inactive(f,left);st!=Status::ok) return st;
        for(std::uint32_t offset=0;offset<m.bytes;) {
            const auto n=static_cast<std::size_t>(m.bytes-offset)<Chunk?static_cast<std::size_t>(m.bytes-offset):Chunk;
            auto data=std::span<std::uint8_t>(scratch.data_).first(n);
            auto back=std::span<std::uint8_t>(scratch.readback_).first(n);
            left=remaining();if(!left) return Status::timeout;
            for(auto& byte:data) byte=0;
            if(auto st=source.read(offset,data,left);st!=Status::ok) return st;
            if(auto st=fresh();st!=Status::ok) return st;
            left=remaining();if(!left) return Status::timeout;
            if(auto st=b.write_inactive(f,offset,data,left);st!=Status::ok) return st;
            for(std::size_t i=0;i<n;++i) back[i]=static_cast<std::uint8_t>(data[i]^0xffU);
            left=remaining();if(!left) return Status::timeout;
            if(auto st=b.read_inactive(f,offset,back,left);st!=Status::ok) return st;
            for(std::size_t i=0;i<n;++i) if(back[i]!=data[i]) return Status::conflict;
            offset+=static_cast<std::uint32_t>(n);
        }
        if(auto st=fresh();st!=Status::ok) return st;
        left=remaining();if(!left) return Status::timeout;
        auto verified=b.verify_inactive(f,m.bytes,left);if(!verified.ok()) return verified.status();
        const auto& v=*verified.get();
        if(v.image!=m.image || v.partition!=f.candidate || v.bytes!=m.bytes || v.target!=m.target ||
           v.rev_min!=m.rev_min || v.rev_max!=m.rev_max || v.security_version!=m.security_version) return Status::conflict;
        if(auto st=fresh();st!=Status::ok) return st;
        left=remaining();if(!left) return Status::timeout;
        if(auto st=b.select_boot(f,v,left);st!=Status::ok) return st;
        auto expected=f;expected.boot=f.candidate;
        auto actual=b.observe_install();if(!actual.ok()) return actual.status();
        if(*actual.get()!=expected) return Status::conflict;
        if(auto st=intent.check(b,expected,*canonical.get());st!=Status::ok) return st;
        return remaining()?Status::ok:Status::timeout;
    }
};
} // namespace luma::lifecycle
