#pragma once

#include "luma/audio_dsp/reference_fft.hpp"

namespace luma::audio_dsp {

// Comparative candidate only, not installed in StreamWindow. 15 Hz pole
// at 24 kHz: round(exp(-2*pi*15/24000)*2^30). Q16 fractional state.
class DcBlockerCandidate final {
public:
    static constexpr std::int64_t pole_q30=1069533518;
    [[nodiscard]] std::int32_t push(std::int16_t x) noexcept {
        const auto scaled=std::int64_t{static_cast<std::int32_t>(x)-previous_}*65536;
        auto y=scaled+state_*pole_q30/1073741824;
        constexpr auto limit=std::int64_t{65536}*65536;
        if (y>limit) y=limit;
        if (y<-limit) y=-limit;
        previous_=x;state_=y;
        return static_cast<std::int32_t>(y/65536);
    }
    void reset() noexcept {previous_=0;state_=0;}
private:
    std::int64_t state_{};
    std::int16_t previous_{};
};

// Reuses reference cosine table: <=0.75 coefficient units quantization error
// from rounded cosine followed by nearest half. Periodic N512, not symmetric.
[[nodiscard]] constexpr std::uint16_t periodic_hann(std::size_t i) noexcept {
    return i<window_size?static_cast<std::uint16_t>((32768-cosine(i)+1)/2):std::uint16_t{0};
}
// Input is the bounded unclipped DC-blocker output, with half-scale headroom.
[[nodiscard]] constexpr std::int16_t periodic_window_sample(std::int32_t x,std::size_t i) noexcept {
    if (x>65535) x=65535;
    if (x<-65536) x=-65536;
    return static_cast<std::int16_t>(std::int64_t{x}*periodic_hann(i)/65536);
}

} // namespace luma::audio_dsp
