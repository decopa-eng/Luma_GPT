#include "luma/simulator/virtual_clock.hpp"
#include "luma/resources/reservation_ledger.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using luma::contracts::Status;
using luma::simulator::VirtualClock;
using luma::resources::ReservationLedger;
using luma::resources::ResourceCredits;
static_assert(!std::is_copy_constructible_v<VirtualClock>);
static_assert(!std::is_move_constructible_v<VirtualClock>);
int main() {
    VirtualClock c;
    if (c.monotonic_us() != 0 || c.wall_us()) return 1;
    if (c.advance(10) != Status::ok || c.monotonic_us() != 10 || c.wall_us()) return 2;
    c.set_wall(1000);
    if (c.advance(7) != Status::ok || c.monotonic_us() != 17 || c.wall_us() != 1007) return 3;
    c.set_wall(5);
    if (c.monotonic_us() != 17 || c.wall_us() != 5) return 4;
    c.set_wall(std::nullopt);
    if (c.advance(3) != Status::ok || c.monotonic_us() != 20 || c.wall_us()) return 5;
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    c.set_wall(max);
    if (c.advance(1) != Status::resource_limit || c.monotonic_us() != 20 || c.wall_us() != max) return 6;
    c.set_wall(0);
    if (c.advance(max - 20) != Status::ok || c.monotonic_us() != max || c.wall_us() != max - 20) return 7;
    if (c.advance(1) != Status::resource_limit || c.monotonic_us() != max || c.wall_us() != max - 20) return 8;
    if (c.advance(0) != Status::ok || c.monotonic_us() != max) return 9;
    VirtualClock t;
    ReservationLedger<2> ledger(10, {100, 100});
    auto r = ledger.reserve({10, 10}, t.monotonic_us(), 10);
    if (!r.ok()) return 10;
    t.set_wall(max - 100);
    if (t.advance(9) != Status::ok) return 11;
    t.set_wall(0); // A backward wall adjustment must not extend the deadline.
    if (t.advance(1) != Status::ok || ledger.commit(*r.get(), t.monotonic_us()) != Status::timeout ||
        ledger.used() != ResourceCredits{10, 10}) return 12;
    if (ledger.cancel(*r.get()) != Status::ok || ledger.used() != ResourceCredits{}) return 13;
    auto s = ledger.reserve({20, 30}, t.monotonic_us(), 20);
    if (!s.ok() || t.advance(9) != Status::ok || ledger.commit(*s.get(), t.monotonic_us()) != Status::ok) return 14;
    t.set_wall(std::nullopt);
    if (t.advance(100) != Status::ok || ledger.used() != ResourceCredits{20, 30} ||
        ledger.release(*s.get()) != Status::ok || ledger.used() != ResourceCredits{}) return 15;
    std::puts("virtual clock: 15 assertion groups including reservation integration PASS");
}
