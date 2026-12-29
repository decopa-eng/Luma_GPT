#pragma once

#include "luma/contracts/audio_block.hpp"
#include "luma/contracts/result.hpp"

namespace luma::audio_dsp {

// Pure local integer oracle; not the qualified ESP-DSP backend. Caller must
// validate live capture epoch and freshness before consuming the result.
[[nodiscard]] constexpr contracts::Result<contracts::AudioLevelFeatures>
levels(const contracts::AudioBlock& block) noexcept {
    using R = contracts::Result<contracts::AudioLevelFeatures>;
    if (block.stamp.epoch == 0) return R::failure(contracts::Status::invalid);
    std::uint64_t sum = 0;
    std::uint32_t peak = 0;
    for (auto sample : block.pcm) {
        const auto wide = static_cast<std::int32_t>(sample);
        const auto mag = static_cast<std::uint32_t>(wide < 0 ? -wide : wide);
        if (mag > peak) peak = mag;
        sum += std::uint64_t{mag} * mag;
    }
    const auto mean = sum / contracts::audio_hop;
    std::uint32_t lo = 0, hi = 32769;
    while (hi - lo > 1) { // at most 16 iterations
        const auto mid = lo + (hi - lo) / 2;
        if (std::uint64_t{mid} * mid <= mean) lo = mid;
        else hi = mid;
    }
    return R::success(contracts::AudioLevelFeatures{block.stamp,
        static_cast<std::uint16_t>(lo), static_cast<std::uint16_t>(peak)});
}

} // namespace luma::audio_dsp
