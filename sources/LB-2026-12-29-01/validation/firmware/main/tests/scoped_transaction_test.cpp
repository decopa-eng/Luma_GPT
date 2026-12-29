#include "scoped_request_admission.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::resources;
using luma::control::LightIntentOwner;
constexpr auto ok=Status::ok, conflict=Status::conflict, busy=Status::busy, limit=Status::resource_limit;
constexpr auto rest=ControlTransport::rest, ws=ControlTransport::websocket, mqtt=ControlTransport::mqtt, ha=ControlTransport::home_assistant;
constexpr LightPatch on{PowerIntent::on,{},{}}, off{PowerIntent::off,{},{}}, blue{{},{},Rgb8{0,0,255}}, dim{{},40,{}};
constexpr ResourceCredits cost{60,20};
#define CHECK(x,n) do {if (!(x)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
struct Auth {
    bool live=true;
    bool permits(const OwnerCommand& c) noexcept {return live && (c.peer.principal==1 || c.peer.principal==2);}
};
struct Mute {unsigned calls{};Status mute() noexcept {++calls;return ok;}};
using Owner=LightIntentOwner<>;
using Ledger=ReservationLedger<4>;
using Commit=LedgerLightCommit<Owner,Ledger>;
using Gate=ScopedRequestAdmission<2,2,1,Owner,Auth,Commit,Mute>;
OwnerCommand cmd(ControlTransport t,LightPatch p,std::optional<std::uint64_t> rev=0,std::uint64_t expires=100) noexcept {
    return {{t,1,10},CommandOperation::light,7,expires,rev,p};
}
int main() {
    Owner owner(7,100,{1,2,3});Ledger ledger(7,{120,40});Commit commit(owner,ledger,cost);Auth auth;Mute mute;
    Gate gate(owner,auth,commit,mute,0,100);
    auto c=cmd(rest,on);
    CHECK(gate.submit(c,0,0).status==Status::invalid,1);
    CHECK(gate.submit(cmd(ha,on,{}),1,0).status==Status::invalid,2);
    auto first=gate.submit(c,1,0);CHECK(first.status==ok&&first.recorded&&!first.duplicate&&gate.size()==1,3);
    c.peer.transport=ws;auto retry=gate.submit(c,1,1);CHECK(retry.status==ok&&retry.recorded&&retry.duplicate&&gate.size()==1,4);
    c.patch=off;CHECK(gate.submit(c,1,1).status==conflict&&gate.size()==1,5);
    c.patch=on;c.expires_us=99;CHECK(gate.submit(c,1,1).status==conflict,6);
    c.expires_us=100;auth.live=false;CHECK(gate.submit(c,1,1).status==Status::unauthorized,7);
    auth.live=true;c.peer.session=11;CHECK(gate.submit(c,1,1).status==ok&&gate.size()==2,8);
    CHECK(gate.submit(cmd(rest,on),2,1).status==busy,9);
    CHECK(gate.dispatch(1)==ok&&owner.snapshot().requested_on&&ledger.used()==cost,10);
    CHECK(gate.dispatch(1)==conflict&&ledger.used()==cost&&gate.size()==0,11);
    c.peer.session=10;CHECK(gate.submit(c,1,1).duplicate&&gate.size()==0,12);
    CHECK(gate.submit(cmd(rest,blue,1),3,1).status==busy,13); // cache, not queue, full
    CHECK(gate.submit(cmd(ha,blue,{}),0,1).status==ok&&gate.dispatch(1)==ok&&owner.snapshot().color==Rgb8(0,0,255)&&ledger.used()==cost,14);
    auto other=ledger.reserve({1,1},1,90);CHECK(other.ok()&&ledger.commit(*other.get(),1)==ok,15);
    const auto before=owner.snapshot();
    CHECK(gate.submit(cmd(mqtt,dim,{}),0,1).status==ok&&gate.dispatch(1)==limit,16);
    CHECK(owner.snapshot().stamp.revision==before.stamp.revision&&owner.snapshot().preferred_brightness==100&&ledger.used()==(ResourceCredits{61,21}),17);
    CHECK(gate.submit(cmd(ha,blue,{}),0,1).status==ok&&gate.dispatch(1)==ok&&ledger.used()==(ResourceCredits{61,21}),18); // no-op needs no second reserve
    CHECK(ledger.release(*other.get())==ok,19);
    CHECK(gate.submit(cmd(ha,dim,{}),0,1).status==ok&&gate.dispatch(1)==ok&&ledger.used()==cost&&owner.snapshot().preferred_brightness==40,20);
    auto stop=cmd(rest,off,owner.snapshot().stamp.revision);auto sr=gate.submit(stop,4,1);
    CHECK(sr.status==ok&&sr.recorded&&!owner.snapshot().requested_on,21);
    const auto fence=owner.snapshot().stamp.off_fence;
    CHECK(gate.submit(stop,4,2).duplicate&&owner.snapshot().stamp.off_fence==fence,22);
    auto m=cmd(ws,{},{});m.operation=CommandOperation::mic_mute;
    auto mr=gate.submit(m,5,2);CHECK(mr.status==ok&&!mr.recorded&&mute.calls==1,23); // safety cache full, mute still executes
    CHECK(gate.submit(cmd(rest,on,owner.snapshot().stamp.revision,110),5,20).status==busy,24); // horizon protects unrecorded ID
    CHECK(gate.submit(m,5,3).status==conflict,25); // clock rollback seals owner normal lane
    CHECK(gate.mute_local()==ok&&mute.calls==2&&gate.size()==0,26);
    CHECK(gate.submit(cmd(ha,on,{},120),0,21).status==conflict,27);
    CHECK(commit.retire()==ok&&ledger.used()==ResourceCredits{},28);
    // Fresh runtime fixture for scope, expiry, safety priority and post-expiry IDs.
    Owner o2(7,100,{});Ledger l2(7,{120,40});Commit k2(o2,l2,cost);Gate g2(o2,auth,k2,mute,0,100);
    auto a=cmd(rest,on,0,10);CHECK(g2.submit(a,1,0).status==ok,29);
    auto b=a;b.peer.principal=2;auto br=g2.submit(b,1,0);CHECK(br.status==ok&&!br.duplicate&&g2.size()==2,30);
    auto off2=cmd(rest,off,0,20);CHECK(g2.submit(off2,2,0).status==ok&&g2.size()==2,31);
    CHECK(g2.dispatch(0)==conflict&&g2.dispatch(0)==conflict&&!o2.snapshot().requested_on&&l2.used()==ResourceCredits{},32);
    CHECK(g2.submit(a,1,10).status==Status::timeout,33);
    a.expires_us=30;CHECK(g2.submit(a,1,10).status==ok&&g2.dispatch(10)==ok&&o2.snapshot().requested_on,34);
    auto revoke=cmd(ws,dim,o2.snapshot().stamp.revision,30);CHECK(g2.submit(revoke,8,10).status==ok,35);
    auth.live=false;CHECK(g2.dispatch(10)==Status::unauthorized&&o2.snapshot().preferred_brightness==100,36);
    auth.live=true;CHECK(g2.submit(revoke,8,10).duplicate&&g2.size()==0,37); // receipt is admission, not applied
    auto remote_enable=cmd(ha,{},{});remote_enable.operation=CommandOperation::mic_enable;
    CHECK(g2.submit(remote_enable,0,10).status==Status::unauthorized,38);
    // Actual failed logical publish after staging due to revision exhaustion.
    LightIntentOwner<std::uint8_t> tiny(7,100,{});Ledger lt(7,{120,40});LedgerLightCommit tx(tiny,lt,cost);
    auto p=cmd(rest,on,0,100);CHECK(tx.apply(tiny,p,{7,0,0},0)==ok&&lt.used()==cost,39);
    for(unsigned i=0;i<253;++i) {
        auto st=tiny.snapshot().stamp;LightPatch change{{},static_cast<std::uint8_t>(i%2+1),{}};
        CHECK(tiny.apply(change,{7,st.off_fence,st.revision})==ok,40);
    }
    auto st=tiny.snapshot().stamp;CHECK(st.revision==254,41);
    p=cmd(rest,dim,st.revision);CHECK(tx.apply(tiny,p,{7,st.off_fence,st.revision},1)==limit,42);
    CHECK(tiny.snapshot().terminal_fault&&!tiny.snapshot().requested_on&&lt.used()==cost,43);
    CHECK(tx.retire()==ok&&lt.used()==ResourceCredits{},44);
    Owner otherowner(7,100,{});const auto fresh=o2.snapshot().stamp;
    CHECK(k2.apply(otherowner,cmd(rest,dim,fresh.revision),{7,fresh.off_fence,fresh.revision},10)==conflict&&o2.snapshot().preferred_brightness==100,45);
    CHECK(k2.retire()==conflict,46);
    CHECK(k2.apply(o2,cmd(rest,dim,0),{7,0,0},10)==conflict,47);
    CHECK(k2.apply(o2,cmd(rest,dim,o2.snapshot().stamp.revision,10),{7,o2.snapshot().stamp.off_fence,o2.snapshot().stamp.revision},10)==Status::timeout,48);
    // Safety saturation horizon expires without permanent normal shutdown.
    Owner o3(7,100,{});Ledger l3(7,{120,40});Commit k3(o3,l3,cost);Gate g3(o3,auth,k3,mute,0,100);
    auto s3=cmd(rest,off,0,5);CHECK(g3.submit(s3,1,0).recorded,49);
    auto s4=cmd(ws,{}, {},10);s4.operation=CommandOperation::mic_mute;
    CHECK(g3.submit(s4,2,0).status==ok&&!g3.submit(s4,2,0).recorded,50);
    CHECK(g3.submit(cmd(rest,on,0,20),2,9).status==busy,51);
    CHECK(g3.submit(cmd(rest,on,0,20),2,10).status==ok&&g3.dispatch(10)==ok&&o3.snapshot().requested_on,52);
    // Exact command payload and peer/epoch validation, including revision.
    Owner o4(7,100,{});Ledger l4(7,{120,40});Commit k4(o4,l4,cost);Gate g4(o4,auth,k4,mute,0,100);
    auto z=cmd(rest,dim,0,100);CHECK(g4.submit(z,1,0).recorded,53);
    z.revision=1;CHECK(g4.submit(z,1,0).status==conflict,54);
    z.revision=0;z.patch.brightness=41;CHECK(g4.submit(z,1,0).status==conflict,55);
    z.patch=dim;z.epoch=8;CHECK(g4.submit(z,1,0).status==conflict,56);
    z.epoch=7;z.peer.transport=static_cast<ControlTransport>(255);CHECK(g4.submit(z,1,0).status==Status::unauthorized,57);
    z.peer.transport=rest;z.expires_us=101;CHECK(g4.submit(z,1,0).status==Status::timeout,58);
    CHECK(g4.dispatch(0)==ok&&o4.snapshot().preferred_brightness==40,59);
    z=cmd(rest,blue,1,100);CHECK(g4.submit(z,2,0).recorded,60);
    z.patch.color=Rgb8{0,0,254};CHECK(g4.submit(z,2,0).status==conflict,61);
    g4.close_normal_admission();CHECK(g4.size()==0&&g4.dispatch(0)==conflict,62);
    CHECK(g4.mute_local()==ok,63);
    // A ledger from another runtime must not pay for this owner's transaction.
    Owner o5(7,100,{});Ledger wrong_ledger(8,{120,40});Commit k5(o5,wrong_ledger,cost);
    CHECK(k5.apply(o5,cmd(rest,on),{7,0,0},0)==conflict&&wrong_ledger.used()==ResourceCredits{}&&!o5.snapshot().requested_on,64);
    // Queue saturation must not record an unsuccessful normal admission.
    Owner o6(7,100,{});Ledger l6(7,{120,40});Commit k6(o6,l6,cost);
    ScopedRequestAdmission<1,3,1,Owner,Auth,Commit,Mute> g6(o6,auth,k6,mute,0,100);
    CHECK(g6.submit(cmd(rest,on),1,0).recorded,65);
    auto rejected=g6.submit(cmd(rest,dim),2,0);CHECK(rejected.status==busy&&!rejected.recorded,66);
    CHECK(g6.dispatch(0)==ok&&o6.snapshot().requested_on,67);
    CHECK(g6.submit(cmd(rest,dim,1),2,0).recorded&&g6.dispatch(0)==ok&&o6.snapshot().preferred_brightness==40,68);
    // Isolated normal-cache saturation, with queue space and no prior overflow.
    Owner o7(7,100,{});Ledger l7(7,{120,40});Commit k7(o7,l7,cost);
    ScopedRequestAdmission<2,1,1,Owner,Auth,Commit,Mute> g7(o7,auth,k7,mute,0,100);
    CHECK(g7.submit(cmd(rest,on),1,0).recorded&&g7.dispatch(0)==ok,69);
    CHECK(g7.submit(cmd(rest,dim,1),2,0).status==busy&&g7.size()==0,70);
    // Full replay cache and distinct standard queue values must coexist.
    // Expired receipt reuse must not change the queued historical command.
    Owner o8(7,100,{},8);Ledger l8(7,{120,40});Commit k8(o8,l8,cost);Gate g8(o8,auth,k8,mute,0,100);
    EffectSelection one{EffectId::gradient,1,{0,0,255}},two{EffectId::pulse,1,{0,255,0},100,0};
    one.layout={Geometry::strip,1,{{{0,3,1,true,false},{}}}};
    const LightPatch p1{{},{},{},one},p2{{},{},{},two};
    auto first8=cmd(rest,p1,0,10);CHECK(g8.submit(first8,1,0).recorded && g8.dispatch(0)==ok,71);
    auto second8=cmd(rest,p2,1,100);CHECK(g8.submit(second8,2,0).recorded && g8.dispatch(0)==ok,72);
    CHECK(o8.snapshot().effect==two && !o8.snapshot().requested_on,73);
    auto safe8=cmd(rest,{PowerIntent::off,{},{},EffectSelection{}},2,100);
    CHECK(g8.submit(safe8,3,0).recorded,74);
    EffectSelection three{EffectId::noise,1,{255,0,0},100,7},four{EffectId::gradient,1,{255,255,0}};
    auto q1=cmd(ha,{{},{},{},three},{},100),q2=cmd(mqtt,{{},{},{},four},{},100);
    CHECK(g8.submit(q1,0,0).status==ok && g8.submit(q2,0,0).status==ok && g8.size()==2,75);
    q1.patch.effect->seed=9;q2.patch.effect->end_color={};
    CHECK(g8.submit(second8,2,1).duplicate && g8.submit(safe8,3,1).duplicate,76);
    CHECK(g8.dispatch(1)==ok && o8.snapshot().effect==three,77);
    CHECK(g8.dispatch(1)==ok && o8.snapshot().effect==four,78);
    // Expired native record may be replaced even while its expired queue
    // entry is still waiting. The old entry must time out, not apply new data.
    auto old8=cmd(rest,p1,o8.snapshot().stamp.revision,20);
    CHECK(g8.submit(old8,1,10).recorded,79);
    auto fresh8=cmd(rest,p2,o8.snapshot().stamp.revision,40);
    CHECK(g8.submit(fresh8,1,20).recorded && g8.size()==2,80);
    CHECK(g8.dispatch(20)==Status::timeout && o8.snapshot().effect==four,81);
    CHECK(g8.dispatch(20)==ok && o8.snapshot().effect==two,82);
    CHECK(g8.submit(fresh8,1,20).duplicate && g8.size()==0,83);
    g8.close_normal_admission();CHECK(g8.size()==0 && k8.retire()==ok && l8.used()==ResourceCredits{},84);
    std::printf("84 assertion groups; scoped gate=%zu transaction=%zu bytes\n",sizeof(gate),sizeof(commit));
}
