#pragma once
#include "luma/contracts/storage_record.hpp"

namespace luma::lifecycle {
using contracts::Status;
using contracts::Result;
using Digest=std::array<std::uint8_t,32>;
struct OtaBinding {
    Digest image{},data{};
    std::uint64_t lineage{},generation{};
    std::uint32_t schema{},next_id{};
    constexpr bool operator==(const OtaBinding&) const noexcept = default;
};
struct OtaSelection {
    OtaBinding binding;
    std::uint64_t sequence{};
    constexpr bool operator==(const OtaSelection&) const noexcept = default;
};
struct OtaFloor {
    std::uint64_t lineage{},sequence{},generation{};
    std::uint32_t next_id{};
    constexpr bool operator==(const OtaFloor&) const noexcept = default;
};
struct OtaTicket {
    OtaSelection before,after;
    constexpr bool operator==(const OtaTicket&) const noexcept = default;
};
constexpr OtaFloor floor_of(const OtaSelection& s) noexcept {
    return {s.binding.lineage,s.sequence,s.binding.generation,s.binding.next_id};
}
constexpr bool valid(const OtaSelection& s) noexcept {
    return s.sequence && s.binding.lineage && s.binding.generation && s.binding.schema &&
        s.binding.next_id && s.binding.image!=Digest{} && s.binding.data!=Digest{};
}
constexpr bool valid(const OtaTicket& t) noexcept {
    const auto& a=t.before;const auto& b=t.after;
    return valid(a) && valid(b) && a.sequence!=UINT64_MAX && b.sequence==a.sequence+1 &&
        a.binding.generation!=UINT64_MAX && b.binding.generation==a.binding.generation+1 &&
        a.binding.lineage==b.binding.lineage && b.binding.next_id>=a.binding.next_id &&
        a.binding.image!=b.binding.image;
}
// Stable, schema-independent metadata envelope; digest verification is a trusted
// backend obligation. CRC is not authentication. No data payload is parsed here.
class OtaCodec final {
    template<class B> static void put(B& b,std::size_t o,std::uint64_t v,unsigned n) noexcept {
        for(unsigned i=0;i<n;++i) b[o+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    template<class B> static std::uint64_t get(const B& b,std::size_t o,unsigned n) noexcept {
        std::uint64_t v=0;for(unsigned i=0;i<n;++i) v|=std::uint64_t{b[o+i]}<<(8U*i);return v;
    }
    template<class B> static void pack(B& b,std::size_t o,const OtaBinding& s) noexcept {
        for(std::size_t i=0;i<32;++i) {b[o+i]=s.image[i];b[o+32+i]=s.data[i];}
        put(b,o+64,s.lineage,8);put(b,o+72,s.generation,8);put(b,o+80,s.schema,4);put(b,o+84,s.next_id,4);
    }
    template<class B> static OtaBinding unpack(const B& b,std::size_t o) noexcept {
        OtaBinding s{};for(std::size_t i=0;i<32;++i) {s.image[i]=b[o+i];s.data[i]=b[o+32+i];}
        s.lineage=get(b,o+64,8);s.generation=get(b,o+72,8);
        s.schema=static_cast<std::uint32_t>(get(b,o+80,4));s.next_id=static_cast<std::uint32_t>(get(b,o+84,4));return s;
    }
public:
    using Selector=contracts::StorageRecord<88>;
    using Ticket=contracts::StorageRecord<184>;
    static Status encode(Selector::Bytes& out,const OtaSelection& s) noexcept {
        if(!valid(s)) return Status::invalid;
        std::array<std::uint8_t,88> b{};pack(b,0,s.binding);return Selector::encode(out,s.sequence,1,b);
    }
    static Result<OtaSelection> decode(const Selector::Bytes& b) noexcept {
        using R=Result<OtaSelection>;auto m=Selector::inspect(b,true);if(!m.ok()) return R::failure(m.status());
        if(m.get()->schema!=1 || m.get()->length!=88) return R::failure(Status::unsupported);
        OtaSelection s{unpack(b,Selector::payload_offset),m.get()->generation};
        return valid(s)?R::success(std::move(s)):R::failure(Status::invalid);
    }
    static Status encode(Ticket::Bytes& out,const OtaTicket& t) noexcept {
        if(!valid(t)) return Status::invalid;
        std::array<std::uint8_t,184> b{};put(b,0,t.before.sequence,8);pack(b,8,t.before.binding);pack(b,96,t.after.binding);
        return Ticket::encode(out,t.after.sequence,1,b);
    }
    static Result<OtaTicket> decode(const Ticket::Bytes& b) noexcept {
        using R=Result<OtaTicket>;auto m=Ticket::inspect(b,true);if(!m.ok()) return R::failure(m.status());
        if(m.get()->schema!=1 || m.get()->length!=184) return R::failure(Status::unsupported);
        const auto o=Ticket::payload_offset;
        OtaTicket t{{unpack(b,o+8),get(b,o,8)},{unpack(b,o+96),m.get()->generation}};
        return valid(t)?R::success(std::move(t)):R::failure(Status::invalid);
    }
    static Result<OtaSelection> recover(const std::array<Selector::Bytes,2>& slots) noexcept {
        using R=Result<OtaSelection>;std::optional<OtaSelection> best;
        for(const auto& b:slots) {
            if(b[Selector::marker_offset]==0) continue;
            auto r=decode(b);if(!r.ok()) return R::failure(r.status());
            const auto s=*r.get();
            if(best) {
                const OtaTicket pair=s.sequence>best->sequence?OtaTicket{*best,s}:OtaTicket{s,*best};
                if(!valid(pair)) return R::failure(Status::conflict);
            }
            if(!best || s.sequence>best->sequence) best=s;
        }
        return best?R::success(OtaSelection{*best}):R::failure(Status::driver_fault);
    }
};
enum class ImageState : std::uint8_t {pending,valid};
enum class BootAction : std::uint8_t {progress,old_read_only,new_ready};
// A read-only/ready observation is not a lease to admit controls. The owner
// must revalidate the exact selection/floor before mounting or enabling.
struct BootDecision {
    BootAction action;
    OtaSelection selection{};
    OtaFloor floor{};
};
struct OtaFacts {
    Digest running{};
    ImageState state{};
    OtaSelection selected;
    OtaFloor floor;
    OtaCodec::Ticket::Bytes ticket{};
    constexpr bool operator==(const OtaFacts&) const noexcept = default;
};
// Trusted backend owns native boot facts, image eligibility, verified immutable
// data and maintenance/resource claim. All operations bounded and noexcept,
// serialized, no reentry. Mutations compare exact expected facts and durably
// read back, or return failure (possibly ambiguous). One mutation per step;
// only a fresh observation can grant new_ready. No autoformat/erase/release.
// Unbound callers cannot authorize a new-image transition. Production
// composition must select the signed policy (or qualified equivalent).
struct DenyUnboundHandoffPolicy {
    template<class B> Status authorize(B&,const OtaFacts&,const OtaTicket&) const noexcept {return Status::unauthorized;}
};
template<class Backend,class Policy=DenyUnboundHandoffPolicy> class OtaHandoff final {
    Backend& b_;
    [[no_unique_address]] Policy policy_;
    struct Lease {
        Backend& b;Status status;
        static Status acquire(Backend& b,Policy& p) noexcept {
            if constexpr (requires { p.workspace_bytes(); }) {
                static_assert(noexcept(b.claim(p.workspace_bytes())));
                return b.claim(p.workspace_bytes());
            } else return b.claim();
        }
        explicit Lease(Backend& backend,Policy& policy) noexcept:b(backend),status(acquire(b,policy)) {}
        ~Lease(){if(status==Status::ok) b.release();}
        Lease(const Lease&)=delete;Lease& operator=(const Lease&)=delete;
    };
    Status readback(const OtaFacts& expected) noexcept {
        OtaFacts actual{};if(auto s=b_.observe(actual);s!=Status::ok) return s;
        return actual==expected?Status::ok:Status::conflict;
    }
public:
    explicit OtaHandoff(Backend& b,Policy policy={}) noexcept:b_(b),policy_(std::move(policy)) {}
    OtaHandoff(const OtaHandoff&)=delete;OtaHandoff& operator=(const OtaHandoff&)=delete;
    // The migration writer must already have durably staged the exact data
    // under its new binding, preserving stable IDs. This commits its metadata.
    [[nodiscard]] Status stage(const OtaTicket& t) noexcept {
        if(!valid(t)) return Status::invalid;
        Lease l(b_,policy_);if(l.status!=Status::ok) return l.status;
        OtaFacts f{};if(auto s=b_.observe(f);s!=Status::ok) return s;
        if(f.running!=t.after.binding.image || f.state!=ImageState::pending ||
            f.selected!=t.before || f.floor!=floor_of(t.before)) return Status::conflict;
        if(auto s=b_.verify(t.before.binding);s!=Status::ok) return s;
        if(auto s=b_.verify(t.after.binding);s!=Status::ok) return s;
        if(auto s=b_.verify_migration(t);s!=Status::ok) return s;
        if(auto s=policy_.authorize(b_,f,t);s!=Status::ok) return s;
        if(f.ticket[OtaCodec::Ticket::marker_offset]!=0) {
            auto existing=OtaCodec::decode(f.ticket);
            return existing.ok() && *existing.get()==t?Status::ok:Status::conflict;
        }
        OtaCodec::Ticket::Bytes next{};if(auto s=OtaCodec::encode(next,t);s!=Status::ok) return s;
        if(auto s=b_.write_ticket(f,next);s!=Status::ok) return s;
        next[OtaCodec::Ticket::marker_offset]=OtaCodec::Ticket::committed;f.ticket=next;
        return readback(f);
    }
    [[nodiscard]] Result<BootDecision> step() noexcept {
        using R=Result<BootDecision>;
        Lease l(b_,policy_);if(l.status!=Status::ok) return R::failure(l.status);
        OtaFacts f{};if(auto s=b_.observe(f);s!=Status::ok) return R::failure(s);
        // An interrupted ticket cannot authorize any write or new-ready.
        // A verified running valid image may read its exact selected data only.
        if(f.ticket[OtaCodec::Ticket::marker_offset]==0) {
            if(f.state!=ImageState::valid || !valid(f.selected) ||
                f.running!=f.selected.binding.image || f.floor!=floor_of(f.selected))
                return R::failure(Status::conflict);
            if(auto s=b_.verify(f.selected.binding);s!=Status::ok) return R::failure(s);
            return R::success(BootDecision{BootAction::old_read_only,f.selected,f.floor});
        }
        auto ticket=OtaCodec::decode(f.ticket);if(!ticket.ok()) return R::failure(ticket.status());
        const auto& t=*ticket.get();const bool old=f.selected==t.before, next=f.selected==t.after;
        const bool low=f.floor==floor_of(t.before), high=f.floor==floor_of(t.after);
        if((!old && !next) || (!low && !high) || (old && high)) return R::failure(Status::conflict);
        if(f.running==t.before.binding.image) {
            if(f.state!=ImageState::valid) return R::failure(Status::conflict);
            if(auto s=b_.verify(t.before.binding);s!=Status::ok) return R::failure(s);
            return R::success(BootDecision{BootAction::old_read_only,t.before,f.floor});
        }
        if(f.running!=t.after.binding.image) return R::failure(Status::conflict);
        if(auto s=b_.verify(t.before.binding);s!=Status::ok) return R::failure(s);
        if(auto s=b_.verify(t.after.binding);s!=Status::ok) return R::failure(s);
        if(auto s=b_.verify_migration(t);s!=Status::ok) return R::failure(s);
        if(auto s=b_.health(t.after.binding);s!=Status::ok) return R::failure(s);
        if(auto st=policy_.authorize(b_,f,t);st!=Status::ok) return R::failure(st);
        Status s=Status::conflict;
        if(f.state==ImageState::pending) {
            if(!old || !low) return R::failure(Status::conflict);
            s=b_.mark_valid(f);f.state=ImageState::valid;
        } else if(f.state==ImageState::valid) {
            if(old) {s=b_.select(f,t.after);f.selected=t.after;}
            else if(low) {s=b_.advance_floor(f,floor_of(t.after));f.floor=floor_of(t.after);}
            else {
                if constexpr (requires { policy_.finish(b_,f,t); }) {
                    auto done=policy_.finish(b_,f,t);if(!done.ok()) return R::failure(done.status());
                    if(!*done.get()) return R::success(BootDecision{BootAction::progress});
                } else return R::failure(Status::unauthorized);
                return R::success(BootDecision{BootAction::new_ready,t.after,f.floor});
            }
        }
        if(s!=Status::ok) return R::failure(s);
        if(auto st=readback(f);st!=Status::ok) return R::failure(st);
        return R::success(BootDecision{BootAction::progress});
    }
};
} // namespace luma::lifecycle
