#include "preset_catalog_access.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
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
    unsigned checks{};
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t epoch() const noexcept {return runtime;}
    bool permits(const CatalogRequest& r,CatalogAction) noexcept {
        ++checks;return allow && r.peer.principal==1 && r.peer.session==2;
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
using Access=PresetCatalogAccess<Store,Gate,2>;
using Legacy=PresetCatalogAccess<Store,Gate>;
struct Auth {
    Access& access;bool allow{true};
    bool permits(const OwnerCommand& c) noexcept {return allow && c.peer.principal==1 && c.peer.session==2;}
    bool permits_preset(const OwnerCommand& c) noexcept {return access.permits_preset(c);}
};
struct Mute {Status mute() noexcept {return ok;}};
// The tagged opt-in is a host observation fixture ONLY. This is not RuntimeRoot
// or applied scene publication. Uses the actual logical credit transaction.
struct Commit {
    static constexpr bool supports_preset_reference=true;
    LedgerLightCommit<Owner,Ledger> logical;
    PresetReference last{};unsigned calls{};
    Commit(Owner& o,Ledger& l) noexcept : logical(o,l,{60,20}) {}
    Status apply(Owner& o,const OwnerCommand& c,CommandExpectation e,std::uint64_t now) noexcept {
        ++calls;const auto s=logical.apply(o,c,e,now);
        if(s==ok) last=c.preset;
        return s;
    }
};
struct Root {
    Gate& gate;Owner owner{7,255,{},300};Ledger ledger{7,{120,40}};Auth auth;
    Commit commit{owner,ledger};Mute mute;
    ScopedRequestAdmission<3,16,4,Owner,Auth,Commit,Mute> gateway{owner,auth,commit,mute,0,100};
    unsigned submissions{};OwnerCommand observed{};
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
int main() {
    Gate gate;Medium medium{gate};Store store(medium,11,300,1);Access access(store,gate,100);Root root(gate,access);
    CHECK(store.recover()==ok,1);
    ScenePreset p{120,{1,2,3},{}},q=p;q.brightness=200;
    p.effect.layout={Geometry::strip,2,{{{0,100,3,true,false},{120,180,4,false,true}}}};
    p.effect.second_style=SegmentStyle{EffectId::noise,1,{11,12,13},{14,15,16},42,100,{}};
    const auto a=ScenePresetCodec::encode(p,300),b=ScenePresetCodec::encode(q,300);CHECK(a.ok() && b.ok(),2);
    auto stamp=store.stamp();CHECK(stamp.ok(),3);
    CatalogRequest r{{ControlTransport::rest,1,2},7,80,*stamp.get(),0};
    auto first=access.create(r,*a.get());CHECK(first.ok(),4);r.catalog=first.get()->stamp;
    auto second=access.create(r,*b.get());CHECK(second.ok(),5);r.catalog=second.get()->stamp;r.preset_id=1;
    const auto before=medium.reads;
    OwnerCommand forged{r.peer,CommandOperation::light,7,r.expires_us,0,p.patch(),{r.catalog.epoch,r.catalog.generation,1}};
    CHECK(!access.permits_preset(forged) && root.gateway.submit(forged,1,gate.now).status==Status::unauthorized && medium.reads==before,6);
    medium.deny_on_read=true;CHECK(access.select(root,r,0,1).status==Status::unauthorized && root.submissions==0,7);
    medium.deny_on_read=false;gate.allow=true;
    auto receipt=access.select(root,r,0,1);CHECK(receipt.status==ok && receipt.recorded && !receipt.duplicate && root.gateway.size()==1,8);
    CHECK(root.observed.preset==forged.preset && root.observed.patch.effect==p.effect && !root.observed.patch.power,9);
    auto reads=medium.reads;CHECK(access.permits_preset(root.observed) && medium.reads==reads,10);
    auto bad=root.observed;bad.patch.brightness=121;CHECK(!access.permits_preset(bad),11);
    bad=root.observed;bad.patch.color=Rgb8{1,2,4};CHECK(!access.permits_preset(bad),12);
    bad=root.observed;bad.patch.effect->second_style->seed=43;CHECK(!access.permits_preset(bad),13);
    bad=root.observed;bad.preset.id=2;CHECK(!access.permits_preset(bad),14);
    bad=root.observed;bad.preset.generation++;CHECK(!access.permits_preset(bad),15);
    bad=root.observed;bad.preset.catalog_epoch++;CHECK(!access.permits_preset(bad),16);
    bad=root.observed;bad.peer.session++;CHECK(!access.permits_preset(bad),17);
    bad=root.observed;bad.peer.transport=ControlTransport::websocket;CHECK(!access.permits_preset(bad),18);
    bad=root.observed;bad.revision=1;CHECK(!access.permits_preset(bad),19);
    bad=root.observed;bad.expires_us++;CHECK(!access.permits_preset(bad),20);
    CHECK(medium.reads==reads && root.owner.snapshot().preferred_brightness==255 && root.commit.calls==0,21);
    receipt=access.select(root,r,0,1);CHECK(receipt.duplicate && root.gateway.size()==1,22);
    gate.allow=false;CHECK(root.dispatch()==Status::unauthorized && root.commit.calls==0,23);gate.allow=true;
    CHECK(access.select(root,r,0,1).duplicate && root.gateway.size()==0,24);
    CHECK(access.select(root,r,0,2).status==ok && root.dispatch()==ok && root.commit.last==forged.preset &&
        root.owner.snapshot().preferred_brightness==120 && !root.owner.snapshot().requested_on,25);
    CHECK(root.owner.snapshot().effect==p.effect,26);
    // Two witnesses retained even after dispatch; no eviction at capacity.
    auto rev=root.owner.snapshot().stamp.revision;
    r.preset_id=2;CHECK(access.select(root,r,rev,3).status==ok,27);
    auto held=root.ledger.reserve({60,20},gate.now,r.expires_us);CHECK(held.ok(),28);
    CHECK(root.dispatch()==Status::resource_limit && root.commit.last==forged.preset && root.owner.snapshot().preferred_brightness==120,29);
    CHECK(root.ledger.cancel(*held.get())==ok && access.select(root,r,rev,3).duplicate,30);
    auto other=r;other.expires_us++;CHECK(access.select(root,other,rev,4).status==Status::busy,31);
    // Exact ready stamp is live, not a cached grant. Replace invalidates old
    // witnesses even while their deadline remains valid.
    CHECK(access.select(root,r,rev,5).status==ok,32);
    const auto old_command=root.observed;auto updated=access.replace(r,*a.get());CHECK(updated.ok(),33);
    r.catalog=updated.get()->stamp;reads=medium.reads;
    CHECK(!access.permits_preset(old_command) && medium.reads==reads && root.dispatch()==Status::unauthorized,34);
    CHECK(access.select(root,r,rev,6).status==ok && root.gateway.size()==1,35);
    CHECK(root.manual({PowerIntent::off,{},{}},7).status==ok && root.dispatch()==Status::conflict && !root.owner.snapshot().requested_on,36);
    // Expiry and immutable historical admission. New deadline can recycle
    // old witnesses only after expiry; expired queued work never commits.
    gate.now=80;CHECK(!access.permits_preset(root.observed),37);
    r.expires_us=130;CHECK(access.select(root,r,rev,8).status==ok,38);
    gate.now=130;CHECK(root.dispatch()==Status::unauthorized && root.commit.last==forged.preset,39);
    gate.now=131;r.expires_us=180;CHECK(access.select(root,r,rev,9).status==ok,40);
    medium.lost_ack=true;auto deleted=access.erase(r);CHECK(deleted.status()==Status::timeout && !store.stamp().ok(),41);
    reads=medium.reads;CHECK(!access.permits_preset(root.observed) && medium.reads==reads && root.dispatch()==Status::unauthorized,42);
    medium.lost_ack=false;CHECK(store.recover()==ok,43);auto recovered=store.stamp();CHECK(recovered.ok(),44);
    r.catalog=*recovered.get();CHECK(access.select(root,r,rev,10).status==Status::invalid,45);
    r.preset_id=1;CHECK(access.select(root,r,rev,10).status==ok,46);
    const auto queued=root.observed;gate.runtime=8;CHECK(!access.permits_preset(queued) && root.dispatch()==Status::unauthorized,47);gate.runtime=7;
    // Default-deny even with the real witness policy; old logical commit is
    // not a scene-capable implementation. No capability is enabled here.
    LedgerLightCommit<Owner,Ledger> old(root.owner,root.ledger,{60,20});
    ScopedRequestAdmission<1,1,1,Owner,Auth,decltype(old),Mute> closed(root.owner,root.auth,old,root.mute,0,100);
    CHECK(closed.submit(queued,11,gate.now).status==Status::unauthorized && closed.size()==0,48);
    // New rejected admission must remove its freshly issued witness.
    root.auth.allow=false;auto reject=r;reject.expires_us++;CHECK(access.select(root,reject,rev,11).status==Status::unauthorized,49);
    CHECK(!access.permits_preset(root.observed),50);root.auth.allow=true;
    CHECK(access.select(root,reject,rev,11).status==ok,51);
    CHECK(root.dispatch()==ok && root.commit.last.id==1,54);
    CHECK(root.manual({{},125,{}},12).status==ok && root.dispatch()==ok && root.commit.last.empty(),55);
    // HA selection uses the real direct path and cannot turn on the owner.
    // Reclaim the two expired witnesses before using a distinct peer/expiry.
    gate.now=181;r.expires_us=230;r.peer.transport=ControlTransport::home_assistant;
    CHECK(access.select(root,r,{},0).status==ok && !root.owner.snapshot().requested_on,56);
    const auto ha=root.observed;reads=medium.reads;
    CHECK(access.permits_preset(ha) && medium.reads==reads && root.dispatch()==ok && root.commit.last.id==1,57);
    bad=ha;bad.operation=CommandOperation::mic_mute;CHECK(!access.permits_preset(bad),58);
    bad=ha;bad.patch.power=PowerIntent::on;CHECK(!access.permits_preset(bad),59);
    bad=ha;bad.peer.principal++;CHECK(!access.permits_preset(bad),60);
    gate.now=180;CHECK(!access.permits_preset(root.observed),52);gate.now=182;
    CHECK(!access.permits_preset(root.observed) && access.select(root,r,{},0).status==Status::conflict,53);
    std::printf("preset reference bridge: 60 groups; access=%zu legacy=%zu witness=%zu store=%zu\n",sizeof(Access),sizeof(Legacy),sizeof(StoredOwnerCommand),sizeof(Store));
}
