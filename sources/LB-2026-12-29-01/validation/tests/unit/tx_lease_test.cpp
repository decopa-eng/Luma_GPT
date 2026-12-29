#include "luma/contracts/tx_lease.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
static_assert(!std::is_copy_constructible_v<TxLease<>>);
static_assert(!std::is_move_constructible_v<TxLease<>>);
int main() {
    TxLease<> a(7, 0), b(7, 1), other_epoch(8, 0), invalid(0, 0);
    if (invalid.begin_fill().status() != Status::invalid || a.phase() != TxPhase::free) return 1;
    auto first = a.begin_fill();
    if (!first.ok() || a.phase() != TxPhase::filling || a.begin_fill().status() != Status::busy) return 2;
    const auto token = *first.get();
    auto bt = b.begin_fill(); auto et = other_epoch.begin_fill();
    if (!bt.ok() || !et.ok() || a.ready(*bt.get()) != Status::conflict ||
        a.ready(*et.get()) != Status::conflict || a.submit(token) != Status::conflict) return 3;
    if (a.ready(token) != Status::ok || a.abort_fill(token) != Status::conflict ||
        a.phase() != TxPhase::ready || a.discard_ready(token) != Status::ok) return 4;
    auto second = a.begin_fill();
    if (!second.ok() || second.get()->sequence == token.sequence || a.ready(token) != Status::conflict ||
        a.complete({token, Status::ok}) != Status::conflict) return 5;
    const auto current = *second.get();
    if (a.ready(current) != Status::ok || a.submit(current) != Status::ok ||
        a.submit(current) != Status::conflict || a.discard_ready(current) != Status::conflict ||
        a.abort_fill(current) != Status::conflict || a.reclaim_after_quiescence(current) != Status::conflict) return 6;
    if (a.timeout(current) != Status::ok || a.phase() != TxPhase::quarantined ||
        a.begin_fill().status() != Status::busy) return 7;
    if (a.complete({current, Status::ok}) != Status::conflict || a.phase() != TxPhase::quarantined ||
        a.reclaim_after_quiescence(token) != Status::conflict) return 8;
    if (a.reclaim_after_quiescence(current) != Status::ok ||
        a.reclaim_after_quiescence(current) != Status::conflict) return 9;
    auto third = a.begin_fill();
    if (!third.ok() || a.ready(*third.get()) != Status::ok || a.submit(*third.get()) != Status::ok) return 10;
    if (a.complete({current, Status::ok}) != Status::conflict || a.phase() != TxPhase::in_flight) return 11;
    if (a.complete({*third.get(), Status::driver_fault}) != Status::driver_fault ||
        a.phase() != TxPhase::quarantined || a.begin_fill().status() != Status::busy) return 12;
    if (a.reclaim_after_quiescence(*third.get()) != Status::ok) return 13;
    auto fourth = a.begin_fill();
    if (!fourth.ok() || a.ready(*fourth.get()) != Status::ok || a.submit(*fourth.get()) != Status::ok ||
        a.complete({*fourth.get(), Status::ok}) != Status::ok || a.phase() != TxPhase::free ||
        a.complete({*fourth.get(), Status::ok}) != Status::conflict) return 14;
    TxLease<std::uint8_t> narrow(9, 0);
    for (unsigned i = 1; i <= 255; ++i) {
        auto r = narrow.begin_fill();
        if (!r.ok() || r.get()->sequence != i || narrow.abort_fill(*r.get()) != Status::ok) return 15;
    }
    if (narrow.begin_fill().status() != Status::resource_limit || narrow.phase() != TxPhase::free) return 16;
    std::puts("TX lease: 16 assertion groups + 255 sequence allocations PASS");
}
