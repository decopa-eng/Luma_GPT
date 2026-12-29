#include "preset_catalog_access.hpp"
#include "ledger_light_commit.hpp"
#include "scene_reference_commit.hpp"
#include "luma/effects/basic_effects.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::storage;
using namespace luma::resources;
using Owner=luma::control::LightIntentOwner<>;
using Cat=PresetCatalog<3>;
using Ledger=ReservationLedger<4>;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Exact trusted in-memory byte medium and policy, not native storage/TLS.
struct Gate {
    std::uint64_t now{10},runtime{7};
    bool allow{true};
    unsigned checks{},deny_at{};
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t epoch() const noexcept {return runtime;}
    bool permits(const CatalogRequest& r,CatalogAction) noexcept {
        ++checks;return allow && checks!=deny_at && r.peer.principal==1 && r.peer.session==2;
    }
    bool write_ready(const CatalogRequest&) noexcept {return true;}
};
struct Medium {
    Gate& gate;Cat::Bytes bytes{Cat::empty()};const void* owner{};
    std::uint64_t generation{1};unsigned reads{},writes{};
    bool deny_on_read{},lost_ack{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Cat::Bytes& out,std::uint64_t& g) noexcept {
        if(owner!=who) return Status::unauthorized;
        ++reads;out=bytes;g=generation;
        if(deny_on_read) gate.allow=false;
        return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        if(owner!=who || generation!=expected) return Status::conflict;
        bytes=next;++generation;++writes;return lost_ack?Status::timeout:ok;
    }
    Status matches(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        return owner==who && expected==generation && next==bytes?ok:Status::conflict;
    }
};
using Store=PresetStore<3,Medium>;
using Access=PresetCatalogAccess<Store,Gate,8>;
using Legacy=PresetCatalogAccess<Store,Gate>;
struct Auth {
    Access& access;bool allow{true};
    bool permits(const OwnerCommand& c) noexcept {return allow && c.peer.principal==1 && c.peer.session==2;}
    bool permits_preset(const OwnerCommand& c) noexcept {return access.permits_preset(c);}
};
struct Mute {Status mute() noexcept {return ok;}};
// Test-only commit capability. Actual scene publication below, not RuntimeRoot.
struct Commit {
    static constexpr bool supports_preset_reference=true;
    LedgerLightCommit<Owner,Ledger> logical;
    struct Pending { StoredOwnerCommand command; ControlStamp stamp; };
    std::optional<Pending> pending;unsigned calls{};
    Commit(Owner& o,Ledger& l) noexcept : logical(o,l,{60,20}) {}
    Status apply(Owner& o,const OwnerCommand& c,CommandExpectation e,std::uint64_t now) noexcept {
        ++calls;const auto s=logical.apply(o,c,e,now);
        if(s==ok) pending=Pending{StoredOwnerCommand(c),o.snapshot().stamp};
        return s;
    }
};
struct Root {
    Gate& gate;Owner owner{7,255,{},300};Ledger ledger{7,{200,100}};Auth auth;
    Commit commit{owner,ledger};Mute mute;
    ScopedRequestAdmission<3,16,4,Owner,Auth,Commit,Mute> gateway{owner,auth,commit,mute,0,100};
    luma::control::LightSceneOwner<> scene{owner};
    std::optional<ReservationHandle> scene_credit;
    std::optional<luma::effects::PreparedBasicEffect> rendered;
    unsigned submissions{};OwnerCommand observed{};
    // Host boundary fixture: actual logical owner, effect preparation, scene
    // owner and ledger. No TX/RuntimeControl/RuntimeRoot/native proof.
    template<class Hook>
    Status publish(std::uint8_t effective,Hook&& hook) noexcept {
        if(!commit.pending) return Status::busy;
        const auto pending=*commit.pending;commit.pending.reset();
        const auto command=pending.command.expand();
        const auto current=owner.snapshot();
        auto prepared=luma::control::PreparedLightScene::prepare(current,effective);
        if(!prepared.ok()) return prepared.status();
        if(gate.now>=command.expires_us) return Status::timeout;
        auto staged=ledger.reserve({20,10},gate.now,command.expires_us);
        if(!staged.ok()) return staged.status();
        const auto h=*staged.get();
        auto effect=luma::effects::PreparedBasicEffect::prepare_scene(current.effect,300,current.color);
        if(!effect.ok()) {if(ledger.cancel(h)!=ok) return Status::driver_fault;return effect.status();}
        hook();
        if(auto s=ledger.commit(h,gate.now);s!=ok) {if(ledger.cancel(h)!=ok) return Status::driver_fault;return s;}
        const auto result=commit_preset_scene(scene,*prepared.get(),command,pending.stamp,auth,gate);
        if(result!=ok) {if(ledger.release(h)!=ok) return Status::driver_fault;return result;}
        rendered.emplace(std::move(*effect.get()));
        const auto previous=scene_credit;scene_credit=h;
        if(previous && ledger.release(*previous)!=ok) return Status::driver_fault;
        return ok;
    }
    Status publish(std::uint8_t effective=0) noexcept {return publish(effective,[]() noexcept {});}
    PresetReference selection(Access& access) const noexcept {return access.reported_selection(scene);}
    Status ordinary(std::uint8_t effective,bool manual=false) noexcept {
        auto p=luma::control::PreparedLightScene::prepare(owner.snapshot(),effective);
        if(!p.ok()) return p.status();
        return manual?scene.commit_manual_at_boundary(*p.get()):scene.commit_at_boundary(*p.get());
    }
    CommandExpectation expected() const noexcept {const auto s=owner.snapshot().stamp;return {s.epoch,s.off_fence,s.revision};}
    Root(Gate& g,Access& a) noexcept : gate(g),auth{a} {}
    struct Endpoint {
        Root& root;CommandPeer peer;std::uint64_t epoch;
        AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) const noexcept {
            ++root.submissions;root.observed=c;
            if(c.epoch!=epoch || c.peer.principal!=peer.principal || c.peer.session!=peer.session ||
                    c.peer.transport!=peer.transport) return {Status::conflict};
            return root.gateway.submit(c,id,root.gate.now);
        }
    };
    std::optional<Endpoint> endpoint(CommandPeer p) noexcept {return Endpoint{*this,p,owner.snapshot().stamp.epoch};}
    auto intent() const noexcept {return std::optional{owner.snapshot()};}
    Status dispatch() noexcept {return gateway.dispatch(gate.now);}
    AdmissionReceipt manual(LightPatch patch,std::uint64_t id) noexcept {
        return gateway.submit({{ControlTransport::rest,1,2},CommandOperation::light,7,gate.now+50,
            owner.snapshot().stamp.revision,patch},id,gate.now);
    }
};
int reconciliation_cases() {
    Gate gate;Medium medium{gate};Store store(medium,11,300,1);Access access(store,gate,100);Root root(gate,access);
    CHECK(store.recover()==ok,80);
    const ScenePreset preset{120,{1,2,3},{}};
    auto encoded=ScenePresetCodec::encode(preset,300);CHECK(encoded.ok(),81);
    auto initial=store.stamp();CHECK(initial.ok(),119);
    CatalogRequest r{{ControlTransport::rest,1,2},7,80,*initial.get(),0};
    auto a=access.create(r,*encoded.get());CHECK(a.ok(),82);r.catalog=a.get()->stamp;
    auto b=access.create(r,*encoded.get());CHECK(b.ok(),83);r.catalog=b.get()->stamp;r.preset_id=1;
    CHECK(access.select(root,r,root.owner.snapshot().stamp.revision,1).status==ok && root.dispatch()==ok && root.publish()==ok,84);
    const auto original=*root.scene.last_committed_selection();
    const auto prior_command=root.observed;
    CHECK(root.selection(access).id==1 && access.permits_preset(prior_command),85);
    // Unrelated edit, and later a second unrelated edit. No scene publish,
    // request admission or old witness reauthorization is implied.
    ScenePreset different=preset;different.color={9,8,7};auto changed=ScenePresetCodec::encode(different,300);CHECK(changed.ok(),86);
    r.preset_id=2;auto edit=access.replace(r,*changed.get());CHECK(edit.ok(),87);r.catalog=edit.get()->stamp;
    CHECK(root.selection(access).empty() && !access.permits_preset(prior_command),88);
    const auto reads=medium.reads;const auto writes=medium.writes;const auto submits=root.submissions;const auto used=root.ledger.used();
    CHECK(access.reconcile_selection(root.scene,r)==Status::conflict && medium.reads==reads,89);
    r.preset_id=1;
    CHECK(access.reconcile_selection(root.scene,r)==ok && root.selection(access)==(PresetReference{r.catalog.epoch,r.catalog.generation,1}),90);
    CHECK(medium.reads==reads+1 && medium.writes==writes && root.submissions==submits && root.ledger.used()==used && !access.permits_preset(prior_command),91);
    const auto after=*root.scene.last_committed_selection();
    CHECK(after.scene.applied_revision==original.scene.applied_revision && after.scene.request_stamp.revision==original.scene.request_stamp.revision &&
          after.scene.request_stamp.off_fence==original.scene.request_stamp.off_fence && after.scene.effect==original.scene.effect &&
          after.scene.color==original.scene.color && after.scene.effective_brightness==original.scene.effective_brightness &&
          after.preferred_brightness==original.preferred_brightness && !root.owner.snapshot().requested_on,92);
    CHECK(access.reconcile_selection(root.scene,r)==Status::conflict,93);
    // Reconcile uses a new permission/deadline, not original admission TTL.
    gate.now=80;r.expires_us=130;r.preset_id=2;auto edit2=access.replace(r,*encoded.get());CHECK(edit2.ok(),94);r.catalog=edit2.get()->stamp;r.preset_id=1;
    CHECK(access.reconcile_selection(root.scene,r)==ok && root.selection(access).id==1,95);
    // Changed content of the selected ID is not an unrelated change.
    auto edit3=access.replace(r,*changed.get());CHECK(edit3.ok(),96);r.catalog=edit3.get()->stamp;
    CHECK(access.reconcile_selection(root.scene,r)==Status::conflict && root.selection(access).empty(),97);
    medium.deny_on_read=true;
    CHECK(access.reconcile_selection(root.scene,r)==Status::unauthorized && root.selection(access).empty(),121);
    medium.deny_on_read=false;gate.allow=true;
    // Explicitly restore exact content in the same catalog epoch; only a fresh
    // explicit reconciliation may preserve the historical association.
    auto edit4=access.replace(r,*encoded.get());CHECK(edit4.ok(),98);r.catalog=edit4.get()->stamp;
    gate.allow=false;const auto before_denied=medium.reads;
    CHECK(access.reconcile_selection(root.scene,r)==Status::unauthorized && medium.reads==before_denied,99);
    gate.allow=true;medium.deny_on_read=true;
    CHECK(access.reconcile_selection(root.scene,r)==Status::unauthorized && root.selection(access).empty(),100);
    gate.allow=true;medium.deny_on_read=false;
    auto bad=r;++bad.catalog.epoch;CHECK(access.reconcile_selection(root.scene,bad)==Status::conflict,101);
    bad=r;++bad.catalog.generation;CHECK(access.reconcile_selection(root.scene,bad)==Status::conflict,102);
    bad=r;bad.expires_us=80;CHECK(access.reconcile_selection(root.scene,bad)==Status::timeout,103);
    Legacy legacy(store,gate,100);CHECK(legacy.reconcile_selection(root.scene,r)==Status::unsupported,104);
    gate.deny_at=gate.checks+3;
    CHECK(access.reconcile_selection(root.scene,r)==Status::unauthorized && root.selection(access).empty(),122);
    gate.deny_at=0;
    CHECK(access.reconcile_selection(root.scene,r)==ok && root.selection(access).id==1,105);
    // Exact historical snapshot and current fence must survive final permit.
    const auto previous=*root.scene.last_committed_selection();
    auto next=previous.preset;++next.generation;
    auto bad_id=next;bad_id.id=2;
    auto permit=[]() noexcept {return ok;};
    CHECK(root.scene.reconcile_preset_reference(previous,bad_id,preset.patch(),permit)==Status::invalid,106);
    auto bad_generation=next;bad_generation.generation=previous.preset.generation;
    CHECK(root.scene.reconcile_preset_reference(previous,bad_generation,preset.patch(),permit)==Status::invalid,107);
    auto fake=previous;++fake.scene.applied_revision;
    CHECK(root.scene.reconcile_preset_reference(fake,next,preset.patch(),permit)==Status::conflict,108);
    CHECK(root.scene.reconcile_preset_reference(previous,next,preset.patch(),[]() noexcept {return Status::unauthorized;})==Status::unauthorized,109);
    CHECK(root.scene.reconcile_preset_reference(previous,next,preset.patch(),[&]() noexcept {
        (void)root.owner.apply({PowerIntent::off,{},{}},root.expected());return ok;
    })==Status::conflict && root.scene.last_committed_selection()->preset==previous.preset,110);
    CHECK(root.ordinary(0,true)==ok && root.scene.last_committed_selection()->preset.empty(),111);
    CHECK(access.reconcile_selection(root.scene,r)==Status::conflict,112);
    // Another exact selection, then an ambiguous erase invalidates readiness.
    r.expires_us=140;CHECK(access.select(root,r,root.owner.snapshot().stamp.revision,2).status==ok && root.dispatch()==ok && root.publish()==ok,113);
    medium.lost_ack=true;r.preset_id=2;CHECK(access.erase(r).status()==Status::timeout,114);r.preset_id=1;++r.catalog.generation;
    CHECK(access.reconcile_selection(root.scene,r)==Status::busy && root.selection(access).empty(),115);
    medium.lost_ack=false;CHECK(store.recover()==ok && access.reconcile_selection(root.scene,r)==ok && root.selection(access).id==1,116);
    CHECK(access.erase(r).ok(),117);auto latest=store.stamp();CHECK(latest.ok(),120);r.catalog=*latest.get();
    CHECK(access.reconcile_selection(root.scene,r)==Status::invalid && root.selection(access).empty(),118);
    std::printf("cold selection reconciliation: 43 assertion groups\n");
    return 0;
}
int main() {
    Gate gate;Medium medium{gate};Store store(medium,11,300,1);Access access(store,gate,100);Root root(gate,access);
    CHECK(store.recover()==ok,1);
    ScenePreset p{120,{1,2,3},{}};
    p.effect.layout={Geometry::strip,2,{{{0,100,3,true,false},{120,180,4,false,true}}}};
    p.effect.second_style=SegmentStyle{EffectId::noise,1,{11,12,13},{14,15,16},42,100,{}};
    const auto bytes=ScenePresetCodec::encode(p,300);CHECK(bytes.ok(),2);
    auto stamp=store.stamp();CHECK(stamp.ok(),3);
    CatalogRequest r{{ControlTransport::rest,1,2},7,80,*stamp.get(),0};
    auto first=access.create(r,*bytes.get());CHECK(first.ok(),4);r.catalog=first.get()->stamp;
    auto second=access.create(r,*bytes.get());CHECK(second.ok(),5);r.catalog=second.get()->stamp;
    auto select=[&](std::uint32_t id,std::uint64_t request) noexcept {r.preset_id=id;return access.select(root,r,root.owner.snapshot().stamp.revision,request);};
    CHECK(root.ordinary(0)==ok && root.selection(access).empty(),6);
    CHECK(select(1,1).status==ok && root.dispatch()==ok && root.selection(access).empty(),7);
    const auto reads=medium.reads;
    CHECK(root.publish()==ok && root.selection(access).id==1 && medium.reads==reads,8);
    CHECK(!root.owner.snapshot().requested_on && !root.scene.eligible_lit_scene(),9);
    CHECK(root.scene.last_committed_selection()->preferred_brightness==120 && root.scene.last_committed()->effect==p.effect,10);
    auto render_hash=[&]() noexcept {
        std::uint64_t hash=0;std::size_t count=0;
        if(!root.rendered || root.rendered->render_scene(300,[&](std::size_t i,luma::domain::LinearRgb16 c) noexcept {
            hash=(hash*1099511628211ULL)^((std::uint64_t{c.r}<<32)|(std::uint64_t{c.g}<<16)|c.b)^i;++count;
        },123456)!=ok || count!=300) return std::uint64_t{0};
        return hash;
    };
    const auto hash=render_hash();CHECK(hash!=0,58);
    const auto revision=root.scene.last_committed()->applied_revision;
    CHECK(select(2,2).status==ok && root.dispatch()==ok && root.publish()==ok && root.selection(access).id==2,11);
    CHECK(root.scene.last_committed()->applied_revision==revision && render_hash()==hash,12);
    CHECK(select(2,3).status==ok && root.dispatch()==ok && root.publish()==ok && root.scene.last_committed()->applied_revision==revision,13);
    CHECK(root.ordinary(0,true)==ok && root.selection(access).empty() && root.scene.last_committed()->applied_revision==revision,14);
    CHECK(select(1,4).status==ok && root.dispatch()==ok && root.publish()==ok && root.selection(access).id==1,15);
    CHECK(root.owner.apply({PowerIntent::on,{},{}},root.expected())==ok && root.ordinary(80)==ok && root.selection(access).id==1,16);
    CHECK(root.ordinary(70)==ok && root.selection(access).id==1 && root.scene.eligible_lit_scene(),17);
    const auto old=*root.scene.last_committed();
    CHECK(select(2,5).status==ok && root.dispatch()==ok,18);
    const auto used=root.ledger.used();
    CHECK(root.publish(70,[&]() noexcept {gate.allow=false;})==Status::unauthorized && root.selection(access).id==1 && root.ledger.used()==used,19);
    gate.allow=true;CHECK(root.scene.last_committed()->applied_revision==old.applied_revision && root.publish(70)==Status::busy,20);
    CHECK(select(2,6).status==ok && root.dispatch()==ok,21);
    CHECK(root.publish(70,[&]() noexcept {root.auth.allow=false;})==Status::unauthorized && root.selection(access).id==1,22);
    root.auth.allow=true;
    // Forged pending command/shape and stamp must not override actual scene.
    CHECK(select(2,7).status==ok && root.dispatch()==ok,23);
    auto command=root.commit.pending->command.expand();auto source=root.commit.pending->stamp;
    auto prep=luma::control::PreparedLightScene::prepare(root.owner.snapshot(),70);CHECK(prep.ok(),24);
    auto bad=command;bad.patch.brightness=121;
    CHECK(commit_preset_scene(root.scene,*prep.get(),bad,source,root.auth,gate)==Status::conflict,25);
    bad=command;bad.patch.effect->second_style->seed++;
    CHECK(commit_preset_scene(root.scene,*prep.get(),bad,source,root.auth,gate)==Status::conflict,26);
    auto wrong=source;++wrong.off_fence;
    CHECK(commit_preset_scene(root.scene,*prep.get(),command,wrong,root.auth,gate)==Status::conflict,27);
    bad=command;bad.preset={};CHECK(commit_preset_scene(root.scene,*prep.get(),bad,source,root.auth,gate)==Status::invalid,28);
    struct NoPreset {bool permits(const OwnerCommand&) noexcept {return true;}} no;
    CHECK(commit_preset_scene(root.scene,*prep.get(),command,source,no,gate)==Status::unauthorized,29);
    auto held=root.ledger.reserve({120,50},gate.now,80);CHECK(held.ok(),30);
    CHECK(root.publish(70)==Status::resource_limit && root.selection(access).id==1,31);
    CHECK(root.ledger.cancel(*held.get())==ok,32);
    // Fresh catalog generation after preparation: do not change scene on veto.
    CHECK(select(2,8).status==ok && root.dispatch()==ok,33);
    ScenePreset q=p;q.brightness=121;const auto qbytes=ScenePresetCodec::encode(q,300);CHECK(qbytes.ok(),34);
    CHECK(root.publish(70,[&]() noexcept {auto replaced=access.replace(r,*qbytes.get());if(replaced.ok()) r.catalog=replaced.get()->stamp;})==Status::unauthorized,35);
    CHECK(root.selection(access).empty() && root.scene.last_committed_selection()->preset.id==1 && root.scene.last_committed()->applied_revision==old.applied_revision,36);
    CHECK(root.scene.reported_selection(0,r.catalog.generation).empty() && root.scene.reported_selection(r.catalog.epoch,0).empty(),37);
    CHECK(select(2,9).status==ok && root.dispatch()==ok,38);
    CHECK(root.publish(70)==ok && root.selection(access).id==2 && root.scene.last_committed_selection()->preferred_brightness==121,39);
    CHECK(root.owner.apply({{},122,{}},root.expected())==ok && root.ordinary(70)==ok && root.selection(access).empty(),40);
    CHECK(root.owner.apply({{},121,{}},root.expected())==ok && root.ordinary(70)==ok && root.selection(access).empty(),41);
    CHECK(select(2,10).status==ok && root.dispatch()==ok && root.publish(70)==ok && root.selection(access).id==2,42);
    CHECK(select(1,11).status==ok && root.dispatch()==ok,43);
    // OFF during preparation: old stamp must never publish, even if the
    // caller already reserved credits; existing eligible scene is vetoed.
    CHECK(root.publish(70,[&]() noexcept {(void)root.owner.apply({PowerIntent::off,{},{}},root.expected());})==Status::conflict,44);
    CHECK(root.selection(access).id==2 && !root.scene.eligible_lit_scene() && !root.owner.snapshot().requested_on,45);
    CHECK(root.publish()==Status::busy,46);
    CHECK(select(1,12).status==ok && root.dispatch()==ok,47);
    CHECK(root.publish(0,[&]() noexcept {gate.now=80;})==Status::timeout && root.selection(access).id==2,48);
    gate.now=81;r.expires_us=130;
    CHECK(select(1,13).status==ok && root.dispatch()==ok && root.publish()==ok && root.selection(access).id==1,49);
    CHECK(!root.scene.eligible_lit_scene(),50);
    gate.now=130;CHECK(root.selection(access).id==1,72);
    r.expires_us=180;CHECK(select(1,14).status==ok && root.dispatch()==ok,51);
    medium.lost_ack=true;
    CHECK(root.publish(0,[&]() noexcept {(void)access.erase(r);})==Status::unauthorized && root.selection(access).empty(),52);
    medium.lost_ack=false;CHECK(store.recover()==ok,53);
    CHECK(root.selection(access).empty() && root.scene.last_committed_selection()->preset.id==1,54);
    // Direct owner callback changes live intent after prepared validation.
    // It must not publish a new tag using the earlier matching snapshot.
    auto now=root.owner.snapshot();auto prepared=luma::control::PreparedLightScene::prepare(now,0);CHECK(prepared.ok(),55);
    const auto prior=root.scene.last_committed()->applied_revision;
    const PresetReference candidate{11,77,3};
    CHECK(root.scene.commit_preset_at_boundary(*prepared.get(),now.stamp,candidate,p.patch(),[&]() noexcept {
        (void)root.owner.protect_off();return ok;
    })==Status::conflict && root.scene.last_committed()->applied_revision==prior,56);
    CHECK(!root.scene.eligible_lit_scene(),57);
    // Direct exact scene-owner checks with a permissive policy fixture. A
    // caller cannot use an arbitrary patch/stamp to relabel a prepared scene.
    luma::control::LightIntentOwner<> direct(9,120,p.color,300);
    auto st=direct.snapshot().stamp;CHECK(direct.apply(p.patch(),{st.epoch,st.off_fence,st.revision})==ok,59);
    st=direct.snapshot().stamp;luma::control::LightSceneOwner<> direct_scene(direct);
    auto dp=luma::control::PreparedLightScene::prepare(direct.snapshot(),0);CHECK(dp.ok(),60);
    auto permit=[]() noexcept {return ok;};
    auto wrong_patch=p.patch();wrong_patch.brightness=121;
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,wrong_patch,permit)==Status::conflict,61);
    wrong_patch=p.patch();wrong_patch.color=Rgb8{4,5,6};
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,wrong_patch,permit)==Status::conflict,62);
    wrong_patch=p.patch();wrong_patch.effect->second_style->seed++;
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,wrong_patch,permit)==Status::conflict,63);
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),{9,st.revision,st.off_fence+1},candidate,p.patch(),permit)==Status::conflict,64);
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,{},p.patch(),permit)==Status::invalid,65);
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,p.patch(),[]() noexcept {return Status::unauthorized;})==Status::unauthorized && !direct_scene.last_committed(),66);
    OwnerCommand direct_command{{ControlTransport::rest,1,2},CommandOperation::light,9,100,{},p.patch(),candidate};
    struct Policy {bool permits(const OwnerCommand&) noexcept {return true;}bool permits_preset(const OwnerCommand&) noexcept {return true;}} policy;
    struct Clock {std::uint64_t first,second;unsigned reads{};std::uint64_t now_us() noexcept {return reads++?second:first;}} expired{99,100},rollback{99,98},valid_clock{98,99};
    CHECK(commit_preset_scene(direct_scene,*dp.get(),direct_command,st,policy,expired)==Status::timeout,67);
    CHECK(commit_preset_scene(direct_scene,*dp.get(),direct_command,st,policy,rollback)==Status::conflict,68);
    CHECK(commit_preset_scene(direct_scene,*dp.get(),direct_command,st,policy,valid_clock)==ok && direct_scene.reported_selection(11,77)==candidate,69);
    CHECK(direct_scene.reported_selection(11,78).empty() && direct_scene.reported_selection(12,77).empty(),70);
    CHECK(direct_scene.commit_manual_at_boundary(*dp.get())==ok && direct_scene.reported_selection(11,77).empty(),71);
    auto foreign=direct_command;++foreign.epoch;
    CHECK(commit_preset_scene(direct_scene,*dp.get(),foreign,st,policy,valid_clock)==Status::conflict,73);
    wrong_patch=p.patch();wrong_patch.power=PowerIntent::on;
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,wrong_patch,permit)==Status::invalid,74);
    // A no-op OFF while already dark still advances the safety fence.
    CHECK(direct_scene.commit_preset_at_boundary(*dp.get(),st,candidate,p.patch(),[&]() noexcept {
        (void)direct.apply({PowerIntent::off,{},{}},{st.epoch,st.off_fence,st.revision});return ok;
    })==Status::conflict && direct_scene.reported_selection(11,77).empty(),78);
    CHECK(direct.protect_off()==ok,75);auto protected_p=luma::control::PreparedLightScene::prepare(direct.snapshot(),0);CHECK(protected_p.ok(),76);
    CHECK(direct_scene.commit_preset_at_boundary(*protected_p.get(),direct.snapshot().stamp,candidate,p.patch(),permit)==Status::conflict,77);
    if (const auto result=reconciliation_cases();result!=0) return result;
    std::printf("scene reference commit: 78 groups; owner=%zu scene=%zu selection=%zu prepared=%zu\n",sizeof(root.scene),sizeof(luma::control::AppliedLightScene),sizeof(luma::control::AppliedSceneSelection),sizeof(luma::control::PreparedLightScene));
}
