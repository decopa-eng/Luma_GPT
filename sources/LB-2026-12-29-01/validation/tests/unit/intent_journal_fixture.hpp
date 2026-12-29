#pragma once
#include "luma/lifecycle/intent_journal.hpp"
#include "luma/lifecycle/retired_ready.hpp"
#include <cstdio>
using namespace luma::lifecycle;
using C=IntentJournalCodec;
using R=C::Record;
constexpr auto ok=Status::ok;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);return 1;}} while(false)
constexpr OtaPartition slot0{0x20000,0x1c0000,0},slot1{0x1e0000,0x1c0000,1};
Digest digest(std::uint8_t x) noexcept {Digest d{};d.fill(x);return d;}
ManifestCodec::Bytes manifest(std::uint8_t version) noexcept {
    OtaManifest m{digest(version),digest(9),version,1559756,1,3,version,2,300,399,OtaTarget::esp32};
    auto r=ManifestCodec::encode(m);return r.ok()?*r.get():ManifestCodec::Bytes{};
}
OtaSelection selection(std::uint8_t v) noexcept {return {{digest(v),digest(static_cast<std::uint8_t>(v+10)),7,v,v,static_cast<std::uint32_t>(v+20)},v};}
InstallIntent intent(std::uint8_t v) noexcept {
    auto next=static_cast<std::uint8_t>(v+1);
    return {{v,7,manifest(v)},manifest(next),{selection(v),selection(next)},v==1?slot0:slot1,v==1?slot1:slot0};
}
ReleaseState completed(const InstallIntent& i) noexcept {return {i.predecessor.sequence+1,i.predecessor.lineage,i.manifest};}
struct Backend {
    // Persistent test media, including independent exact anchor. It models
    // trusted durability, not hardware atomicity, crypto or antirollback.
    std::array<R::Bytes,2> slots{};
    R::Bytes anchor_record{};
    std::uint64_t anchor{},now{10};
    IntentJournalFacts facts{};
    IntentJournal::Workspace* ready_workspace{};
    IntentJournalEntry history_origin{};
    OtaSelection history_current{};
    unsigned history_checks{},history_revoke_at{};
    bool history_proven{},history_late{};
    Status verify_catalog_continuity(const IntentJournalEntry& origin,const OtaSelection& current,
            std::uint64_t left) noexcept {
        ++history_checks;
        if(history_checks==history_revoke_at) history_proven=false;
        if(history_late) now+=100;
        return held && left && history_proven && origin==history_origin && current==history_current &&
            facts.media.selected==current && facts.media.floor==floor_of(current)?ok:Status::unauthorized;
    }
    std::size_t cut{SIZE_MAX};
    unsigned claims{},releases{},writes{},anchors{},anchor_attempts{},authorizations{},clears{};
    unsigned revoke_at{},late_at{};
    bool lost_clear{},false_clear{},partial_clear{},held{},deny{},retention{},lost_record{},false_record{},lost_anchor{},false_anchor{},short_read{},deny_anchor{},bad_signature{},deny_current{};
    Status claim(std::size_t n) noexcept {if(held || deny || n<sizeof(IntentJournal::Workspace)) return Status::busy;held=true;++claims;return ok;}
    Status claim() noexcept {return claim(sizeof(IntentJournal::Workspace));}
    void release() noexcept {held=false;++releases;}
    std::uint64_t now_us() const noexcept {return now;}
    Result<std::uint64_t> observe_anchor() noexcept {
        using X=Result<std::uint64_t>;return held?X::success(std::uint64_t{anchor}):X::failure(Status::unauthorized);
    }
    Status read_journal(std::uint8_t s,R::Bytes& out,std::uint64_t left) noexcept {
        if(!held || !left || s>=2) return Status::unauthorized;
        for(std::size_t k=0;k<out.size()-(short_read?1U:0U);++k) out[k]=slots[s][k];
        return ok;
    }
    Status verify_anchor(std::uint64_t seq,const R::Bytes& bytes,std::uint64_t left) noexcept {
        return held && left && !deny_anchor && seq==anchor && bytes==anchor_record?ok:Status::conflict;
    }
    Result<IntentJournalFacts> observe_journal_facts() noexcept {
        using X=Result<IntentJournalFacts>;return held?X::success(IntentJournalFacts{facts}):X::failure(Status::unauthorized);
    }
    Status authorize_journal(const IntentJournalFacts& f,const IntentJournalEntry* old,const IntentJournalEntry& n,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        if(!held || !left || f!=facts || bad_signature || sig.size()!=1 || sig[0]!=42) return Status::unauthorized;
        if(old && old->phase==IntentPhase::retired && !retention) return Status::unauthorized;
        if(n.sequence!=anchor+1) return Status::conflict;
        ++authorizations;if(authorizations==revoke_at) ++facts.policy_epoch;if(authorizations==late_at) now+=100;
        return ok;
    }
    Status write_journal(const IntentJournalFacts& f,std::uint64_t old,std::uint8_t s,const R::Bytes& observed,
            const R::Bytes& staged,std::uint64_t left) noexcept {
        if(!held || !left || f!=facts || old!=anchor || s>=2 || s==(anchor&1U) || observed!=slots[s] || staged[R::marker_offset]!=0)
            return Status::conflict;
        ++writes;if(false_record) return ok;
        // Marker invalidated before overwriting any payload, then full staged
        // readback, then marker. Each cut is an independent reset boundary.
        if(cut==0) return Status::timeout;
        slots[s][R::marker_offset]=0;
        for(std::size_t k=0;k<R::marker_offset;++k) {if(cut==k+1) return Status::timeout;slots[s][k]=staged[k];}
        if(slots[s]!=staged) return Status::conflict;
        if(cut==R::marker_offset+1) return Status::timeout;
        slots[s][R::marker_offset]=R::committed;
        return lost_record || cut==R::marker_offset+2?Status::timeout:ok;
    }
    Status advance_anchor(const IntentJournalFacts& f,std::uint64_t old,const R::Bytes& raw,std::uint64_t left) noexcept {
        ++anchor_attempts;
        if(!held || !left || f!=facts || anchor!=old || old==UINT64_MAX || slots[(old+1)&1U]!=raw) return Status::conflict;
        auto e=C::decode(raw);if(!e.ok() || e.get()->sequence!=old+1) return Status::conflict;
        ++anchors;if(false_anchor) return ok;
        anchor_record=raw;anchor=old+1;return lost_anchor?Status::timeout:ok;
    }
    Status authorize_ticket_clear(const IntentJournalFacts& f,const IntentJournalEntry& e,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        return held && left && f==facts && e.sequence==anchor && e.phase==IntentPhase::retired &&
            !bad_signature && sig.size()==1 && sig[0]==42?ok:Status::unauthorized;
    }
    Status clear_ticket(const IntentJournalFacts& f,std::uint64_t seq,std::uint64_t left) noexcept {
        if(!held || !left || f!=facts || seq!=anchor) return Status::conflict;
        ++clears;if(false_clear) return ok;
        if(partial_clear){facts.media.ticket[0]=0;return Status::timeout;}
        facts.media.ticket={};return lost_clear?Status::timeout:ok;
    }
    void before(const InstallIntent& i) noexcept {
        facts={};facts.media.running=i.ticket.before.binding.image;facts.media.state=ImageState::valid;
        facts.media.selected=i.ticket.before;facts.media.floor=floor_of(i.ticket.before);facts.release=i.predecessor;
        facts.running=facts.boot=i.running;facts.boot_epoch=1;facts.policy_epoch=2;facts.maintenance=true;
    }
    bool finish(const InstallIntent& i) noexcept {
        facts.media.running=i.ticket.after.binding.image;facts.media.state=ImageState::valid;
        facts.media.selected=i.ticket.after;facts.media.floor=floor_of(i.ticket.after);facts.release=completed(i);
        facts.running=facts.boot=i.candidate;++facts.boot_epoch;
        if(OtaCodec::encode(facts.media.ticket,i.ticket)!=ok) return false;
        facts.media.ticket[OtaCodec::Ticket::marker_offset]=OtaCodec::Ticket::committed;return true;
    }
    Result<RetiredReadyFacts> observe_ready() noexcept {
        using X=Result<RetiredReadyFacts>;if(!held) return X::failure(Status::unauthorized);
        auto m=ManifestCodec::decode(facts.release.manifest);if(!m.ok()) return X::failure(m.status());
        return X::success(RetiredReadyFacts{facts.media,facts.release,facts.running,facts.boot,m.get()->profile,
            facts.boot_epoch,facts.policy_epoch,m.get()->release,4194304,1559756,m.get()->security_version,2,301,m.get()->target,true,facts.maintenance});
    }
    Status verify_signature(const ManifestCodec::Bytes& raw,std::span<const std::uint8_t> sig) noexcept {
        return held && !bad_signature && raw==facts.release.manifest && sig.size()==1 && sig[0]==42?ok:Status::unauthorized;
    }
    Status verify_retirement(const RetiredReadyFacts& f,std::uint64_t left) noexcept {
        if(!held || !ready_workspace) return Status::unauthorized;
        return IntentJournal::verify_retired_claimed(*this,*ready_workspace,f.release,f.media.selected,f.running,left);
    }
    Result<OtaVerifiedImage> verify_running(const RetiredReadyFacts& f,std::uint32_t n,std::uint64_t left) noexcept {
        using X=Result<OtaVerifiedImage>;auto m=ManifestCodec::decode(facts.release.manifest);
        if(!held || !left || !m.ok() || deny_current || n!=m.get()->bytes || f.running!=facts.running) return X::failure(Status::conflict);
        return X::success(OtaVerifiedImage{m.get()->image,f.running,n,m.get()->security_version,m.get()->rev_min,m.get()->rev_max,m.get()->target});
    }
    Status verify_current_data(const RetiredReadyFacts& f,std::uint64_t left) noexcept {return held && left && f.media.selected==facts.media.selected?ok:Status::conflict;}
    Status health_current(const RetiredReadyFacts&,std::uint64_t left) noexcept {return held && left?ok:Status::conflict;}
};
