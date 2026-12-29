#pragma once

#include "luma/audio_dsp/stream_window.hpp"
#include <limits>

namespace luma::audio_dsp {

struct ComplexQ15 { std::int16_t re{}, im{}; };
using FftWorkspace=std::array<ComplexQ15,window_size>;
// Quarter cosine table, Q15 including +32768; no vendor code.
inline constexpr std::array<std::uint16_t,129> cosine_quarter{
    32768,32766,32758,32746,32729,32706,32679,32647,32610,32568,32522,32470,32413,32352,32286,32214,
    32138,32058,31972,31881,31786,31686,31581,31471,31357,31238,31114,30986,30853,30715,30572,30425,
    30274,30118,29957,29792,29622,29448,29269,29086,28899,28707,28511,28311,28106,27897,27684,27467,
    27246,27020,26791,26557,26320,26078,25833,25583,25330,25073,24812,24548,24279,24008,23732,23453,
    23170,22884,22595,22302,22006,21706,21403,21097,20788,20475,20160,19841,19520,19195,18868,18538,
    18205,17869,17531,17190,16846,16500,16151,15800,15447,15091,14733,14373,14010,13646,13279,12910,
    12540,12167,11793,11417,11039,10660,10279,9896,9512,9127,8740,8351,7962,7571,7180,6787,
    6393,5998,5602,5205,4808,4410,4011,3612,3212,2811,2411,2009,1608,1206,804,402,
    0,
};
[[nodiscard]] constexpr std::int32_t cosine(std::size_t k) noexcept {
    k%=window_size;
    if (k<=128) return cosine_quarter[k];
    if (k<=256) return -static_cast<std::int32_t>(cosine_quarter[256-k]);
    if (k<=384) return -static_cast<std::int32_t>(cosine_quarter[k-256]);
    return cosine_quarter[512-k];
}
[[nodiscard]] constexpr std::int64_t rounded_half_stage(std::int64_t x) noexcept {
    return x>=0?(x+32768)/65536:-((-x+32768)/65536);
}
// Reference backend only: real Q15 input, natural-order complex DFT/N,
// negative exponent, one half-scale per stage, ties away from zero.
// Exact synchronous workspace ownership; no retained pointers or allocation.
class ReferenceFft512 final {
public:
    [[nodiscard]] contracts::Status transform(FftWorkspace& a) noexcept {
        using S=contracts::Status;
        for (const auto& x:a) if (x.im) return S::invalid;
        for (std::size_t i=1,j=0;i<window_size;++i) {
            std::size_t bit=window_size/2;
            while (j&bit) {j^=bit;bit>>=1;}
            j^=bit;
            if (i<j) {const auto t=a[i];a[i]=a[j];a[j]=t;}
        }
        bool saturated=false;
        for (std::size_t len=2;len<=window_size;len*=2) {
            const auto half=len/2;
            for (std::size_t base=0;base<window_size;base+=len) {
                for (std::size_t j=0;j<half;++j) {
                    const auto k=j*(window_size/len);
                    const auto c=cosine(k), s=cosine(k+128);
                    const auto u=a[base+j],v=a[base+j+half];
                    const auto re=std::int64_t{v.re}*c-std::int64_t{v.im}*s;
                    const auto im=std::int64_t{v.re}*s+std::int64_t{v.im}*c;
                    const auto ur=std::int64_t{u.re}*32768,ui=std::int64_t{u.im}*32768;
                    a[base+j]={narrow(rounded_half_stage(ur+re),saturated),narrow(rounded_half_stage(ui+im),saturated)};
                    a[base+j+half]={narrow(rounded_half_stage(ur-re),saturated),narrow(rounded_half_stage(ui-im),saturated)};
                }
            }
        }
        return saturated?S::resource_limit:S::ok;
    }
private:
    static std::int16_t narrow(std::int64_t x,bool& saturated) noexcept {
        if (x>32767) {saturated=true;return 32767;}
        if (x<-32768) {saturated=true;return -32768;}
        return static_cast<std::int16_t>(x);
    }
};

// Canonical one-sided power of DFT/N. DC and Nyquist counted once.
[[nodiscard]] constexpr std::uint64_t bin_power(ComplexQ15 x,std::size_t k) noexcept {
    const auto re=std::int64_t{x.re},im=std::int64_t{x.im};
    return static_cast<std::uint64_t>(re*re+im*im)*(k==0 || k==256?1U:2U);
}
inline constexpr auto hann_mean_square=[]() constexpr {
    std::uint64_t sum=0;
    for (std::size_t i=0;i<window_size;++i) sum+=std::uint64_t{hann(i)}*hann(i);
    return sum/window_size;
}();
// Fractional overlap of bin interval and band [lo,hi), in Hz*1024.
[[nodiscard]] constexpr std::uint32_t band_overlap(std::size_t k,std::uint32_t lo,std::uint32_t hi) noexcept {
    if (!k || k>=256 || lo>=hi || hi>12000) return 0;
    const auto center=static_cast<std::uint32_t>(k)*48000U;
    const auto a=center-24000U,b=center+24000U;
    const auto l=a>lo*1024U?a:lo*1024U,r=b<hi*1024U?b:hi*1024U;
    return r>l?r-l:0;
}
[[nodiscard]] inline contracts::Result<contracts::AudioSpectrum> spectrum(const FftWorkspace& a) noexcept {
    using R=contracts::Result<contracts::AudioSpectrum>;
    std::uint64_t total=0,bass=0,mid=0,treble=0;
    if (a[0].im || a[256].im) return R::failure(contracts::Status::invalid);
    for (std::size_t k=0;k<=256;++k) {
        const auto p=bin_power(a[k],k);
        total+=p;
        bass+=p*band_overlap(k,60,250);
        mid+=p*band_overlap(k,250,2000);
        treble+=p*band_overlap(k,2000,10000);
    }
    // Conservative malformed-backend bound prevents overflow below.
    if (total>2147483647U) return R::failure(contracts::Status::resource_limit);
    const auto normalize=[](std::uint64_t p) noexcept {return p*(std::uint64_t{4}<<30)/hann_mean_square;};
    return R::success(contracts::AudioSpectrum{normalize(bass/48000),normalize(mid/48000),normalize(treble/48000),normalize(total),true});
}

// Opt-in host reference composition. A qualified replacement backend must
// implement the same real-input, DFT/N, natural-bin, rounding/error contract.
// No production default changes. Entire workspace is charged by sizeof.
template<class Backend>
class SpectralWindow final {
    using R=contracts::Result<contracts::AudioWindowFeatures>;
public:
    SpectralWindow() noexcept = default;
    SpectralWindow(const SpectralWindow&)=delete;
    SpectralWindow& operator=(const SpectralWindow&)=delete;
    [[nodiscard]] R push(const contracts::AudioBlock& b) noexcept {
        static_assert(noexcept(backend_.transform(workspace_)));
        auto r=window_.push_with(b,[this](std::size_t i,std::int16_t x) noexcept {workspace_[i]={x,0};});
        if (!r.ok()) {wipe();return r;}
        const auto s=backend_.transform(workspace_);
        if (s!=contracts::Status::ok) {close();return R::failure(s);}
        auto energy=spectrum(workspace_); wipe();
        if (!energy.ok()) {close();return R::failure(energy.status());}
        auto value=*r.get(); value.spectrum=*energy.get(); return R::success(contracts::AudioWindowFeatures{value});
    }
    void close() noexcept {window_.close();wipe();}
private:
    void wipe() noexcept {for (auto& x:workspace_) x={};}
    StreamWindow window_;
    FftWorkspace workspace_{};
    Backend backend_{};
};

} // namespace luma::audio_dsp
