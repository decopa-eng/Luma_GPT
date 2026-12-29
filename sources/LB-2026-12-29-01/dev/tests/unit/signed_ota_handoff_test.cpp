#include "signed_ota_handoff_fixture.hpp"
using Signed=SignedOtaHandoff<SignedBackend>;
int main() {
    SignedBackend base;CHECK(base.seed(),1);auto encoded=ManifestCodec::encode(manifest());CHECK(encoded.ok(),2);
    const auto raw=*encoded.get();base.signed_bytes=raw;
    auto stage=[&](SignedBackend& b) noexcept {Signed h(b);return h.stage(raw,sig,t,100);};
    auto step=[&](SignedBackend& b) noexcept {Signed h(b);return h.step(raw,sig,t,100);};
    auto advance=[&](SignedBackend& b) noexcept {auto r=step(b);return r.ok() && r.get()->action==BootAction::progress;};
    auto b=base;b.denied=true;CHECK(stage(b)==Status::unauthorized && b.writes==0 && b.claims==1 && b.releases==1,3);
    b=base;b.wrong_profile=true;CHECK(stage(b)==Status::conflict && b.writes==0,4);
    b=base;b.wrong_image=true;CHECK(stage(b)==Status::conflict && b.writes==0,5);
    b=base;b.wrong_selector=true;CHECK(stage(b)==Status::conflict && b.writes==0,6);
    b=base;b.wrong_floor=true;CHECK(stage(b)==Status::conflict && b.writes==0,7);
    b=base;b.stale=true;CHECK(stage(b)==Status::conflict && b.writes==0,8);
    b=base;b.rewind=true;CHECK(stage(b)==Status::timeout && b.writes==0,9);
    b=base;b.expire=true;CHECK(stage(b)==Status::timeout && b.writes==0,10);
    b=base;b.media_change=true;CHECK(stage(b)==Status::conflict && b.writes==0,11);
    b=base;b.admitted=false;CHECK(stage(b)==Status::busy && b.signatures==0 && b.releases==0,12);
    b=base;b.final_delay=true;CHECK(stage(b)==Status::timeout && b.writes==0,39);
    b=base;OtaHandoff<SignedBackend> unbound(b);CHECK(unbound.stage(t)==Status::unauthorized && b.writes==0,40);
    for(std::size_t cut=0;cut<C::Ticket::marker_offset+2;++cut) {
        b=base;b.budget=cut;CHECK(stage(b)==Status::timeout && !b.claimed,42);
        b.budget=SIZE_MAX;b.denied=true;const auto writes=b.writes;
        CHECK(stage(b)==Status::unauthorized && b.writes==writes,43);
        b.denied=false;CHECK(stage(b)==ok && b.claims==b.releases,44);
    }
    b=base;b.lose=true;CHECK(stage(b)==Status::timeout && !b.claimed,45);
    b.lose=false;b.denied=true;CHECK(stage(b)==Status::unauthorized,46);
    b.denied=false;CHECK(stage(b)==ok && b.writes==1,47);
    b=base;b.bad_ack=true;CHECK(stage(b)==Status::conflict && !b.claimed,48);
    b.bad_ack=false;CHECK(stage(b)==ok,49);
    CHECK(stage(base)==ok && base.writes==1 && base.claims==1 && base.releases==1 && base.signatures==1,13);
    CHECK(stage(base)==ok && base.writes==1 && base.signatures==2,14);
    b=base;OtaHandoff<SignedBackend> unbound_step(b);CHECK(unbound_step.step().status()==Status::unauthorized && b.writes==base.writes,41);
    b=base;b.media_change=true;CHECK(stage(b)==Status::conflict && b.writes==base.writes,50);
    // Revalidate every transition, including ready after reset. No cached grant.
    for(unsigned phase=0;phase<4;++phase) {
        b=base;for(unsigned i=0;i<phase;++i) CHECK(advance(b),15);
        const auto writes=b.writes;const auto claims=b.claims;const auto checks=b.signatures;
        b.denied=true;CHECK(step(b).status()==Status::unauthorized && b.writes==writes && !b.claimed,16);
        b.denied=false;b.stale=true;CHECK(step(b).status()==Status::conflict && b.writes==writes,17);
        b.stale=false;b.release_floor=11;CHECK(step(b).status()==Status::conflict && b.writes==writes,18);
        b.release_floor=10;b.wrong_image=true;CHECK(step(b).status()==Status::conflict && b.writes==writes,19);
        b.wrong_image=false;b.wrong_selector=true;CHECK(step(b).status()==Status::conflict && b.writes==writes,20);
        b.wrong_selector=false;b.wrong_floor=true;CHECK(step(b).status()==Status::conflict && b.writes==writes,21);
        b.wrong_floor=false;b.expire=true;CHECK(step(b).status()==Status::timeout && b.writes==writes,22);
        b.expire=false;auto wrong=t;wrong.after.binding.data[0]=9;Signed h(b);
        CHECK(h.step(raw,sig,wrong,100).status()==Status::conflict && b.writes==writes,23);
        CHECK(b.claims==claims+8 && b.releases==b.claims && b.signatures>checks,24);
        auto r=step(b);CHECK(r.ok() && r.get()->action==(BootAction::progress),25);
    }
    // Each signed write cut, including validity (modeled atomic), must fail
    // without an ACK. Recreate the coordinator, revoke, then permit recovery.
    const std::array<std::size_t,3> counts{1,C::Selector::marker_offset+2,F::Record::marker_offset+2};
    unsigned cuts=0;
    for(unsigned phase=0;phase<3;++phase) {
        auto start=base;for(unsigned i=0;i<phase;++i) CHECK(advance(start),26);
        for(std::size_t cut=0;cut<counts[phase];++cut) {
            b=start;b.budget=cut;CHECK(step(b).status()==Status::timeout && !b.claimed,27);
            b.budget=SIZE_MAX;b.denied=true;const auto writes=b.writes;
            CHECK(step(b).status()==Status::unauthorized && b.writes==writes,28);
            b.denied=false;CHECK(advance(b),29);++cuts;
        }
        b=start;b.lose=true;CHECK(step(b).status()==Status::timeout && !b.claimed,30);
        b.lose=false;b.denied=true;CHECK(step(b).status()==Status::unauthorized,31);
        b.denied=false;auto recovered=step(b);CHECK(recovered.ok() && recovered.get()->action==(BootAction::progress),32);
        b=start;b.bad_ack=true;CHECK(step(b).status()==Status::conflict && !b.claimed,33);
        b.bad_ack=false;CHECK(advance(b),34);
    }
    b=base;CHECK(advance(b) && advance(b) && advance(b) && advance(b),35);const auto writes=b.writes;
    for(unsigned i=0;i<64;++i) {auto r=step(b);CHECK(r.ok() && r.get()->action==BootAction::new_ready && b.writes==writes && b.release_writes==1,36);}
    // Old-reader behavior remains deliberately independent of new-image proof.
    b.running=t.before.binding.image;b.denied=true;b.data[1]={};const auto reads=b.new_reads;
    auto old=step(b);CHECK(old.ok() && old.get()->action==BootAction::old_read_only && b.new_reads==reads && b.writes==writes,37);
    CHECK(b.claims==b.releases && !b.claimed,38);
    using J=ReleaseJournal;
    const auto old_release=SignedBackend::initial_release();const ReleaseState new_release{2,77,raw};
    CHECK(release_advances(old_release,new_release),51);
    auto ready=base;CHECK(advance(ready) && advance(ready) && advance(ready),52);
    constexpr auto journal_cuts=J::Record::marker_offset+2;
    for(std::size_t cut=0;cut<journal_cuts;++cut) {
        b=ready;b.budget=cut;CHECK(step(b).status()==Status::timeout && !b.claimed,53);
        auto r=J::recover(b.releases_journal,77);CHECK(r.ok() && r.get()->state==old_release,54);
        b.budget=SIZE_MAX;b.denied=true;CHECK(step(b).status()==Status::unauthorized,55);
        b.denied=false;CHECK(advance(b),56);auto result=step(b);
        CHECK(result.ok() && result.get()->action==BootAction::new_ready && b.release_writes==2,57);
    }
    b=ready;b.lose=true;CHECK(step(b).status()==Status::timeout,58);
    b.lose=false;b.denied=true;CHECK(step(b).status()==Status::unauthorized,59);
    b.denied=false;auto result=step(b);CHECK(result.ok() && result.get()->action==BootAction::new_ready && b.release_writes==1,60);
    b=ready;b.bad_ack=true;CHECK(step(b).status()==Status::conflict,61);
    b.bad_ack=false;CHECK(advance(b),62);
    b=ready;b.release_substitute=true;CHECK(step(b).status()==Status::conflict,63);
    b.release_substitute=false;CHECK(step(b).status()==Status::conflict,64);
    b=base;b.release_changed=true;CHECK(stage(b)==Status::conflict && b.release_writes==0,65);
    b=ready;CHECK(advance(b),66);auto same_release=manifest();same_release.image[0]=1;
    auto different=ManifestCodec::encode(same_release);b.signed_bytes=*different.get();Signed h(b);
    CHECK(h.step(*different.get(),sig,t,100).status()==Status::conflict,67);
    b=ready;CHECK(advance(b),68);auto modified=manifest();++modified.bytes;auto different2=ManifestCodec::encode(modified);b.signed_bytes=*different2.get();Signed h2(b);
    const auto signature_count=b.signatures;
    CHECK(h2.step(*different2.get(),sig,t,100).status()==Status::conflict && b.signatures==signature_count,69);
    b=ready;b.releases_journal[0][J::Record::crc_offset]^=1;CHECK(!step(b).ok(),70);
    auto medium=base.releases_journal;auto plan=J::prepare(medium,old_release,new_release);CHECK(plan.ok(),71);
    CHECK(!J::prepare(medium,new_release,old_release).ok(),72);
    auto bad=new_release;bad.lineage=78;CHECK(!J::prepare(medium,old_release,bad).ok(),73);
    bad=new_release;bad.sequence=3;CHECK(!J::prepare(medium,old_release,bad).ok(),74);
    auto terminal=old_release;terminal.sequence=UINT64_MAX;CHECK(!release_advances(terminal,new_release),75);
    auto downgrade=manifest();downgrade.security_version=1;auto down=ManifestCodec::encode(downgrade);bad=new_release;bad.manifest=*down.get();CHECK(!J::prepare(medium,old_release,bad).ok(),76);
    medium[1]=medium[0];CHECK(!J::recover(medium,77).ok(),77);
    CHECK(!J::recover(base.releases_journal,78).ok() && !J::initialize(base.releases_journal,old_release).ok(),78);
    for(std::size_t cut=0;cut<journal_cuts;++cut) {
        SignedBackend blank;auto p=J::initialize(blank.releases_journal,old_release);CHECK(p.ok(),79);
        blank.budget=cut;CHECK(blank.write<J::Record>(blank.releases_journal[0],p.get()->bytes)==Status::timeout && !J::recover(blank.releases_journal,77).ok(),80);
    }
    b=base;b.releases_journal={};auto full=J::encode(b.releases_journal[0],terminal);CHECK(full==ok,81);
    b.releases_journal[0][J::Record::marker_offset]=J::Record::committed;
    CHECK(step(b).status()==Status::conflict && b.release_writes==0,82);
    b=base;CHECK(advance(b) && advance(b) && advance(b) && advance(b),83);
    b.state=ImageState::pending;CHECK(step(b).status()==Status::conflict,84);
    b=base;auto bad_predecessor=old_release;auto prior=ManifestCodec::decode(bad_predecessor.manifest);prior.get()->image[0]=9;
    auto altered=ManifestCodec::encode(*prior.get());bad_predecessor.manifest=*altered.get();
    CHECK(J::encode(b.releases_journal[0],bad_predecessor)==ok,85);
    b.releases_journal[0][J::Record::marker_offset]=J::Record::committed;
    CHECK(stage(b)==Status::conflict && b.signatures==base.signatures,86);
    auto equal=old_release;equal.sequence=2;CHECK(!release_advances(old_release,equal),87);
    auto wrong_profile=manifest();wrong_profile.profile[0]=99;auto profile_bytes=ManifestCodec::encode(wrong_profile);
    bad=new_release;bad.manifest=*profile_bytes.get();CHECK(!release_advances(old_release,bad),88);
    auto same_image=manifest();same_image.image=t.before.binding.image;auto image_bytes=ManifestCodec::encode(same_image);
    bad=new_release;bad.manifest=*image_bytes.get();CHECK(!release_advances(old_release,bad),89);
    std::printf("release journal: 39 new groups, %zu commit + %zu init cuts; record pair=%zu state=%zu B\n",journal_cuts,journal_cuts,sizeof(J::Medium),sizeof(ReleaseState));
    std::printf("signed OTA: 50 groups, %u transition cuts + 206 ticket cuts, 64 ready repeats\n",cuts);
}
