#pragma once
#include "luma/lifecycle/ota_admission.hpp"

namespace luma::lifecycle {
// Independent trusted journal domain. CRC detects torn/corrupt records, not
// malicious substitution or rollback of this entire domain. No autoformat.
class ReleaseJournal final {
public:
    using Record=contracts::StorageRecord<112>;
    using Medium=std::array<Record::Bytes,2>;
    struct Selected {ReleaseState state;std::uint8_t slot;};
    struct Plan {Record::Bytes bytes;std::uint8_t slot;};
    static Status encode(Record::Bytes& out,const ReleaseState& s) noexcept {
        if(!release_valid(s)) return Status::invalid;
        std::array<std::uint8_t,112> p{};
        for(unsigned i=0;i<8;++i) p[i]=static_cast<std::uint8_t>(s.lineage>>(8U*i));
        for(std::size_t i=0;i<s.manifest.size();++i) p[8+i]=s.manifest[i];
        return Record::encode(out,s.sequence,1,p);
    }
    static Result<ReleaseState> decode(const Record::Bytes& b) noexcept {
        using R=Result<ReleaseState>;
        auto meta=Record::inspect(b,true);if(!meta.ok()) return R::failure(meta.status());
        if(meta.get()->schema!=1 || meta.get()->length!=112) return R::failure(Status::unsupported);
        ReleaseState s{};s.sequence=meta.get()->generation;
        for(unsigned i=0;i<8;++i) s.lineage|=std::uint64_t{b[Record::payload_offset+i]}<<(8U*i);
        for(std::size_t i=0;i<s.manifest.size();++i) s.manifest[i]=b[Record::payload_offset+8+i];
        return release_valid(s)?R::success(std::move(s)):R::failure(Status::invalid);
    }
    static Result<Selected> recover(const Medium& m,std::uint64_t lineage) noexcept {
        using R=Result<Selected>;
        if(!lineage) return R::failure(Status::invalid);
        std::optional<Selected> best;
        for(std::uint8_t i=0;i<2;++i) {
            if(m[i][Record::marker_offset]==0) continue;
            auto r=decode(m[i]);if(!r.ok()) return R::failure(r.status());
            const auto& s=*r.get();if(s.lineage!=lineage) return R::failure(Status::conflict);
            if(best && !(s.sequence>best->state.sequence?release_advances(best->state,s):release_advances(s,best->state)))
                return R::failure(Status::conflict);
            if(!best || s.sequence>best->state.sequence) best=Selected{s,i};
        }
        return best?R::success(Selected{*best}):R::failure(Status::driver_fault);
    }
    static Result<Plan> initialize(const Medium& m,const ReleaseState& initial) noexcept {
        using R=Result<Plan>;
        if(initial.sequence!=1) return R::failure(Status::invalid);
        for(const auto& b:m) for(auto byte:b) if(byte) return R::failure(Status::conflict);
        Plan p{};auto s=encode(p.bytes,initial);
        return s==Status::ok?R::success(std::move(p)):R::failure(s);
    }
    static Result<Plan> prepare(const Medium& m,const ReleaseState& expected,const ReleaseState& next) noexcept {
        using R=Result<Plan>;
        auto live=recover(m,expected.lineage);if(!live.ok()) return R::failure(live.status());
        if(live.get()->state!=expected || !release_advances(expected,next)) return R::failure(Status::conflict);
        Plan p{};p.slot=static_cast<std::uint8_t>(1U-live.get()->slot);auto s=encode(p.bytes,next);
        return s==Status::ok?R::success(std::move(p)):R::failure(s);
    }
};
} // namespace luma::lifecycle
