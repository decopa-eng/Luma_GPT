#include "preset_catalog_access.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::storage;
using Cat=PresetCatalog<3>;
using luma::control::LightIntentOwner;
using namespace luma::resources;
using Ledger=ReservationLedger<4>;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Trusted host policy fixture, not a native auth or maintenance proof.
struct Gate {
    std::uint64_t now{10},runtime_epoch{7},principal{1},session{2};
    bool select_ok{true},manage_ok{true},writable{true};
    unsigned checks{},write_checks{};
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t epoch() const noexcept {return runtime_epoch;}
    bool permits(const CatalogRequest& r,CatalogAction action) noexcept {
        ++checks;
        return r.peer.principal==principal && r.peer.session==session &&
            (action==CatalogAction::select?select_ok:manage_ok);
    }
    bool write_ready(const CatalogRequest&) noexcept {++write_checks;return writable;}
};
// Trusted test medium: exact reads/compare-and-commit; read-side injection
// changes policy facts, never reenters the owner. No physical durability claim.
struct Port {
    enum class Event { none, deny_select, deny_manage, expire, close_maintenance, epoch, clock };
    Gate& gate;
    Cat::Bytes data{Cat::empty()};
    const void* owner{};
    std::uint64_t generation{1};
    unsigned reads{},writes{};
    Event event{};
    std::uint64_t expire_at{100};
    bool lost_ack{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Cat::Bytes& out,std::uint64_t& g) noexcept {
        if (owner!=who) return Status::unauthorized;
        ++reads;out=data;g=generation;
        switch(event) {
        case Event::none:break;
        case Event::deny_select:gate.select_ok=false;break;
        case Event::deny_manage:gate.manage_ok=false;break;
        case Event::expire:gate.now=expire_at;break;
        case Event::close_maintenance:gate.writable=false;break;
        case Event::epoch:++gate.runtime_epoch;break;
        case Event::clock:gate.now=0;break;
        }
        event=Event::none;return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        if (owner!=who) return Status::unauthorized;
        if (generation!=expected) return Status::conflict;
        data=next;++generation;++writes;
        return lost_ack?Status::timeout:ok;
    }
    Status matches(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        return owner==who && expected==generation && next==data?ok:Status::driver_fault;
    }
};
using Store=PresetStore<3,Port>;
using Access=PresetCatalogAccess<Store,Gate>;
struct Auth {
    bool live{true};
    unsigned checks{};
    bool permits(const OwnerCommand& c) noexcept {
        ++checks;return live && c.peer.principal==1 && c.peer.session==2;
    }
};
struct Commit {
    LedgerLightCommit<LightIntentOwner<>,Ledger> logical;
    unsigned calls{};
    Commit(LightIntentOwner<>& owner,Ledger& ledger) noexcept : logical(owner,ledger,{60,20}) {}
    Status apply(LightIntentOwner<>& owner,const OwnerCommand& c,CommandExpectation e,std::uint64_t now) noexcept {
        ++calls;return logical.apply(owner,c,e,now);
    }
};
struct Mute {unsigned calls{};Status mute() noexcept {++calls;return ok;}};
// Adapter-shaped host fixture; real ScopedRequestAdmission, OwnerCommandAdmission
// LightIntentOwner, LedgerLightCommit and ReservationLedger. No RuntimeRoot,
// applied-frame/lease/native allocator proof.
struct Root {
    Gate& gate;
    LightIntentOwner<> owner{7,255,{0,0,0},300};
    Ledger ledger{7,{120,40}};
    Auth auth{};Commit commit{owner,ledger};Mute mute{};
    ScopedRequestAdmission<3,16,4,LightIntentOwner<>,Auth,Commit,Mute> gateway{owner,auth,commit,mute,0,200};
    bool running{true};unsigned submissions{};
    struct Endpoint {
        Root& root;CommandPeer peer;std::uint64_t epoch;
        AdmissionReceipt submit_preset(std::span<const std::uint8_t> bytes,std::uint64_t expires,
                    std::optional<std::uint64_t> revision,std::uint64_t id) const noexcept {
            ++root.submissions;
            if (epoch!=root.owner.snapshot().stamp.epoch) return {Status::conflict};
            auto p=ScenePresetCodec::decode(bytes,UINT32_MAX);
            if (!p.ok()) return {p.status()};
            return root.gateway.submit({peer,CommandOperation::light,epoch,expires,revision,p.get()->patch()},id,root.gate.now);
        }
    };
    std::optional<Endpoint> endpoint(CommandPeer peer) noexcept {
        if (!running) return {};
        return Endpoint{*this,peer,owner.snapshot().stamp.epoch};
    }
    auto intent() const noexcept {return std::optional{owner.snapshot()};}
    AdmissionReceipt light(LightPatch patch,std::uint64_t id,std::uint64_t expiry=100) noexcept {
        auto stamp=owner.snapshot().stamp;
        return gateway.submit({{ControlTransport::rest,1,2},CommandOperation::light,stamp.epoch,expiry,stamp.revision,patch},id,gate.now);
    }
    Status dispatch() noexcept {return gateway.dispatch(gate.now);}
};
static_assert(!std::is_copy_constructible_v<Access> && !std::is_move_constructible_v<Access>);
int main() {
    Gate gate;Port port{gate};Store store(port,11,300,1);Access access(store,gate,100);Root root{gate};
    CHECK(store.recover()==ok,1);
    auto s=store.stamp();CHECK(s.ok(),2);
    CatalogRequest request{{ControlTransport::rest,1,2},7,100,*s.get(),0};
    ScenePreset p{120,{1,2,3},{}};auto bytes=ScenePresetCodec::encode(p,300);CHECK(bytes.ok(),3);
    auto p2=p;p2.brightness=200;auto different=ScenePresetCodec::encode(p2,300);CHECK(different.ok(),4);
    const auto empty=port.data;const auto reads=port.reads;
    gate.manage_ok=false;CHECK(access.create(request,*bytes.get()).status()==Status::unauthorized && port.reads==reads,5);
    gate.manage_ok=true;gate.writable=false;CHECK(access.create(request,*bytes.get()).status()==Status::busy && port.reads==reads,6);
    gate.writable=true;
    auto bad=request;bad.peer.transport=ControlTransport::home_assistant;
    CHECK(access.create(bad,*bytes.get()).status()==Status::unauthorized && port.reads==reads,7);
    port.event=Port::Event::deny_manage;
    CHECK(access.create(request,*bytes.get()).status()==Status::unauthorized && port.writes==0 && port.data==empty,8);
    gate.manage_ok=true;port.event=Port::Event::close_maintenance;
    CHECK(access.create(request,*bytes.get()).status()==Status::busy && port.writes==0 && port.data==empty,9);
    gate.writable=true;port.event=Port::Event::expire;
    CHECK(access.create(request,*bytes.get()).status()==Status::timeout && port.writes==0 && port.data==empty,10);
    gate.now=101;request.expires_us=190;
    auto created=access.create(request,*bytes.get());CHECK(created.ok() && created.get()->id==1 && port.writes==1,11);
    CHECK(access.create(request,*bytes.get()).status()==Status::conflict && port.writes==1,12);
    const auto first=created.get()->stamp;request.catalog=first;request.preset_id=1;
    gate.manage_ok=true;port.event=Port::Event::deny_manage;
    CHECK(access.replace(request,*bytes.get()).status()==Status::unauthorized && port.writes==1,13);
    gate.manage_ok=true;auto no_change=access.replace(request,*bytes.get());
    CHECK(no_change.ok() && no_change.get()->stamp==first && port.writes==1,14);
    port.event=Port::Event::deny_manage;
    CHECK(access.replace(request,*different.get()).status()==Status::unauthorized && port.writes==1,15);
    gate.manage_ok=true;port.event=Port::Event::deny_manage;
    CHECK(access.erase(request).status()==Status::unauthorized && port.writes==1,16);
    gate.manage_ok=true;
    // Separate catalog/read auth from light auth. Invalid scopes do not access storage.
    const auto before_reads=port.reads;
    gate.select_ok=false;CHECK(access.select(root,request,0,1).status==Status::unauthorized && port.reads==before_reads,17);
    gate.select_ok=true;bad=request;bad.peer.session=3;
    CHECK(access.select(root,bad,0,1).status==Status::unauthorized && port.reads==before_reads,18);
    bad=request;bad.runtime_epoch=6;CHECK(access.select(root,bad,0,1).status==Status::conflict && port.reads==before_reads,19);
    bad=request;bad.expires_us=gate.now;CHECK(access.select(root,bad,0,1).status==Status::timeout && port.reads==before_reads,20);
    bad=request;bad.expires_us=UINT64_MAX;CHECK(access.select(root,bad,0,1).status==Status::timeout && port.reads==before_reads,21);
    CHECK(access.select(root,request,{},1).status==Status::invalid && access.select(root,request,0,0).status==Status::invalid && port.reads==before_reads,22);
    bad=request;bad.peer.transport=ControlTransport::home_assistant;
    CHECK(access.select(root,bad,{},1).status==Status::invalid && port.reads==before_reads,23);
    root.running=false;CHECK(access.select(root,request,0,1).status==Status::conflict && port.reads==before_reads,24);root.running=true;
    gate.runtime_epoch=8;bad=request;bad.runtime_epoch=8;
    CHECK(access.select(root,bad,0,1).status==Status::conflict && port.reads==before_reads,25);gate.runtime_epoch=7;
    bad=request;bad.catalog.generation--;
    CHECK(access.select(root,bad,0,1).status==Status::conflict && port.reads==before_reads,26);
    bad=request;bad.preset_id=0;CHECK(access.select(root,bad,0,1).status==Status::invalid && port.reads==before_reads,27);
    bad=request;bad.preset_id=2;CHECK(access.select(root,bad,0,1).status==Status::invalid && root.submissions==0,28);
    port.event=Port::Event::deny_select;
    CHECK(access.select(root,request,0,1).status==Status::unauthorized && root.submissions==0,29);gate.select_ok=true;
    port.event=Port::Event::epoch;
    CHECK(access.select(root,request,0,1).status==Status::conflict && root.submissions==0,30);gate.runtime_epoch=7;
    root.auth.live=false;CHECK(access.select(root,request,0,1).status==Status::unauthorized && root.gateway.size()==0,31);root.auth.live=true;
    CHECK(access.select(root,request,1,1).status==Status::conflict && root.gateway.size()==0,32);
    auto admitted=access.select(root,request,0,1);
    CHECK(admitted.status==ok && admitted.recorded && !admitted.duplicate && root.gateway.size()==1 && root.owner.snapshot().preferred_brightness==255,33);
    auto replay=access.select(root,request,0,1);CHECK(replay.status==ok && replay.duplicate && root.gateway.size()==1,34);
    CHECK(root.dispatch()==ok && root.owner.snapshot().preferred_brightness==120 && root.owner.snapshot().color==p.color && !root.owner.snapshot().requested_on,35);
    replay=access.select(root,request,0,1);CHECK(replay.status==ok && replay.duplicate && root.gateway.size()==0,36);
    CHECK(access.select(root,request,0,2).status==Status::conflict,37);
    // Revoked common light authority prevents queued commit even after successful catalog read.
    auto rev=root.owner.snapshot().stamp.revision;
    CHECK(access.select(root,request,rev,2).status==ok,38);root.auth.live=false;
    CHECK(root.dispatch()==Status::unauthorized && root.commit.calls==1,39);root.auth.live=true;
    // ON only via separately explicit light request; preset preserves existing ON/OFF.
    CHECK(root.light({PowerIntent::on,{},{}},3,190).status==ok && root.dispatch()==ok && root.owner.snapshot().requested_on,40);
    auto changed=access.replace(request,*different.get());CHECK(changed.ok() && port.writes==2,41);
    auto old=request;request.catalog=changed.get()->stamp;
    CHECK(access.select(root,old,{},0).status==Status::invalid,42);
    rev=root.owner.snapshot().stamp.revision;
    // Actual logical resource transaction: old credits + another participant
    // deny the new scene, yet a historical admission receipt stays historical.
    auto held=root.ledger.reserve({60,20},gate.now,request.expires_us);
    CHECK(held.ok() && (root.ledger.used()==ResourceCredits{120,40}),65);
    CHECK(access.select(root,request,rev,10).status==ok,66);
    CHECK(root.dispatch()==Status::resource_limit && root.owner.snapshot().requested_on &&
          root.owner.snapshot().preferred_brightness==120 && root.owner.snapshot().stamp.revision==rev,67);
    CHECK(root.ledger.cancel(*held.get())==ok && (root.ledger.used()==ResourceCredits{60,20}),68);
    auto rejected_replay=access.select(root,request,rev,10);
    CHECK(rejected_replay.status==ok && rejected_replay.duplicate && root.gateway.size()==0,69);
    CHECK(access.select(root,request,rev,4).status==ok && root.dispatch()==ok && root.owner.snapshot().requested_on && root.owner.snapshot().preferred_brightness==200,43);
    CHECK(access.select(root,old,rev,4).status==Status::conflict,44);
    auto replace_again=access.replace(request,*bytes.get());CHECK(replace_again.ok(),45);request.catalog=replace_again.get()->stamp;
    CHECK(access.select(root,request,rev,4).status==Status::conflict,46);
    rev=root.owner.snapshot().stamp.revision;
    CHECK(access.select(root,request,rev,5).status==ok,47);
    CHECK(root.light({PowerIntent::off,{},{}},6,190).status==ok && root.dispatch()==Status::conflict && !root.owner.snapshot().requested_on && root.owner.snapshot().preferred_brightness==200,48);
    CHECK(root.owner.protect_off()==ok,49);
    rev=root.owner.snapshot().stamp.revision;
    CHECK(access.select(root,request,rev,7).status==Status::conflict && !root.owner.snapshot().requested_on,50);
    CHECK(root.owner.clear_protection_after_local_recovery()==ok,51);
    auto ha=request;ha.peer.transport=ControlTransport::home_assistant;
    auto ha_receipt=access.select(root,ha,{},0);
    CHECK(ha_receipt.status==ok && !ha_receipt.recorded && root.dispatch()==ok && !root.owner.snapshot().requested_on && root.owner.snapshot().preferred_brightness==120,52);
    // A deleted preset cannot be resolved; acknowledged deletion advances the stamp.
    auto erased=access.erase(request);CHECK(erased.ok() && port.writes==4,53);
    request.catalog=erased.get()->stamp;rev=root.owner.snapshot().stamp.revision;
    CHECK(access.select(root,request,rev,8).status==Status::invalid,54);
    request.preset_id=0;port.lost_ack=true;
    CHECK(access.create(request,*bytes.get()).status()==Status::timeout && store.stamp().status()==Status::busy,55);
    request.preset_id=2;CHECK(access.select(root,request,rev,8).status==Status::busy,56);
    port.lost_ack=false;CHECK(store.recover()==ok,57);auto recovered=store.stamp();CHECK(recovered.ok(),58);request.catalog=*recovered.get();
    // Queued normal command expiry and expiry during catalog IO are distinct.
    gate.now=102;request.expires_us=110;const auto commits=root.commit.calls;
    CHECK(access.select(root,request,rev,8).status==ok && root.gateway.size()==1,59);
    gate.now=110;CHECK(root.dispatch()==Status::timeout && root.commit.calls==commits && root.gateway.size()==0,60);
    request.expires_us=120;port.expire_at=120;port.event=Port::Event::expire;
    const auto submitted=root.submissions;
    CHECK(access.select(root,request,rev,9).status==Status::timeout && root.submissions==submitted,61);
    gate.now=121;request.expires_us=190;
    // Clock rollback closes this catalog owner permanently, before delivery.
    port.event=Port::Event::clock;
    CHECK(access.select(root,request,rev,9).status==Status::conflict && root.submissions==submitted && root.gateway.size()==0,62);
    gate.now=122;CHECK(access.select(root,request,rev,9).status==Status::conflict && root.submissions==submitted,63);
    CHECK(root.mute.calls==0,64);
    std::printf("preset catalog access: 69 assertion groups, access=%zu B, request=%zu B, store=%zu B\n",sizeof(Access),sizeof(CatalogRequest),sizeof(Store));
}
