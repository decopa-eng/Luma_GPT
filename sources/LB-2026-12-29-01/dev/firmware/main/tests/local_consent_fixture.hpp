#pragma once

#include "local_consent_authority.hpp"

// Test-only identity and clock adapters; no native identity or physical proof.
namespace luma::app::test {
struct Proof { LocalConsentScope scope; bool verified; };
struct Verifier {
    bool live{true};
    bool verify_local_consent(const Proof& p,LocalConsentScope s) noexcept {
        const auto& a=p.scope;
        return live && p.verified && a.local_session==s.local_session && a.event_sequence==s.event_sequence &&
            a.expected_generation==s.expected_generation && a.token==s.token && same_lease(a.lease,s.lease) &&
            a.mask==s.mask && a.minimum==s.minimum && a.expires_us==s.expires_us;
    }
    bool still_authorized(LocalConsentScope) noexcept {return live;}
};
using Authority=LocalConsentAuthority<Verifier>;
template<class Scheduler>
[[nodiscard]] contracts::Status start(Authority& a,Scheduler& s,AudioCaptureToken token,
    resources::ReservationHandle h,std::uint32_t mask,resources::ResourceCredits minimum,
    std::uint64_t sequence,std::uint64_t now,bool verified=true) noexcept {
    const LocalConsentScope scope{1,sequence,a.generation(),token,h,mask,minimum,now+100000};
    auto grant=a.issue(Proof{scope,verified},scope,now);
    if (!grant.ok()) return grant.status();
    return a.start_capture(s,*grant.get(),mask,minimum,now);
}
template<class Safety>
struct Bridge {
    Safety& safety; std::uint64_t now{};
    bool matches_consent(const Authority& a) const noexcept {return safety.consent_matches(a);}
    contracts::Status start_capture(AudioStartPermit& permit) noexcept {return safety.start_authorized_audio(permit,now);}
    contracts::Status stop_capture(AudioCaptureToken token) noexcept {return safety.stop_authorized_audio(token);}
};
template<class Safety>
concept RawBooleanStart=requires(Safety& s,resources::ReservationHandle h,resources::ResourceCredits c) {
    s.start_audio(h,1,c,8,true);
};
template<class Port>
concept RawPortStart=requires(Port& p) {p.start_audio(AudioCaptureToken{});};
} // namespace luma::app::test
