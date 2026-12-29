#pragma once
#include "luma/lifecycle/ota_admission.hpp"

namespace luma::lifecycle {
// Explicit signed path. Borrowed immutable manifest/signature/ticket must
// outlive the synchronous handoff call; no successful proof is cached.
// The same backend claim must hold trust, boot identity, resource and
// maintenance facts stable through mutation AND readback. A native writer
// must still enforce this contract at its own compare-and-commit boundary.
class SignedHandoffPolicy final {
    std::span<const std::uint8_t> raw_,signature_;
    const OtaTicket& ticket_;
    std::uint64_t budget_;
    std::optional<ReleaseState> verified_;
public:
    SignedHandoffPolicy(std::span<const std::uint8_t> raw,std::span<const std::uint8_t> signature,
                        const OtaTicket& ticket,std::uint64_t budget) noexcept
        :raw_(raw),signature_(signature),ticket_(ticket),budget_(budget) {}
    template<class B> Status authorize(B& b,const OtaFacts& expected,const OtaTicket& t) noexcept {
        verified_.reset();
        static_assert(noexcept(b.now_us()) && noexcept(b.observe()) && noexcept(b.verify_signature(ManifestCodec::Bytes{},signature_)) &&
            noexcept(b.verify_image(OtaPartition{},std::uint32_t{})) && noexcept(b.health(t,std::uint64_t{})));
        if(t!=ticket_ || !valid(t)) return Status::conflict;
        if(signature_.empty() || signature_.size()>512 || !budget_) return Status::invalid;
        auto m=ManifestCodec::decode(raw_);if(!m.ok()) return m.status();
        auto canonical=ManifestCodec::encode(*m.get());if(!canonical.ok()) return canonical.status();
        // Verify in the claim already owned by OtaHandoff. The overload of
        // observe() returns device facts; observe(OtaFacts&) returns media.
        ReleaseState observed{};
        auto status=OtaAdmission::verify_claimed(b,*m.get(),*canonical.get(),signature_,t,budget_,&expected,&observed);
        if(status==Status::ok) verified_=observed;
        return status;
    }
    template<class B> Result<bool> finish(B& b,const OtaFacts& f,const OtaTicket& t) noexcept {
        using R=Result<bool>;
        static_assert(noexcept(b.observe_release()) && noexcept(b.commit_release(f,ReleaseState{},ReleaseState{})));
        if(!verified_ || t!=ticket_ || f.state!=ImageState::valid || f.selected!=t.after || f.floor!=floor_of(t.after))
            return R::failure(Status::conflict);
        const auto old=*verified_;verified_.reset();
        auto live=b.observe_release();if(!live.ok()) return R::failure(live.status());
        if(*live.get()!=old) return R::failure(Status::conflict);
        auto m=ManifestCodec::decode(raw_);if(!m.ok()) return R::failure(m.status());
        auto bytes=ManifestCodec::encode(*m.get());if(!bytes.ok()) return R::failure(bytes.status());
        if(old.manifest==*bytes.get()) return R::success(true);
        if(old.sequence==UINT64_MAX) return R::failure(Status::resource_limit);
        ReleaseState next{old.sequence+1,t.after.binding.lineage,*bytes.get()};
        if(!release_advances(old,next)) return R::failure(Status::conflict);
        if(auto s=b.commit_release(f,old,next);s!=Status::ok) return R::failure(s);
        auto actual=b.observe_release();if(!actual.ok()) return R::failure(actual.status());
        if(*actual.get()!=next) return R::failure(Status::conflict);
        OtaFacts media{};if(auto s=b.observe(media);s!=Status::ok) return R::failure(s);
        if(media!=f) return R::failure(Status::conflict);
        return R::success(false);
    }
};
// Construct the borrowing policy only for a synchronous invocation.
template<class B> class SignedOtaHandoff final {
    B& backend_;
public:
    explicit SignedOtaHandoff(B& b) noexcept:backend_(b) {}
    SignedOtaHandoff(const SignedOtaHandoff&)=delete;
    SignedOtaHandoff& operator=(const SignedOtaHandoff&)=delete;
    [[nodiscard]] Status stage(std::span<const std::uint8_t> manifest,std::span<const std::uint8_t> signature,
            const OtaTicket& ticket,std::uint64_t budget) noexcept {
        OtaHandoff<B,SignedHandoffPolicy> h(backend_,{manifest,signature,ticket,budget});
        return h.stage(ticket);
    }
    [[nodiscard]] Result<BootDecision> step(std::span<const std::uint8_t> manifest,std::span<const std::uint8_t> signature,
            const OtaTicket& ticket,std::uint64_t budget) noexcept {
        OtaHandoff<B,SignedHandoffPolicy> h(backend_,{manifest,signature,ticket,budget});
        return h.step();
    }
};
} // namespace luma::lifecycle
