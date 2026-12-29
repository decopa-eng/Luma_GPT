#pragma once
#include "intent_journal_ota_fixture.hpp"
#include "luma/storage/preset_history_port.hpp"
#include "luma/storage/preset_store.hpp"

namespace {
using H=luma::storage::PresetHistory<3>;
using F=luma::storage::HistoryFloor<3>;
using Cat=luma::contracts::PresetCatalog<3>;
using Codec=luma::contracts::ScenePresetCodec;
constexpr std::uint32_t capacity=300;
constexpr std::uint64_t lineage=7;
// Persistent byte model, independent floor records; no hardware atomicity claim.
struct Media {
    H::Medium bytes{};F::Medium floors{};
    const void* owner{};bool reserved{},lost_floor{},false_floor{},deny_scratch{},false_snapshot{};
    const bool* ota_held{};bool delegated{};
    unsigned writes{},floor_writes{};
    using EditGate=Status(*)(void*,H::Floor,std::span<const std::uint8_t>,std::span<const std::uint8_t>,std::span<const std::uint8_t>,H::Action) noexcept;
    void* gate_context{};EditGate gate{};
    Status authorize_history_edit(const void* who,H::Floor floor,std::span<const std::uint8_t> selected,
            std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained,H::Action action) noexcept {
        if(owner!=who || !reserved) return Status::unauthorized;
        return gate?gate(gate_context,floor,selected,selector,retained,action):ok;
    }

    template<class R> static void commit(typename R::Bytes& out,const typename R::Bytes& staged) noexcept {
        out=staged;out[R::marker_offset]=R::committed;
    }
    bool initialize() noexcept {
        auto p=H::initialize(bytes,lineage,capacity);auto f=F::initialize(floors,lineage);
        if(!p.ok() || !f.ok()) return false;
        commit<H::Data>(bytes.data[p.get()->data_slot],p.get()->data);
        commit<H::Selector>(bytes.selectors[p.get()->selector_slot],p.get()->selector);
        commit<F::Record>(floors[f.get()->slot],f.get()->bytes);return true;
    }
    bool claim(const void* who) noexcept {
        if(!who || owner || (ota_held && *ota_held && !delegated)) return false;
        owner=who;return true;
    }
    void release(const void* who) noexcept {if(owner==who && !reserved) owner=nullptr;}
    Status reserve_scratch(const void* who,std::size_t n) noexcept {
        if(owner!=who || reserved || deny_scratch || n<sizeof(H::Medium)) return Status::busy;
        reserved=true;return ok;
    }
    void release_scratch(const void* who) noexcept {if(owner==who) reserved=false;}
    Status snapshot(const void* who,H::Medium& out,H::Floor& floor) noexcept {
        if(owner!=who || !reserved) return Status::unauthorized;
        auto f=F::recover(floors,lineage);if(!f.ok()) return f.status();
        if(!false_snapshot) out=bytes;
        floor=f.get()->floor;return ok;
    }
    Status write_data(const void* who,std::uint8_t slot,const H::Data::Bytes& raw) noexcept {
        if(owner!=who || !reserved || delegated || slot>=bytes.data.size()) return Status::unauthorized;
        auto f=F::recover(floors,lineage);if(!f.ok()) return f.status();
        auto s=H::recover(bytes,f.get()->floor,capacity);
        if(!s.ok() || slot==s.get()->active || slot==s.get()->retained) return Status::conflict;
        commit<H::Data>(bytes.data[slot],raw);++writes;return ok;
    }
    Status write_selector(const void* who,std::uint8_t slot,const H::Selector::Bytes& raw) noexcept {
        if(owner!=who || !reserved || delegated || slot>=bytes.selectors.size()) return Status::unauthorized;
        auto f=F::recover(floors,lineage);if(!f.ok()) return f.status();
        auto s=H::recover(bytes,f.get()->floor,capacity);if(!s.ok() || slot==s.get()->selector) return Status::conflict;
        commit<H::Selector>(bytes.selectors[slot],raw);++writes;return ok;
    }
    Status advance(H::Floor old,H::Floor next) noexcept {
        auto p=F::prepare(floors,old,next);if(!p.ok()) return p.status();
        ++floor_writes;if(!false_floor) commit<F::Record>(floors[p.get()->slot],p.get()->bytes);
        return lost_floor?Status::timeout:ok;
    }
    Status advance_floor(const void* who,H::Floor old,H::Floor next) noexcept {
        if(owner!=who || !reserved || delegated) return Status::unauthorized;
        auto s=H::recover(bytes,old,capacity);if(!s.ok() || !F::equal(s.get()->floor,next)) return Status::conflict;
        return advance(old,next);
    }
};
using Port=luma::storage::PresetHistoryPort<3,Media>;
using Store=luma::storage::PresetStore<3,Port>;
using Catalog=H::Catalog;
struct Snapshot {H::State state{};Catalog catalog{};};
Status observe(Port& port,Snapshot& out) noexcept {
    if(!port.claim(&out)) return Status::busy;
    const auto st=port.observe_committed(&out,out.state,out.catalog);port.release(&out);return st;
}
Status prove(Port& port,const Snapshot& before,const Snapshot& after,H::Action action) noexcept {
    if(!port.claim(&before)) return Status::busy;
    const auto st=port.verify_committed_successor(&before,before.state.floor,before.catalog,after.state.floor,after.catalog,action);
    port.release(&before);return st;
}
Codec::Bytes scene(std::uint8_t value) noexcept {
    luma::contracts::ScenePreset p{};p.color={value,3,9};auto r=Codec::encode(p,capacity);return r.ok()?*r.get():Codec::Bytes{};
}
// Reuse the preceding two-slot firmware backend. Catalog bytes are no longer
// the seven-byte synthetic data fixture; the exact trusted identity table is
// a bounded host oracle, not native authentication or durable antirollback.
struct HistoryOtaBackend : FullBackend {
    struct Identity {OtaSelection selection{};Catalog bytes{};};
    std::array<Identity,8> trusted{};std::size_t identities{};
    std::array<Media,2> histories{};std::array<OtaSelection,2> selections{};
    Port::Scratch history_scratch;
    const void* mount_owner{};
    unsigned continuity_proofs{},mounts{};
    static H::Floor floor(const OtaSelection& s) noexcept {
        return {s.binding.lineage,s.sequence,s.binding.generation,s.binding.next_id};
    }
    static ManifestCodec::Bytes same_schema_manifest(std::uint8_t v) noexcept {
        OtaManifest m{digest(v),digest(9),v,1559756,1,3,1,2,300,399,OtaTarget::esp32};
        auto raw=ManifestCodec::encode(m);return raw.ok()?*raw.get():ManifestCodec::Bytes{};
    }
    OtaSelection bind(std::uint8_t v,H::Floor f,const Catalog& bytes) noexcept {
        if(identities>=trusted.size()) return {};
        OtaSelection s{{digest(v),digest(static_cast<std::uint8_t>(128U+identities)),f.lineage,f.generation,1,f.next_id},f.sequence};
        trusted[identities++]={s,bytes};return s;
    }
    const Catalog* exact(const OtaSelection& s) const noexcept {
        for(std::size_t k=0;k<identities;++k) if(trusted[k].selection==s) return &trusted[k].bytes;
        return nullptr;
    }
    bool history_matches(std::uint8_t slot,const OtaSelection& s,bool pending=false) const noexcept {
        if(slot>=histories.size() || selections[slot]!=s || !exact(s)) return false;
        const auto& media=histories[slot];auto f=F::recover(media.floors,lineage);if(!f.ok()) return false;
        const auto low=f.get()->floor;const auto next=floor(s);
        if(!F::equal(low,next) && !(pending && F::advances(low,next) &&
            low.lineage==facts.media.floor.lineage && low.sequence==facts.media.floor.sequence &&
            low.generation==facts.media.floor.generation && low.next_id==facts.media.floor.next_id)) return false;
        auto live=H::recover(media.bytes,low,capacity);if(!live.ok() || !F::equal(live.get()->floor,next)) return false;
        const auto raw=std::span<const std::uint8_t>(media.bytes.data[live.get()->active]).subspan(H::Data::payload_offset+8,Cat::byte_size);
        const auto* expected=exact(s);for(std::size_t k=0;k<raw.size();++k) if(raw[k]!=(*expected)[k]) return false;
        return true;
    }
    Status claim(std::size_t n) noexcept {
        for(std::size_t k=0;k<histories.size();++k) if(histories[k].owner &&
            !(k==facts.running.slot && histories[k].owner==mount_owner && !histories[k].reserved)) return Status::busy;
        if(n>SIZE_MAX-sizeof(Port::Scratch)) return Status::resource_limit;
        return FullBackend::claim(n+sizeof(Port::Scratch));
    }
    Status claim() noexcept {return claim(0);}
    Status verify_signature(const ManifestCodec::Bytes& raw,std::span<const std::uint8_t> sig) noexcept {
        auto m=ManifestCodec::decode(raw);if(!held || bad_signature || !m.ok() || sig.size()!=1 || sig[0]!=42) return Status::unauthorized;
        const auto v=m.get()->image[0];return v>=1 && v<=4 && raw==same_schema_manifest(v)?ok:Status::unauthorized;
    }
    Status verify(const OtaBinding& binding) noexcept {
        if(!held) return Status::unauthorized;
        for(const auto p:{slot0,slot1}) if(selections[p.slot].binding==binding &&
            exact_image(p,binding.image[0]) && history_matches(p.slot,selections[p.slot],true)) return ok;
        return Status::conflict;
    }
    Status verify_migration(const OtaTicket& t) noexcept {
        if(verify(t.before.binding)!=ok || verify(t.after.binding)!=ok) return Status::conflict;
        const auto* a=exact(t.before);const auto* z=exact(t.after);
        return a && z && *a==*z?ok:Status::conflict;
    }
    Status health(const OtaBinding& b) noexcept {return verify(b);}
    Status health(const OtaTicket& t,std::uint64_t left) noexcept {return left?verify_migration(t):Status::timeout;}
    using FullBackend::observe;
    Result<OtaAdmissionFacts> observe() noexcept {
        auto v=FullBackend::observe();if(!v.ok()) return v;
        const auto prior=v.get()->previous;
        v.get()->previous_eligible=exact_image(prior,selections[prior.slot].binding.image[0]) && history_matches(prior.slot,selections[prior.slot]);
        return v;
    }
    Status verify_catalog_continuity(const IntentJournalEntry& retired,const OtaSelection& current,std::uint64_t left) noexcept {
        if(!held || !left || facts.media.selected!=current || facts.media.floor!=floor_of(current) ||
            retired.intent.candidate!=facts.running || !history_matches(facts.running.slot,current)) return Status::conflict;
        const auto& origin=retired.intent.ticket.after;const auto* old=exact(origin);const auto* next=exact(current);
        if(!old || !next) return Status::conflict;
        auto& media=histories[facts.running.slot];if(media.owner) return Status::busy;
        media.delegated=true;Port port(media,history_scratch,lineage,capacity);
        if(!port.claim(this)) {media.delegated=false;return Status::busy;}
        const auto s=port.verify_committed_successor(this,floor(origin),*old,floor(current),*next,H::Action::save);
        port.release(this);media.delegated=false;if(s==ok) ++continuity_proofs;return s;
    }
    Status verify_retirement(const RetiredReadyFacts& f,std::uint64_t left) noexcept {
        if(!held || !ready_workspace) return Status::unauthorized;
        return IntentJournal::verify_retired_claimed(*this,*ready_workspace,f.release,f.media.selected,f.running,left);
    }
    Status verify_current_data(const RetiredReadyFacts& f,std::uint64_t left) noexcept {
        return held && left && f.media.selected==facts.media.selected && history_matches(f.running.slot,f.media.selected)?ok:Status::conflict;
    }
    Status authorize_journal(const IntentJournalFacts& f,const IntentJournalEntry* old,const IntentJournalEntry& n,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        if(auto st=Backend::authorize_journal(f,old,n,sig,left);st!=ok) return st;
        if(auto st=verify_signature(n.intent.manifest,sig);st!=ok) return st;
        if(n.phase==IntentPhase::retired) return verify_migration(n.intent.ticket);
        if(verify(n.intent.ticket.before.binding)!=ok || !history_matches(n.intent.running.slot,n.intent.ticket.before) ||
            !can_recycle(n.intent.candidate)) return Status::conflict;
        if(old && !history_matches(old->intent.running.slot,old->intent.ticket.before)) return Status::conflict;
        return ok;
    }
    Status authorize_ticket_clear(const IntentJournalFacts& f,const IntentJournalEntry& e,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        if(auto st=Backend::authorize_ticket_clear(f,e,sig,left);st!=ok) return st;
        return verify_signature(e.intent.manifest,sig)==ok && history_matches(f.running.slot,e.intent.ticket.after)?ok:Status::conflict;
    }
    Status select(const OtaFacts& f,const OtaSelection& s) noexcept {
        if(!held || f!=facts.media || verify(s.binding)!=ok || selections[facts.running.slot]!=s) return Status::conflict;
        ++selects;if(!false_step) facts.media.selected=s;return mutation();
    }
    Status advance_floor(const OtaFacts& f,const OtaFloor& next) noexcept {
        if(!held || f!=facts.media || next!=floor_of(f.selected) || !history_matches(facts.running.slot,f.selected,true)) return Status::conflict;
        ++FullBackend::floors;
        if(!false_step) {
            auto& media=histories[facts.running.slot];auto low=F::recover(media.floors,lineage);
            if(!low.ok() || !F::equal(low.get()->floor,{f.floor.lineage,f.floor.sequence,f.floor.generation,f.floor.next_id})) return Status::conflict;
            if(auto st=media.advance(low.get()->floor,floor(f.selected));st!=ok) return st;
            if(!history_matches(facts.running.slot,f.selected)) return Status::conflict;
            facts.media.floor=next;
        }
        return mutation();
    }
    bool initialize_history() noexcept {
        for(auto& media:histories) media.ota_held=&held;
        auto& media=histories[0];if(!media.initialize()) return false;
        Port port(media,history_scratch,lineage,capacity);
        {Store store(port,1,capacity,1);if(store.recover()!=ok) return false;auto st=store.stamp();if(!st.ok()) return false;
            auto r=store.create(*st.get(),scene(10));if(!r.ok() || r.get()->id!=1) return false;}
        Snapshot snap{};if(::observe(port,snap)!=ok) return false;
        auto expected=Cat::empty();auto id=Cat::create(expected,scene(10),capacity);if(!id.ok() || expected!=snap.catalog) return false;
        selections[0]=bind(1,snap.state.floor,expected);return valid(selections[0]);
    }
    InstallIntent request(std::uint8_t v) noexcept {
        const auto current=selections[facts.running.slot];auto next=floor(current);++next.sequence;++next.generation;
        const auto* bytes=exact(current);if(!bytes) return {};
        const auto future=bind(v,next,*bytes);
        return {facts.release,same_schema_manifest(v),{current,future},facts.running,other(facts.running)};
    }
    bool stage_history(const InstallIntent& i) noexcept {
        if(facts.media.state!=ImageState::pending || facts.running!=i.candidate || !can_recycle(i.candidate) || claim()!=ok) return false;
        struct Done {HistoryOtaBackend& b;~Done(){b.release();}} done{*this};
        if(!history_matches(i.running.slot,i.ticket.before)) return false;
        const auto* expected=exact(i.ticket.after);if(!expected) return false;
        const auto& old=histories[i.running.slot];auto& next=histories[i.candidate.slot];
        auto p=H::prepare(old.bytes,floor(i.ticket.before),i.ticket.before.sequence,H::Action::save,expected,capacity);
        if(!p.ok()) return false;
        next.bytes=old.bytes;next.floors=old.floors;
        Media::commit<H::Data>(next.bytes.data[p.get()->data_slot],p.get()->data);
        Media::commit<H::Selector>(next.bytes.selectors[p.get()->selector_slot],p.get()->selector);
        selections[i.candidate.slot]=i.ticket.after;
        if(verify_migration(i.ticket)!=ok) return false;
        recyclable[i.candidate.slot]=false;recyclable[i.running.slot]=false;requires_retention[i.candidate.slot]=true;return true;
    }
    bool release_history(const InstallIntent& i,const std::array<std::uint8_t,1>& sig) noexcept {
        if(!retention || claim()!=ok) return false;
        struct Done {HistoryOtaBackend& b;~Done(){b.release();}} done{*this};
        if(!history_matches(i.running.slot,i.ticket.before) || verify_signature(i.manifest,sig)!=ok ||
            facts.media.ticket!=OtaCodec::Ticket::Bytes{} ||
            IntentJournal::verify_retired_claimed(*this,*ready_workspace,facts.release,facts.media.selected,facts.running,100)!=ok) return false;
        recyclable[i.running.slot]=true;return true;
    }
};
} // namespace
