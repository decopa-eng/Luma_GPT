#pragma once
#include "luma/storage/preset_history_port.hpp"

namespace luma::storage {
// Bounded evidence, not a second selector or recovery authority. Native
// backend must authenticate the exact scope (retired release/intent), origin
// and independently anchored record, and enforce same-claim durable CAS,
// retention policy, resource admission and bounded IO. SHA-256 identity is
// supplied by the qualified backend; CRC is not authentication.
template<std::size_t Slots> class HistoryCheckpoint final {
    using H=PresetHistory<Slots>;
    using F=HistoryFloor<Slots>;
    using Status=contracts::Status;
    using Floor=typename H::Floor;
    using State=typename H::State;
    using Catalog=typename H::Catalog;
    using Action=typename H::Action;
public:
    using Digest=std::array<std::uint8_t,32>;
    struct Endpoint {Floor floor{};Digest digest{};};
    struct Entry {Digest scope{};Endpoint origin{},tip{};Digest origin_state{},tip_state{};};
    using Record=contracts::StorageRecord<216>;
    class Workspace final {
        friend class HistoryCheckpoint;
        typename Record::Bytes prior_{},staged_{},readback_{};
        Catalog current_{},previous_{};
        bool busy_{};
    public:
        Workspace() noexcept=default;
        Workspace(const Workspace&)=delete;
        Workspace& operator=(const Workspace&)=delete;
    };
    static bool equal(const Endpoint& a,const Endpoint& b) noexcept {
        return F::equal(a.floor,b.floor) && a.digest==b.digest;
    }
private:
    static bool nonzero(const Digest& d) noexcept {for(auto b:d) if(b) return true;return false;}
    static bool valid(const Endpoint& e) noexcept {
        return e.floor.lineage && e.floor.sequence && e.floor.generation && e.floor.next_id && nonzero(e.digest);
    }
    static bool follows(const Endpoint& a,const Endpoint& b) noexcept {
        return valid(a) && valid(b) && a.floor.lineage==b.floor.lineage && b.floor.sequence>=a.floor.sequence &&
            b.floor.generation>=a.floor.generation && b.floor.generation-a.floor.generation<=b.floor.sequence-a.floor.sequence &&
            b.floor.next_id>=a.floor.next_id && (b.floor.generation!=a.floor.generation ||
            (b.floor.next_id==a.floor.next_id && b.digest==a.digest));
    }
    template<class B> static void put(B& b,std::size_t o,std::uint64_t v,unsigned n) noexcept {
        for(unsigned k=0;k<n;++k) b[o+k]=static_cast<std::uint8_t>(v>>(8U*k));
    }
    template<class B> static std::uint64_t get(const B& b,std::size_t o,unsigned n) noexcept {
        std::uint64_t v=0;for(unsigned k=0;k<n;++k) v|=std::uint64_t{b[o+k]}<<(8U*k);return v;
    }
    template<class B> static void pack(B& b,std::size_t o,const Endpoint& e) noexcept {
        put(b,o,e.floor.lineage,8);put(b,o+8,e.floor.sequence,8);put(b,o+16,e.floor.generation,8);put(b,o+24,e.floor.next_id,4);
        for(std::size_t k=0;k<32;++k) b[o+28+k]=e.digest[k];
    }
    template<class B> static Endpoint unpack(const B& b,std::size_t o) noexcept {
        Endpoint e{{get(b,o,8),get(b,o+8,8),get(b,o+16,8),static_cast<std::uint32_t>(get(b,o+24,4))},{}};
        for(std::size_t k=0;k<32;++k) e.digest[k]=b[o+28+k];
        return e;
    }
    template<class B> struct Lease {
        B& b;Workspace& w;Status status{Status::busy};
        Lease(B& backend,Workspace& workspace) noexcept:b(backend),w(workspace) {
            if(w.busy_) return;
            w.busy_=true;status=b.reserve_checkpoint(sizeof(Workspace));if(status!=Status::ok) w.busy_=false;
        }
        ~Lease(){if(status==Status::ok){b.release_checkpoint();w.busy_=false;}}
        Lease(const Lease&)=delete;
        Lease& operator=(const Lease&)=delete;
    };
    template<class B> struct Deadline {
        B& b;std::uint64_t start,last,budget;
        explicit Deadline(B& backend,std::uint64_t max) noexcept:b(backend),start(b.now_us()),last(start),budget(max){}
        std::uint64_t left() noexcept {const auto n=b.now_us();if(n<last || n-start>=budget) return 0;last=n;return budget-(n-start);}
    };
public:
    static Status encode(typename Record::Bytes& out,const Entry& e) noexcept {
        if(!nonzero(e.scope) || !nonzero(e.origin_state) || !nonzero(e.tip_state) || !follows(e.origin,e.tip) || (equal(e.origin,e.tip) && e.origin_state!=e.tip_state)) return Status::invalid;
        std::array<std::uint8_t,216> payload{};for(std::size_t k=0;k<32;++k) payload[k]=e.scope[k];
        pack(payload,32,e.origin);pack(payload,92,e.tip);
        for(std::size_t k=0;k<32;++k){payload[152+k]=e.origin_state[k];payload[184+k]=e.tip_state[k];}
        return Record::encode(out,e.tip.floor.sequence,1,payload);
    }
    static contracts::Result<Entry> decode(const typename Record::Bytes& raw) noexcept {
        using R=contracts::Result<Entry>;auto meta=Record::inspect(raw,true);if(!meta.ok()) return R::failure(meta.status());
        if(meta.get()->schema!=1 || meta.get()->length!=216) return R::failure(Status::unsupported);
        const auto p=std::span<const std::uint8_t>(raw).subspan(Record::payload_offset,216);Entry e{};
        for(std::size_t k=0;k<32;++k) e.scope[k]=p[k];
        e.origin=unpack(p,32);e.tip=unpack(p,92);
        for(std::size_t k=0;k<32;++k){e.origin_state[k]=p[152+k];e.tip_state[k]=p[184+k];}
        if(!nonzero(e.scope) || !nonzero(e.origin_state) || !nonzero(e.tip_state) || !follows(e.origin,e.tip) || meta.get()->generation!=e.tip.floor.sequence || (equal(e.origin,e.tip) && e.origin_state!=e.tip_state)) return R::failure(Status::conflict);
        return R::success(std::move(e));
    }
    // For an opted-in writer, this gate runs inside the existing storage
    // claim and scratch lease, before any next data/selector write. A pending
    // unsealed edge must be reconciled first. No extra medium snapshot needed.
    template<class B> static Status verify_edit_gate(B& b,Workspace& w,const Digest& scope,
            const Endpoint& origin,Floor current,std::span<const std::uint8_t> selected,
            std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained,
            Action action,std::uint64_t budget) noexcept {
        if(!budget) return Status::invalid;
        Lease<B> lease(b,w);if(lease.status!=Status::ok) return lease.status;
        Deadline<B> d(b,budget);
        w.prior_.fill(0xff);auto left=d.left();if(!left) return Status::timeout;
        if(auto s=b.read_checkpoint(w.prior_,left);s!=Status::ok) return s;
        auto old=decode(w.prior_);
        if(!old.ok() || old.get()->scope!=scope || !equal(old.get()->origin,origin) ||
            !F::equal(old.get()->tip.floor,current)) return Status::conflict;
        auto hash=[&](std::span<const std::uint8_t> bytes,Digest& out) noexcept {
            const auto time=d.left();if(!time) return Status::timeout;
            out={};return b.hash_bytes(bytes,out,time);
        };
        Digest data{},a{},r{},state{};
        if(auto s=hash(selected,data);s!=Status::ok) return s;
        if(auto s=hash(selector,a);s!=Status::ok) return s;
        if(auto s=hash(retained,r);s!=Status::ok) return s;
        std::array<std::uint8_t,64> pair{};
        for(std::size_t k=0;k<32;++k){pair[k]=a[k];pair[32+k]=r[k];}
        if(auto s=hash(pair,state);s!=Status::ok) return s;
        if(data!=old.get()->tip.digest || state!=old.get()->tip_state) return Status::conflict;
        left=d.left();if(!left) return Status::timeout;
        if(auto s=b.authorize_checkpoint(old.get(),*old.get(),action,left);s!=Status::ok) return s;
        for(std::size_t k=0;k<w.prior_.size();++k) w.readback_[k]=static_cast<std::uint8_t>(w.prior_[k]^0xffU);
        left=d.left();if(!left) return Status::timeout;
        if(auto s=b.read_checkpoint(w.readback_,left);s!=Status::ok) return s;
        if(w.readback_!=w.prior_) return Status::conflict;
        return d.left()?Status::ok:Status::timeout;
    }
    // Explicit same-schema retirement rotation. The old exact checkpoint is
    // the expected CAS predecessor, never a caller-supplied trust grant.
    // authorize_scope_rotation must independently bind it to the previous
    // trusted scope and the new retired intent, including retained old media,
    // exact new release/image/slot/schema/floor, no pending action and fresh
    // rotation authority. On ACK reconciliation it must prove the retained
    // predecessor record independently, not just the new anchor. No erase.
    template<class P,class B> static Status rotate(P& port,const void* who,B& b,Workspace& w,
            const typename Record::Bytes& predecessor,const Digest& scope,const Endpoint& current,
            std::uint64_t budget) noexcept {
        static_assert(noexcept(b.authorize_scope_rotation(predecessor,std::declval<const Entry&>(),budget)));
        if(!budget || !nonzero(scope)) return Status::invalid;
        Lease<B> lease(b,w);if(lease.status!=Status::ok) return lease.status;
        Deadline<B> d(b,budget);
        auto old=decode(predecessor);
        if(!old.ok() || old.get()->scope==scope || !valid(current) ||
            !F::advances(old.get()->tip.floor,current.floor) ||
            current.floor.generation==old.get()->tip.floor.generation ||
            current.floor.next_id!=old.get()->tip.floor.next_id ||
            current.digest!=old.get()->tip.digest) return Status::conflict;
        auto read=[&](typename Record::Bytes& out) noexcept {
            const auto left=d.left();if(!left) return Status::timeout;
            return b.read_checkpoint(out,left);
        };
        auto hash=[&](std::span<const std::uint8_t> bytes,Digest& out) noexcept {
            const auto left=d.left();if(!left) return Status::timeout;
            out={};return b.hash_bytes(bytes,out,left);
        };
        Entry next{scope,current,current};
        auto observe=[&](Digest& state) noexcept {
            State live{};
            auto inspect=[&](std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained) noexcept {
                Digest a{},r{};if(auto st=hash(selector,a);st!=Status::ok) return st;
                if(auto st=hash(retained,r);st!=Status::ok) return st;
                std::array<std::uint8_t,64> pair{};
                for(std::size_t k=0;k<32;++k){pair[k]=a[k];pair[k+32]=r[k];}
                return hash(pair,state);
            };
            if(auto st=port.observe_checkpoint(who,current.floor,nullptr,live,w.current_,inspect);st!=Status::ok) return st;
            Digest actual{};if(auto st=hash(w.current_,actual);st!=Status::ok) return st;
            return F::equal(live.floor,current.floor) && actual==current.digest && nonzero(state)?Status::ok:Status::conflict;
        };
        w.prior_.fill(0xff);if(auto st=read(w.prior_);st!=Status::ok) return st;
        if(auto st=observe(next.tip_state);st!=Status::ok) return st;
        next.origin_state=next.tip_state;
        if(auto st=encode(w.staged_,next);st!=Status::ok) return st;
        w.staged_[Record::marker_offset]=Record::committed;
        const bool already=w.prior_==w.staged_;
        if(!already && w.prior_!=predecessor) return Status::conflict;
        auto authorize=[&]() noexcept {
            const auto left=d.left();if(!left) return Status::timeout;
            return b.authorize_scope_rotation(predecessor,next,left);
        };
        auto fresh=[&]() noexcept {
            Digest state{};if(auto st=observe(state);st!=Status::ok) return st;
            return state==next.tip_state?Status::ok:Status::conflict;
        };
        auto exact=[&](const typename Record::Bytes& expected) noexcept {
            for(std::size_t k=0;k<expected.size();++k) w.readback_[k]=static_cast<std::uint8_t>(expected[k]^0xffU);
            if(auto st=read(w.readback_);st!=Status::ok) return st;
            return w.readback_==expected?Status::ok:Status::conflict;
        };
        if(auto st=authorize();st!=Status::ok) return st;
        if(auto st=fresh();st!=Status::ok) return st;
        if(auto st=exact(w.prior_);st!=Status::ok) return st;
        if(!already) {
            w.staged_[Record::marker_offset]=0;
            const auto left=d.left();if(!left) return Status::timeout;
            if(auto st=b.commit_checkpoint(w.prior_,w.staged_,left);st!=Status::ok) return st;
            w.staged_[Record::marker_offset]=Record::committed;
            if(auto st=exact(w.staged_);st!=Status::ok) return st;
        }
        if(auto st=authorize();st!=Status::ok) return st;
        if(auto st=fresh();st!=Status::ok) return st;
        if(auto st=exact(w.staged_);st!=Status::ok) return st;
        return d.left()?Status::ok:Status::timeout;
    }
    // Existing port must be claimed by who for the full call. Backend must
    // admit checkpoint workspace simultaneously with port scratch. A missing
    // or stale checkpoint cannot authorize another edit. The composition must
    // seal each completed edge before allowing the next one; gap fails closed.
    // verify_only never writes. Initialization requires exact origin==current
    // plus independent first-use authorization, not just an empty marker.
    template<class P,class B> static Status run(P& port,const void* who,B& b,Workspace& w,
            const Digest& scope,const Endpoint& origin,const Endpoint& expected,Action action,
            std::uint64_t budget,bool verify_only=false) noexcept {
        static_assert(noexcept(b.reserve_checkpoint(sizeof(Workspace))) && noexcept(b.release_checkpoint()) &&
            noexcept(b.now_us()) && noexcept(b.read_checkpoint(w.prior_,budget)) &&
            noexcept(b.hash_bytes(std::span<const std::uint8_t>{},std::declval<Digest&>(),budget)) &&
            noexcept(b.authorize_checkpoint(static_cast<const Entry*>(nullptr),std::declval<const Entry&>(),action,budget)) &&
            noexcept(b.commit_checkpoint(w.prior_,w.staged_,budget)));
        if(!nonzero(scope) || !follows(origin,expected) || !budget) return Status::invalid;
        Lease<B> lease(b,w);if(lease.status!=Status::ok) return lease.status;
        Deadline<B> d(b,budget);
        auto read=[&](typename Record::Bytes& out) noexcept {
            auto left=d.left();if(!left) return Status::timeout;
            return b.read_checkpoint(out,left);
        };
        w.prior_.fill(0xff);if(auto s=read(w.prior_);s!=Status::ok) return s;
        const bool blank=w.prior_==typename Record::Bytes{};
        Entry next{scope,origin,expected};
        auto old=decode(w.prior_);
        if(!blank && (!old.ok() || old.get()->scope!=scope || !equal(old.get()->origin,origin))) return Status::conflict;
        if(blank && (verify_only || !equal(origin,expected))) return Status::conflict;
        const bool already=!blank && equal(old.get()->tip,expected);
        if(verify_only && !already) return Status::conflict;
        auto digest=[&](std::span<const std::uint8_t> bytes,Digest& out) noexcept {
            const auto left=d.left();if(!left) return Status::timeout;
            out={};return b.hash_bytes(bytes,out,left);
        };
        auto state_identity=[&](std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained,Digest& out) noexcept {
            Digest a{},r{};if(auto s=digest(selector,a);s!=Status::ok) return s;
            if(auto s=digest(retained,r);s!=Status::ok) return s;
            std::array<std::uint8_t,64> pair{};
            for(std::size_t k=0;k<32;++k){pair[k]=a[k];pair[32+k]=r[k];}
            return digest(pair,out);
        };
        State live{};
        auto inspect=[&](std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained) noexcept {
            return state_identity(selector,retained,next.tip_state);
        };
        if(auto s=port.observe_checkpoint(who,expected.floor,nullptr,live,w.current_,inspect);s!=Status::ok) return s;
        Digest actual{};if(auto s=digest(w.current_,actual);s!=Status::ok) return s;
        if(!F::equal(live.floor,expected.floor) || actual!=expected.digest || !nonzero(next.tip_state)) return Status::conflict;
        next.origin_state=blank?next.tip_state:old.get()->origin_state;
        if(already && next.tip_state!=old.get()->tip_state) return Status::conflict;
        if(!blank && !already) {
            const auto& tip=old.get()->tip;State previous{};Digest previous_state{};
            if(!F::advances(tip.floor,expected.floor)) return Status::conflict;
            auto prior_inspect=[&](std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained) noexcept {
                return state_identity(selector,retained,previous_state);
            };
            if(auto s=port.observe_checkpoint(who,expected.floor,&tip.floor,previous,w.previous_,prior_inspect);s!=Status::ok) return s;
            if(auto s=digest(w.previous_,actual);s!=Status::ok) return s;
            if(actual!=tip.digest || previous_state!=old.get()->tip_state) return Status::conflict;
            if(auto s=port.verify_committed_successor(who,tip.floor,w.previous_,expected.floor,w.current_,action);s!=Status::ok) return s;
        }
        auto fresh=[&]() noexcept {
            State latest{};Digest state{};
            auto check=[&](std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained) noexcept {
                return state_identity(selector,retained,state);
            };
            if(auto s=port.observe_checkpoint(who,expected.floor,nullptr,latest,w.previous_,check);s!=Status::ok) return s;
            return state==next.tip_state && w.previous_==w.current_?Status::ok:Status::conflict;
        };
        auto authorize=[&]() noexcept {
            const auto left=d.left();if(!left) return Status::timeout;
            return b.authorize_checkpoint(blank?nullptr:old.get(),next,action,left);
        };
        auto exact=[&](const typename Record::Bytes& bytes) noexcept {
            for(std::size_t k=0;k<bytes.size();++k) w.readback_[k]=static_cast<std::uint8_t>(bytes[k]^0xffU);
            if(auto s=read(w.readback_);s!=Status::ok) return s;
            return w.readback_==bytes?Status::ok:Status::conflict;
        };
        if(auto s=authorize();s!=Status::ok) return s;
        if(auto s=fresh();s!=Status::ok) return s;
        if(auto s=exact(w.prior_);s!=Status::ok) return s;
        if(!already) {
            if(auto s=encode(w.staged_,next);s!=Status::ok) return s;
            const auto left=d.left();if(!left) return Status::timeout;
            if(auto s=b.commit_checkpoint(w.prior_,w.staged_,left);s!=Status::ok) return s;
            w.staged_[Record::marker_offset]=Record::committed;
            if(auto s=exact(w.staged_);s!=Status::ok) return s;
        }
        const auto left=d.left();if(!left) return Status::timeout;
        if(auto s=b.authorize_checkpoint(&next,next,action,left);s!=Status::ok) return s;
        if(auto s=fresh();s!=Status::ok) return s;
        if(auto s=exact(already?w.prior_:w.staged_);s!=Status::ok) return s;
        return d.left()?Status::ok:Status::timeout;
    }
};
} // namespace luma::storage
