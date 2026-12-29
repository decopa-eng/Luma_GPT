#pragma once

#include "luma/contracts/audio_block.hpp"
#include "luma/simulator/virtual_clock.hpp"

namespace luma::simulator {

// Host-only synthetic mono square wave. One owner task; clock outlives mic.
// No physical consent/stop ACK, asynchronous worker or PCM queue. New local
// grant requires a strictly newer nonzero epoch; fault/mute never auto-rearm.
class VirtualMicrophone final {
    using Status = contracts::Status;
public:
    explicit VirtualMicrophone(const VirtualClock& clock) noexcept : clock_(clock) {}
    VirtualMicrophone(const VirtualClock&&) = delete;
    VirtualMicrophone(const VirtualMicrophone&) = delete;
    VirtualMicrophone& operator=(const VirtualMicrophone&) = delete;

    [[nodiscard]] Status grant_local(std::uint64_t epoch, std::uint16_t amplitude) noexcept {
        if (active_) return Status::busy;
        if (epoch == 0 || epoch <= epoch_ || amplitude > 32767) return Status::invalid;
        epoch_ = epoch;
        amplitude_ = amplitude;
        start_ = clock_.monotonic_us();
        first_ = 0;
        last_.reset();
        active_ = true;
        return Status::ok;
    }
    void mute() noexcept { active_ = false; last_.reset(); }
    // Synthetic capture stop is synchronous; real DMA requires external ACK.
    void inject_gap() noexcept { mute(); }

    [[nodiscard]] Status capture(contracts::AudioBlock& out) noexcept {
        if (!active_) return Status::unauthorized;
        std::uint64_t next{}, after{}, due{}, following{};
        if (!contracts::checked_add(first_, std::uint64_t{contracts::audio_hop}, next) ||
            !contracts::checked_add(next, std::uint64_t{contracts::audio_hop}, after) ||
            !end_time(next, due) || !end_time(after, following)) {
            mute();
            return Status::resource_limit;
        }
        const auto now = clock_.monotonic_us();
        if (now < due) return Status::busy;
        if (now >= following) { inject_gap(); return Status::timeout; }
        out.stamp = {epoch_, first_, due};
        for (std::size_t i = 0; i < contracts::audio_hop; ++i) {
            const auto amp = static_cast<std::int32_t>(amplitude_);
            out.pcm[i] = static_cast<std::int16_t>((first_ + i) % 24 < 12 ? amp : -amp);
        }
        first_ = next;
        last_ = out.stamp;
        return Status::ok;
    }
    // Check immediately before local use. Revocation cannot erase copies
    // owned by another component; real publication/cleanup is still required.
    [[nodiscard]] bool eligible(contracts::AudioStamp stamp, std::uint64_t max_age_us) const noexcept {
        const auto now = clock_.monotonic_us();
        std::uint64_t next{}, next_due{};
        return active_ && last_ && stamp == *last_ && now >= stamp.end_us &&
            now - stamp.end_us <= max_age_us &&
            contracts::checked_add(first_, std::uint64_t{contracts::audio_hop}, next) &&
            end_time(next, next_due) && now < next_due;
    }
private:
    [[nodiscard]] bool end_time(std::uint64_t samples, std::uint64_t& out) const noexcept {
        std::uint64_t scaled{};
        // ceil(sample count * 1e6 / rate), checked before addition.
        if (!contracts::checked_mul(samples, std::uint64_t{1000000}, scaled)) return false;
        const auto us = scaled / contracts::audio_sample_rate + (scaled % contracts::audio_sample_rate != 0 ? 1U : 0U);
        return contracts::checked_add(start_, us, out);
    }
    const VirtualClock& clock_;
    std::uint64_t epoch_{}, start_{}, first_{};
    std::uint16_t amplitude_{};
    std::optional<contracts::AudioStamp> last_;
    bool active_{};
};

} // namespace luma::simulator
