#pragma once

#include "luma/resources/reservation_ledger.hpp"

namespace luma::app {

struct AudioCaptureToken {
    std::uint64_t runtime_epoch{}, capture_epoch{};
    constexpr bool operator==(const AudioCaptureToken&) const noexcept = default;
};

// Internal value only; never a wire credential or evidence of local identity.
struct AudioStartGrant {
    AudioCaptureToken token;
    resources::ReservationHandle lease;
    std::uint64_t consent_generation{}, expires_us{};
};

// Synchronous owner-only capability. It cannot be constructed from a grant
// or copied by a caller. Both authority and interlock must outlive the call.
template<class Verifier> class LocalConsentAuthority;
template<class Issuer,class Native,class Authority> class MaintenanceInterlock;
class AudioStartPermit final {
    template<class> friend class LocalConsentAuthority;
    template<class,class,class> friend class MaintenanceInterlock;
public:
    AudioStartPermit(const AudioStartPermit&)=delete;
    AudioStartPermit& operator=(const AudioStartPermit&)=delete;
    [[nodiscard]] const AudioStartGrant& grant() const noexcept {return grant_;}
private:
    AudioStartPermit(const void* authority,const void* audience,AudioStartGrant grant,
                     std::uint32_t mask,resources::ResourceCredits minimum,std::uint64_t admitted) noexcept
        : authority_(authority),audience_(audience),grant_(grant),mask_(mask),minimum_(minimum),admitted_(admitted) {}
    [[nodiscard]] contracts::Status consume(const void* authority,const void* audience,std::uint64_t now) noexcept {
        using contracts::Status;
        if (consumed_ || authority_!=authority || audience_!=audience) return Status::unauthorized;
        consumed_=true;
        if (now<admitted_ || now>=grant_.expires_us) return Status::unauthorized;
        return Status::ok;
    }
    const void* const authority_;
    const void* const audience_;
    const AudioStartGrant grant_;
    const std::uint32_t mask_;
    const resources::ResourceCredits minimum_;
    const std::uint64_t admitted_;
    bool consumed_{};
};

} // namespace luma::app
