#include "unbound_install_fixture.hpp"
#include "ota_install_handoff_fixture.hpp"
// Large byte medium intentionally static in the HOST fixture, not target RAM.
static CombinedBackend b;
template<std::size_t Chunk> bool full_write() noexcept {
    b.boot=slot0;b.boot_lost=false;b.written=0;b.chunks=0;b.backs=0;
    typename OtaInstaller<Chunk>::Scratch scratch;ImageSource src;
    const auto result=OtaInstaller<Chunk>::install(b,src,scratch,b.signed_bytes,sig,100,FixtureInstallIntent{});
    const auto count=(image_bytes+Chunk-1)/Chunk;
    return result==ok && src.offset==image_bytes && b.chunks==count && b.backs==count && b.exact_image();
}
int main() {
    using I=OtaInstaller<1024>;I::Scratch scratch;
    CHECK(b.seed_install(),1);
    const auto retained=b.data[0];const auto before=SignedBackend::initial_release();
    CHECK(full_write<128>(),2);CHECK(full_write<512>(),3);
    // Independent install fixtures, NOT two successive firmware releases.
    b.boot=slot0;b.boot_lost=true;ImageSource src;
    CHECK(I::install(b,src,scratch,b.signed_bytes,sig,100,FixtureInstallIntent{})==Status::timeout && b.boot==slot1 && b.exact_image(),4);
    auto reconcile=[&](const OtaTicket& request,const ReleaseState& prior,OtaPartition slot) noexcept {
        return I::reconcile(b,b.signed_bytes,sig,request,prior,slot,100,FixtureInstallIntent{});
    };
    const auto erased=b.erases,written=b.chunks,selected=b.boots,media_writes=b.writes;
    CHECK(reconcile(t,before,slot1)==ok && !b.claimed,5);
    b.denied=true;CHECK(reconcile(t,before,slot1)==Status::unauthorized,6);b.denied=false;
    auto wrong=t;wrong.after.binding.image[0]=9;CHECK(reconcile(wrong,before,slot1)==Status::conflict,7);
    wrong=t;++wrong.after.binding.schema;CHECK(reconcile(wrong,before,slot1)==Status::conflict,8);
    wrong=t;++wrong.before.binding.data[0];CHECK(reconcile(wrong,before,slot1)==Status::conflict,9);
    auto stale=before;++stale.sequence;CHECK(reconcile(t,stale,slot1)==Status::conflict,10);
    CHECK(reconcile(t,before,slot0)==Status::conflict,11);
    b.boot_ineligible=true;CHECK(reconcile(t,before,slot1)==Status::unauthorized,12);b.boot_ineligible=false;
    b.corrupt_proof=true;CHECK(reconcile(t,before,slot1)==Status::conflict,13);b.corrupt_proof=false;
    b.late=true;CHECK(reconcile(t,before,slot1)==Status::timeout,14);b.late=false;
    b.revoke=true;CHECK(reconcile(t,before,slot1)==Status::conflict,15);b.revoke=false;
    b.inactive[image_bytes-1]^=1;CHECK(reconcile(t,before,slot1)==Status::conflict,16);b.inactive[image_bytes-1]^=1;
    b.boot=slot0;CHECK(reconcile(t,before,slot1)==Status::conflict,17);b.boot=slot1;
    for(unsigned i=0;i<16;++i) CHECK(reconcile(t,before,slot1)==ok,18);
    CHECK(b.erases==erased && b.chunks==written && b.boots==selected && b.writes==media_writes,19);
    ImageSource retry;CHECK(I::install(b,retry,scratch,b.signed_bytes,sig,100,FixtureInstallIntent{})==Status::conflict && b.erases==erased,20);
    CHECK(b.reboot(),21);
    SignedOtaHandoff<CombinedBackend> h(b);
    b.denied=true;CHECK(h.stage(b.signed_bytes,sig,t,100)==Status::unauthorized,22);b.denied=false;
    CHECK(h.stage(b.signed_bytes,sig,t,100)==ok,23);
    b.inactive[0]^=1;CHECK(h.step(b.signed_bytes,sig,t,100).status()==Status::conflict,24);b.inactive[0]^=1;
    for(unsigned i=0;i<4;++i) {
        auto r=h.step(b.signed_bytes,sig,t,100);CHECK(r.ok() && r.get()->action==BootAction::progress,25);
        CHECK(b.data[0]==retained,26);
    }
    auto ready=h.step(b.signed_bytes,sig,t,100);CHECK(ready.ok() && ready.get()->action==BootAction::new_ready && ready.get()->selection==t.after,27);
    auto release=ReleaseJournal::recover(b.releases_journal,77);CHECK(release.ok() && release.get()->state.manifest==b.signed_bytes,28);
    CHECK(b.data[0]==retained && b.erases==erased && b.boots==selected && b.claims==b.releases,29);
    CHECK(reconcile(t,before,slot1)==Status::conflict,30);
    std::printf("installer/handoff: 30 groups, 3 x %u byte images, chunks128/512/1024, 16 read-only repeats\n",image_bytes);
}
