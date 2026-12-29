#include "intent_journal_ota_fixture.hpp"
static FullBackend b;
int main() {
    const auto i=intent(1),j=intent(2);const std::array<std::uint8_t,1> sig{42};
    IntentJournal::Workspace journal;IntentWorkspace binding;OtaInstaller<1024>::Scratch scratch;
    using Bound=IntentBoundOta<1024>;b.ready_workspace=&journal;b.seed(i);
    auto ready=[&]() noexcept {return RetiredReady::observe(b,b.facts.release,b.facts.media.selected,sig,100);};
    for(const auto* req:{&i,&j}) {
        const auto& x=*req;const auto v=x.ticket.after.binding.image[0];const auto start=b.anchor;
        if(v==3) {
            CHECK(!b.release_old(i,sig) && !b.recyclable[0]);
            CHECK(IntentJournal::advance(b,journal,start,x,IntentPhase::active,sig,100)==Status::unauthorized);
            b.retention=true;CHECK(b.release_old(i,sig) && b.retained(slot0,1) && b.retained(slot1,2));
        }
        CHECK(IntentJournal::advance(b,journal,start,x,IntentPhase::active,sig,100)==ok);
        CHECK(!ready().ok());
        if(v==3){b.retention=false;Source denied{v};CHECK(Bound::install(b,denied,scratch,binding,x,sig,100)==Status::unauthorized);b.retention=true;}
        Source cut{v};b.cut_write=true;
        CHECK(Bound::install(b,cut,scratch,binding,x,sig,100)==Status::timeout && b.written[x.candidate.slot]==17 && b.facts.boot==x.running);
        CHECK(b.retained(x.running,x.ticket.before.binding.image[0]) && b.anchor==start+1);
        b.cut_write=false;++b.facts.boot_epoch;
        Source source{v};b.lost_boot=true;
        CHECK(Bound::install(b,source,scratch,binding,x,sig,100)==Status::timeout && source.offset==image_size);
        b.lost_boot=false;CHECK(b.exact_image(x.candidate,v) && b.retained(x.running,x.ticket.before.binding.image[0]));
        CHECK(Bound::reconcile(b,binding,x,sig,100)==ok);
        auto stale=x;++stale.ticket.after.binding.next_id;CHECK(Bound::reconcile(b,binding,stale,sig,100)==Status::conflict);
        Source retry{v};CHECK(Bound::install(b,retry,scratch,binding,x,sig,100)==Status::conflict && retry.offset==0);
        CHECK(b.reboot() && b.stage_migration());
        CHECK(b.retained(x.running,x.ticket.before.binding.image[0]) && b.retained(x.candidate,v));
        b.lost_step=true;CHECK(Bound::stage(b,binding,x,sig,100)==Status::timeout);b.lost_step=false;++b.facts.boot_epoch;
        CHECK(Bound::stage(b,binding,x,sig,100)==ok);
        auto old_reader=[&]() noexcept {
            const auto saved=b.facts;const auto mutations=b.valids+b.selects+b.floors+b.release_commits;
            b.facts.running=b.facts.boot=x.running;b.facts.media.running=x.ticket.before.binding.image;b.facts.media.state=ImageState::valid;
            auto r=Bound::step(b,binding,x,sig,100);b.facts=saved;++b.facts.boot_epoch;
            return r.ok() && r.get()->action==BootAction::old_read_only && r.get()->selection==x.ticket.before &&
                b.valids+b.selects+b.floors+b.release_commits==mutations;
        };
        CHECK(old_reader());
        // False ACK leaves the current mutation uncommitted. Lost ACK commits
        // it but returns timeout. Reset/reobserve between all four mutations.
        for(unsigned phase=0;phase<4;++phase){
            const auto prior=b.facts;b.false_step=true;CHECK(Bound::step(b,binding,x,sig,100).status()==Status::conflict && b.facts==prior);
            b.false_step=false;b.lost_step=true;CHECK(Bound::step(b,binding,x,sig,100).status()==Status::timeout && b.facts!=prior);
            b.lost_step=false;++b.facts.boot_epoch;CHECK(b.retained(x.running,x.ticket.before.binding.image[0]) && b.retained(x.candidate,v));
        }
        auto r=Bound::step(b,binding,x,sig,100);CHECK(r.ok() && r.get()->action==BootAction::new_ready && b.facts.release==completed(x));
        CHECK(old_reader());
        CHECK(IntentJournal::advance(b,journal,start+1,x,IntentPhase::retired,sig,100)==ok);
        CHECK(!ready().ok() && b.retained(x.running,x.ticket.before.binding.image[0]));
        b.lost_clear=true;CHECK(IntentJournal::clear_retired_ticket(b,journal,start+2,sig,100)==Status::timeout);
        b.lost_clear=false;++b.facts.boot_epoch;CHECK(IntentJournal::clear_retired_ticket(b,journal,start+2,sig,100)==ok);
        CHECK(ready().ok() && b.facts.media.floor==floor_of(x.ticket.after) && b.retained(x.running,x.ticket.before.binding.image[0]));
        CHECK(!b.recyclable[x.running.slot] && !b.recyclable[x.candidate.slot]);
    }
    CHECK(b.anchor==4 && b.erases==4 && b.partial_chunks==2 && b.boots==2 && b.facts.release==completed(j) && b.facts.running==slot0);
    CHECK(b.chunks==2*((image_size+1023)/1024) && b.retained(slot0,3) && b.retained(slot1,2));
    CHECK(b.valids==4 && b.selects==4 && b.floors==4 && b.release_commits==4 && b.clears==2 && b.claims==b.releases && !b.held);
    std::printf("two sequential actual bound OTA host transitions 1->2->3, %u chunks, two full %u-byte writes, two retained byte slots, 4 journal anchors; synthetic data and trust, no native proof\n",b.chunks,image_size);
}
