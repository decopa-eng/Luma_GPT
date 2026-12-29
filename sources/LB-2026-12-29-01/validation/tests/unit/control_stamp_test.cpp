#include "luma/contracts/control_stamp.hpp"
#include <cstdio>
#include <limits>

using namespace luma::contracts;
static_assert(check_expectation({1, 0, 0}, {1, 0, 0}) == Status::ok);
static_assert(check_expectation({1, 0, 1}, {1, 0, std::nullopt}) == Status::conflict);
int main() {
    unsigned cases = 0;
    // Exhaust all small epoch/revision/fence combinations, with/without revision.
    for (std::uint64_t e = 0; e < 3; ++e)
        for (std::uint64_t r = 0; r < 3; ++r)
            for (std::uint64_t f = 0; f < 3; ++f)
                for (std::uint64_t ee = 0; ee < 3; ++ee)
                    for (std::uint64_t ef = 0; ef < 3; ++ef)
                        for (unsigned er = 0; er < 4; ++er) {
                            const bool has_rev = er != 3;
                            const Status want = (e == 0 || ee == 0) ? Status::invalid :
                                (e == ee && f == ef && (!has_rev || r == er)) ? Status::ok : Status::conflict;
                            const auto got = has_rev ? check_expectation({e, r, f}, {ee, ef, er}) :
                                check_expectation({e, r, f}, {ee, ef, std::nullopt});
                            if (got != want) return 1;
                            ++cases;
                        }
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    if (check_expectation({max, max, max}, {max, max, max}) != Status::ok) return 2;
    if (check_expectation({max, max, max}, {max, max - 1, std::nullopt}) != Status::conflict) return 3;
    if (check_expectation({max, max, max}, {max - 1, max, max}) != Status::conflict) return 4;
    if (check_expectation({max, max, max}, {max, max, max - 1}) != Status::conflict) return 5;
    std::printf("control stamp: %u exhaustive cases + 4 uint64 boundary cases PASS\n", cases);
    return 0;
}
