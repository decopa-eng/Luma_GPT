#include "local_consent_authority.hpp"
#include "owner_command_admission.hpp"
#include "maintenance_interlock.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>
#include <limits>

using namespace luma::app;
using namespace luma::resources;
using namespace luma::contracts;
using luma::control::LightIntentOwner;
constexpr auto ok=Status::ok;
constexpr auto unauthorized=Status::unauthorized;
constexpr auto conflict=Status::conflict;
constexpr auto busy=Status::busy;
constexpr auto limit=Status::resource_limit;
constexpr auto max=std::numeric_limits<std::uint64_t>::max();
#define CHECK(x,n) do {if (!(x)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)

// Test-only proof fixture, not a native local identity or physical presence proof.
struct Proof { LocalConsentScope scope; bool verified; };
struct Verifier {
    bool live=true;
    unsigned verifies{},rechecks{};
    bool verify_local_consent(const Proof& p,LocalConsentScope s) noexcept {
        ++verifies;
        const auto& a=p.scope;
        return live && p.verified && a.local_session==s.local_session && a.event_sequence==s.event_sequence &&
            a.expected_generation==s.expected_generation && a.token==s.token && same_lease(a.lease,s.lease) &&
            a.mask==s.mask && a.minimum==s.minimum && a.expires_us==s.expires_us;
    }
    bool still_authorized(LocalConsentScope) noexcept {++rechecks;return live;}
};
struct Native {
    static constexpr bool restartable_audio=true;
    static constexpr std::size_t resident_audio_bytes() noexcept {return sizeof(Native);}
    AudioCaptureToken active{7,0};
    unsigned starts{},stops{};
    bool stopped{},released{},absence{},fail_start{};
    Verifier* revoke_during_start{}; Verifier* revoke_during_minimum{};
    Result<ResourceCredits> minimum_audio_credits() noexcept {if(revoke_during_minimum) revoke_during_minimum->live=false;return Result<ResourceCredits>::success(ResourceCredits{100,20});}
    Status start_audio(AudioCaptureToken t) noexcept {active=t;++starts;stopped=released=false;if(revoke_during_start) revoke_during_start->live=false;return fail_start?Status::driver_fault:ok;}
    bool capture_healthy() noexcept {return !fail_start;}
    Status request_audio_stop(AudioCaptureToken t) noexcept {if (t!=active) return conflict;++stops;return ok;}
    Status verify_audio_stopped(AudioCaptureToken t) noexcept {return t==active&&stopped?ok:busy;}
    Status verify_audio_released(AudioCaptureToken t) noexcept {return t==active&&released?ok:busy;}
    Status verify_audio_unbound(ReservationHandle,AudioCaptureToken) noexcept {return absence?ok:busy;}
    Status request_cutoff(std::uint64_t) noexcept {return ok;}
    Status verify_cutoff(std::uint64_t) noexcept {return ok;}
    Status verify_quiescent(std::uint64_t) noexcept {return ok;}
    Status verify_worker_idle(std::uint64_t) noexcept {return ok;}
    template<class I> Status service(I&,AudioCaptureToken) noexcept {return ok;}
};
using Issuer=ExclusiveLeaseTable<3>;
using Authority=LocalConsentAuthority<Verifier>;
using Safety=MaintenanceInterlock<Issuer,Native,Authority>;
struct StartBridge {
    Safety& safety; std::uint64_t now;
    // Host-only bridge to actual interlock; actual scheduler's clock and native
    // producer/reader proof require separate integration regression.
    bool matches_consent(const Authority& a) const noexcept {return safety.consent_matches(a);}
    Status start_capture(AudioStartPermit& permit) noexcept {return safety.start_authorized_audio(permit,now); }
    Status stop_capture(AudioCaptureToken token) noexcept {return safety.stop_authorized_audio(token);}
};
struct Mute {
    Authority& authority; Safety& safety; unsigned requests{};
    Status mute() noexcept {++requests;return authority.mute(safety);}
};
struct Auth {
    bool valid=true; unsigned checks{};
    bool permits(const OwnerCommand& c) noexcept {++checks;return valid&&c.peer.principal==11&&c.peer.session==22;}
};
struct Commit {
    bool available=true; unsigned calls{};
    Status apply(LightIntentOwner<>& owner,const OwnerCommand& c,CommandExpectation e) noexcept {
        ++calls;return available?owner.apply(c.patch,e):limit;
    }
};
using Gateway=OwnerCommandAdmission<2,LightIntentOwner<>,Auth,Commit,Mute>;
constexpr ResourceCredits credits{100,20};
LocalConsentScope scope(ReservationHandle h,std::uint64_t gen,std::uint64_t event,std::uint64_t capture,std::uint64_t expiry=100) noexcept {
    return {12,event,gen,{7,capture},h,2,credits,expiry};
}
OwnerCommand command(ControlTransport t,CommandOperation op,LightPatch patch={},std::optional<std::uint64_t> rev=0,
                     std::uint64_t expiry=100) noexcept {
    return {{t,11,22},op,7,expiry,rev,patch};
}
int main() {
    Verifier v; Issuer issuer(7,{500,100},3); Native native; Authority a(v,7,100,0); Safety safety(issuer,native,7,a);
    StartBridge bridge{safety,0};
    CHECK(safety.activate_scope(7)==ok,1);
    auto claim=issuer.claim(2,credits,0,100);CHECK(claim.ok(),2);
    auto h=*claim.get(); auto s=scope(h,0,1,8); Proof p{s,true};
    CHECK(a.issue(Proof{p.scope,false},s,1).status()==unauthorized,3);
    auto wrong=s;wrong.local_session=13;CHECK(a.issue(p,wrong,1).status()==unauthorized,4);
    wrong=s;wrong.token.runtime_epoch=9;CHECK(a.issue(p,wrong,1).status()==Status::invalid,5);
    wrong=s;wrong.lease.incarnation=9;CHECK(a.issue(p,wrong,1).status()==Status::invalid,6);
    wrong=s;wrong.expires_us=102;CHECK(a.issue(p,wrong,1).status()==Status::invalid,7);
    auto g=a.issue(p,s,1);CHECK(g.ok()&&a.generation()==1&&g.get()->consent_generation==1,8);
    auto forged=*g.get();++forged.token.capture_epoch;
    CHECK(a.start_capture(bridge,forged,2,credits,2)==conflict&&native.starts==0,9);
    forged=*g.get();++forged.lease.slot;CHECK(a.start_capture(bridge,forged,2,credits,2)==conflict,10);
    forged=*g.get();++forged.lease.sequence;CHECK(a.start_capture(bridge,forged,2,credits,2)==conflict,11);
    forged=*g.get();++forged.consent_generation;CHECK(a.start_capture(bridge,forged,2,credits,2)==conflict,12);
    forged=*g.get();++forged.expires_us;CHECK(a.start_capture(bridge,forged,2,credits,2)==conflict,13);
    CHECK(a.start_capture(bridge,*g.get(),1,credits,2)==conflict,14);
    CHECK(a.start_capture(bridge,*g.get(),2,{101,20},2)==conflict,15);
    bridge.now=2;CHECK(a.start_capture(bridge,*g.get(),2,credits,2)==ok&&native.starts==1&&safety.accepts_audio({7,8}),16);
    CHECK(a.start_capture(bridge,*g.get(),2,credits,2)==unauthorized&&native.starts==1,17);
    CHECK(a.active_authorized({7,8},h)&&!a.active_authorized({7,9},h)&&!a.active_authorized({7,8},{7,h.sequence,h.slot+1}),79);
    auto active_attempt=scope(h,1,2,9);CHECK(a.issue(Proof{active_attempt,true},active_attempt,2).status()==busy,80);
    CHECK(a.issue(p,s,2).status()==conflict,18);
    CHECK(a.mute(safety)==ok&&a.generation()==2&&native.stops==1&&!safety.accepts_audio({7,8}),19);
    CHECK(safety.verify_audio_stopped(7)==busy&&issuer.used()==credits,20);
    native.stopped=true;CHECK(safety.verify_audio_stopped(7)==busy&&issuer.used()==credits,21);
    native.released=true;CHECK(safety.verify_audio_stopped(7)==ok&&issuer.used()==ResourceCredits{},22);
    auto claim2=issuer.claim(2,credits,3,100);CHECK(claim2.ok(),23);
    auto h2=*claim2.get();auto s2=scope(h2,1,2,9); // unconsumed proof from before mute
    CHECK(a.issue(Proof{s2,true},s2,3).status()==conflict,24);
    s2.expected_generation=2;auto g2=a.issue(Proof{s2,true},s2,3);CHECK(g2.ok(),25);
    v.live=false;CHECK(a.start_capture(bridge,*g2.get(),2,credits,4)==unauthorized&&native.starts==1,26);
    v.live=true;CHECK(a.start_capture(bridge,*g2.get(),2,credits,4)==unauthorized,27);
    CHECK(safety.rollback_audio_claim(*g2.get())==busy&&issuer.used()==credits,28);
    native.absence=true;CHECK(safety.rollback_audio_claim(*g2.get())==ok&&issuer.used()==ResourceCredits{},29);
    auto claim3=issuer.claim(2,{50,20},5,100);CHECK(claim3.ok(),30);
    auto s3=scope(*claim3.get(),3,3,10,50);auto g3=a.issue(Proof{s3,true},s3,5);CHECK(g3.ok(),31);
    bridge.now=6;CHECK(a.start_capture(bridge,*g3.get(),2,credits,6)==limit&&native.starts==1,32);
    CHECK(a.start_capture(bridge,*g3.get(),2,credits,6)==unauthorized,33);
    CHECK(safety.rollback_audio_claim(*g3.get())==ok&&issuer.used()==ResourceCredits{},34);
    auto claim4=issuer.claim(2,credits,7,100);CHECK(claim4.ok(),35);
    auto s4=scope(*claim4.get(),4,4,11,10);auto g4=a.issue(Proof{s4,true},s4,7);CHECK(g4.ok(),36);
    CHECK(a.start_capture(bridge,*g4.get(),2,credits,10)==unauthorized&&native.starts==1,37);
    CHECK(safety.rollback_audio_claim(*g4.get())==ok,38);
    auto claim5=issuer.claim(2,credits,11,100);CHECK(claim5.ok(),39);
    auto s5=scope(*claim5.get(),5,5,12);auto g5=a.issue(Proof{s5,true},s5,11);CHECK(g5.ok(),40);
    auto s6=scope(*claim5.get(),6,6,13);CHECK(a.issue(Proof{s6,true},s6,11).status()==busy,41);
    bridge.now=12;CHECK(a.start_capture(bridge,*g5.get(),2,credits,12)==ok&&safety.accepts_audio({7,12}),42);
    CHECK(a.issue(Proof{s5,true},s5,12).status()==conflict,43);
    LightIntentOwner<> light(7,100,{1,2,3});Auth auth;Commit commit;Mute mute{a,safety};Gateway gateway(light,auth,commit,mute,12,100);
    constexpr LightPatch on{PowerIntent::on,std::nullopt,std::nullopt};
    constexpr LightPatch off{PowerIntent::off,std::nullopt,std::nullopt};
    constexpr LightPatch brightness{std::nullopt,80,std::nullopt};
    constexpr auto rest=ControlTransport::rest, ws=ControlTransport::websocket, mqtt=ControlTransport::mqtt,ha=ControlTransport::home_assistant;
    for (auto t:{rest,ws,mqtt,ha}) CHECK(gateway.submit(command(t,CommandOperation::mic_enable),12)==unauthorized,44);
    auto invalid=command(rest,CommandOperation::light,on);invalid.peer.session=0;
    CHECK(gateway.submit(invalid,12)==unauthorized&&gateway.size()==0,45);
    CHECK(gateway.submit(command(rest,CommandOperation::light,on,std::nullopt),12)==Status::invalid,46);
    CHECK(gateway.submit(command(ws,CommandOperation::light,on,1),12)==conflict,47);
    CHECK(gateway.submit(command(rest,CommandOperation::light,on),12)==ok,48);
    CHECK(gateway.submit(command(ha,CommandOperation::light,brightness,std::nullopt),12)==ok,49);
    CHECK(gateway.submit(command(mqtt,CommandOperation::light,on,std::nullopt),12)==busy&&gateway.size()==2,50);
    CHECK(gateway.submit(command(ha,CommandOperation::mic_mute,{},std::nullopt,12),12)==Status::timeout&&mute.requests==0,51);
    CHECK(gateway.submit(command(ha,CommandOperation::mic_mute),12)==ok&&mute.requests==1&&!safety.accepts_audio({7,12})&&gateway.size()==2,52);
    CHECK(gateway.submit(command(mqtt,CommandOperation::light,off,std::nullopt),12)==ok&&light.snapshot().stamp.off_fence==1,53);
    CHECK(gateway.dispatch(12)==conflict&&gateway.dispatch(12)==conflict&&commit.calls==0&&!light.snapshot().requested_on,54);
    CHECK(gateway.submit(command(rest,CommandOperation::light,on,0),13)==ok,55);
    auth.valid=false;CHECK(gateway.dispatch(13)==unauthorized&&!light.snapshot().requested_on,56);
    auth.valid=true;commit.available=false;
    CHECK(gateway.submit(command(rest,CommandOperation::light,on,0),13)==ok&&gateway.dispatch(13)==limit&&!light.snapshot().requested_on,57);
    commit.available=true;CHECK(gateway.submit(command(ws,CommandOperation::light,on,0),13)==ok&&gateway.dispatch(13)==ok&&light.snapshot().requested_on,58);
    CHECK(gateway.submit(command(ha,CommandOperation::light,brightness,std::nullopt,14),13)==ok&&gateway.dispatch(14)==Status::timeout,59);
    CHECK(gateway.submit(command(mqtt,CommandOperation::light,brightness,std::nullopt),14)==ok,60);
    CHECK(light.protect_off()==ok&&gateway.dispatch(14)==conflict&&!light.snapshot().requested_on,61);
    CHECK(light.clear_protection_after_local_recovery()==ok&&!light.snapshot().requested_on,62);
    CHECK(gateway.dispatch(13)==conflict&&gateway.mute_local()==ok&&mute.requests==2,63);
    Gateway exhausted(light,auth,commit,mute,14,100,max);
    CHECK(exhausted.submit(command(mqtt,CommandOperation::light,on,std::nullopt),14)==limit,64);
    CHECK(exhausted.mute_local()==ok&&mute.requests==3,65);
    CHECK(exhausted.submit(command(mqtt,CommandOperation::light,off,std::nullopt),14)==ok&&!light.snapshot().requested_on,66);
    Verifier v2;Authority overflow(v2,7,100,0,max-1);Issuer io(7,{500,100},3);Native no;Safety so(io,no,7,overflow);StartBridge bo{so,1};
    auto smax=scope({7,99,0},max-1,1,99);auto gm=overflow.issue(Proof{smax,true},smax,1);
    CHECK(gm.ok()&&overflow.generation()==max,67);
    CHECK(overflow.mute(so)==limit&&overflow.generation()==max,68);
    CHECK(overflow.start_capture(bo,*gm.get(),2,credits,1)==unauthorized,69);
    CHECK(overflow.issue(Proof{smax,true},smax,1).status()==limit,70);
    Authority rollback(v2,7,100,20);auto sr=scope({7,98,0},0,1,100);
    CHECK(rollback.issue(Proof{sr,true},sr,19).status()==conflict,71);
    CHECK(rollback.issue(Proof{sr,true},sr,20).status()==limit,72);
    // Same owner, FIFO wrap and current-state absolute HA updates; not exactly once.
    Gateway fifo(light,auth,commit,mute,20,100);
    for(unsigned i=0;i<64;++i) {
        CHECK(fifo.submit(command(ha,CommandOperation::light,on,std::nullopt),20)==ok,73);
        CHECK(fifo.submit(command(mqtt,CommandOperation::light,brightness,std::nullopt),20)==ok,74);
        CHECK(fifo.dispatch(20)==ok&&fifo.dispatch(20)==ok&&fifo.size()==0,75);
    }
    CHECK(light.snapshot().requested_on&&light.snapshot().preferred_brightness==80,76);
    native.stopped=native.released=true;CHECK(safety.verify_audio_stopped(7)==ok&&issuer.used()==ResourceCredits{},77);
    CHECK(native.starts==2&&native.stops==2,78);
    // Independent fixture: revocation before consumption, stale event/capture
    // counters, after native start and active session loss without renderer.
    Verifier vv;Issuer ii(7,{500,100},3);Native nn;Authority aa(vv,7,100,0);Safety ss(ii,nn,7,aa);StartBridge bb{ss,0};
    CHECK(ss.activate_scope(7)==ok,81);
    auto cc=ii.claim(2,credits,0,100);CHECK(cc.ok(),82);
    auto sc=scope(*cc.get(),0,1,8);auto gg=aa.issue(Proof{sc,true},sc,1);CHECK(gg.ok(),83);
    CHECK(aa.mute(ss)==ok&&aa.generation()==2&&aa.start_capture(bb,*gg.get(),2,credits,1)==unauthorized,84);
    nn.absence=true;nn.stopped=nn.released=true;CHECK(ss.rollback_audio_claim(*gg.get())==ok,85);
    auto cd=ii.claim(2,credits,2,100);CHECK(cd.ok(),86);
    auto replay=scope(*cd.get(),2,1,9);CHECK(aa.issue(Proof{replay,true},replay,2).status()==conflict,87);
    replay=scope(*cd.get(),2,2,8);CHECK(aa.issue(Proof{replay,true},replay,2).status()==conflict,88);
    auto sd=scope(*cd.get(),2,2,9,4);auto gd=aa.issue(Proof{sd,true},sd,2);CHECK(gd.ok(),89);
    bb.now=3;CHECK(aa.start_capture(bb,*gd.get(),2,credits,3)==ok&&aa.active_authorized({7,9},*cd.get()),90);
    CHECK(aa.service(ss,4)==ok&&aa.active_authorized({7,9},*cd.get())&&ss.accepts_audio({7,9}),91);
    vv.live=false;CHECK(!aa.active_authorized({7,9},*cd.get())&&aa.service(ss,5)==ok&&!ss.accepts_audio({7,9}),92);
    CHECK(nn.stops==2&&aa.generation()==4,93);
    nn.stopped=nn.released=true;CHECK(ss.verify_audio_stopped(7)==ok,94);
    vv.live=true;auto ce=ii.claim(2,credits,6,100);CHECK(ce.ok(),95);
    auto se=scope(*ce.get(),4,3,10);auto ge=aa.issue(Proof{se,true},se,6);CHECK(ge.ok(),96);
    bb.now=7;nn.revoke_during_start=&vv;
    CHECK(aa.start_capture(bb,*ge.get(),2,credits,7)==unauthorized&&!ss.accepts_audio({7,10})&&nn.starts==2&&nn.stops==3,97);
    nn.stopped=nn.released=true;CHECK(ss.verify_audio_stopped(7)==ok&&ii.used()==ResourceCredits{},98);
    CHECK(aa.start_capture(bb,*ge.get(),2,credits,8)==unauthorized,99);
    vv.live=true;nn.revoke_during_start=nullptr;
    auto cf=ii.claim(2,credits,9,100);CHECK(cf.ok(),106);
    auto sf=scope(*cf.get(),6,4,11);auto gf=aa.issue(Proof{sf,true},sf,9);CHECK(gf.ok(),107);
    bb.now=10;CHECK(aa.start_capture(bb,*gf.get(),2,credits,10)==ok,108);
    CHECK(aa.issue(Proof{sf,true},sf,9).status()==conflict&&!aa.active_authorized({7,11},*cf.get()),109);
    CHECK(aa.service(ss,10)==ok&&!ss.accepts_audio({7,11})&&nn.stops==4,110);
    nn.stopped=nn.released=true;CHECK(ss.verify_audio_stopped(7)==ok&&ii.used()==ResourceCredits{},111);
    // Fresh composition, interlock-originated stop invalidates authority too.
    Verifier vx;Issuer ix(7,{500,100},3);Native nx;Authority ax(vx,7,100,0);Safety sx(ix,nx,7,ax);StartBridge bx{sx,0};
    CHECK(sx.activate_scope(7)==ok,112);
    auto cx=ix.claim(2,credits,0,100);CHECK(cx.ok(),113);
    auto rx=scope(*cx.get(),0,1,8);auto gx=ax.issue(Proof{rx,true},rx,1);CHECK(gx.ok(),114);
    bx.now=2;CHECK(ax.start_capture(bx,*gx.get(),2,credits,2)==ok,115);
    CHECK(sx.request_audio_stop(7)==ok&&ax.service(sx,2)==ok&&!ax.active_authorized({7,8},*cx.get()),116);
    nx.stopped=nx.released=true;CHECK(sx.verify_audio_stopped(7)==ok,117);
    Authority maxed(vx,7,100,0,max);
    auto sm=scope({7,999,0},max,1,8);CHECK(maxed.issue(Proof{sm,true},sm,1).status()==limit,118);
    auto bad_peer=command(rest,CommandOperation::light,on);bad_peer.peer.principal=12;
    CHECK(gateway.submit(bad_peer,20)==unauthorized,119);
    // Ambiguous native attach must retain the committed lease until proof.
    Verifier vy;Issuer iy(7,{500,100},3);Native ny;Authority ay(vy,7,100,0);Safety sy(iy,ny,7,ay);StartBridge by{sy,0};
    CHECK(sy.activate_scope(7)==ok,120);
    auto cy=iy.claim(2,credits,0,100);CHECK(cy.ok(),121);
    auto ry=scope(*cy.get(),0,1,8);auto gy=ay.issue(Proof{ry,true},ry,1);CHECK(gy.ok(),122);
    ny.fail_start=true;by.now=2;
    CHECK(ay.start_capture(by,*gy.get(),2,credits,2)==Status::driver_fault&&ny.stops==1&&!sy.healthy()&&iy.used()==credits,123);
    CHECK(ay.start_capture(by,*gy.get(),2,credits,2)==unauthorized&&!ay.active_authorized({7,8},*cy.get()),124);
    ny.absence=true;CHECK(sy.rollback_audio_claim(*gy.get())==conflict&&sy.verify_audio_stopped(7)==busy&&iy.used()==credits,125);
    ny.stopped=ny.released=true;CHECK(sy.verify_audio_stopped(7)==ok&&iy.used()==ResourceCredits{},126);
    // Normal-lane clock failure discards queued work, no delayed ON replay.
    Gateway broken(light,auth,commit,mute,20,100);
    CHECK(broken.submit(command(mqtt,CommandOperation::light,on,std::nullopt),20)==ok,100);
    CHECK(broken.dispatch(19)==conflict&&broken.size()==0&&broken.dispatch(20)==conflict,101);
    CHECK(broken.mute_local()==ok,102);
    Gateway last_sequence(light,auth,commit,mute,20,100,max-1);
    CHECK(last_sequence.submit(command(mqtt,CommandOperation::light,on,std::nullopt),20)==ok,103);
    CHECK(last_sequence.submit(command(mqtt,CommandOperation::light,on,std::nullopt),20)==limit&&last_sequence.size()==0,104);
    CHECK(last_sequence.dispatch(20)==conflict&&last_sequence.mute_local()==ok,105);
    // No raw bool start entry and no public construction or copy of a permit.
    static_assert(!std::is_constructible_v<Safety,Issuer&,Native&,std::uint64_t>);
    static_assert(!std::is_default_constructible_v<AudioStartPermit> && !std::is_copy_constructible_v<AudioStartPermit> && !std::is_move_constructible_v<AudioStartPermit>);
    Verifier vz;Authority az(vz,7,100,0);Issuer iz(7,{500,100},3);Native nz;Safety sz(iz,nz,7,az);StartBridge bz{sz,1};
    CHECK(sz.activate_scope(7)==ok,127);
    Issuer other_issuer(7,{500,100},3);Native other_native;Safety other(other_issuer,other_native,7,az);
    CHECK(other.activate_scope(7)==conflict&&!other.healthy(),128);
    auto cz=iz.claim(2,credits,0,100);CHECK(cz.ok(),129);
    auto rz=scope(*cz.get(),0,1,8);auto gz=az.issue(Proof{rz,true},rz,1);CHECK(gz.ok(),130);
    CHECK(az.start_capture(bridge,*gz.get(),2,credits,1)==unauthorized&&nz.starts==0,131);
    CHECK(az.mute(safety)==unauthorized&&az.service(safety,1)==unauthorized,132);
    CHECK(az.start_capture(bz,*gz.get(),2,credits,1)==ok&&sz.accepts_audio({7,8}),133);
    vz.live=false;CHECK(!sz.accepts_audio({7,8})&&nz.stops==0,134);
    vz.live=true;CHECK(!sz.accepts_audio({7,8}),138);
    sz.service_audio(2);CHECK(nz.stops==1&&!sz.accepts_audio({7,8})&&iz.used()==credits,135);
    nz.stopped=nz.released=true;sz.service_audio(3);CHECK(iz.used()==ResourceCredits{},136);
    vz.live=true;sz.service_audio(4);CHECK(nz.starts==1&&nz.stops==1,137);
    Verifier vp; Authority ap(vp,7,100,0); Issuer ip(7,{500,100},3); Native np; Safety sp(ip,np,7,ap); StartBridge bp{sp,1};
    CHECK(sp.activate_scope(7)==ok,139);
    auto cp=ip.claim(2,credits,0,100);CHECK(cp.ok(),140);
    auto rp=scope(*cp.get(),0,1,8);auto gp=ap.issue(Proof{rp,true},rp,1);CHECK(gp.ok(),141);
    np.revoke_during_minimum=&vp;
    CHECK(ap.start_capture(bp,*gp.get(),2,credits,1)==unauthorized&&np.starts==0&&ip.used()==credits,142);
    np.absence=true;CHECK(sp.rollback_audio_claim(*gp.get())==ok&&ip.used()==ResourceCredits{},143);
    vp.live=true;CHECK(ap.start_capture(bp,*gp.get(),2,credits,1)==unauthorized,144);
    std::printf("144 assertion groups; 64 FIFO wrap cycles; authority=%zu gateway2=%zu bytes\n",sizeof(a),sizeof(gateway));
}
