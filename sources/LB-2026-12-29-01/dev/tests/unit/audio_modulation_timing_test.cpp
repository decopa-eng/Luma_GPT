#include "luma/render/audio_modulation.hpp"
#include <cstdio>
#include <limits>

using namespace luma::contracts;
using namespace luma::render;
#define CHECK(c,n) do { if (!(c)) return n; } while(false)
constexpr AudioModulationConfig slow{AudioChannel::peak,256,0,32768,1000000,1000000};
constexpr std::uint64_t age=4000000;
constexpr AudioWindowFeatures silence{{8,0,1},0,0,0,0,{}};
constexpr AudioWindowFeatures loud{{8,256,1000002},0,32768,32768,0,{}};
int main() {
    AudioModulator fine(slow),coarse(slow);
    CHECK(fine.update(silence,8,1,age).factor==32768 && coarse.update(silence,8,1,age).factor==32768,1);
    // At 1 us cadence an independently truncated step is always zero.
    for (std::uint64_t t=2;t<=1001;++t) (void)fine.update(silence,8,t,age);
    CHECK(fine.update(silence,8,1001,age).factor==32736,2);
    CHECK(coarse.update(silence,8,1001,age).factor==32736,3);
    for (std::uint64_t t=1018;t<=1000001;t+=17) (void)fine.update(silence,8,t,age);
    CHECK(fine.update(silence,8,1000001,age).factor==0 && coarse.update(silence,8,1000001,age).factor==0,4);
    CHECK(fine.update(loud,8,1000002,age).factor==0 && coarse.update(loud,8,1000002,age).factor==0,5);
    for (std::uint64_t t=1000003;t<=1001002;++t) (void)fine.update(loud,8,t,age);
    CHECK(fine.update(loud,8,1001002,age).factor==32 && coarse.update(loud,8,1001002,age).factor==32,6);
    CHECK(fine.update(loud,8,2000001,age).factor==32768 && coarse.update(loud,8,2000001,age).factor==32768,7);
    AudioModulator neutralized(slow);
    CHECK(neutralized.update(silence,8,1,age).active,8);
    CHECK(neutralized.update(silence,8,31,age).factor==32768,9);
    CHECK(!neutralized.neutral(31).active && neutralized.update(silence,8,31,age).factor==32768,10);
    CHECK(neutralized.update(silence,8,32,age).factor==32768,11);
    AudioModulator immutable(slow);
    CHECK(immutable.update(silence,8,1,age).active,12);
    auto equivocated=silence; equivocated.rms=equivocated.peak=32768;
    CHECK(!immutable.update(equivocated,8,2,age).active,13);
    CHECK(immutable.update(silence,8,3,age).active,14);
    CHECK(!immutable.update(silence,9,4,age).active,15);
    CHECK(!immutable.update(silence,8,age+1,age).active,16);
    CHECK(!immutable.update(silence,8,age,age).active && !immutable.update(silence,8,age+2,age+10).active,17);
    // Direction reversal must discard the fraction accumulated in the old direction.
    AudioModulator reverse(slow);
    CHECK(reverse.update(silence,8,1,age).active && reverse.update(silence,8,1001,age).factor==32736,18);
    auto rising=loud;rising.stamp.end_us=1002;
    CHECK(reverse.update(rising,8,1002,age).factor==32736 && reverse.update(rising,8,1011,age).factor==32736,19);
    CHECK(reverse.update(rising,8,1032,age).factor==32737,25);
    // Accumulated fraction must not survive hitting the target.
    AudioModulator settled(slow);
    CHECK(settled.update(loud,8,1000002,age).factor==32768 && settled.update(loud,8,1000032,age).factor==32768,20);
    auto falling=silence;falling.stamp={8,512,1000033};
    CHECK(settled.update(falling,8,1000033,age).factor==32768,21);
    AudioModulator reached(slow);
    auto near=silence;near.rms=near.peak=32767;
    CHECK(reached.update(near,8,1,age).active && reached.update(near,8,62,age).factor==32767,26);
    auto next=near;next.stamp={8,256,63};next.rms=next.peak=32766;
    CHECK(reached.update(next,8,63,age).factor==32767,27);
    AudioModulator huge(slow);
    CHECK(huge.update(silence,8,1,std::numeric_limits<std::uint64_t>::max()).active,22);
    CHECK(huge.update(silence,8,(std::uint64_t{1}<<49)+1,std::numeric_limits<std::uint64_t>::max()).factor==0,23);
    for (unsigned code=0;code<256;++code) {
        for (unsigned factor=0;factor<=32768;factor+=128) {
            const auto x=static_cast<std::uint8_t>(code);
            const auto r=modulate({x,x,x},{static_cast<std::uint16_t>(factor),true});
            CHECK(r.r<=x && r.r==r.g && r.g==r.b && r.r==(code*factor+16384U)/32768U,24);
        }
    }
    std::printf("27 groups; 65792 attenuation cases; AudioModulator=%zu B\n",sizeof(AudioModulator));
}
