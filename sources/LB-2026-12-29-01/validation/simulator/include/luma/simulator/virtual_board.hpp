#pragma once

#include "luma/contracts/device_capabilities.hpp"
#include "luma/simulator/virtual_clock.hpp"

namespace luma::simulator {

enum class ReferenceProfile : std::uint8_t { dev01, dev02 };
struct BoardProbe {
    ReferenceProfile profile;
    contracts::ReferenceTarget target;
    std::uint8_t major, minor;
    std::uint32_t flash_bytes;
};

// Synthetic identity fixture, not hardware attestation or OTA compatibility.
// Single owner; clock outlives board. No GPIO/peripheral operation is exposed.
class VirtualBoard final {
    using Status = contracts::Status;
public:
    VirtualBoard(ReferenceProfile profile, const VirtualClock& clock) noexcept
        : profile_(profile), clock_(clock) {}
    VirtualBoard(ReferenceProfile, const VirtualClock&&) = delete;
    VirtualBoard(const VirtualBoard&) = delete;
    VirtualBoard& operator=(const VirtualBoard&) = delete;

    // Every probe invalidates prior state; even rejected epochs cannot revive it.
    [[nodiscard]] Status probe(BoardProbe observed, std::uint64_t epoch) noexcept {
        caps_.reset();
        observation_.reset();
        if (epoch == 0 || epoch <= epoch_) return Status::conflict;
        epoch_ = epoch;
        using T = contracts::ReferenceTarget;
        if (profile_ != ReferenceProfile::dev01 && profile_ != ReferenceProfile::dev02)
            return Status::invalid;
        const auto target = profile_ == ReferenceProfile::dev01 ? T::esp32 : T::esp32c3;
        const auto major = profile_ == ReferenceProfile::dev01 ? 3U : 1U;
        if (observed.profile != profile_ || observed.target != target ||
            observed.major != major || observed.minor != 1 || observed.flash_bytes != 4194304)
            return Status::unsupported;
        auto reference = contracts::DeviceCapabilities::reference(target);
        if (!reference.ok()) return reference.status();
        caps_ = *reference.get();
        return Status::ok;
    }
    [[nodiscard]] std::optional<contracts::NominalResources> nominal() const noexcept {
        if (!caps_) return std::nullopt;
        return caps_->nominal();
    }
    // Injection timestamp is the local monotonic time; never a real heap measurement.
    // Invalid samples clear previously accepted observations.
    [[nodiscard]] Status observe(contracts::HeapObservation sample) noexcept {
        observation_.reset();
        if (!caps_ || sample.epoch != epoch_) return Status::conflict;
        auto result = caps_->with_heap_observation(sample);
        if (!result.ok()) return result.status();
        observation_ = sample;
        sampled_at_ = clock_.monotonic_us();
        return Status::ok;
    }
    [[nodiscard]] std::optional<contracts::HeapObservation> fresh_heap(std::uint64_t max_age_us) const noexcept {
        const auto now = clock_.monotonic_us();
        if (!caps_ || !observation_ || observation_->epoch != epoch_ || now < sampled_at_ ||
            now - sampled_at_ > max_age_us) return std::nullopt;
        return observation_;
    }
    // Both reference profiles have unqualified pins. Matching identity or
    // adequate simulated memory never grants output permission.
    [[nodiscard]] Status request_gpio(std::uint8_t) const noexcept {
        if (!caps_) return Status::conflict;
        return Status::unsupported;
    }
private:
    const ReferenceProfile profile_;
    const VirtualClock& clock_;
    std::uint64_t epoch_{}, sampled_at_{};
    std::optional<contracts::DeviceCapabilities> caps_;
    std::optional<contracts::HeapObservation> observation_;
};

} // namespace luma::simulator
