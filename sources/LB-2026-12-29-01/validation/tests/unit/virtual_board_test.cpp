#include "luma/simulator/virtual_board.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::simulator;
static_assert(!std::is_move_constructible_v<VirtualBoard>);
static_assert(!std::is_constructible_v<VirtualBoard, ReferenceProfile, VirtualClock&&>);
int exercise(ReferenceProfile profile, ReferenceTarget target, std::uint8_t major, std::uint32_t sram) {
    VirtualClock clock;
    VirtualBoard board(profile, clock);
    const BoardProbe valid{profile,target,major,1,4194304};
    if (board.nominal() || board.fresh_heap(0) || board.request_gpio(18) != Status::conflict) return 1;
    auto wrong = valid; wrong.target = target == ReferenceTarget::esp32 ? ReferenceTarget::esp32c3 : ReferenceTarget::esp32;
    if (board.probe(wrong,1) != Status::unsupported || board.nominal()) return 2;
    wrong = valid; wrong.major = 0;
    if (board.probe(wrong,2) != Status::unsupported || board.nominal()) return 3;
    wrong = valid; wrong.minor = 0;
    if (board.probe(wrong,3) != Status::unsupported || board.nominal()) return 4;
    wrong = valid; wrong.flash_bytes = 8388608;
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
    return 0;
}
int main() {
    auto a = exercise(ReferenceProfile::dev01, ReferenceTarget::esp32,3,532480);
    if (a) return a;
    auto b = exercise(ReferenceProfile::dev02, ReferenceTarget::esp32c3,1,409600);
    if (b) return b;
    VirtualClock clock;
    VirtualBoard invalid(static_cast<ReferenceProfile>(255),clock);
    if (invalid.probe({ReferenceProfile::dev02,ReferenceTarget::esp32c3,1,1,4194304},1) != Status::invalid) return 17;
    std::puts("virtual board: 33 assertion groups, 512 GPIO veto cases PASS");
}
