#pragma once

#include "luma/contracts/audio_block.hpp"
#include "luma/contracts/result.hpp"
#include <limits>

namespace luma::audio_dsp {

// Symmetric Hann, Q15 coefficient 0..32768 inclusive, N=512.
// Generated from round(32768*(1-cos(2*pi*i/511))/2), i=0..255.
inline constexpr std::array<std::uint16_t,256> hann_half{
    0,1,5,11,20,31,45,61,79,100,124,150,178,209,242,278,
    316,357,400,445,493,543,596,651,708,768,830,895,961,1031,1102,1176,
    1252,1330,1411,1494,1579,1667,1756,1848,1942,2038,2137,2237,2340,2445,2552,2661,
    2772,2885,3000,3117,3236,3358,3481,3606,3733,3862,3993,4126,4260,4397,4535,4675,
    4817,4960,5105,5252,5401,5551,5703,5857,6012,6169,6327,6487,6648,6811,6975,7141,
    7308,7476,7646,7817,7989,8163,8338,8514,8691,8870,9049,9230,9412,9595,9778,9963,
    10149,10336,10523,10712,10901,11092,11283,11475,11667,11860,12054,12249,12444,12640,12836,13033,
    13231,13429,13627,13826,14025,14225,14425,14625,14825,15026,15227,15428,15629,15830,16031,16233,
    16434,16636,16837,17039,17240,17441,17642,17843,18043,18243,18443,18643,18843,19041,19240,19438,
    19636,19833,20030,20226,20421,20616,20811,21004,21197,21389,21581,21772,21961,22150,22338,22526,
    22712,22897,23082,23265,23447,23629,23809,23988,24166,24342,24518,24692,24865,25037,25207,25376,
    25544,25710,25875,26039,26201,26361,26520,26678,26834,26988,27141,27292,27442,27589,27735,27880,
    28023,28163,28303,28440,28575,28709,28841,28971,29099,29225,29349,29471,29591,29710,29826,29940,
    30052,30162,30270,30376,30480,30581,30681,30778,30873,30966,31057,31145,31232,31316,31398,31477,
    31554,31629,31702,31772,31840,31906,31969,32030,32089,32145,32199,32250,32299,32346,32390,32432,
    32471,32508,32543,32575,32604,32632,32656,32679,32698,32716,32731,32743,32753,32760,32765,32768,
};
inline constexpr std::size_t window_size=2*contracts::audio_hop;
[[nodiscard]] constexpr std::uint16_t hann(std::size_t i) noexcept {
    return i<window_size?hann_half[i<contracts::audio_hop?i:window_size-1-i]:0;
}
// Mean removal, explicit 1/2 headroom, truncation toward zero. Range fits Q15.
[[nodiscard]] constexpr std::int16_t window_sample(std::int16_t x,std::int16_t dc,std::size_t i) noexcept {
    return static_cast<std::int16_t>((static_cast<std::int32_t>(x)-dc)*static_cast<std::int32_t>(hann(i))/65536);
}

// Owner-only streaming preprocessor. Retains exactly one previous hop; no
// raw view or FFT workspace escapes. One output for every contiguous new hop
// after warm-up. Gap/epoch/time faults are terminal until object replacement.
class StreamWindow final {
    using Status=contracts::Status;
    using R=contracts::Result<contracts::AudioWindowFeatures>;
public:
    StreamWindow() noexcept = default;
    StreamWindow(const StreamWindow&)=delete;
    StreamWindow& operator=(const StreamWindow&)=delete;
    [[nodiscard]] R push(const contracts::AudioBlock& b) noexcept {
        return push_with(b,[](std::size_t,std::int16_t) noexcept {});
    }
    // Trusted synchronous scalar sink; no pointer/view of retained PCM.
    template<class Sink>
    [[nodiscard]] R push_with(const contracts::AudioBlock& b,Sink&& sink) noexcept {
        static_assert(noexcept(sink(std::size_t{},std::int16_t{})));
        if (closed_) return R::failure(Status::conflict);
        if (!b.stamp.epoch || !b.stamp.end_us || b.stamp.first_sample>std::numeric_limits<std::uint64_t>::max()-contracts::audio_hop ||
            (!ready_ && b.stamp.first_sample!=0) || (ready_ && (b.stamp.epoch!=stamp_.epoch ||
            b.stamp.first_sample!=stamp_.first_sample+contracts::audio_hop || b.stamp.end_us<=stamp_.end_us))) {
            close(); return R::failure(Status::invalid);
        }
        if (!ready_) { previous_=b.pcm; stamp_=b.stamp; ready_=true; return R::failure(Status::busy); }
        std::int32_t sum=0;
        std::uint16_t clipped=0;
        for (std::size_t i=0;i<window_size;++i) {
            const auto x=sample(b,i); sum+=x;
            if (x==-32768 || x==32767) ++clipped;
        }
        const auto dc=static_cast<std::int16_t>(sum/static_cast<std::int32_t>(window_size));
        std::uint64_t power=0;
        std::uint16_t peak=0;
        for (std::size_t i=0;i<window_size;++i) {
            const auto x=static_cast<std::int32_t>(window_sample(sample(b,i),dc,i));
            sink(i,static_cast<std::int16_t>(x));
            const auto magnitude=static_cast<std::uint16_t>(x<0?-x:x);
            if (magnitude>peak) peak=magnitude;
            power+=std::uint64_t{magnitude}*magnitude;
        }
        const auto mean=power/window_size;
        std::uint32_t lo=0,hi=32769;
        while (hi-lo>1) {
            const auto mid=lo+(hi-lo)/2;
            if (std::uint64_t{mid}*mid<=mean) lo=mid; else hi=mid;
        }
        const contracts::AudioWindowFeatures result{{stamp_.epoch,stamp_.first_sample,b.stamp.end_us},dc,
            static_cast<std::uint16_t>(lo),peak,clipped};
        previous_=b.pcm; stamp_=b.stamp;
        return R::success(contracts::AudioWindowFeatures{result});
    }
    void close() noexcept { previous_={}; stamp_={}; ready_=false; closed_=true; }
private:
    [[nodiscard]] std::int16_t sample(const contracts::AudioBlock& b,std::size_t i) const noexcept {
        return i<contracts::audio_hop?previous_[i]:b.pcm[i-contracts::audio_hop];
    }
    std::array<std::int16_t,contracts::audio_hop> previous_{};
    contracts::AudioStamp stamp_{};
    bool ready_{},closed_{};
};

} // namespace luma::audio_dsp
