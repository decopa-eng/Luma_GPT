#include "luma/resources/fixed_byte_pool.hpp"
#include "luma/simulator/allocation_fault.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::resources;
using luma::simulator::AllocationFault;
using Pool = FixedBytePool<2, 5, 4>;
static_assert(Pool::block_bytes == 8 && Pool::block_alignment == 4);
static_assert(!std::is_move_constructible_v<Pool>);
int main() {
    Pool p(1, {16, 10}), other(2, {16, 10});
    std::array<std::uint8_t, 3> input{1,2,3}, out{9,9,9};
    auto a = p.prepare(input, 4, 0, 10);
    if (!a.ok() || p.used() != ResourceCredits{8,4}) return 1;
    auto h = *a.get();
    input[0] = 7;
    if (p.copy_out(h, out) != Status::conflict || out[0] != 9 || p.release(h) != Status::conflict) return 2;
    if (p.commit(h, 10) != Status::timeout || p.used() != ResourceCredits{8,4}) return 3;
    if (p.cancel(h) != Status::ok || p.cancel(h) != Status::conflict || p.used() != ResourceCredits{}) return 4;
    auto b = p.prepare(input, 4, 10, 20);
    if (!b.ok() || b.get()->slot != h.slot || b.get()->sequence == h.sequence || p.commit(h, 11) != Status::conflict) return 5;
    auto j = *b.get();
    auto foreign = other.prepare(input, 4, 10, 20);
    if (!foreign.ok() || other.commit(j, 11) != Status::conflict || other.cancel(*foreign.get()) != Status::ok) return 6;
    const auto copied = input;
    input[0] = 42;
    if (p.commit(j, 11) != Status::ok || p.copy_out(j, out) != Status::ok || out != copied || p.cancel(j) != Status::conflict) return 7;
    if (p.copy_out(h, out) != Status::conflict || out != copied) return 24;
    input = copied;
    std::array<std::uint8_t, 2> small{9,9};
    if (p.copy_out(j, small) != Status::invalid || small != std::array<std::uint8_t, 2>{9,9}) return 8;
    if (p.prepare(input, 7, 11, 20).status() != Status::resource_limit || p.used() != ResourceCredits{8,4}) return 9;
    auto c = p.prepare(input, 6, 11, 20);
    if (!c.ok() || p.prepare(input, 0, 11, 20).status() != Status::resource_limit || p.used() != ResourceCredits{16,10}) return 10;
    if (p.cancel(*c.get()) != Status::ok || p.release(j) != Status::ok || p.release(j) != Status::conflict || p.used() != ResourceCredits{}) return 11;
    Pool roomy(3, {100,100});
    auto r1 = roomy.prepare(input, 1, 0, 1); auto r2 = roomy.prepare(input, 1, 0, 1);
    if (!r1.ok() || !r2.ok() || roomy.prepare(input, 1, 0, 1).status() != Status::busy || roomy.used() != ResourceCredits{16,2}) return 12;
    std::array<std::uint8_t, 6> big{};
    if (p.prepare(big, 0, 0, 1).status() != Status::invalid || p.prepare({}, 0, 0, 1).status() != Status::invalid || p.used() != ResourceCredits{}) return 13;
    FixedBytePool<1, 5, 4, std::uint8_t> narrow(4, {8,1});
    ReservationHandle first{};
    for (unsigned i = 1; i <= 255; ++i) {
        auto r = narrow.prepare(input, 1, 0, 1);
        if (!r.ok() || r.get()->sequence != i) return 14;
        if (i == 1) first = *r.get();
        else if (narrow.cancel(first) != Status::conflict) return 15;
        if (narrow.cancel(*r.get()) != Status::ok) return 16;
    }
    if (narrow.prepare(input, 1, 0, 1).status() != Status::resource_limit || narrow.used() != ResourceCredits{}) return 17;
    // Inject a preparation failure after reserving the replacement; rollback
    // the new slot explicitly and preserve the old committed bytes/credits.
    for (unsigned nth = 0; nth <= 8; ++nth) {
        Pool pool(10 + nth, {16,10});
        AllocationFault fault(nth);
        auto old = pool.prepare(input, 4, 0, 10);
        if (!old.ok() || pool.commit(*old.get(), 1) != Status::ok) return 18;
        unsigned failures = 0;
        for (unsigned attempt = 1; attempt <= 8; ++attempt) {
            auto candidate = pool.prepare(out, 5, 1, 10);
            if (!candidate.ok() || pool.used() != ResourceCredits{16,9}) return 19;
            const auto status = fault.checkpoint();
            if (status == Status::resource_limit) {
                if (attempt != nth || pool.cancel(*candidate.get()) != Status::ok) return 20;
                ++failures;
            } else if (status != Status::ok || pool.commit(*candidate.get(), 2) != Status::ok || pool.release(*candidate.get()) != Status::ok) return 21;
            if (pool.used() != ResourceCredits{8,4} || pool.copy_out(*old.get(), out) != Status::ok || out != input) return 22;
        }
        if (failures != (nth == 0 ? 0U : 1U) || pool.release(*old.get()) != Status::ok || pool.used() != ResourceCredits{}) return 23;
    }
    std::puts("fixed byte pool: 24 assertion groups, 255 sequences, 72 fault checkpoints PASS");
}
