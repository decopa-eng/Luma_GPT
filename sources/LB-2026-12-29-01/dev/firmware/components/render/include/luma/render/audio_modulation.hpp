#pragma once

#include "luma/contracts/audio_block.hpp"
#include "luma/contracts/final_rgb8.hpp"

namespace luma::render {

// Candidate effect envelope. Unity is the unmodulated scene, not ON.
// Spectral channels use sqrt(Q30 energy); level channels use window levels.
enum class AudioChannel : std::uint8_t { rms, peak, bass, mid, treble };
struct AudioModulationConfig {
    AudioChannel channel;
    std::uint16_t gain_q8, floor_q15, depth_q15;
    std::uint32_t attack_us, release_us;
};
struct AudioModulation {
    std::uint16_t factor{32768};
    bool active{};
};
[[nodiscard]] constexpr contracts::FinalRgb8 modulate(contracts::FinalRgb8 base,AudioModulation m) noexcept {
    const auto factor=m.active && m.factor<=32768?m.factor:32768U;
    const auto scale=[factor](std::uint8_t x) noexcept {
        return static_cast<std::uint8_t>((std::uint32_t{x}*factor+16384U)/32768U);
    };
    return {scale(base.r),scale(base.g),scale(base.b)};
}

// Serialized renderer owner. No capture/FFT dependencies, no retained PCM.
class AudioModulator final {
public:
    explicit AudioModulator(AudioModulationConfig config) noexcept : config_(config) {}
    AudioModulator(const AudioModulator&)=delete;
    AudioModulator& operator=(const AudioModulator&)=delete;
    [[nodiscard]] bool configured() const noexcept {
        return static_cast<unsigned>(config_.channel)<=static_cast<unsigned>(AudioChannel::treble) &&
            config_.gain_q8<=1024 && config_.floor_q15<=32768 && config_.depth_q15<=32768 &&
            config_.attack_us && config_.attack_us<=1000000 && config_.release_us && config_.release_us<=1000000;
    }
    // Neutral immediately, not a decay of stale/private input. Keep replay
    // high-water mark and monotonic clock across temporary loss.
    [[nodiscard]] AudioModulation neutral(std::uint64_t now) noexcept {
        (void)time_ok(now); envelope_=32768; fraction_=0; engaged_=false; return {};
    }
    [[nodiscard]] AudioModulation update(const contracts::AudioWindowFeatures& f,std::uint64_t epoch,
                                          std::uint64_t now,std::uint64_t age) noexcept {
        if (!configured() || clock_fault_ || (seen_time_ && now<last_now_) || !epoch || f.stamp.epoch!=epoch ||
            !f.stamp.end_us || f.stamp.first_sample%contracts::audio_hop || !age || now<f.stamp.end_us ||
            now-f.stamp.end_us>=age || f.rms>f.peak || f.peak>32768 || f.clipped>512 ||
            (seen_stamp_ && (f.stamp.epoch!=stamp_.epoch || f.stamp.first_sample<stamp_.first_sample ||
             (f.stamp.first_sample==stamp_.first_sample && f.stamp.end_us!=stamp_.end_us) ||
             (f.stamp.first_sample>stamp_.first_sample && f.stamp.end_us<=stamp_.end_us)))) return neutral(now);
        std::uint32_t amplitude{};
        switch(config_.channel) {
        case AudioChannel::rms: amplitude=f.rms; break;
        case AudioChannel::peak: amplitude=f.peak; break;
        default: {
            const auto& s=f.spectrum;
            if (!s.valid || s.total>(std::uint64_t{1}<<35) || s.bass>s.total || s.mid>s.total || s.treble>s.total ||
                s.bass+s.mid+s.treble>s.total) return neutral(now);
            const auto power=config_.channel==AudioChannel::bass?s.bass:config_.channel==AudioChannel::mid?s.mid:s.treble;
            amplitude=root(power); break;
        }
        }
        // A repeated immutable stamp cannot change the selected amplitude.
        if (seen_stamp_ && f.stamp.first_sample==stamp_.first_sample && amplitude!=last_amplitude_) return neutral(now);
        const auto delta=seen_time_?now-last_now_:0;
        (void)time_ok(now); stamp_=f.stamp; last_amplitude_=amplitude; seen_stamp_=true;
        const auto above=amplitude>config_.floor_q15?amplitude-config_.floor_q15:0U;
        const auto gained=above*config_.gain_q8/256U;
        const auto target=gained>32768?32768U:gained;
        if (engaged_ && target!=envelope_) {
            const bool rising=target>envelope_;
            const auto duration=rising?config_.attack_us:config_.release_us;
            const auto bounded=delta>duration?duration:delta;
            if (rising!=rising_) fraction_=0;
            rising_=rising;
            // Carry sub-LSB progress across updates; partitioning a constant
            // target interval must not change the envelope. At most 1e6 us.
            const auto numerator=bounded*32768U+fraction_;
            const auto step=static_cast<std::uint32_t>(numerator/duration);
            fraction_=static_cast<std::uint32_t>(numerator%duration);
            if (rising) envelope_+=step>target-envelope_?target-envelope_:step;
            else envelope_-=step>envelope_-target?envelope_-target:step;
            if (envelope_==target) fraction_=0;
        } else fraction_=0;
        engaged_=true;
        const auto factor=32768U-config_.depth_q15+std::uint32_t{config_.depth_q15}*envelope_/32768U;
        return {static_cast<std::uint16_t>(factor),true};
    }
private:
    [[nodiscard]] bool time_ok(std::uint64_t now) noexcept {
        if (clock_fault_ || (seen_time_ && now<last_now_)) {clock_fault_=true;return false;}
        last_now_=now;seen_time_=true;return true;
    }
    [[nodiscard]] static std::uint32_t root(std::uint64_t power) noexcept {
        std::uint32_t lo=0,hi=32769;
        while (hi-lo>1) {const auto m=lo+(hi-lo)/2;if (std::uint64_t{m}*m<=power) lo=m;else hi=m;}
        return lo;
    }
    const AudioModulationConfig config_;
    contracts::AudioStamp stamp_{};
    std::uint64_t last_now_{};
    std::uint32_t envelope_{32768},fraction_{},last_amplitude_{};
    bool seen_time_{},seen_stamp_{},engaged_{},clock_fault_{},rising_{};
};

} // namespace luma::render
