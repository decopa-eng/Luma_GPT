#pragma once
#include "luma/lifecycle/ota_admission.hpp"

namespace luma::lifecycle {
// Immutable original intent. Not an authorization or proof of signature.
struct InstallIntent {
    ReleaseState predecessor{};
    ManifestCodec::Bytes manifest{};
    OtaTicket ticket{};
    OtaPartition running{},candidate{};
    constexpr bool operator==(const InstallIntent&) const noexcept=default;
};
class InstallIntentCodec final {
    template<class B> static void put(B& b,std::size_t o,std::uint64_t v,unsigned n) noexcept {
        for(unsigned i=0;i<n;++i) b[o+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    template<class B> static std::uint64_t get(const B& b,std::size_t o,unsigned n) noexcept {
        std::uint64_t v=0;for(unsigned i=0;i<n;++i) v|=std::uint64_t{b[o+i]}<<(8U*i);return v;
    }
    static bool partition(OtaPartition p) noexcept {
        return p.slot<2 && p.offset && p.size && p.size<=UINT32_MAX-p.offset;
    }
public:
    // Canonical LE predecessor (120), manifest (104), nested committed ticket
    // (205), running and candidate partitions (9 each). No object padding.
    using Record=contracts::StorageRecord<447>;
    static bool valid_intent(const InstallIntent& i) noexcept {
        if(!valid(i.ticket) || !release_valid(i.predecessor) || i.predecessor.sequence==UINT64_MAX ||
           i.predecessor.lineage!=i.ticket.before.binding.lineage || !partition(i.running) || !partition(i.candidate) ||
           i.running.slot==i.candidate.slot || !(i.running.offset+i.running.size<=i.candidate.offset ||
               i.candidate.offset+i.candidate.size<=i.running.offset)) return false;
        auto before=ManifestCodec::decode(i.predecessor.manifest);auto after=ManifestCodec::decode(i.manifest);
        if(!before.ok() || !after.ok()) return false;
        const auto& a=*before.get();const auto& b=*after.get();
        return release_advances(i.predecessor,{i.predecessor.sequence+1,i.predecessor.lineage,i.manifest}) &&
            a.image==i.ticket.before.binding.image && a.write_schema==i.ticket.before.binding.schema && a.bytes<=i.running.size &&
            b.image==i.ticket.after.binding.image && b.write_schema==i.ticket.after.binding.schema && b.bytes<=i.candidate.size &&
            a.write_schema>=b.read_min && a.write_schema<=b.read_max;
    }
    static Status encode(Record::Bytes& out,const InstallIntent& i) noexcept {
        if(!valid_intent(i)) return Status::invalid;
        std::array<std::uint8_t,447> p{};put(p,0,i.predecessor.sequence,8);put(p,8,i.predecessor.lineage,8);
        for(std::size_t k=0;k<104;++k) {p[16+k]=i.predecessor.manifest[k];p[120+k]=i.manifest[k];}
        OtaCodec::Ticket::Bytes ticket{};if(auto s=OtaCodec::encode(ticket,i.ticket);s!=Status::ok) return s;
        ticket[OtaCodec::Ticket::marker_offset]=OtaCodec::Ticket::committed;
        for(std::size_t k=0;k<ticket.size();++k) p[224+k]=ticket[k];
        put(p,429,i.running.offset,4);put(p,433,i.running.size,4);p[437]=i.running.slot;
        put(p,438,i.candidate.offset,4);put(p,442,i.candidate.size,4);p[446]=i.candidate.slot;
        return Record::encode(out,i.predecessor.sequence+1,1,p);
    }
    static Result<InstallIntent> decode(const Record::Bytes& b) noexcept {
        using R=Result<InstallIntent>;auto meta=Record::inspect(b,true);if(!meta.ok()) return R::failure(meta.status());
        if(meta.get()->schema!=1 || meta.get()->length!=447) return R::failure(Status::unsupported);
        const auto p=std::span<const std::uint8_t>(b).subspan(Record::payload_offset,447);
        InstallIntent i{};i.predecessor.sequence=get(p,0,8);i.predecessor.lineage=get(p,8,8);
        for(std::size_t k=0;k<104;++k) {i.predecessor.manifest[k]=p[16+k];i.manifest[k]=p[120+k];}
        OtaCodec::Ticket::Bytes raw{};for(std::size_t k=0;k<raw.size();++k) raw[k]=p[224+k];
        auto t=OtaCodec::decode(raw);if(!t.ok()) return R::failure(t.status());i.ticket=*t.get();
        i.running={static_cast<std::uint32_t>(get(p,429,4)),static_cast<std::uint32_t>(get(p,433,4)),p[437]};
        i.candidate={static_cast<std::uint32_t>(get(p,438,4)),static_cast<std::uint32_t>(get(p,442,4)),p[446]};
        if(!valid_intent(i) || meta.get()->generation!=i.predecessor.sequence+1) return R::failure(Status::conflict);
        return R::success(std::move(i));
    }
};
} // namespace luma::lifecycle
