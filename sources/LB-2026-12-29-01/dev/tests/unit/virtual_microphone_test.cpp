#include "luma/simulator/virtual_microphone.hpp"
#include "luma/audio_dsp/audio_levels.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::simulator;
using luma::audio_dsp::levels;
static_assert(!std::is_constructible_v<VirtualMicrophone, VirtualClock&&>);
int main() {
    VirtualClock clock;
    VirtualMicrophone mic(clock);
    AudioBlock block{};
    if (mic.capture(block) != Status::unauthorized || mic.eligible(block.stamp, 1000)) return 1;
    if (mic.grant_local(0, 100) != Status::invalid || mic.grant_local(1, 32768) != Status::invalid ||
        mic.grant_local(1, 1234) != Status::ok || mic.grant_local(2, 0) != Status::busy) return 2;
    if (clock.advance(10666) != Status::ok || mic.capture(block) != Status::busy || block.stamp.epoch != 0) return 3;
    if (clock.advance(1) != Status::ok || mic.capture(block) != Status::ok ||
        block.stamp != AudioStamp{1, 0, 10667} || !mic.eligible(block.stamp, 0)) return 4;
    const auto first = block.stamp;
    for (std::size_t i = 0; i < audio_hop; ++i)
        if (block.pcm[i] != (i % 24 < 12 ? 1234 : -1234)) return 5;
    auto f = levels(block);
    if (!f.ok() || f.get()->rms != 1234 || f.get()->peak != 1234 || f.get()->stamp != first) return 6;
    clock.set_wall(1);
    if (clock.advance(10667) != Status::ok || mic.eligible(first, 100000) || mic.capture(block) != Status::ok ||
        block.stamp != AudioStamp{1, 256, 21334} || mic.eligible(first, 100000)) return 7;
    if (clock.advance(10666) != Status::ok || mic.capture(block) != Status::ok ||
        block.stamp != AudioStamp{1, 512, 32000}) return 8;
    for (std::size_t i = 0; i < audio_hop; ++i)
        if (block.pcm[i] != ((512+i) % 24 < 12 ? 1234 : -1234)) return 9;
    if (clock.advance(1) != Status::ok || mic.eligible(block.stamp, 0) || !mic.eligible(block.stamp, 1)) return 10;
    const auto saved = block;
    mic.mute();
    if (mic.eligible(saved.stamp, 100000) || mic.capture(block) != Status::unauthorized ||
        block.stamp != saved.stamp || block.pcm != saved.pcm || mic.grant_local(1, 0) != Status::invalid) return 11;
    if (mic.grant_local(2, 0) != Status::ok || clock.advance(10667) != Status::ok || mic.capture(block) != Status::ok ||
        mic.eligible(saved.stamp, 100000) || block.stamp.epoch != 2) return 12;
    auto silence = levels(block);
    if (!silence.ok() || silence.get()->peak != 0 || silence.get()->rms != 0) return 13;
    mic.inject_gap();
    if (mic.eligible(block.stamp, 100000) || mic.capture(block) != Status::unauthorized) return 14;
    if (mic.grant_local(3, 100) != Status::ok || clock.advance(21334) != Status::ok ||
        mic.capture(block) != Status::timeout || mic.capture(block) != Status::unauthorized ||
        mic.eligible(block.stamp, 100000)) return 15;
    AudioBlock extreme{}; extreme.stamp.epoch = 4;
    extreme.pcm.fill(std::numeric_limits<std::int16_t>::min());
    auto loud = levels(extreme);
    if (!loud.ok() || loud.get()->rms != 32768 || loud.get()->peak != 32768) return 16;
    extreme.pcm.fill(0); extreme.pcm[0] = -32768;
    auto impulse = levels(extreme);
    if (!impulse.ok() || impulse.get()->rms != 2048 || impulse.get()->peak != 32768) return 17;
    extreme.stamp.epoch = 0;
    if (levels(extreme).status() != Status::invalid) return 18;
    VirtualClock end;
    VirtualMicrophone near_end(end);
    if (end.advance(std::numeric_limits<std::uint64_t>::max()-1) != Status::ok ||
        near_end.grant_local(1, 1) != Status::ok || near_end.capture(block) != Status::resource_limit ||
        near_end.capture(block) != Status::unauthorized) return 19;
    // All signed 16-bit constant levels: exact magnitude, including -32768.
    extreme.stamp.epoch = 4;
    for (int value = -32768; value <= 32767; ++value) {
        extreme.pcm.fill(static_cast<std::int16_t>(value));
        auto result = levels(extreme);
        const auto magnitude = static_cast<unsigned>(value < 0 ? -value : value);
        if (!result.ok() || result.get()->rms != magnitude || result.get()->peak != magnitude) return 20;
    }
    std::puts("virtual microphone: 19 assertion groups + 65536 constant level cases PASS");
}
