#include "scoped_request_admission.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>
using namespace luma::app;
using namespace luma::contracts;
using namespace luma::resources;
using luma::control::LightIntentOwner;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if (!(c)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
struct Auth {
    bool live=true, select=true;
    std::uint64_t catalog_epoch=11,generation=20;
    bool permits(const OwnerCommand&) noexcept {return live;}
    bool permits_preset(const OwnerCommand& c) noexcept {
        return select && c.preset.catalog_epoch==catalog_epoch && c.preset.generation==generation;
    }
};
struct PlainAuth {bool permits(const OwnerCommand&) noexcept {return true;}};
struct Mute {unsigned calls{}; Status mute() noexcept {++calls;return ok;}};
using Owner=LightIntentOwner<>;
using Ledger=ReservationLedger<4>;
struct Commit {
    static constexpr bool supports_preset_reference=true; // observation fixture only
    LedgerLightCommit<Owner,Ledger> logical;
    PresetReference last{};
    unsigned calls{};
    Commit(Owner& o,Ledger& l) noexcept : logical(o,l,{60,20}) {}
    Status apply(Owner& o,const OwnerCommand& c,CommandExpectation e,std::uint64_t now) noexcept {
        ++calls;
        auto s=logical.apply(o,c,e,now);
        if (s==ok) last=c.preset; // observed successful logical intent only, not applied scene
        return s;
    }
};
OwnerCommand command(std::uint32_t id=1) noexcept {
    return {{ControlTransport::rest,1,2},CommandOperation::light,7,100,0,
        {{},120,Rgb8{1,2,3},EffectSelection{}},{11,20,id}};
}
int main() {
    Owner owner(7,255,{},300);Ledger ledger(7,{120,40});Commit commit(owner,ledger);Auth auth;Mute mute;
    ScopedRequestAdmission<3,8,2,Owner,Auth,Commit,Mute> gate(owner,auth,commit,mute,0,100);
    auto c=command(); auto initial=c;auto stored=StoredOwnerCommand(c);c.preset.id=2;
    CHECK(stored.expand().preset==initial.preset,1);
    auto partial=initial;partial.preset.catalog_epoch=0;
    CHECK(gate.submit(partial,1,1).status==Status::invalid,2);
    partial=initial;partial.preset.generation=0;CHECK(gate.submit(partial,1,1).status==Status::invalid,3);
    partial=initial;partial.preset.id=0;CHECK(gate.submit(partial,1,1).status==Status::invalid,4);
    partial=initial;partial.preset.id=UINT32_MAX;CHECK(gate.submit(partial,1,1).status==Status::invalid,5);
    partial=initial;partial.patch.power=PowerIntent::on;CHECK(gate.submit(partial,1,1).status==Status::invalid,6);
    partial.patch.power=PowerIntent::off;CHECK(gate.submit(partial,1,1).status==Status::invalid,7);
    partial=initial;partial.patch.brightness=0;CHECK(gate.submit(partial,1,1).status==Status::invalid,8);
    partial=initial;partial.patch.color.reset();CHECK(gate.submit(partial,1,1).status==Status::invalid,9);
    partial=initial;partial.patch.effect.reset();CHECK(gate.submit(partial,1,1).status==Status::invalid,10);
    partial=initial;partial.patch.brightness.reset();CHECK(gate.submit(partial,1,1).status==Status::invalid,11);
    partial=initial;partial.operation=CommandOperation::mic_mute;partial.patch={};
    CHECK(gate.submit(partial,1,1).status==Status::invalid && mute.calls==0,12);
    auth.select=false;CHECK(gate.submit(initial,1,1).status==Status::unauthorized,13);auth.select=true;
    CHECK(gate.submit(initial,1,1).recorded && gate.size()==1 && commit.calls==0,14);
    CHECK(gate.submit(c,1,1).status==Status::conflict && gate.size()==1,15);
    auto manual=initial;manual.preset={};CHECK(gate.submit(manual,1,1).status==Status::conflict,16);
    auth.generation=21;auto newgen=initial;newgen.preset.generation=21;
    CHECK(gate.submit(newgen,1,1).status==Status::conflict,17);
    auth.generation=20;auth.catalog_epoch=12;auto newepoch=initial;newepoch.preset.catalog_epoch=12;
    CHECK(gate.submit(newepoch,1,1).status==Status::conflict,18);auth.catalog_epoch=11;
    CHECK(gate.submit(initial,1,1).duplicate && gate.size()==1,19);
    partial=initial;partial.preset.id=0;
    CHECK(gate.submit(partial,1,1).status==Status::invalid,42);
    auth.select=false;CHECK(gate.submit(initial,1,1).status==Status::unauthorized,20);
    CHECK(gate.dispatch(1)==Status::unauthorized && commit.calls==0 && gate.size()==0,21);auth.select=true;
    CHECK(gate.submit(initial,1,1).duplicate && commit.calls==0,22);
    CHECK(gate.submit(initial,2,1).recorded && gate.dispatch(1)==ok,23);
    CHECK(commit.last==initial.preset && !owner.snapshot().requested_on && owner.snapshot().preferred_brightness==120,24);
    auto rev=owner.snapshot().stamp.revision;c.revision=rev;
    CHECK(gate.submit(c,3,1).recorded && gate.dispatch(1)==ok && commit.last==c.preset,25);
    CHECK(owner.snapshot().stamp.revision==rev && !owner.snapshot().requested_on,26);
    auto off=c;off.preset={};off.patch={PowerIntent::off,{},{}};
    CHECK(gate.submit(c,4,1).recorded && gate.submit(off,5,1).status==ok,27);
    CHECK(gate.dispatch(1)==Status::conflict && commit.calls==2,28);
    CHECK(gate.submit(c,4,1).duplicate && gate.size()==0,29);
    // Direct (standard/non-native) path has identical shape and policy checks.
    OwnerCommandAdmission<2,Owner,Auth,Commit,Mute> direct(owner,auth,commit,mute,0,100);
    partial=initial;partial.peer.transport=ControlTransport::home_assistant;partial.revision.reset();partial.preset.id=0;
    CHECK(direct.submit(partial,2)==Status::invalid,30);
    auto ha=c;ha.peer.transport=ControlTransport::home_assistant;ha.revision.reset();auth.select=false;
    CHECK(direct.submit(ha,2)==Status::unauthorized,31);auth.select=true;
    CHECK(direct.submit(ha,2)==ok,32);auth.generation=21;
    CHECK(direct.dispatch(2)==Status::unauthorized && commit.calls==2,33);auth.generation=20;
    CHECK(direct.submit(ha,2)==ok && direct.dispatch(2)==ok && commit.last==ha.preset,34);
    PlainAuth plain;OwnerCommandAdmission<1,Owner,PlainAuth,Commit,Mute> unsupported(owner,plain,commit,mute,0,100);
    CHECK(unsupported.submit(ha,2)==Status::unauthorized,35);
    ScopedRequestAdmission<1,1,1,Owner,PlainAuth,Commit,Mute> no_policy(owner,plain,commit,mute,0,100);
    CHECK(no_policy.submit(c,1,2).status==Status::unauthorized,36);
    manual.revision=rev;CHECK(no_policy.submit(manual,1,2).recorded && no_policy.dispatch(2)==ok,37);
    CHECK(commit.last.empty(),38);
    // Every field preserved exactly, including invalid typed values, by value.
    for (std::uint32_t i=0;i<65536;++i) {
        auto x=initial;x.preset={UINT64_MAX-i,static_cast<std::uint64_t>(i)*65537U,i};
        auto saved=StoredOwnerCommand(x);x.preset={};
        CHECK((saved.expand().preset==PresetReference{UINT64_MAX-i,static_cast<std::uint64_t>(i)*65537U,i}),39);
    }
    // Even with a supporting Auth, a commit path that cannot retain provenance
    // must not accept a tagged request (including direct HA admission).
    LedgerLightCommit<Owner,Ledger> old_commit(owner,ledger,{60,20});
    using OldCommit=decltype(old_commit);
    OwnerCommandAdmission<1,Owner,Auth,OldCommit,Mute> old_direct(owner,auth,old_commit,mute,0,100);
    CHECK(old_direct.submit(ha,2)==Status::unauthorized,40);
    ScopedRequestAdmission<1,1,1,Owner,Auth,OldCommit,Mute> old_gate(owner,auth,old_commit,mute,0,100);
    CHECK(old_gate.submit(c,1,2).status==Status::unauthorized && old_gate.size()==0,41);
    std::printf("preset reference: 42 assertion groups, 65536 provenance round trips; reference=%zu command=%zu stored=%zu gate=%zu\n",sizeof(PresetReference),sizeof(OwnerCommand),sizeof(StoredOwnerCommand),sizeof(gate));
}
