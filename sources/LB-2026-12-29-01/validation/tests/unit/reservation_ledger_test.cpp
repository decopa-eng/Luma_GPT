#include "luma/resources/reservation_ledger.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using namespace luma::resources;
using luma::contracts::Status;
static_assert(!std::is_move_constructible_v<ReservationLedger<2>>);
int main() {
    ReservationLedger<2> a(1, {100, 100}), b(2, {100, 100});
    auto r = a.reserve({60, 70}, 10, 20);
    if (!r.ok() || a.used() != ResourceCredits{60, 70}) return 1;
    auto h = *r.get();
    if (b.commit(h, 11) != Status::conflict || b.used() != ResourceCredits{}) return 2;
    if (a.reserve({41, 0}, 10, 20).status() != Status::resource_limit ||
        a.reserve({0, 31}, 10, 20).status() != Status::resource_limit ||
        a.used() != ResourceCredits{60, 70}) return 3;
    if (a.release(h) != Status::conflict || a.commit(h, 20) != Status::timeout ||
        a.used() != ResourceCredits{60, 70}) return 4;
    if (a.cancel(h) != Status::ok || a.cancel(h) != Status::conflict || a.used() != ResourceCredits{}) return 5;
    auto s = a.reserve({60, 70}, 20, 30);
    if (!s.ok() || s.get()->slot != h.slot || s.get()->sequence == h.sequence ||
        a.commit(h, 21) != Status::conflict || a.cancel(h) != Status::conflict) return 6;
    auto j = *s.get();
    auto t = a.reserve({40, 30}, 20, 30);
    if (!t.ok() || a.used() != ResourceCredits{100, 100}) return 7;
    if (a.commit(j, 29) != Status::ok || a.commit(j, 29) != Status::conflict ||
        a.cancel(j) != Status::conflict || a.used() != ResourceCredits{100, 100}) return 8;
    if (a.release(j) != Status::ok || a.release(j) != Status::conflict ||
        a.cancel(*t.get()) != Status::ok || a.used() != ResourceCredits{}) return 9;
    if (a.reserve({}, 0, 1).status() != Status::invalid ||
        a.reserve({1, 0}, 10, 10).status() != Status::invalid) return 10;
    ReservationLedger<1> invalid(0, {100, 100});
    if (invalid.reserve({1, 1}, 0, 1).status() != Status::invalid) return 11;
    constexpr auto max = std::numeric_limits<std::uint32_t>::max();
    ReservationLedger<1> full(3, {max, max});
    auto f = full.reserve({max-1, 1}, 0, 1);
    if (!f.ok() || full.reserve({1, 1}, 0, 1).status() != Status::busy ||
        full.reserve({2, 1}, 0, 1).status() != Status::resource_limit ||
        full.used() != ResourceCredits{max-1, 1}) return 12;
    auto bad = *f.get(); bad.slot = 999;
    if (full.cancel(bad) != Status::conflict || full.cancel(*f.get()) != Status::ok) return 13;
    ReservationLedger<1, std::uint8_t> short_sequence(4, {1, 1});
    ReservationHandle first{};
    for (unsigned i = 1; i <= 255; ++i) {
        auto x = short_sequence.reserve({1, 1}, 0, 1);
        if (!x.ok() || x.get()->sequence != i) return 14;
        if (i == 1) first = *x.get();
        else if (short_sequence.cancel(first) != Status::conflict) return 15;
        if (short_sequence.cancel(*x.get()) != Status::ok) return 16;
    }
    if (short_sequence.reserve({1, 1}, 0, 1).status() != Status::resource_limit ||
        short_sequence.used() != ResourceCredits{}) return 17;
    std::puts("reservation ledger: 17 assertion groups, 255 sequence allocations PASS");
}
