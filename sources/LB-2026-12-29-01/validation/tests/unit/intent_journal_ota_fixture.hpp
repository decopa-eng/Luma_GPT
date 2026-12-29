#pragma once
#include "intent_journal_fixture.hpp"
#include "luma/lifecycle/install_intent.hpp"

// Actual portable installer/handoff over two persistent synthetic byte slots.
// The byte oracle and exact test signature are NOT native crypto or flash.
constexpr std::uint32_t image_size=1559756;
constexpr std::uint8_t pattern(std::uint8_t v,std::uint32_t off) noexcept {
    return static_cast<std::uint8_t>((static_cast<std::uint32_t>(v)+off*131U+(off>>8U))%251U);
}
struct Source {
    std::uint8_t version;std::uint32_t offset{};
    Status read(std::uint32_t start,std::span<std::uint8_t> out,std::uint64_t left) noexcept {
        if(!left || start!=offset || start>image_size || out.size()>image_size-start) return Status::conflict;
        for(std::size_t k=0;k<out.size();++k) out[k]=pattern(version,start+static_cast<std::uint32_t>(k));
        offset+=static_cast<std::uint32_t>(out.size());return ok;
    }
};
using Data=std::array<std::uint8_t,7>;
constexpr Data data_for(std::uint8_t v) noexcept {return {v,3,11,7,22,15,33};}
struct FullBackend : Backend {
    std::array<std::array<std::uint8_t,image_size>,2> images{};
    std::array<std::uint32_t,2> written{};
    std::array<Data,2> data{};
    std::array<bool,2> recyclable{false,true},requires_retention{true,false};
    unsigned erases{},chunks{},partial_chunks{},boots{},stages{},valids{},selects{},floors{},release_commits{};
    std::size_t reserved{};
    bool lost_boot{},lost_step{},false_step{},cut_write{};
    OtaPartition other(OtaPartition p) const noexcept {return p.slot==0?slot1:slot0;}
    bool exact_image(OtaPartition p,std::uint8_t v) const noexcept {
        if(p.slot>=2 || written[p.slot]!=image_size) return false;
        for(std::uint32_t k=0;k<image_size;++k) if(images[p.slot][k]!=pattern(v,k)) return false;
        return true;
    }
    bool retained(OtaPartition p,std::uint8_t v) const noexcept {return exact_image(p,v) && data[p.slot]==data_for(v);}
    void seed(const InstallIntent& i) noexcept {
        before(i);for(std::uint32_t k=0;k<image_size;++k) images[0][k]=pattern(1,k);
        written[0]=image_size;data[0]=data_for(1);
    }
    Status claim(std::size_t n) noexcept {
        if(held || deny || n>SIZE_MAX-sizeof(IntentJournal::Workspace)) return Status::busy;
        // Conservatively include the journal scratch for every composition.
        reserved=n+sizeof(IntentJournal::Workspace);held=true;++claims;return ok;
    }
    Status claim() noexcept {return claim(0);}
    bool can_recycle(OtaPartition p) const noexcept {
        return p.slot<2 && recyclable[p.slot] && (!requires_retention[p.slot] || retention);
    }
    Status verify_signature(const ManifestCodec::Bytes& raw,std::span<const std::uint8_t> sig) noexcept {
        auto m=ManifestCodec::decode(raw);
        if(!held || bad_signature || !m.ok() || sig.size()!=1 || sig[0]!=42) return Status::unauthorized;
        const auto v=m.get()->image[0];return v>=1 && v<=3 && raw==manifest(v)?ok:Status::unauthorized;
    }
    Status authorize_journal(const IntentJournalFacts& f,const IntentJournalEntry* old,const IntentJournalEntry& n,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        if(auto st=Backend::authorize_journal(f,old,n,sig,left);st!=ok) return st;
        if(auto st=verify_signature(n.intent.manifest,sig);st!=ok) return st;
        if(n.phase==IntentPhase::retired) {
            if(!retained(n.intent.running,n.intent.ticket.before.binding.image[0]) ||
               !retained(n.intent.candidate,n.intent.ticket.after.binding.image[0])) return Status::conflict;
        } else {
            if(!retained(n.intent.running,n.intent.ticket.before.binding.image[0]) || !can_recycle(n.intent.candidate)) return Status::conflict;
            if(old && !retained(old->intent.running,old->intent.ticket.before.binding.image[0])) return Status::conflict;
        }
        return ok;
    }
    Status authorize_ticket_clear(const IntentJournalFacts& f,const IntentJournalEntry& e,
            std::span<const std::uint8_t> sig,std::uint64_t left) noexcept {
        if(auto st=Backend::authorize_ticket_clear(f,e,sig,left);st!=ok) return st;
        return verify_signature(e.intent.manifest,sig)==ok && retained(e.intent.candidate,e.intent.ticket.after.binding.image[0])?ok:Status::conflict;
    }
    Status read_intent(InstallIntentCodec::Record::Bytes& out) noexcept {
        return ready_workspace?IntentJournal::read_active_claimed(*this,*ready_workspace,out,100):Status::unauthorized;
    }
    Status commit_intent(const InstallFacts&,const InstallIntentCodec::Record::Bytes&,
                         const InstallIntentCodec::Record::Bytes&,std::uint64_t) noexcept {return Status::unauthorized;}
    Result<InstallFacts> observe_install() noexcept {
        using X=Result<InstallFacts>;if(!held) return X::failure(Status::unauthorized);
        const auto candidate=other(facts.running);
        return X::success(InstallFacts{facts.running,candidate,facts.boot,facts.media.selected,facts.media.floor,
            facts.release,digest(9),facts.media.running,facts.boot_epoch,facts.policy_epoch,4194304,image_size,2,301,
            OtaTarget::esp32,facts.media.state==ImageState::valid,true,can_recycle(candidate),facts.maintenance});
    }
    bool same_install(const InstallFacts& f) noexcept {auto x=observe_install();return x.ok() && *x.get()==f;}
    Status erase_inactive(const InstallFacts& f,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || f.boot!=f.running || !can_recycle(f.candidate)) return Status::conflict;
        images[f.candidate.slot].fill(255);written[f.candidate.slot]=0;++erases;return ok;
    }
    Status write_inactive(const InstallFacts& f,std::uint32_t off,std::span<const std::uint8_t> in,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || off!=written[f.candidate.slot] || off>image_size || in.size()>image_size-off) return Status::conflict;
        if(cut_write && off==0 && in.size()>17) {
            for(std::size_t k=0;k<17;++k) images[f.candidate.slot][k]=in[k];
            written[f.candidate.slot]=17;++partial_chunks;return Status::timeout;
        }
        for(std::size_t k=0;k<in.size();++k) images[f.candidate.slot][off+k]=in[k];
        written[f.candidate.slot]+=static_cast<std::uint32_t>(in.size());++chunks;return ok;
    }
    Status read_inactive(const InstallFacts& f,std::uint32_t off,std::span<std::uint8_t> out,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || off>written[f.candidate.slot] || out.size()>written[f.candidate.slot]-off) return Status::conflict;
        for(std::size_t k=0;k<out.size();++k) out[k]=images[f.candidate.slot][off+k];
        return ok;
    }
    Result<OtaVerifiedImage> image_at(OtaPartition p,std::uint32_t n) noexcept {
        using X=Result<OtaVerifiedImage>;if(!held || p.slot>=2 || n!=image_size) return X::failure(Status::conflict);
        const auto v=images[p.slot][0];if(v<1 || v>4 || !exact_image(p,v)) return X::failure(Status::conflict);
        return X::success(OtaVerifiedImage{digest(v),p,n,2,300,399,OtaTarget::esp32});
    }
    Result<OtaVerifiedImage> verify_inactive(const InstallFacts& f,std::uint32_t n,std::uint64_t left) noexcept {
        if(!left || !same_install(f)) return Result<OtaVerifiedImage>::failure(Status::conflict);
        return image_at(f.candidate,n);
    }
    Result<OtaVerifiedImage> verify_selected_boot(const InstallFacts& f,std::uint32_t n,std::uint64_t left) noexcept {
        if(f.boot!=f.candidate) return Result<OtaVerifiedImage>::failure(Status::conflict);
        return verify_inactive(f,n,left);
    }
    Status select_boot(const InstallFacts& f,const OtaVerifiedImage& v,std::uint64_t left) noexcept {
        if(!left || !same_install(f) || v.partition!=f.candidate || !exact_image(v.partition,v.image[0])) return Status::conflict;
        facts.boot=f.candidate;++boots;return lost_boot?Status::timeout:ok;
    }
    bool reboot() noexcept {
        if(held || facts.boot==facts.running || !exact_image(facts.boot,images[facts.boot.slot][0])) return false;
        facts.running=facts.boot;facts.media.running=digest(images[facts.running.slot][0]);facts.media.state=ImageState::pending;
        ++facts.boot_epoch;return true;
    }
    bool stage_migration() noexcept {
        const auto old=other(facts.running);
        if(held || facts.media.state!=ImageState::pending || !recyclable[facts.running.slot] ||
           data[old.slot]!=data_for(facts.media.selected.binding.image[0])) return false;
        data[facts.running.slot]=data[old.slot];data[facts.running.slot][0]=facts.media.running[0];
        recyclable[facts.running.slot]=false;recyclable[old.slot]=false;requires_retention[facts.running.slot]=true;return true;
    }
    Status observe(OtaFacts& out) noexcept {if(!held) return Status::unauthorized;out=facts.media;return ok;}
    Result<ReleaseState> observe_release() noexcept {using X=Result<ReleaseState>;return held?X::success(ReleaseState{facts.release}):X::failure(Status::unauthorized);}
    Result<OtaAdmissionFacts> observe() noexcept {
        using X=Result<OtaAdmissionFacts>;if(!held) return X::failure(Status::unauthorized);
        auto m=ManifestCodec::decode(facts.release.manifest);if(!m.ok()) return X::failure(m.status());
        const auto prior=other(facts.running);const auto v=images[prior.slot][0];
        return X::success(OtaAdmissionFacts{digest(9),digest(v),prior,facts.running,facts.media.selected,facts.media.floor,
            facts.boot_epoch,facts.policy_epoch,m.get()->release,4194304,image_size,m.get()->security_version,301,OtaTarget::esp32,
            true,facts.media.state==ImageState::pending,retained(prior,v),facts.maintenance});
    }
    Result<OtaVerifiedImage> verify_image(OtaPartition p,std::uint32_t n) noexcept {return image_at(p,n);}
    Status verify(const OtaBinding& b) noexcept {
        if(!held || b!=selection(b.image[0]).binding) return Status::conflict;
        for(const auto p:{slot0,slot1}) if(retained(p,b.image[0])) return ok;
        return Status::conflict;
    }
    Status verify_migration(const OtaTicket& t) noexcept {
        if(verify(t.before.binding)!=ok || verify(t.after.binding)!=ok) return Status::conflict;
        const auto& a=data[other(facts.running).slot];const auto& z=data[facts.running.slot];
        for(std::size_t k=1;k<a.size();++k) if(a[k]!=z[k]) return Status::conflict;
        return ok;
    }
    Status health(const OtaBinding& b) noexcept {return verify(b);}
    Status health(const OtaTicket& t,std::uint64_t left) noexcept {return left?verify_migration(t):Status::timeout;}
    Status mutation() const noexcept {return lost_step?Status::timeout:ok;}
    Status write_ticket(const OtaFacts& f,const OtaCodec::Ticket::Bytes& bytes) noexcept {
        if(!held || f!=facts.media) return Status::conflict;
        ++stages;if(!false_step){facts.media.ticket=bytes;facts.media.ticket[OtaCodec::Ticket::marker_offset]=OtaCodec::Ticket::committed;}return mutation();
    }
    Status mark_valid(const OtaFacts& f) noexcept {
        if(!held || f!=facts.media) return Status::conflict;
        ++valids;if(!false_step) facts.media.state=ImageState::valid;return mutation();
    }
    Status select(const OtaFacts& f,const OtaSelection& s) noexcept {
        if(!held || f!=facts.media || verify(s.binding)!=ok) return Status::conflict;
        ++selects;if(!false_step) facts.media.selected=s;return mutation();
    }
    Status advance_floor(const OtaFacts& f,const OtaFloor& floor) noexcept {
        if(!held || f!=facts.media || floor!=floor_of(f.selected) || floor.sequence<=f.floor.sequence) return Status::conflict;
        ++floors;if(!false_step) facts.media.floor=floor;return mutation();
    }
    Status commit_release(const OtaFacts& f,const ReleaseState& old,const ReleaseState& next) noexcept {
        if(!held || f!=facts.media || old!=facts.release || !release_advances(old,next)) return Status::conflict;
        ++release_commits;if(!false_step) facts.release=next;return mutation();
    }
    Result<OtaVerifiedImage> verify_running(const RetiredReadyFacts& f,std::uint32_t n,std::uint64_t left) noexcept {
        if(!left || f.running!=facts.running) return Result<OtaVerifiedImage>::failure(Status::conflict);
        return image_at(f.running,n);
    }
    Status verify_current_data(const RetiredReadyFacts& f,std::uint64_t left) noexcept {
        return left && f.media.selected==facts.media.selected && data[f.running.slot]==data_for(f.media.selected.binding.image[0])?ok:Status::conflict;
    }
    // Explicit host retention decision, not a qualified native release port.
    bool release_old(const InstallIntent& retired,const std::array<std::uint8_t,1>& sig) noexcept {
        if(held || !retention || !ready_workspace || !retained(retired.running,retired.ticket.before.binding.image[0])) return false;
        if(claim()!=ok) return false;
        const auto st=IntentJournal::verify_retired_claimed(*this,*ready_workspace,facts.release,facts.media.selected,facts.running,100);
        const auto auth=verify_signature(retired.manifest,sig);
        const bool allowed=st==ok && auth==ok && retention && facts.media.ticket==OtaCodec::Ticket::Bytes{} && facts.release==completed(retired) && facts.running==retired.candidate;
        if(allowed) recyclable[retired.running.slot]=true;
        release();return allowed;
    }
};
