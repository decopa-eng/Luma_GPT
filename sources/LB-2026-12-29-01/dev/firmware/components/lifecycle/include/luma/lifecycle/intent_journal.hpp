#pragma once
#include "luma/lifecycle/install_intent_record.hpp"

namespace luma::lifecycle {
enum class IntentPhase : std::uint8_t { active=1, retired=2 };
struct IntentJournalEntry {
    std::uint64_t sequence{};
    IntentPhase phase{};
    InstallIntent intent{};
    constexpr bool operator==(const IntentJournalEntry&) const noexcept=default;
};
// Sequence orders journal records, not releases. Retirement retains the exact
// original intent; a subsequent active record requires fresh retention proof.
class IntentJournalCodec final {
public:
    using Inner=InstallIntentCodec::Record;
    using Record=contracts::StorageRecord<1+Inner::Bytes{}.size()>;
    static bool valid_phase(IntentPhase p) noexcept {return p==IntentPhase::active || p==IntentPhase::retired;}
    static Status encode(Record::Bytes& out,const IntentJournalEntry& e) noexcept {
        if(!e.sequence || !valid_phase(e.phase)) return Status::invalid;
        Inner::Bytes inner{};if(auto s=InstallIntentCodec::encode(inner,e.intent);s!=Status::ok) return s;
        inner[Inner::marker_offset]=Inner::committed;
        std::array<std::uint8_t,1+Inner::Bytes{}.size()> payload{};
        payload[0]=static_cast<std::uint8_t>(e.phase);
        for(std::size_t k=0;k<inner.size();++k) payload[k+1]=inner[k];
        return Record::encode(out,e.sequence,1,payload);
    }
    static Result<IntentJournalEntry> decode(const Record::Bytes& b) noexcept {
        using R=Result<IntentJournalEntry>;
        auto meta=Record::inspect(b,true);if(!meta.ok()) return R::failure(meta.status());
        if(meta.get()->schema!=1 || meta.get()->length!=1+Inner::Bytes{}.size()) return R::failure(Status::unsupported);
        const auto p=static_cast<IntentPhase>(b[Record::payload_offset]);if(!valid_phase(p)) return R::failure(Status::invalid);
        Inner::Bytes inner{};for(std::size_t k=0;k<inner.size();++k) inner[k]=b[Record::payload_offset+1+k];
        auto i=InstallIntentCodec::decode(inner);if(!i.ok()) return R::failure(i.status());
        return R::success(IntentJournalEntry{meta.get()->generation,p,*i.get()});
    }
};
// A trusted live snapshot, not request-supplied. All backend methods must be
// bounded/noexcept and compare exact facts under one exclusive maintenance and
// resource claim. Authority must remain stable through each durable mutation.
struct IntentJournalFacts {
    OtaFacts media{};
    ReleaseState release{};
    OtaPartition running{},boot{};
    std::uint64_t boot_epoch{},policy_epoch{};
    bool maintenance{};
    constexpr bool operator==(const IntentJournalFacts&) const noexcept=default;
};
class IntentJournal final {
    using C=IntentJournalCodec;
    using R=C::Record;
    using EntryResult=Result<IntentJournalEntry>;
public:
    class Workspace final {
        friend class IntentJournal;
        R::Bytes observed_{},check_{},staged_{};
        bool busy_{};
    public:
        Workspace() noexcept=default;
        Workspace(const Workspace&)=delete;
        Workspace& operator=(const Workspace&)=delete;
    };
private:
    struct ScratchLease {
        Workspace& w;bool acquired;
        explicit ScratchLease(Workspace& x) noexcept:w(x),acquired(!x.busy_) {if(acquired) w.busy_=true;}
        ~ScratchLease(){if(acquired) w.busy_=false;}
        ScratchLease(const ScratchLease&)=delete;ScratchLease& operator=(const ScratchLease&)=delete;
    };
    template<class B> struct Claim {
        B& b;Status status;
        explicit Claim(B& x) noexcept:b(x),status(x.claim(sizeof(Workspace))) {
            static_assert(noexcept(x.claim(sizeof(Workspace))) && noexcept(x.release()));
        }
        ~Claim(){if(status==Status::ok) b.release();}
        Claim(const Claim&)=delete;Claim& operator=(const Claim&)=delete;
    };
    template<class B> struct Deadline {
        B& b;std::uint64_t budget,start,last;
        Deadline(B& x,std::uint64_t n) noexcept:b(x),budget(n),start(x.now_us()),last(start) {static_assert(noexcept(x.now_us()));}
        std::uint64_t left() noexcept {const auto now=b.now_us();if(now<last || now-start>=budget) return 0;last=now;return budget-(now-start);}
    };
    static constexpr std::uint8_t slot(std::uint64_t sequence) noexcept {return static_cast<std::uint8_t>(sequence&1U);}
    static ReleaseState completed(const InstallIntent& i) noexcept {return {i.predecessor.sequence+1,i.predecessor.lineage,i.manifest};}
    // Unknown-byte reads use independent complement initialization to catch
    // false/short ACK. Native port still owes full read and stable media proof.
    template<class B> static Status read(B& b,Workspace& w,std::uint8_t s,Deadline<B>& d) noexcept {
        static_assert(noexcept(b.read_journal(s,w.observed_,std::uint64_t{})));
        auto left=d.left();if(!left) return Status::timeout;
        w.observed_.fill(0);if(auto st=b.read_journal(s,w.observed_,left);st!=Status::ok) return st;
        for(std::size_t k=0;k<w.check_.size();++k) w.check_[k]=static_cast<std::uint8_t>(w.observed_[k]^0xffU);
        left=d.left();if(!left) return Status::timeout;
        if(auto st=b.read_journal(s,w.check_,left);st!=Status::ok) return st;
        if(w.observed_!=w.check_) return Status::conflict;
        return d.left()?Status::ok:Status::timeout;
    }
    template<class B> static EntryResult load(B& b,Workspace& w,std::uint64_t sequence,Deadline<B>& d) noexcept {
        static_assert(noexcept(b.observe_anchor()) && noexcept(b.verify_anchor(sequence,w.observed_,std::uint64_t{})));
        if(!sequence) return EntryResult::failure(Status::conflict);
        if(auto st=read(b,w,slot(sequence),d);st!=Status::ok) return EntryResult::failure(st);
        auto e=C::decode(w.observed_);if(!e.ok()) return e;
        if(e.get()->sequence!=sequence) return EntryResult::failure(Status::conflict);
        const auto left=d.left();if(!left) return EntryResult::failure(Status::timeout);
        if(auto st=b.verify_anchor(sequence,w.observed_,left);st!=Status::ok) return EntryResult::failure(st);
        auto a=b.observe_anchor();if(!a.ok()) return EntryResult::failure(a.status());
        if(*a.get()!=sequence) return EntryResult::failure(Status::conflict);
        if(!d.left()) return EntryResult::failure(Status::timeout);
        return e;
    }
    // Shape is necessary, never sufficient for a changed catalog. The trusted
    // history owner must prove exact durable forward continuity separately.
    static bool selection_forward(const OtaSelection& before,const OtaSelection& after) noexcept {
        if(before==after) return true;
        if(!valid(before) || !valid(after) || after.sequence<=before.sequence ||
           after.binding.image!=before.binding.image || after.binding.lineage!=before.binding.lineage ||
           after.binding.schema!=before.binding.schema || after.binding.generation<before.binding.generation ||
           after.binding.next_id<before.binding.next_id) return false;
        if(after.binding.generation-before.binding.generation>after.sequence-before.sequence) return false;
        return after.binding.generation!=before.binding.generation || after.binding==before.binding;
    }
    template<class B> static Status prove_forward(B& b,const IntentJournalEntry& retired,
            const OtaSelection& current,Deadline<B>& d) noexcept {
        if(retired.intent.ticket.after==current) return Status::ok;
        if(!selection_forward(retired.intent.ticket.after,current)) return Status::conflict;
        if constexpr (requires { b.verify_catalog_continuity(retired,current,std::uint64_t{}); }) {
            static_assert(noexcept(b.verify_catalog_continuity(retired,current,std::uint64_t{})));
            const auto left=d.left();if(!left) return Status::timeout;
            if(auto st=b.verify_catalog_continuity(retired,current,left);st!=Status::ok) return st;
            return d.left()?Status::ok:Status::timeout;
        } else return Status::unauthorized;
    }
    static bool follows(const IntentJournalEntry* old,const IntentJournalEntry& next) noexcept {
        if(!old) return next.sequence==1 && next.phase==IntentPhase::active;
        if(old->sequence==UINT64_MAX || next.sequence!=old->sequence+1) return false;
        if(old->phase==IntentPhase::active) return next.phase==IntentPhase::retired && next.intent==old->intent;
        return old->phase==IntentPhase::retired && next.phase==IntentPhase::active &&
            next.intent.predecessor==completed(old->intent) && selection_forward(old->intent.ticket.after,next.intent.ticket.before) &&
            next.intent.running==old->intent.candidate && next.intent.candidate==old->intent.running;
    }
    static Status compatible(const IntentJournalFacts& f,const IntentJournalEntry& e,bool allow_empty=false) noexcept {
        if(!f.boot_epoch || !f.policy_epoch) return Status::unauthorized;
        if(!f.maintenance) return Status::busy;
        const auto& i=e.intent;const bool retiring=e.phase==IntentPhase::retired;
        const auto& selected=retiring?i.ticket.after:i.ticket.before;
        if(f.media.state!=ImageState::valid || f.media.running!=selected.binding.image || f.media.selected!=selected ||
           f.media.floor!=floor_of(selected) || f.release!=(retiring?completed(i):i.predecessor) ||
           f.running!=(retiring?i.candidate:i.running) || f.boot!=f.running) return Status::conflict;
        if(retiring) {
            if(allow_empty && f.media.ticket==OtaCodec::Ticket::Bytes{}) return Status::ok;
            auto t=OtaCodec::decode(f.media.ticket);if(!t.ok() || *t.get()!=i.ticket) return Status::conflict;
        } else if(f.media.ticket!=OtaCodec::Ticket::Bytes{}) return Status::conflict;
        return Status::ok;
    }
    template<class B> static Status previous_active(B& b,Workspace& w,const IntentJournalEntry& retired,Deadline<B>& d) noexcept {
        if(retired.phase!=IntentPhase::retired || retired.sequence<2) return Status::conflict;
        if(auto st=C::encode(w.staged_,{retired.sequence-1,IntentPhase::active,retired.intent});st!=Status::ok) return st;
        w.staged_[R::marker_offset]=R::committed;
        if(auto st=read(b,w,slot(retired.sequence-1),d);st!=Status::ok) return st;
        if(w.observed_!=w.staged_) return Status::conflict;
        auto latest=b.observe_anchor();if(!latest.ok()) return latest.status();
        if(*latest.get()!=retired.sequence) return Status::conflict;
        return d.left()?Status::ok:Status::timeout;
    }
public:
    // For composition under an existing backend claim (e.g. RetiredReady).
    // Caller reserves Workspace and stack before entry. Backend enforces held
    // claim. Anchor is independently trusted exact durable authority, not CRC
    // or a sequence inferred from slots; zero means proven provisioned genesis.
    template<class B> [[nodiscard]] static EntryResult inspect_claimed(B& b,Workspace& w,std::uint64_t budget) noexcept {
        if(!budget) return EntryResult::failure(Status::invalid);
        ScratchLease lease(w);if(!lease.acquired) return EntryResult::failure(Status::busy);
        Deadline<B> d(b,budget);auto a=b.observe_anchor();if(!a.ok()) return EntryResult::failure(a.status());
        return load(b,w,*a.get(),d);
    }
    template<class B> [[nodiscard]] static EntryResult inspect(B& b,Workspace& w,std::uint64_t budget) noexcept {
        if(!budget) return EntryResult::failure(Status::invalid);
        Claim<B> c(b);if(c.status!=Status::ok) return EntryResult::failure(c.status);
        return inspect_claimed(b,w,budget);
    }
    // Stronger retirement proof for RetiredReady: exact current retirement
    // and its unchanged previous active record. Any attempted replacement
    // (even a torn write) vetoes readiness until explicitly reconciled.
    template<class B> [[nodiscard]] static Status verify_retired_claimed(B& b,Workspace& w,
            const ReleaseState& release,const OtaSelection& selected,OtaPartition running,std::uint64_t budget) noexcept {
        if(!budget) return Status::invalid;
        ScratchLease lease(w);if(!lease.acquired) return Status::busy;
        Deadline<B> d(b,budget);auto a=b.observe_anchor();if(!a.ok()) return a.status();
        auto e=load(b,w,*a.get(),d);if(!e.ok()) return e.status();
        const auto& retired=*e.get();
        if(retired.phase!=IntentPhase::retired || retired.sequence<2 || completed(retired.intent)!=release ||
           !selection_forward(retired.intent.ticket.after,selected) || retired.intent.candidate!=running) return Status::conflict;
        if(auto st=previous_active(b,w,retired,d);st!=Status::ok) return st;
        if(retired.intent.ticket.after==selected) return Status::ok;
        if(auto st=prove_forward(b,retired,selected,d);st!=Status::ok) return st;
        return previous_active(b,w,retired,d);
    }
    // Return exact original canonical bytes for the existing IntentPolicy.
    // Retired records and absent/unanchored intents cannot authorize install.
    template<class B> [[nodiscard]] static Status read_active_claimed(B& b,Workspace& w,C::Inner::Bytes& out,
            std::uint64_t budget) noexcept {
        if(!budget) return Status::invalid;
        ScratchLease lease(w);if(!lease.acquired) return Status::busy;
        Deadline<B> d(b,budget);auto a=b.observe_anchor();if(!a.ok()) return a.status();
        auto e=load(b,w,*a.get(),d);if(!e.ok()) return e.status();
        if(e.get()->phase!=IntentPhase::active) return Status::conflict;
        for(std::size_t k=0;k<out.size();++k) out[k]=w.observed_[R::payload_offset+1+k];
        return Status::ok;
    }
    // Separate ticket mutation, only after durable exact retirement. No
    // firmware/data release. A lost ACK is retried read-only if already empty.
    template<class B> [[nodiscard]] static Status clear_retired_ticket(B& b,Workspace& w,std::uint64_t expected,
            std::span<const std::uint8_t> signature,std::uint64_t budget) noexcept {
        static_assert(noexcept(b.observe_journal_facts()) && noexcept(b.authorize_ticket_clear(std::declval<const IntentJournalFacts&>(),std::declval<const IntentJournalEntry&>(),signature,std::uint64_t{})) &&
            noexcept(b.clear_ticket(std::declval<const IntentJournalFacts&>(),expected,std::uint64_t{})));
        if(!expected || !budget || signature.empty() || signature.size()>512) return Status::invalid;
        ScratchLease lease(w);if(!lease.acquired) return Status::busy;
        Claim<B> c(b);if(c.status!=Status::ok) return c.status;
        Deadline<B> d(b,budget);
        auto a=b.observe_anchor();if(!a.ok()) return a.status();if(*a.get()!=expected) return Status::conflict;
        auto e=load(b,w,expected,d);if(!e.ok()) return e.status();const auto& retired=*e.get();
        if(retired.phase!=IntentPhase::retired) return Status::conflict;
        auto observed=b.observe_journal_facts();if(!observed.ok()) return observed.status();auto& f=*observed.get();
        if(auto st=compatible(f,retired,true);st!=Status::ok) return st;
        if(auto st=previous_active(b,w,retired,d);st!=Status::ok) return st;
        auto left=d.left();if(!left) return Status::timeout;
        if(auto st=b.authorize_ticket_clear(f,retired,signature,left);st!=Status::ok) return st;
        {
            auto latest=b.observe_journal_facts();if(!latest.ok()) return latest.status();if(*latest.get()!=f) return Status::conflict;
        }
        if(auto st=previous_active(b,w,retired,d);st!=Status::ok) return st;
        left=d.left();if(!left) return Status::timeout;
        if(f.media.ticket==OtaCodec::Ticket::Bytes{}) return Status::ok;
        if(auto st=b.clear_ticket(f,expected,left);st!=Status::ok) return st;
        auto after=b.observe_journal_facts();if(!after.ok()) return after.status();
        f.media.ticket={};if(*after.get()!=f) return Status::conflict;
        return previous_active(b,w,retired,d);
    }
    // Exact retry after lost record ACK can complete only the same committed
    // unanchored successor. Lost anchor ACK is reconciled by inspect(), not
    // automatic mutation. No erase of firmware/data/ticket in this module.
    // Changed selection additionally requires an explicit verify_catalog_continuity
    // port under this same claim, proving the exact anchored retired selection
    // to the exact current durable history/floor, including stable ID semantics.
    // A numeric increase or matching digest alone cannot authorize movement.
    // authorize_journal must freshly verify signatures, actual image/data and
    // maintenance/trust. On rotation it must additionally verify explicit live
    // retention policy for the exact old slot AND data, not a cached grant.
    // write_journal compares anchor, facts and full old slot bytes, verifies
    // staged bytes then commits marker. advance_anchor independently durably
    // binds exact committed bytes and monotonically advances only one sequence.
    // Neither is an implicit grant to clear ticket or recycle firmware/data.
    template<class B> [[nodiscard]] static Status advance(B& b,Workspace& w,std::uint64_t expected,
            const InstallIntent& intent,IntentPhase phase,std::span<const std::uint8_t> signature,std::uint64_t budget) noexcept {
        static_assert(noexcept(b.observe_journal_facts()) && noexcept(b.authorize_journal(std::declval<const IntentJournalFacts&>(),nullptr,std::declval<const IntentJournalEntry&>(),signature,std::uint64_t{})) &&
            noexcept(b.write_journal(std::declval<const IntentJournalFacts&>(),expected,std::uint8_t{},w.observed_,w.staged_,std::uint64_t{})) &&
            noexcept(b.advance_anchor(std::declval<const IntentJournalFacts&>(),expected,w.staged_,std::uint64_t{})));
        if(!budget || signature.empty() || signature.size()>512 || expected==UINT64_MAX) return Status::invalid;
        ScratchLease lease(w);if(!lease.acquired) return Status::busy;
        const IntentJournalEntry next{expected+1,phase,intent};
        if(auto st=C::encode(w.staged_,next);st!=Status::ok) return st;
        Claim<B> c(b);if(c.status!=Status::ok) return c.status;
        Deadline<B> d(b,budget);
        auto anchor=b.observe_anchor();if(!anchor.ok()) return anchor.status();
        if(*anchor.get()!=expected) return Status::conflict;
        auto old=expected?load(b,w,expected,d):EntryResult::failure(Status::invalid);
        if(expected && !old.ok()) return old.status();
        const auto* previous=old.get();
        if(!follows(previous,next)) return Status::conflict;
        auto facts=b.observe_journal_facts();if(!facts.ok()) return facts.status();const auto& f=*facts.get();
        if(auto st=compatible(f,next);st!=Status::ok) return st;
        auto fresh=[&](std::uint64_t seq) noexcept {
            if(!d.left()) return Status::timeout;
            auto a=b.observe_anchor();if(!a.ok()) return a.status();if(*a.get()!=seq) return Status::conflict;
            auto v=b.observe_journal_facts();if(!v.ok()) return v.status();if(*v.get()!=f) return Status::conflict;
            return d.left()?Status::ok:Status::timeout;
        };
        auto authorize=[&]() noexcept {
            if(previous && previous->phase==IntentPhase::retired) {
                if(auto st=prove_forward(b,*previous,next.intent.ticket.before,d);st!=Status::ok) return st;
                if(auto st=fresh(expected);st!=Status::ok) return st;
            }
            auto left=d.left();if(!left) return Status::timeout;
            if(auto st=b.authorize_journal(f,previous,next,signature,left);st!=Status::ok) return st;
            return fresh(expected);
        };
        if(auto st=authorize();st!=Status::ok) return st;
        const auto target=slot(next.sequence);
        if(auto st=read(b,w,target,d);st!=Status::ok) return st;
        bool already=false;
        if(w.observed_[R::marker_offset]==R::committed) {
            auto e=C::decode(w.observed_);if(!e.ok()) return e.status();
            if(e.get()->sequence==next.sequence) {
                w.staged_[R::marker_offset]=R::committed;
                if(w.observed_!=w.staged_) return Status::conflict;
                already=true;
            } else if(expected<2 || e.get()->sequence!=expected-1 || slot(e.get()->sequence)!=target) return Status::conflict;
        } else if(w.observed_[R::marker_offset]!=0) return Status::conflict;
        if(!already) {
            if(auto st=authorize();st!=Status::ok) return st;
            auto left=d.left();if(!left) return Status::timeout;
            if(auto st=b.write_journal(f,expected,target,w.observed_,w.staged_,left);st!=Status::ok) return st;
            w.staged_[R::marker_offset]=R::committed;
        }
        if(auto st=read(b,w,target,d);st!=Status::ok) return st;
        if(w.observed_!=w.staged_) return Status::conflict;
        if(auto st=authorize();st!=Status::ok) return st;
        const auto left=d.left();if(!left) return Status::timeout;
        if(auto st=b.advance_anchor(f,expected,w.staged_,left);st!=Status::ok) return st;
        auto e=load(b,w,next.sequence,d);if(!e.ok()) return e.status();
        if(*e.get()!=next) return Status::conflict;
        return fresh(next.sequence);
    }
};
} // namespace luma::lifecycle
