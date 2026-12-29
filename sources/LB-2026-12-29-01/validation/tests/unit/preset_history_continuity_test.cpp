#include "preset_history_continuity_fixture.hpp"
namespace {
int storage_cases() {
    Media media;CHECK(media.initialize());Port::Scratch scratch;Port port(media,scratch,lineage,capacity);
    Snapshot a{},b{},first{};CHECK(observe(port,a)==ok);first=a;
    CHECK(port.observe_committed(&a,b.state,b.catalog)==Status::unauthorized);
    media.false_snapshot=true;CHECK(observe(port,b)!=ok);media.false_snapshot=false;
    CHECK(port.claim(&a));CHECK(port.observe_committed(&b,b.state,b.catalog)==Status::unauthorized);port.release(&a);
    // A rogue backend mutation during policy is not an owner authorization.
    // Even a valid selector-only pin (same catalog generation/bytes) vetoes mount.
    {
        const auto saved_bytes=media.bytes;const auto saved_floors=media.floors;
        Store store(port,99,capacity,a.state.floor.generation);
        auto mutate=[&](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {
            auto p=H::prepare(media.bytes,a.state.floor,a.state.floor.sequence,H::Action::pin,nullptr,capacity);
            if(!p.ok()) return p.status();
            Media::commit<H::Selector>(media.bytes.selectors[p.get()->selector_slot],p.get()->selector);
            auto next=a.state.floor;++next.sequence;return media.advance(a.state.floor,next);
        };
        CHECK(store.recover_committed_checked(mutate)==Status::conflict && !store.stamp().ok());
        media.bytes=saved_bytes;media.floors=saved_floors;
        auto false_read=[&](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {media.false_snapshot=true;return ok;};
        CHECK(store.recover_committed_checked(false_read)!=ok && !store.stamp().ok());media.false_snapshot=false;
        CHECK(store.recover_committed_checked([](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {return ok;})==ok);
    }
    // Actual Store edits. Each proof runs the actual planner, not counters alone.
    unsigned proofs=0;std::uint64_t epoch=1;
    auto verify=[&](H::Action action) noexcept {
        if(observe(port,b)!=ok) return false;
        const auto w=media.writes, f=media.floor_writes;
        if(prove(port,a,b,action)!=ok || media.writes!=w || media.floor_writes!=f) return false;
        ++proofs;return true;
    };
    {Store store(port,epoch++,capacity,a.state.floor.generation);CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        auto r=store.create(*st.get(),scene(1));CHECK(r.ok() && r.get()->id==1);CHECK(observe(port,b)==Status::busy);}
    CHECK(verify(H::Action::save));auto wrong=a;wrong.catalog[0]^=1;
    CHECK(prove(port,wrong,b,H::Action::save)==Status::conflict);
    wrong=b;wrong.catalog[0]^=1;CHECK(prove(port,a,wrong,H::Action::save)==Status::conflict);
    CHECK(prove(port,a,b,H::Action::pin)!=ok);a=b;
    CHECK(port.maintain(a.state.floor,H::Action::pin,[](H::Action) noexcept {return ok;})==ok);
    CHECK(verify(H::Action::pin));a=b;
    {Store store(port,epoch++,capacity,a.state.floor.generation);CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        auto r=store.replace(*st.get(),1,scene(2));CHECK(r.ok() && r.get()->id==1);}
    CHECK(verify(H::Action::save));CHECK(prove(port,a,b,H::Action::undo)!=ok);a=b;
    {Store store(port,epoch++,capacity,a.state.floor.generation);CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        auto r=store.erase(*st.get(),1);CHECK(r.ok());}
    CHECK(verify(H::Action::save));a=b;
    CHECK(port.maintain(a.state.floor,H::Action::undo,[](H::Action) noexcept {return ok;})==ok);
    CHECK(verify(H::Action::undo));auto id=Cat::id_at(b.catalog,0,capacity);CHECK(id.ok() && *id.get()==1 && b.state.floor.next_id==2);a=b;
    CHECK(port.maintain(a.state.floor,H::Action::release,[](H::Action) noexcept {return ok;})==ok);
    CHECK(verify(H::Action::release));CHECK(prove(port,first,b,H::Action::save)!=ok);a=b;
    // A lost independent floor ACK may be reconciled by real Store recovery;
    // a pending floor must not be repaired by the read-only proof API.
    {Store store(port,epoch++,capacity,a.state.floor.generation);CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        media.false_floor=true;auto r=store.create(*st.get(),scene(3));CHECK(!r.ok());media.false_floor=false;}
    const auto fw=media.floor_writes;auto untouched=b;CHECK(observe(port,b)==Status::conflict && media.floor_writes==fw && b.catalog==untouched.catalog);
    {Store store(port,epoch++,capacity,a.state.floor.generation);
        CHECK(store.recover_committed_checked([](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {return ok;})==Status::conflict && media.floor_writes==fw && !store.stamp().ok());
        CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        auto r=store.resolve(*st.get(),2);CHECK(r.ok() && *r.get()==scene(3));}
    CHECK(verify(H::Action::save));a=b;
    {Store store(port,epoch++,capacity,a.state.floor.generation);CHECK(store.recover()==ok);auto st=store.stamp();CHECK(st.ok());
        media.lost_floor=true;auto r=store.replace(*st.get(),2,scene(4));CHECK(r.status()==Status::timeout);media.lost_floor=false;CHECK(store.recover()==ok);}
    CHECK(verify(H::Action::save));
    media.deny_scratch=true;CHECK(observe(port,b)==Status::busy);media.deny_scratch=false;
    const auto current=b;const auto saved=media.bytes;
    // Invalid CRC / missing predecessor / valid CRC alternate selected bytes.
    media.bytes.selectors[current.state.selector][0]^=1;CHECK(observe(port,b)!=ok);media.bytes=saved;
    media.bytes.selectors[1U-current.state.selector][H::Selector::marker_offset]=0;
    CHECK(prove(port,a,current,H::Action::save)!=ok);media.bytes=saved;
    auto alt=current.catalog;CHECK(Cat::replace(alt,2,scene(5),capacity)==ok);
    auto raw=media.bytes.data[current.state.active];std::array<std::uint8_t,8+Cat::byte_size> payload{};
    for(std::size_t k=0;k<8;++k) payload[k]=raw[H::Data::payload_offset+k];
    for(std::size_t k=0;k<alt.size();++k) payload[k+8]=alt[k];
    CHECK(H::Data::encode(raw,current.state.floor.generation,1,payload)==ok);
    Media::commit<H::Data>(media.bytes.data[current.state.active],raw);
    CHECK(prove(port,a,current,H::Action::save)==Status::conflict);media.bytes=saved;
    CHECK(proofs==8 && !media.owner && !media.reserved);
    std::printf("actual PresetStore/HistoryPort: %u exact successor proofs (save/pin/undo/release), floor ACK recovery and stable IDs\n",proofs);
    return 0;
}
static HistoryOtaBackend history_ota;
int integrated_cases() {
    auto& b=history_ota;CHECK(b.initialize_history());
    b.facts.running=b.facts.boot=slot0;b.facts.release={1,lineage,HistoryOtaBackend::same_schema_manifest(1)};
    b.facts.media.selected=b.selections[0];b.facts.media.floor=floor_of(b.selections[0]);b.facts.media.running=digest(1);
    b.facts.media.state=ImageState::valid;b.facts.boot_epoch=1;b.facts.policy_epoch=2;b.facts.maintenance=true;
    auto first=b.request(2);CHECK(InstallIntentCodec::valid_intent(first));b.seed(first); // seed actual firmware bytes
    const std::array<std::uint8_t,1> sig{42};IntentJournal::Workspace journal;IntentWorkspace binding;OtaInstaller<1024>::Scratch scratch;
    b.ready_workspace=&journal;using Bound=IntentBoundOta<1024>;
    auto ready=[&]() noexcept {return RetiredReady::observe(b,b.facts.release,b.facts.media.selected,sig,100);};
    auto update=[&](const InstallIntent& i) noexcept -> bool {
        const auto start=b.anchor;const auto v=i.ticket.after.binding.image[0];
        if(IntentJournal::advance(b,journal,start,i,IntentPhase::active,sig,100)!=ok) return false;
        Source source{v};if(Bound::install(b,source,scratch,binding,i,sig,100)!=ok || source.offset!=image_size ||
            Bound::reconcile(b,binding,i,sig,100)!=ok || !b.reboot() || !b.stage_history(i)) return false;
        if(Bound::stage(b,binding,i,sig,100)!=ok) return false;
        for(unsigned phase=0;phase<4;++phase) {
            b.lost_step=true;auto r=Bound::step(b,binding,i,sig,100);b.lost_step=false;++b.facts.boot_epoch;
            if(r.status()!=Status::timeout || !b.history_matches(i.running.slot,i.ticket.before) ||
                !b.history_matches(i.candidate.slot,i.ticket.after,true)) return false;
        }
        auto r=Bound::step(b,binding,i,sig,100);
        if(!r.ok() || r.get()->action!=BootAction::new_ready || b.facts.release!=completed(i)) return false;
        if(IntentJournal::advance(b,journal,start+1,i,IntentPhase::retired,sig,100)!=ok ||
            IntentJournal::clear_retired_ticket(b,journal,start+2,sig,100)!=ok || !ready().ok()) return false;
        return b.history_matches(i.running.slot,i.ticket.before) && b.history_matches(i.candidate.slot,i.ticket.after);
    };
    CHECK(update(first));
    auto& media=b.histories[b.facts.running.slot];Port port(media,b.history_scratch,lineage,capacity);
    const auto origin=b.facts.media.selected;const auto* prior=b.exact(origin);CHECK(prior);
    auto expected=*prior;auto id=Cat::create(expected,scene(20),capacity);CHECK(id.ok() && *id.get()==2);
    {Store store(port,2,capacity,origin.binding.generation);
        CHECK(store.recover_committed_checked([](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {return Status::unauthorized;})==Status::unauthorized && !store.stamp().ok());
        auto permit=[&](luma::storage::CatalogStamp stamp,std::span<const std::uint8_t> bytes) noexcept {
            if(!media.owner || stamp.epoch!=2 || stamp.generation!=origin.binding.generation || bytes.size()!=prior->size()) return Status::conflict;
            for(std::size_t k=0;k<bytes.size();++k) if(bytes[k]!=(*prior)[k]) return Status::conflict;
            // Mount claim is nested only under this exact storage owner. All
            // competing OTA/storage claims remain vetoed in the byte model.
            b.mount_owner=media.owner;const auto r=ready();b.mount_owner=nullptr;
            if(!r.ok()) return r.status();
            ++b.mounts;return ok;
        };
        CHECK(store.recover_committed_checked(permit)==ok);auto stamp=store.stamp();CHECK(stamp.ok());
        CHECK(b.claim()==Status::busy);auto created=store.create(*stamp.get(),scene(20));CHECK(created.ok() && created.get()->id==2);
    }
    Snapshot edited{};CHECK(::observe(port,edited)==ok && edited.catalog==expected);
    // Project the actual committed selector and independent history floor into
    // lifecycle facts; no hand-edited generation/ID counter is accepted.
    const auto current=b.bind(2,edited.state.floor,expected);CHECK(valid(current));
    b.selections[b.facts.running.slot]=current;b.facts.media.selected=current;b.facts.media.floor=floor_of(current);
    CHECK(ready().ok() && b.continuity_proofs>0 && b.history_matches(first.running.slot,first.ticket.before));
    CHECK(!b.release_history(first,sig));b.retention=true;
    CHECK(b.release_history(first,sig));
    const auto second=b.request(3);CHECK(InstallIntentCodec::valid_intent(second));
    const auto saved=media.bytes;media.bytes.selectors[1U-edited.state.selector][H::Selector::marker_offset]=0;
    CHECK(!ready().ok());CHECK(IntentJournal::advance(b,journal,2,second,IntentPhase::active,sig,100)!=ok && b.anchor==2);media.bytes=saved;
    CHECK(update(second));
    CHECK(b.anchor==4 && b.boots==2 && b.chunks==2*((image_size+1023)/1024) && b.mounts==1 &&
        b.facts.media.selected.binding.next_id==3 && b.history_matches(second.running.slot,second.ticket.before));
    const auto& final_media=b.histories[b.facts.running.slot];auto f=F::recover(final_media.floors,lineage);CHECK(f.ok());
    auto actual=H::read(final_media.bytes,f.get()->floor,capacity);CHECK(actual.ok() && *actual.get()==expected);
    auto one=Cat::lookup_encoded(*actual.get(),1,capacity),two=Cat::lookup_encoded(*actual.get(),2,capacity);
    CHECK(one.ok() && two.ok() && *one.get()==scene(10) && *two.get()==scene(20) && b.claims==b.releases && !b.held);
    std::printf("two bound OTA releases with real intervening PresetStore create, %u chunks, %u exact history proofs, same schema, synthetic trust/flash\n",b.chunks,b.continuity_proofs);
    return 0;
}
} // namespace
int main() {if(auto s=storage_cases();s!=0) return s;return integrated_cases();}
