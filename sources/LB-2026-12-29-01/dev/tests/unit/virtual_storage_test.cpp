#include "luma/simulator/virtual_storage.hpp"
#include <cstdio>
#include <limits>

using namespace luma::contracts;
using namespace luma::simulator;
using Store = VirtualStorage<32>;
using Record = Store::Record;
constexpr std::array<std::uint8_t, 9> check{{49,50,51,52,53,54,55,56,57}};
static_assert(storage_crc32(check) == 0xcbf43926U);

int main() {
    Store::Medium base{};
    constexpr std::array<std::uint8_t, 3> old{{1,2,3}}, next{{4,5,6}};
    if (Store::recover(base, 1).status() != Status::driver_fault) return 1;
    if (Record::encode(base[0], 7, 1, old) != Status::ok) return 2;
    base[0][Record::marker_offset] = Record::committed;
    if (Record::encode(base[1], 6, 1, next) != Status::ok) return 3;
    base[1][Record::marker_offset] = Record::committed;
    auto marker_probe = base;
    if (Store::save(marker_probe, 1, next, 1) != Status::timeout ||
        marker_probe[1][Record::marker_offset] != 0) return 18;
    // Every possible byte-write cut, including before the first write and
    // after full completion; restart recovery from persisted bytes only.
    for (std::size_t cut = 0; cut <= Store::write_count; ++cut) {
        auto medium = base;
        const auto status = Store::save(medium, 1, next, cut);
        const bool complete = cut == Store::write_count;
        if (status != (complete ? Status::ok : Status::timeout) || medium[0] != base[0]) return 4;
        auto r = Store::recover(medium, 1);
        if (!r.ok() || r.get()->metadata.generation != (complete ? 8U : 7U) ||
            r.get()->slot != (complete ? 1U : 0U) || r.get()->metadata.length != 3) return 5;
        const auto& want = complete ? next : old;
        for (std::size_t i = 0; i < want.size(); ++i)
            if (medium[r.get()->slot][Record::payload_offset + i] != want[i]) return 6;
        // A subsequent retry after a torn write is deterministic.
        if (!complete && Store::save(medium, 1, next, Store::write_count) != Status::ok) return 7;
        auto again = Store::recover(medium, 1);
        if (!again.ok() || again.get()->metadata.generation != 8) return 8;
    }
    auto corrupted = base;
    if (Store::save(corrupted, 1, next, Store::write_count, true) != Status::driver_fault ||
        corrupted[0] != base[0] || corrupted[1][Record::marker_offset] != 0) return 9;
    auto preserved = Store::recover(corrupted, 1);
    if (!preserved.ok() || preserved.get()->metadata.generation != 7) return 10;
    // All single-bit changes in the CRC-protected envelope must fail inspection.
    for (std::size_t i = 0; i < Record::marker_offset; ++i)
        for (unsigned bit = 0; bit < 8; ++bit) {
            auto broken = base[0];
            broken[i] ^= static_cast<std::uint8_t>(1U << bit);
            if (Record::inspect(broken, true).ok()) return 11;
        }
    auto damaged = base; damaged[0][Record::payload_offset] ^= 1U;
    if (Store::recover(damaged, 1).status() != Status::driver_fault) return 12;
    auto conflict = base; conflict[1] = conflict[0];
    if (Store::recover(conflict, 1).status() != Status::conflict) return 13;
    if (Store::recover(base, 2).status() != Status::unsupported) return 14;
    auto invalid = base; std::array<std::uint8_t, 33> big{};
    if (Store::save(invalid, 1, big, Store::write_count) != Status::invalid || invalid != base) return 15;
    auto exhausted = base;
    if (Record::encode(exhausted[0], std::numeric_limits<std::uint64_t>::max(), 1, old) != Status::ok) return 16;
    exhausted[0][Record::marker_offset] = Record::committed;
    const auto before = exhausted;
    if (Store::save(exhausted, 1, next, Store::write_count) != Status::resource_limit || exhausted != before) return 17;
    std::printf("virtual storage: %zu byte-cut boundaries, %zu single-bit corruptions PASS\n", Store::write_count+1, Record::marker_offset*8);
}
