#include "preset_history_continuity_fixture.hpp"
#include "luma/storage/history_checkpoint.hpp"
#include <openssl/sha.h>

namespace {
using Checkpoint=luma::storage::HistoryCheckpoint<3>;
using Record=Checkpoint::Record;
using Endpoint=Checkpoint::Endpoint;
using Entry=Checkpoint::Entry;
using Hash=Checkpoint::Digest;
Hash sha(std::span<const std::uint8_t> bytes) noexcept {
    Hash out{};if(!SHA256(bytes.data(),bytes.size(),out.data())) return {};return out;
}
Endpoint endpoint(const Snapshot& s) noexcept {return {s.state.floor,sha(s.catalog)};}
struct ProofMedia {
    // Independent trusted anchor binds the exact committed bytes and slot.
    // This is a persistent byte fixture, not native antirollback.
    std::array<Record::Bytes,2> slots{};Record::Bytes anchor{};
    std::uint8_t slot{};bool anchored{};
};
struct ProofBackend {
    Media& media;ProofMedia& durable;Hash scope{};Endpoint origin{};
    bool reserved{},permit{true},deny{},false_read{},false_ack{},lost_ack{},late{};
    std::size_t cut{SIZE_MAX};std::uint64_t now{};unsigned writes{},authorizations{},revoke_at{};
    std::uint64_t now_us() noexcept {return now;}
    Status reserve_checkpoint(std::size_t n) noexcept {
        if(!media.owner || reserved || deny || n!=sizeof(Checkpoint::Workspace)) return Status::busy;
        reserved=true;return ok;
    }
    void release_checkpoint() noexcept {reserved=false;}
    Status read_checkpoint(Record::Bytes& out,std::uint64_t left) noexcept {
        if(!media.owner || !reserved || !left) return Status::unauthorized;
        if(durable.anchored && durable.slots[durable.slot]!=durable.anchor) return Status::conflict;
        if(!false_read) out=durable.anchored?durable.anchor:Record::Bytes{};
        return ok;
    }
    Status hash_bytes(std::span<const std::uint8_t> bytes,Hash& out,std::uint64_t left) noexcept {
        if(!media.owner || !reserved || !left) return Status::unauthorized;
        out=sha(bytes);return ok;
    }
    Status authorize_checkpoint(const Entry* old,const Entry& next,H::Action,std::uint64_t left) noexcept {
        if(late) now+=100;
        if(++authorizations==revoke_at) permit=false;
        return media.owner && reserved && permit && left && next.scope==scope && Checkpoint::equal(next.origin,origin) &&
            (old!=nullptr)==durable.anchored?ok:Status::unauthorized;
    }
    Status commit_checkpoint(const Record::Bytes& prior,const Record::Bytes& staged,std::uint64_t left) noexcept {
        if(!media.owner || !reserved || !permit || !left || prior!=(durable.anchored?durable.anchor:Record::Bytes{})) return Status::conflict;
        if(!Record::inspect(staged,false).ok()) return Status::invalid;
        if(false_ack) return ok;
        ++writes;const auto target=static_cast<std::uint8_t>(durable.anchored?1U-durable.slot:0U);
        auto& raw=durable.slots[target];raw={};
        for(std::size_t k=0;k<raw.size();++k) {if(k==cut) return Status::timeout;raw[k]=staged[k];}
        if(cut==raw.size()) return Status::timeout;
        raw[Record::marker_offset]=Record::committed;
        if(cut==raw.size()+1) return Status::timeout;
        durable.anchor=raw;durable.slot=target;durable.anchored=true;
        return lost_ack?Status::timeout:ok;
    }
};
struct Gate {
    ProofBackend& proof;Checkpoint::Workspace& work;
    static Status check(void* context,H::Floor floor,std::span<const std::uint8_t> selected,
            std::span<const std::uint8_t> selector,std::span<const std::uint8_t> retained,H::Action action) noexcept {
        auto& g=*static_cast<Gate*>(context);
        return Checkpoint::verify_edit_gate(g.proof,g.work,g.proof.scope,g.proof.origin,floor,selected,selector,retained,action,100);
    }
};
Status seal(Port& port,ProofBackend& backend,Checkpoint::Workspace& work,const Endpoint& tip,H::Action action,bool verify=false) noexcept {
    if(!port.claim(&backend)) return Status::busy;
    const auto s=Checkpoint::run(port,&backend,backend,work,backend.scope,backend.origin,tip,action,100,verify);
    port.release(&backend);return s;
}
int checkpoint_cases() {
    Media media;CHECK(media.initialize());Port::Scratch scratch;Port port(media,scratch,lineage,capacity);
    Checkpoint::Workspace work;ProofMedia durable;Snapshot a{},b{};CHECK(observe(port,a)==ok);
    const auto origin=endpoint(a);const auto scope=sha(scene(90));ProofBackend proof{media,durable,scope,origin};
    CHECK(seal(port,proof,work,origin,H::Action::save,true)!=ok);
    proof.permit=false;CHECK(seal(port,proof,work,origin,H::Action::save)==Status::unauthorized);proof.permit=true;
    // Every record byte cut, marker boundary and anchor boundary; retry only
    // with fresh exact proof, and no unanchored successor accepted as ready.
    for(std::size_t k=0;k<=Record::Bytes{}.size()+1;++k){durable={};proof.cut=k;
        CHECK(seal(port,proof,work,origin,H::Action::save)==Status::timeout && !durable.anchored);
        proof.cut=SIZE_MAX;CHECK(seal(port,proof,work,origin,H::Action::save)==ok && durable.anchored);}
    const auto initial=durable;Gate gate{proof,work};media.gate=&Gate::check;media.gate_context=&gate;
    auto edit=[&](std::uint64_t epoch,std::uint8_t val) noexcept {
        Store store(port,epoch,capacity,a.state.floor.generation);if(store.recover()!=ok) return false;
        auto st=store.stamp();if(!st.ok()) return false;
        auto r=store.create(*st.get(),scene(val));return r.ok();
    };
    CHECK(edit(1,1));CHECK(observe(port,b)==ok);const auto one=endpoint(b);
    CHECK(seal(port,proof,work,one,H::Action::pin)!=ok); // wrong actual planner action
    proof.permit=false;CHECK(seal(port,proof,work,one,H::Action::save)==Status::unauthorized);proof.permit=true;
    const auto writes=media.writes;CHECK(!edit(2,2) && media.writes==writes); // unsealed edge veto
    for(std::size_t k=0;k<=Record::Bytes{}.size()+1;++k){durable=initial;proof.cut=k;
        CHECK(seal(port,proof,work,one,H::Action::save)==Status::timeout && durable.anchor==initial.anchor);
        proof.cut=SIZE_MAX;CHECK(seal(port,proof,work,one,H::Action::save)==ok);}
    const auto first=durable;
    proof.false_read=true;CHECK(seal(port,proof,work,one,H::Action::save,true)!=ok);proof.false_read=false;
    proof.deny=true;CHECK(seal(port,proof,work,one,H::Action::save,true)==Status::busy);proof.deny=false;
    proof.late=true;CHECK(seal(port,proof,work,one,H::Action::save,true)==Status::timeout);proof.late=false;
    CHECK(seal(port,proof,work,one,H::Action::save,true)==ok);
    for(std::size_t k=0;k<durable.anchor.size();++k) for(unsigned bit=0;bit<8;++bit){
        durable=first;durable.slots[durable.slot][k]^=static_cast<std::uint8_t>(1U<<bit);
        CHECK(seal(port,proof,work,one,H::Action::save,true)!=ok);}
    durable=first;a=b;
    proof.permit=false;CHECK(!edit(2,2));proof.permit=true;
    proof.deny=true;CHECK(!edit(2,2));proof.deny=false;
    CHECK(edit(2,2));CHECK(observe(port,b)==ok);const auto two=endpoint(b);
    proof.false_ack=true;CHECK(seal(port,proof,work,two,H::Action::save)==Status::conflict && durable.anchor==first.anchor);proof.false_ack=false;
    proof.lost_ack=true;CHECK(seal(port,proof,work,two,H::Action::save)==Status::timeout);proof.lost_ack=false;
    CHECK(seal(port,proof,work,two,H::Action::save,true)==ok);
    ProofBackend reboot{media,durable,scope,origin};Checkpoint::Workspace fresh;
    CHECK(seal(port,reboot,fresh,two,H::Action::save,true)==ok && reboot.writes==0);
    reboot.revoke_at=reboot.authorizations+2;
    CHECK(seal(port,reboot,fresh,two,H::Action::save,true)==Status::unauthorized);
    reboot.permit=true;reboot.revoke_at=0;
    auto wrong=two;wrong.digest[0]^=1;CHECK(seal(port,reboot,fresh,wrong,H::Action::save,true)!=ok);
    reboot.scope[0]^=1;CHECK(seal(port,reboot,fresh,two,H::Action::save,true)!=ok);reboot.scope=scope;
    auto saved=durable;durable=initial;CHECK(seal(port,reboot,fresh,two,H::Action::save)!=ok);durable=saved;
    CHECK(!media.owner && !media.reserved && !reboot.reserved);
    std::printf("checkpoint: %zu cut/retry cases, %zu single-bit corruptions, false/lost ACK and reboot\n",2*(Record::Bytes{}.size()+2),Record::Bytes{}.size()*8);
    return 0;
}
// Same two-slot bound OTA fixture, now using an actual SHA-256 checkpoint
// rather than requiring the retired origin selector to still be present.
struct CheckpointOta : HistoryOtaBackend {
    ProofMedia witness;Checkpoint::Workspace witness_work;
    Hash scope{};Endpoint origin{};Port* mount_port{};const void* mount_store{};
    Status claim(std::size_t n) noexcept {
        if(n>SIZE_MAX-sizeof(Checkpoint::Workspace)) return Status::resource_limit;
        return HistoryOtaBackend::claim(n+sizeof(Checkpoint::Workspace));
    }
    Status claim() noexcept {return claim(0);}
    Status verify_catalog_continuity(const IntentJournalEntry& retired,const OtaSelection& current,std::uint64_t left) noexcept {
        if(!held || !left || facts.media.selected!=current || facts.media.floor!=floor_of(current) ||
            retired.intent.candidate!=facts.running || !history_matches(facts.running.slot,current)) return Status::conflict;
        IntentJournalCodec::Record::Bytes raw{};if(IntentJournalCodec::encode(raw,retired)!=ok) return Status::conflict;
        raw[IntentJournalCodec::Record::marker_offset]=IntentJournalCodec::Record::committed;
        const auto* old=exact(retired.intent.ticket.after);const auto* next=exact(current);
        if(!old || !next || sha(raw)!=scope || !Checkpoint::equal(origin,{floor(retired.intent.ticket.after),sha(*old)})) return Status::conflict;
        auto& media=histories[facts.running.slot];ProofBackend proof{media,witness,scope,origin};
        if(media.owner) {
            if(media.owner!=mount_owner || !mount_port || !mount_store) return Status::busy;
            const auto s=Checkpoint::run(*mount_port,mount_store,proof,witness_work,scope,origin,{floor(current),sha(*next)},H::Action::save,left,true);
            if(s==ok) ++continuity_proofs;
            return s;
        }
        media.delegated=true;Port port(media,history_scratch,lineage,capacity);
        if(!port.claim(this)){media.delegated=false;return Status::busy;}
        const auto s=Checkpoint::run(port,this,proof,witness_work,scope,origin,{floor(current),sha(*next)},H::Action::save,left,true);
        port.release(this);media.delegated=false;if(s==ok) ++continuity_proofs;return s;
    }
    Status verify_retirement(const RetiredReadyFacts& f,std::uint64_t left) noexcept {
        if(!held || !ready_workspace) return Status::unauthorized;
        return IntentJournal::verify_retired_claimed(*this,*ready_workspace,f.release,f.media.selected,f.running,left);
    }
    bool release_history(const InstallIntent& i,const std::array<std::uint8_t,1>& sig) noexcept {
        if(!retention || claim()!=ok) return false;
        struct Done {CheckpointOta& b;~Done(){b.release();}} done{*this};
        if(!history_matches(i.running.slot,i.ticket.before) || verify_signature(i.manifest,sig)!=ok ||
            facts.media.ticket!=OtaCodec::Ticket::Bytes{} ||
            IntentJournal::verify_retired_claimed(*this,*ready_workspace,facts.release,facts.media.selected,facts.running,100)!=ok) return false;
        recyclable[i.running.slot]=true;return true;
    }
};
// Test-only independent rotation authority: the current exact retired journal
// and original checkpoint scope are bound to retained old and current media.
// Real SHA-256, modeled trusted anchor/retention/authorization, no native proof.
struct RotationProof : ProofBackend {
    CheckpointOta& ota;
    IntentJournal::Workspace& journal;
    const InstallIntent& transfer;
    const Record::Bytes& prior;
    bool rotation_permit{true};
    unsigned rotation_checks{},rotation_revoke_at{},rotation_false_read_at{};
    Status authorize_scope_rotation(const Record::Bytes& previous,const Entry& next,std::uint64_t left) noexcept {
        ++rotation_checks;
        if(rotation_checks==rotation_revoke_at) rotation_permit=false;
        if(rotation_checks==rotation_false_read_at) false_read=true;
        if(!rotation_permit || !permit || !media.owner || !reserved || !left || previous!=prior || !durable.anchored)
            return Status::unauthorized;
        // Before CAS, the predecessor must be authoritative. After CAS, it
        // must still exist in the other slot, with exact bytes.
        if(durable.anchor!=previous && durable.slots[1U-durable.slot]!=previous) return Status::conflict;
        auto old=Checkpoint::decode(previous);
        if(!old.ok() || old.get()->scope!=ota.scope || !Checkpoint::equal(old.get()->origin,ota.origin)) return Status::conflict;
        const auto* before=ota.exact(transfer.ticket.before);const auto* after=ota.exact(transfer.ticket.after);
        if(!before || !after || !Checkpoint::equal(old.get()->tip,{ota.floor(transfer.ticket.before),sha(*before)}) ||
            !Checkpoint::equal(next.origin,{ota.floor(transfer.ticket.after),sha(*after)}) || !Checkpoint::equal(next.tip,next.origin))
            return Status::conflict;
        if(!ota.held || !media.delegated || ota.can_recycle(transfer.running)) return Status::unauthorized;
        auto e=IntentJournal::inspect_claimed(ota,journal,left);
        if(!e.ok() || e.get()->phase!=IntentPhase::retired || e.get()->intent!=transfer ||
            ota.facts.media.selected!=transfer.ticket.after || ota.facts.media.floor!=floor_of(transfer.ticket.after) ||
            ota.facts.release!=completed(transfer) || ota.facts.media.ticket!=OtaCodec::Ticket::Bytes{} ||
            ota.facts.running!=transfer.candidate || ota.facts.boot!=transfer.candidate || ota.facts.media.state!=ImageState::valid ||
            !ota.facts.maintenance || !ota.facts.boot_epoch || !ota.facts.policy_epoch ||
            ota.verify_signature(transfer.manifest,std::array<std::uint8_t,1>{42})!=ok ||
            !ota.history_matches(transfer.running.slot,transfer.ticket.before) || !ota.history_matches(transfer.candidate.slot,transfer.ticket.after) ||
            !ota.exact_image(transfer.running,transfer.ticket.before.binding.image[0]) ||
            !ota.exact_image(transfer.candidate,transfer.ticket.after.binding.image[0])) return Status::conflict;
        IntentJournalCodec::Record::Bytes raw{};if(IntentJournalCodec::encode(raw,*e.get())!=ok) return Status::conflict;
        raw[IntentJournalCodec::Record::marker_offset]=IntentJournalCodec::Record::committed;
        if(sha(raw)!=next.scope || IntentJournal::verify_retired_claimed(ota,journal,ota.facts.release,ota.facts.media.selected,ota.facts.running,left)!=ok)
            return Status::conflict;
        const auto& old_media=ota.histories[transfer.running.slot];
        auto f=F::recover(old_media.floors,lineage);if(!f.ok()) return f.status();
        auto s=H::recover(old_media.bytes,f.get()->floor,capacity);if(!s.ok()) return s.status();
        const auto a=sha(old_media.bytes.selectors[s.get()->selector]);
        const auto retained=s.get()->retained==H::none?std::span<const std::uint8_t>{}:std::span<const std::uint8_t>(old_media.bytes.data[s.get()->retained]);
        const auto r=sha(retained);std::array<std::uint8_t,64> pair{};
        for(std::size_t k=0;k<32;++k){pair[k]=a[k];pair[k+32]=r[k];}
        return sha(pair)==old.get()->tip_state?ok:Status::conflict;
    }
};
static CheckpointOta device;
int integrated_checkpoint() {
    auto& b=device;CHECK(b.initialize_history());
    b.facts.running=b.facts.boot=slot0;b.facts.release={1,lineage,HistoryOtaBackend::same_schema_manifest(1)};
    b.facts.media.selected=b.selections[0];b.facts.media.floor=floor_of(b.selections[0]);b.facts.media.running=digest(1);
    b.facts.media.state=ImageState::valid;b.facts.boot_epoch=1;b.facts.policy_epoch=2;b.facts.maintenance=true;
    auto first=b.request(2);CHECK(InstallIntentCodec::valid_intent(first));b.seed(first);
    const std::array<std::uint8_t,1> sig{42};IntentJournal::Workspace journal;IntentWorkspace binding;OtaInstaller<1024>::Scratch scratch;
    b.ready_workspace=&journal;using Bound=IntentBoundOta<1024>;
    auto ready=[&]() noexcept {return RetiredReady::observe(b,b.facts.release,b.facts.media.selected,sig,100);};
    auto update=[&](const InstallIntent& i) noexcept -> bool {
        const auto start=b.anchor;const auto v=i.ticket.after.binding.image[0];
        if(IntentJournal::advance(b,journal,start,i,IntentPhase::active,sig,100)!=ok) return false;
        Source source{v};if(Bound::install(b,source,scratch,binding,i,sig,100)!=ok || source.offset!=image_size ||
            Bound::reconcile(b,binding,i,sig,100)!=ok || !b.reboot() || !b.stage_history(i)) return false;
        if(Bound::stage(b,binding,i,sig,100)!=ok) return false;
        for(unsigned phase=0;phase<4;++phase) {b.lost_step=true;auto r=Bound::step(b,binding,i,sig,100);b.lost_step=false;++b.facts.boot_epoch;
            if(r.status()!=Status::timeout || !b.history_matches(i.running.slot,i.ticket.before) || !b.history_matches(i.candidate.slot,i.ticket.after,true)) return false;}
        auto r=Bound::step(b,binding,i,sig,100);
        if(!r.ok() || r.get()->action!=BootAction::new_ready || b.facts.release!=completed(i)) return false;
        return IntentJournal::advance(b,journal,start+1,i,IntentPhase::retired,sig,100)==ok &&
            IntentJournal::clear_retired_ticket(b,journal,start+2,sig,100)==ok && ready().ok();
    };
    CHECK(update(first));auto retired=IntentJournal::inspect(b,journal,100);CHECK(retired.ok());
    IntentJournalCodec::Record::Bytes raw{};CHECK(IntentJournalCodec::encode(raw,*retired.get())==ok);
    raw[IntentJournalCodec::Record::marker_offset]=IntentJournalCodec::Record::committed;b.scope=sha(raw);
    auto& media=b.histories[b.facts.running.slot];Port port(media,b.history_scratch,lineage,capacity);Snapshot live{};
    CHECK(observe(port,live)==ok);b.origin=endpoint(live);ProofBackend proof{media,b.witness,b.scope,b.origin};
    CHECK(seal(port,proof,b.witness_work,b.origin,H::Action::save)==ok);
    Gate gate{proof,b.witness_work};media.gate=&Gate::check;media.gate_context=&gate;
    const auto original=live;
    auto edit=[&](unsigned step) noexcept {
        Store store(port,10+step,capacity,live.state.floor.generation);
        if(store.recover()!=ok) return false;
        auto st=store.stamp();if(!st.ok()) return false;
        if(step==0){auto r=store.create(*st.get(),scene(20));return r.ok() && r.get()->id==2;}
        if(step==2 || step==6){auto r=store.replace(*st.get(),2,scene(21));return r.ok();}
        auto r=store.erase(*st.get(),1);return r.ok();
    };
    for(unsigned step=0;step<8;++step){
        const auto action=step==1?H::Action::pin:step==4?H::Action::undo:step==5?H::Action::release:H::Action::save;
        if(action==H::Action::save){CHECK(edit(step));}
        else {CHECK(port.maintain(live.state.floor,action,[](H::Action) noexcept {return ok;})==ok);}
        CHECK(observe(port,live)==ok);CHECK(seal(port,proof,b.witness_work,endpoint(live),action)==ok);
        if(step==2){
            // Same floor and active catalog, substituted retained record with
            // a valid CRC. The anchored state hash must still veto it.
            auto& retained=media.bytes.data[live.state.retained];const auto saved=retained;
            Catalog changed{};for(std::size_t k=0;k<changed.size();++k) changed[k]=retained[H::Data::payload_offset+8+k];
            CHECK(Cat::replace(changed,1,scene(99),capacity)==ok);
            std::array<std::uint8_t,8+Cat::byte_size> payload{};
            for(std::size_t k=0;k<8;++k) payload[k]=retained[H::Data::payload_offset+k];
            for(std::size_t k=0;k<changed.size();++k) payload[k+8]=changed[k];
            CHECK(H::Data::encode(retained,live.state.retained_generation,1,payload)==ok);
            retained[H::Data::marker_offset]=H::Data::committed;
            CHECK(seal(port,proof,b.witness_work,endpoint(live),action,true)==Status::conflict); // retained identity veto
            const auto before=media.writes;CHECK(!edit(3) && media.writes==before);
            retained=saved;
        }
    }
    CHECK(live.state.floor.sequence==original.state.floor.sequence+8 && prove(port,original,live,H::Action::save)!=ok);
    const auto current=b.bind(2,live.state.floor,live.catalog);CHECK(valid(current));
    b.selections[b.facts.running.slot]=current;b.facts.media.selected=current;b.facts.media.floor=floor_of(current);
    CHECK(ready().ok() && b.continuity_proofs>0);
    {Store store(port,99,capacity,current.binding.generation);
        auto permit=[&](luma::storage::CatalogStamp stamp,std::span<const std::uint8_t> bytes) noexcept {
            if(stamp.epoch!=99 || stamp.generation!=current.binding.generation || sha(bytes)!=sha(live.catalog)) return Status::conflict;
            b.mount_owner=media.owner;b.mount_port=&port;b.mount_store=&store;
            const auto r=ready();b.mount_owner=nullptr;b.mount_port=nullptr;b.mount_store=nullptr;
            return r.ok()?ok:r.status();
        };
        CHECK(store.recover_committed_checked(permit)==ok);auto stamp=store.stamp();CHECK(stamp.ok());
        auto r=store.resolve(*stamp.get(),2);CHECK(r.ok() && *r.get()==scene(21));}
    CHECK(!b.release_history(first,sig));b.retention=true;CHECK(b.release_history(first,sig));
    const auto second=b.request(3);CHECK(InstallIntentCodec::valid_intent(second));
    auto saved=b.witness;b.witness.slots[b.witness.slot][0]^=1;
    CHECK(!ready().ok() && IntentJournal::advance(b,journal,2,second,IntentPhase::active,sig,100)!=ok && b.anchor==2);b.witness=saved;
    CHECK(update(second));media.gate=nullptr;media.gate_context=nullptr;CHECK(b.anchor==4 && b.boots==2 && b.chunks==2*((image_size+1023)/1024));
    const auto& final_media=b.histories[b.facts.running.slot];auto f=F::recover(final_media.floors,lineage);CHECK(f.ok());
    auto actual=H::read(final_media.bytes,f.get()->floor,capacity);CHECK(actual.ok() && *actual.get()==live.catalog);
    auto two=Cat::lookup_encoded(*actual.get(),2,capacity);CHECK(two.ok() && *two.get()==scene(21) && !Cat::lookup_encoded(*actual.get(),1,capacity).ok());
    CHECK(f.get()->floor.next_id==3 && b.claims==b.releases && !b.held);
    // Second retirement requires an explicit rotation, not blank reseeding.
    auto second_retired=IntentJournal::inspect(b,journal,100);CHECK(second_retired.ok());
    CHECK(IntentJournalCodec::encode(raw,*second_retired.get())==ok);
    raw[IntentJournalCodec::Record::marker_offset]=IntentJournalCodec::Record::committed;
    const auto new_scope=sha(raw);const auto previous=b.witness.anchor;const auto old_witness=b.witness;
    auto& new_media=b.histories[b.facts.running.slot];Port new_port(new_media,b.history_scratch,lineage,capacity);
    Snapshot newer{};CHECK(observe(new_port,newer)==ok);const auto new_origin=endpoint(newer);
    RotationProof rotation{{new_media,b.witness,new_scope,new_origin},b,journal,second,previous};
    auto rotate=[&](const Record::Bytes& old,const Hash& scope,const Endpoint& tip) noexcept {
        if(b.claim()!=ok) return Status::busy;
        new_media.delegated=true;
        if(!new_port.claim(&rotation)){new_media.delegated=false;b.release();return Status::busy;}
        const auto st=Checkpoint::rotate(new_port,&rotation,rotation,b.witness_work,old,scope,tip,100);
        new_port.release(&rotation);new_media.delegated=false;b.release();return st;
    };
    CHECK(seal(new_port,rotation,b.witness_work,new_origin,H::Action::save)!=ok);
    rotation.rotation_permit=false;CHECK(rotate(previous,new_scope,new_origin)==Status::unauthorized && b.witness.anchor==previous); // rotation authority veto
    rotation.rotation_permit=true;
    auto wrong_scope=new_scope;wrong_scope[0]^=1;CHECK(rotate(previous,wrong_scope,new_origin)!=ok);
    auto wrong_tip=new_origin;wrong_tip.digest[0]^=1;CHECK(rotate(previous,new_scope,wrong_tip)!=ok);
    CHECK(rotate(previous,b.scope,new_origin)!=ok);
    auto wrong_record=previous;wrong_record[0]^=1;CHECK(rotate(wrong_record,new_scope,new_origin)!=ok);
    // Every record byte, marker and anchor boundary on the actual two-release
    // backend. A failed CAS must leave the predecessor authoritative.
    for(std::size_t k=0;k<=Record::Bytes{}.size()+1;++k) {
        b.witness=old_witness;rotation.cut=k;
        CHECK(rotate(previous,new_scope,new_origin)==Status::timeout && b.witness.anchor==previous);
        rotation.cut=SIZE_MAX;CHECK(rotate(previous,new_scope,new_origin)==ok);
        CHECK(b.witness.slots[1U-b.witness.slot]==previous);
    }
    b.witness=old_witness;rotation.false_ack=true;
    CHECK(rotate(previous,new_scope,new_origin)==Status::conflict && b.witness.anchor==previous);
    rotation.false_ack=false;rotation.lost_ack=true;
    CHECK(rotate(previous,new_scope,new_origin)==Status::timeout && b.witness.anchor!=previous);
    rotation.lost_ack=false;const auto rotation_writes=rotation.writes;
    // Fresh owner, workspace and authority object after simulated reboot.
    ++b.facts.boot_epoch;
    {RotationProof reboot{{new_media,b.witness,new_scope,new_origin},b,journal,second,previous};Checkpoint::Workspace reboot_work;
        CHECK(b.claim()==ok);new_media.delegated=true;CHECK(new_port.claim(&reboot));
        CHECK(Checkpoint::rotate(new_port,&reboot,reboot,reboot_work,previous,new_scope,new_origin,100)==ok && reboot.writes==0);
        new_port.release(&reboot);new_media.delegated=false;b.release();}
    CHECK(rotate(previous,new_scope,new_origin)==ok && rotation.writes==rotation_writes);
    auto rotated=b.witness;b.witness.slots[1U-b.witness.slot][0]^=1;
    CHECK(rotate(previous,new_scope,new_origin)==Status::conflict);b.witness=rotated;
    rotation.rotation_revoke_at=rotation.rotation_checks+2;
    CHECK(rotate(previous,new_scope,new_origin)==Status::unauthorized);
    rotation.rotation_permit=true;rotation.rotation_revoke_at=0;
    rotation.rotation_false_read_at=rotation.rotation_checks+2;
    CHECK(rotate(previous,new_scope,new_origin)==Status::conflict); // final rotation readback
    rotation.false_read=false;rotation.rotation_false_read_at=0;
    CHECK(rotate(previous,new_scope,new_origin)==ok);
    b.scope=new_scope;b.origin=new_origin;
    ProofBackend new_proof{new_media,b.witness,b.scope,b.origin};Gate new_gate{new_proof,b.witness_work};
    new_media.gate=&Gate::check;new_media.gate_context=&new_gate;
    {Store store(new_port,100,capacity,new_origin.floor.generation);
        CHECK(store.recover_committed_checked([](luma::storage::CatalogStamp,std::span<const std::uint8_t>) noexcept {return ok;})==ok);
        auto stamp=store.stamp();CHECK(stamp.ok());auto added=store.create(*stamp.get(),scene(30));CHECK(added.ok() && added.get()->id==3);}
    CHECK(observe(new_port,newer)==ok);CHECK(seal(new_port,new_proof,b.witness_work,endpoint(newer),H::Action::save)==ok);
    const auto edited=b.bind(3,newer.state.floor,newer.catalog);CHECK(valid(edited));
    b.selections[b.facts.running.slot]=edited;b.facts.media.selected=edited;b.facts.media.floor=floor_of(edited);
    CHECK(ready().ok());b.retention=false;CHECK(!b.release_history(second,sig));b.retention=true;CHECK(b.release_history(second,sig));
    const auto third=b.request(4);CHECK(InstallIntentCodec::valid_intent(third));CHECK(update(third));
    new_media.gate=nullptr;new_media.gate_context=nullptr;
    const auto& last_media=b.histories[b.facts.running.slot];auto last_floor=F::recover(last_media.floors,lineage);CHECK(last_floor.ok());
    auto last=H::read(last_media.bytes,last_floor.get()->floor,capacity);CHECK(last.ok() && *last.get()==newer.catalog);
    CHECK(last_floor.get()->floor.next_id==4 && !Cat::lookup_encoded(*last.get(),1,capacity).ok());
    auto id3=Cat::lookup_encoded(*last.get(),3,capacity);CHECK(id3.ok() && *id3.get()==scene(30));
    CHECK(b.anchor==6 && b.boots==3 && b.chunks==3*((image_size+1023)/1024) && b.claims==b.releases && !b.held);
    std::printf("scope rotation: %zu cut/retry cases, exact ACK reconciliation, three actual OTA transitions\n",Record::Bytes{}.size()+2);

    std::printf("three full OTA transitions, nine actual intervening catalog transitions, %u chunks, %u checkpoint proofs\n",b.chunks,b.continuity_proofs);
    return 0;
}
} // namespace
int main(){if(auto s=checkpoint_cases();s!=0) return s;return integrated_checkpoint();}
