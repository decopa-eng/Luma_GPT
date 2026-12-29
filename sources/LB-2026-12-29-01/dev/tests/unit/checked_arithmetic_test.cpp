#include "luma/contracts/checked_arithmetic.hpp"
#include <cstdint>
#include <cstdio>
#include <limits>

using namespace luma::contracts;
static_assert(__cplusplus == 202002L);
#if defined(__EXCEPTIONS) || defined(__GXX_RTTI) || defined(__cpp_exceptions) || defined(__cpp_rtti)
#error Exceptions and RTTI must be disabled
#endif
static_assert(!UnsignedInteger<bool> && !UnsignedInteger<int>);
static_assert([] { unsigned v = 0; return checked_add(1U, 2U, v) && v == 3; }());

int main() {
    unsigned count = 0;
    // Exhaustive 8-bit oracle using widened arithmetic, including unchanged output.
    for (unsigned a = 0; a <= 255; ++a) {
        for (unsigned b = 0; b <= 255; ++b) {
            const auto x = static_cast<std::uint8_t>(a);
            const auto y = static_cast<std::uint8_t>(b);
            std::uint8_t out = 173;
            const bool add = checked_add(x, y, out);
            if (add != (a+b <= 255) || out != (add ? a+b : 173)) return 1;
            ++count;
            out = 173;
            const bool mul = checked_mul(x, y, out);
            if (mul != (a*b <= 255) || out != (mul ? a*b : 173)) return 2;
            ++count;
            out = 173;
            const unsigned aligned = b == 0 ? 256 : ((a+b-1)/b)*b;
            const bool align = checked_align_up(x, y, out);
            if (align != (aligned <= 255) || out != (align ? aligned : 173)) return 3;
            ++count;
        }
    }
    using U = std::uint64_t;
    constexpr U max = std::numeric_limits<U>::max();
    U out = 9;
    if (checked_add(max, U{1}, out) || out != 9) return 4;
    if (checked_mul(max, U{2}, out) || out != 9) return 5;
    if (checked_align_up(max, U{2}, out) || out != 9) return 6;
    if (!checked_mul(max, U{1}, out) || out != max) return 7;
    if (!checked_add(out, U{0}, out) || out != max) return 8;
    if (!checked_align_up(max, U{1}, out) || out != max) return 9;
    std::printf("checked arithmetic: %u exhaustive cases + 6 uint64 boundary cases PASS\n", count);
    return 0;
}
