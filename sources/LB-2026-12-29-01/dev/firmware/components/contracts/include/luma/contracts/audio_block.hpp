#pragma once

#include <array>
#include <cstdint>

namespace luma::contracts {

// Candidate common capture hop, not a qualified I2S or FFT format.
inline constexpr std::uint32_t audio_sample_rate = 24000;
inline constexpr std::size_t audio_hop = 256;
struct AudioStamp {
    std::uint64_t epoch{}, first_sample{}, end_us{};
    constexpr bool operator==(const AudioStamp&) const noexcept = default;
};
// Local capture/DSP only. Consumer must discard/wipe copies on mute or gap;
// never serialize PCM to logs, storage or network.
struct AudioBlock {
    AudioStamp stamp{};
    std::array<std::int16_t, audio_hop> pcm{};
};
// Partial feature contract: Q15 magnitude units 0..32768 inclusive.
// RMS is floor(sqrt(mean(square))); no frequency bands or beat claims.
struct AudioLevelFeatures {
    AudioStamp stamp{};
    std::uint16_t rms{}, peak{};
};

// Candidate energy in Q30 sample-squared units, corrected for Hann mean
// square and half-scale. No gain, calibration or perceptual weighting.
struct AudioSpectrum {
    std::uint64_t bass{}, mid{}, treble{}, total{};
    bool valid{};
};

// Partial N512/H256 feature value. Windowed RMS/peak include 1/2 headroom
// and Hann attenuation; not interchangeable with unwindowed hop levels.
// clipped counts raw signed Q15 endpoints in the window, not analog clipping.
struct AudioWindowFeatures {
    AudioStamp stamp{};
    std::int16_t dc{};
    std::uint16_t rms{}, peak{}, clipped{};
    AudioSpectrum spectrum{};
};

} // namespace luma::contracts
