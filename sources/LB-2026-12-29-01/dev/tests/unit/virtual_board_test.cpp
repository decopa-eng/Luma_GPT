#include "luma/simulator/virtual_board.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::simulator;
static_assert(!std::is_move_constructible_v<VirtualBoard>);
static_assert(!std::is_constructible_v<VirtualBoard, ReferenceProfile, VirtualClock&&>);
int exercise(ReferenceProfile profile, std::uint16_t revision, std::uint32_t jedec) {
    constexpr std::uint32_t sram = 532480;
    VirtualClock clock;
    VirtualBoard board(profile, clock);
    const BoardProbe valid{profile, {ChipFamily::esp32, revision, 4194304U, jedec, 40000U}};
    if (board.nominal() || board.fresh_heap(0) || board.request_gpio(18) != Status::conflict) return 1;
    auto wrong = valid; wrong.chip_flash.family = ChipFamily::esp32c3;
    if (board.probe(wrong,1) != Status::unsupported || board.nominal()) return 2;
    wrong = valid; wrong.chip_flash.revision_full = static_cast<std::uint16_t>(revision - 100U);
    if (board.probe(wrong,2) != Status::unsupported || board.nominal()) return 3;
    wrong = valid; wrong.chip_flash.revision_full = revision == 300U ? 301U : 300U;
    if (board.probe(wrong,3) != Status::unsupported || board.nominal()) return 4;
    wrong = valid; wrong.chip_flash.flash_bytes = 8388608U;
    if (board.probe(wrong,4) != Status::unsupported || board.nominal()) return 5;
    wrong = valid; wrong.profile = profile == ReferenceProfile::dev01 ? ReferenceProfile::dev02 : ReferenceProfile::dev01;
    if (board.probe(wrong,5) != Status::unsupported || board.nominal()) return 6;
    if (board.probe(valid,5) != Status::conflict || board.probe(valid,6) != Status::ok ||
        !board.nominal() || board.nominal()->sram_bytes != sram || board.fresh_heap(0)) return 7;
    if (board.observe({6,50000,25000,26000}) != Status::ok || !board.fresh_heap(0) ||
        board.fresh_heap(0)->internal_free_bytes != 50000) return 8;
    for (unsigned pin=0;pin<256;++pin)
        if (board.request_gpio(static_cast<std::uint8_t>(pin)) != Status::unsupported) return 9;
    clock.set_wall(5000);
    if (clock.advance(10) != Status::ok || !board.fresh_heap(10) || board.fresh_heap(9)) return 10;
    clock.set_wall(0);
    if (clock.advance(1) != Status::ok || board.fresh_heap(10)) return 11;
    if (board.observe({6,sram+1,0,0}) != Status::invalid || board.fresh_heap(100)) return 12;
    if (board.observe({6,50000,25000,26000}) != Status::ok ||
        board.observe({5,50000,25000,26000}) != Status::conflict || board.fresh_heap(100)) return 13;
    if (board.observe({6,50000,25000,26000}) != Status::ok || board.probe(valid,7) != Status::ok ||
        board.fresh_heap(100) || board.observe({6,50000,25000,26000}) != Status::conflict) return 14;
    if (board.observe({7,0,0,0}) != Status::ok || !board.fresh_heap(0) ||
        board.fresh_heap(0)->internal_free_bytes != 0 || board.request_gpio(18) != Status::unsupported) return 15;
    if (board.probe(valid,7) != Status::conflict || board.nominal() || board.fresh_heap(100) ||
        board.request_gpio(18) != Status::conflict) return 16;
    wrong = valid; wrong.chip_flash.jedec ^= 0x100U;
    if (board.probe(wrong,8) != Status::unsupported || board.nominal()) return 18;
    wrong = valid; wrong.chip_flash.crystal_khz = 26000U;
    if (board.probe(wrong,9) != Status::unsupported || board.nominal()) return 19;
    // A complete opposite-board observation cannot qualify this board ID.
    wrong = valid;
    wrong.chip_flash = profile == ReferenceProfile::dev01
        ? ChipFlashProbe{ChipFamily::esp32, 300, 4194304U, 0xd84016U, 40000U}
        : ChipFlashProbe{ChipFamily::esp32, 301, 4194304U, 0x852016U, 40000U};
    if (board.probe(wrong,10) != Status::unsupported || board.nominal()) return 20;
    // Rejected identity epochs consume the probe and cannot revive old heap or GPIO.
    if (board.probe(valid,10) != Status::conflict || board.nominal() ||
        board.fresh_heap(100) || board.request_gpio(18) != Status::conflict) return 21;
    if (board.probe(valid,11) != Status::ok || !board.nominal() || board.fresh_heap(100) ||
        board.request_gpio(18) != Status::unsupported) return 22;
    return 0;
}
int main() {
    auto a = exercise(ReferenceProfile::dev01, 301, 0x852016U);
    if (a) return a;
    auto b = exercise(ReferenceProfile::dev02, 300, 0xd84016U);
    if (b) return b;
    VirtualClock clock;
    VirtualBoard invalid(static_cast<ReferenceProfile>(255),clock);
    if (invalid.probe({ReferenceProfile::dev02,{ChipFamily::esp32,300,4194304U,0xd84016U,40000U}},1) != Status::invalid) return 17;
    std::puts("virtual board: 43 assertion groups, 512 GPIO veto cases PASS");
}
