#include "luma/contracts/bounded_queue.hpp"
#include <cstdint>
#include <cstdio>
#include <deque>
#include <type_traits>

using namespace luma::contracts;
template<class T> concept QueuePayload = requires { typename BoundedQueue<T, 3>; };
static_assert(!QueuePayload<int*>);
static_assert(!std::is_copy_constructible_v<BoundedQueue<unsigned, 3>>);
static_assert(!std::is_move_constructible_v<BoundedQueue<unsigned, 3>>);

template<std::size_t N>
bool exercise() {
    BoundedQueue<std::uint32_t, N> q;
    std::deque<std::uint32_t> oracle;
    std::uint32_t seed = 1234567;
    for (unsigned i = 0; i < 20000; ++i) {
        seed = seed * 1664525U + 1013904223U;
        if ((seed >> 24) % 3 != 0) {
            const auto got = q.push(seed);
            if (oracle.size() == N) { if (got != Status::busy) return false; }
            else { if (got != Status::ok) return false; oracle.push_back(seed); }
        } else {
            std::uint32_t out = 0xdeadbeefU;
            const auto got = q.pop(out);
            if (oracle.empty()) { if (got != Status::busy || out != 0xdeadbeefU) return false; }
            else { if (got != Status::ok || out != oracle.front()) return false; oracle.pop_front(); }
        }
        if (q.size() != oracle.size()) return false;
    }
    while (!oracle.empty()) {
        std::uint32_t out{};
        if (q.pop(out) != Status::ok || out != oracle.front()) return false;
        oracle.pop_front();
    }
    std::uint32_t out = 7;
    return q.size() == 0 && q.pop(out) == Status::busy && out == 7;
}
int main() {
    if (!exercise<1>() || !exercise<3>() || !exercise<16>()) return 1;
    std::puts("bounded queue: 60000 deterministic operations + drain PASS");
}
