#include "ota_install_handoff_fixture.hpp"
#include "luma/lifecycle/install_intent.hpp"
using Codec=InstallIntentCodec;
using Record=Codec::Record;
using Bound=IntentBoundOta<1024>;
struct IntentBackend : CombinedBackend {
    Record::Bytes intent{};
    bool ever_committed{},allow_initial=true,lose_intent{},false_intent{},short_intent{},change_on_signature{},late_intent{};
    unsigned intent_writes{},intent_reads{};
    bool revoke_second_read{},deny_workspace{};
    std::size_t reserved{};
    Status claim() noexcept {intent_reads=0;return CombinedBackend::claim();}
    Status claim(std::size_t n) noexcept {reserved=n;intent_reads=0;if(deny_workspace) return Status::resource_limit;return CombinedBackend::claim(n); }
    Status read_intent(Record::Bytes& out) noexcept {
        if(!claimed) return Status::unauthorized;
        ++intent_reads;if(revoke_second_read && intent_reads==2) ++epoch;
        if(short_intent) {for(std::size_t k=0;k+1<out.size();++k) out[k]=intent[k];return ok;}
        out=intent;if(late_intent) now+=100;return ok;
    }
    Status commit_intent(const InstallFacts& f,const Record::Bytes& expected,const Record::Bytes& staged,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || expected!=intent || ever_committed || !allow_initial || boot!=slot0)
            return Status::unauthorized;
        ++intent_writes;if(false_intent) return ok;
        const auto s=write<Record>(intent,staged);
        if(intent[Record::marker_offset]==Record::committed) ever_committed=true;
        return s==ok && lose_intent?Status::timeout:s;
    }
    Status verify_signature(const ManifestCodec::Bytes& m,std::span<const std::uint8_t> proof) noexcept {
        auto s=SignedBackend::verify_signature(m,proof);
        if(change_on_signature) intent[Record::crc_offset]^=1;
        return s;
    }
};
static IntentBackend b;
int main() {
    CHECK(b.seed_install(),1);
    const InstallIntent i{SignedBackend::initial_release(),b.signed_bytes,t,slot0,slot1};
    Record::Bytes staged{};CHECK(Codec::encode(staged,i)==ok,2);
    staged[Record::marker_offset]=Record::committed;
    auto decoded=Codec::decode(staged);CHECK(decoded.ok() && *decoded.get()==i,3);
    for(std::size_t k=0;k<staged.size();++k) for(unsigned bit=0;bit<8;++bit) {
        auto corrupt=staged;corrupt[k]^=static_cast<std::uint8_t>(1U<<bit);CHECK(!Codec::decode(corrupt).ok(),4);
    }
    auto bad=i;bad.candidate=slot0;Record::Bytes unused{};CHECK(Codec::encode(unused,bad)!=ok,5);
    bad=i;bad.predecessor.lineage=78;CHECK(Codec::encode(unused,bad)!=ok,6);
    bad=i;bad.ticket.after.binding.next_id=1;CHECK(Codec::encode(unused,bad)!=ok,7);
    bad=i;bad.predecessor.sequence=UINT64_MAX;CHECK(Codec::encode(unused,bad)!=ok,8);
    IntentWorkspace w;OtaInstaller<1024>::Scratch scratch;
    auto install=[&](const InstallIntent& request) noexcept {ImageSource source;return Bound::install(b,source,scratch,w,request,sig,100);};
    auto reconcile=[&](const InstallIntent& request) noexcept {return Bound::reconcile(b,w,request,sig,100);};
    const auto erases=b.erases;
    constexpr auto cuts=Record::marker_offset+2;
    for(std::size_t cut=0;cut<cuts;++cut) {
        // Independent initial-intent cut fixture. No image write before commit.
        b.intent={};b.ever_committed=false;b.budget=cut;b.intent_writes=0;
        CHECK(install(i)==Status::timeout && b.erases==erases && b.boot==slot0 && !b.claimed,9);
        CHECK(!Codec::decode(b.intent).ok(),10);
        b.budget=SIZE_MAX;b.denied=true;CHECK(install(i)==Status::unauthorized && b.intent_writes==1 && b.erases==erases,11);b.denied=false;
    }
    // Last cut left a complete staged record but no committed marker. A trusted
    // backend may retry initial intent; loss of its ACK must not erase image.
    b.lose_intent=true;CHECK(install(i)==Status::timeout && b.intent==staged && b.erases==erases,12);b.lose_intent=false;
    const auto intent_writes=b.intent_writes;
    bad=i;++bad.ticket.after.binding.data[0];CHECK(install(bad)==Status::conflict && b.erases==erases && b.intent_writes==intent_writes,13);
    b.denied=true;CHECK(install(i)==Status::unauthorized && b.erases==erases,14);b.denied=false;
    b.short_intent=true;CHECK(install(i)==Status::conflict && b.erases==erases,15);b.short_intent=false;
    // Corrupt committed marker is not proof that storage is safe to initialize.
    b.intent[Record::marker_offset]=0;CHECK(install(i)==Status::unauthorized && b.erases==erases,16);b.intent=staged;
    b.intent[Record::crc_offset]^=1;CHECK(install(i)==Status::conflict && b.erases==erases,17);b.intent=staged;
    b.boot_lost=true;CHECK(install(i)==Status::timeout && b.boot==slot1 && b.exact_image(),18);
    CHECK(b.reserved==sizeof(w)+sizeof(scratch) && b.intent_writes==intent_writes,19);
    const auto writes=b.writes,boot_writes=b.boots,chunk_writes=b.chunks;
    CHECK(reconcile(i)==ok && b.reserved==sizeof(w),20);
    bad=i;++bad.ticket.after.binding.data[0];CHECK(reconcile(bad)==Status::conflict,21);
    bad=i;++bad.ticket.after.binding.next_id;CHECK(reconcile(bad)==Status::conflict,22);
    bad=i;auto m=ManifestCodec::decode(i.manifest);++m.get()->release;auto raw=ManifestCodec::encode(*m.get());bad.manifest=*raw.get();
    b.signed_bytes=bad.manifest;CHECK(reconcile(bad)==Status::conflict,23);b.signed_bytes=i.manifest;
    b.change_on_signature=true;CHECK(reconcile(i)==Status::conflict,24);b.change_on_signature=false;b.intent=staged;
    b.late_intent=true;CHECK(reconcile(i)==Status::timeout,25);b.late_intent=false;
    for(unsigned n=0;n<16;++n) CHECK(reconcile(i)==ok,26);
    CHECK(b.writes==writes && b.boots==boot_writes && b.chunks==chunk_writes && b.intent_writes==intent_writes,27);
    CHECK(OtaInstaller<1024>::reconcile(b,i.manifest,sig,i.ticket,i.predecessor,i.candidate,100)==Status::unauthorized,48);
    CHECK(b.reboot(),28);
    const auto retained=b.data[0];
    b.intent={};CHECK(Bound::stage(b,w,i,sig,100)==Status::conflict && b.writes==writes,29);b.intent=staged;
    b.change_on_signature=true;CHECK(Bound::stage(b,w,i,sig,100)==Status::conflict && b.writes==writes,30);b.change_on_signature=false;b.intent=staged;
    b.revoke_second_read=true;CHECK(Bound::stage(b,w,i,sig,100)==Status::conflict && b.writes==writes,43);b.revoke_second_read=false;
    b.deny_workspace=true;CHECK(Bound::stage(b,w,i,sig,100)==Status::resource_limit && b.writes==writes,49);b.deny_workspace=false;
    CHECK(Bound::stage(b,w,i,sig,100)==ok && b.reserved==sizeof(w),31);
    for(unsigned phase=0;phase<4;++phase) {
        const auto prior=b.writes;
        b.intent[Record::crc_offset]^=1;CHECK(Bound::step(b,w,i,sig,100).status()==Status::conflict && b.writes==prior,32);b.intent=staged;
        b.denied=true;CHECK(Bound::step(b,w,i,sig,100).status()==Status::unauthorized && b.writes==prior,33);b.denied=false;
        auto step=Bound::step(b,w,i,sig,100);CHECK(step.ok() && step.get()->action==BootAction::progress && b.data[0]==retained,34);
    }
    auto ready=Bound::step(b,w,i,sig,100);CHECK(ready.ok() && ready.get()->action==BootAction::new_ready,35);
    b.intent={};CHECK(Bound::step(b,w,i,sig,100).status()==Status::conflict,36);b.intent=staged;
    CHECK(b.claims==b.releases && b.data[0]==retained && b.intent_writes==intent_writes,37);
    // Independent blank initial record fixture, false ACK and denied reuse.
    static IntentBackend blank;CHECK(blank.seed_install(),38);
    ImageSource s;blank.false_intent=true;CHECK(Bound::install(blank,s,scratch,w,i,sig,100)==Status::conflict && !blank.erases,39);
    blank.false_intent=false;blank.allow_initial=false;CHECK(Bound::install(blank,s,scratch,w,i,sig,100)==Status::unauthorized && !blank.erases,40);
    {IntentLease l(w);CHECK(l.acquired && Bound::reconcile(b,w,i,sig,100)==Status::busy,41);}
    CHECK(reconcile(i)==Status::conflict,42);
    blank.allow_initial=true;ImageSource legacy;
    CHECK(OtaInstaller<1024>::install(blank,legacy,scratch,i.manifest,sig,100)==Status::unauthorized && !blank.erases,44);
    struct StopSource {Status read(std::uint32_t,std::span<std::uint8_t>,std::uint64_t) noexcept {return Status::timeout;}} stop;
    for(std::size_t cut=0;cut<cuts;++cut) {
        blank.intent={};blank.ever_committed=false;blank.budget=cut;blank.intent_writes=0;
        const auto e=blank.erases;
        CHECK(Bound::install(blank,stop,scratch,w,i,sig,100)==Status::timeout && blank.erases==e,45);
        blank.budget=SIZE_MAX;
        CHECK(Bound::install(blank,stop,scratch,w,i,sig,100)==Status::timeout && blank.intent==staged && blank.erases==e+1 && blank.boot==slot0,46);
    }
    CHECK(blank.claims==blank.releases,47);
    bad=i;++bad.ticket.after.binding.data[0];Record::Bytes alternate{};CHECK(Codec::encode(alternate,bad)==ok,50);
    alternate[Record::marker_offset]=Record::committed;b.intent=alternate;
    CHECK(Codec::decode(alternate).ok() && Bound::step(b,w,i,sig,100).status()==Status::conflict,51);
    b.intent=staged; // completed release is no longer preboot
    std::printf("intent: 51 groups, %zu initial byte cuts plus exact retry of each, %zu bit corruptions, workspace=%zu B intent=%zu B record=%zu B\n",cuts,staged.size()*8,sizeof(w),sizeof(i),sizeof(staged));
}
