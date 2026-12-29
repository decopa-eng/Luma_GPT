#include "luma/simulator/virtual_led.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::simulator;
static_assert(!std::is_copy_constructible_v<VirtualLed<30>>);
static_assert(!std::is_move_constructible_v<VirtualLed<30>>);
static_assert(!std::is_constructible_v<VirtualLed<30>, std::uint64_t, VirtualClock&&>);

template<std::size_t N>
bool scale() {
    VirtualClock clock;
    VirtualLed<N> led(1, clock);
    std::array<Rgb8, N> input{};
    for (std::size_t i = 0; i < N; ++i)
        input[i] = {static_cast<std::uint8_t>(i % 256), static_cast<std::uint8_t>((i + 17) % 256), 123};
    auto r = led.submit(input, 0, 1, TxFault::none);
    if (!r.ok() || led.poll(*r.get()) != Status::ok || led.recorded_size() != N) return false;
    for (std::size_t i = 0; i < N; ++i)
        if (led.recorded_pixel(i) != input[i]) return false;
    return !led.recorded_pixel(N);
}

int main() {
    VirtualClock clock;
    VirtualLed<3> led(1, clock);
    std::array<Rgb8, 3> frame{{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}};
    if (led.last_success() || led.recorded_size() || led.recorded_pixel(0)) return 1;
    if (led.submit({}, 1, 2, TxFault::none).status() != Status::invalid ||
        led.submit(frame, 1, 0, TxFault::none).status() != Status::invalid ||
        led.submit(frame, 1, 2, static_cast<TxFault>(255)).status() != Status::invalid ||
        led.phase() != TxPhase::free) return 2;
    std::array<Rgb8, 4> oversized{};
    if (led.submit(oversized, 1, 2, TxFault::none).status() != Status::invalid) return 3;
    auto a = led.submit(frame, 5, 10, TxFault::none);
    if (!a.ok() || led.phase() != TxPhase::in_flight || led.recorded_size()) return 4;
    const auto first = *a.get();
    frame[0] = {90, 91, 92};
    if (led.submit(frame, 1, 2, TxFault::none).status() != Status::busy ||
        led.poll(first) != Status::busy || led.stop_simulated_and_reclaim(first) != Status::conflict) return 5;
    clock.set_wall(9000);
    if (clock.advance(5) != Status::ok || led.poll(first) != Status::ok ||
        led.last_success() != first || led.recorded_size() != 3 ||
        led.recorded_pixel(0) != Rgb8{1, 2, 3} || led.recorded_pixel(2) != Rgb8{7, 8, 9} ||
        led.recorded_pixel(3) || led.phase() != TxPhase::free) return 6;
    auto b = led.submit(frame, 5, 5, TxFault::none);
    if (!b.ok() || led.poll(first) != Status::conflict) return 7;
    const auto second = *b.get();
    clock.set_wall(0);
    if (clock.advance(5) != Status::ok || led.poll(second) != Status::timeout ||
        led.phase() != TxPhase::quarantined || led.last_success() != first) return 8;
    if (led.poll(second) != Status::conflict || led.stop_simulated_and_reclaim(first) != Status::conflict ||
        led.submit(frame, 0, 5, TxFault::none).status() != Status::busy ||
        led.stop_simulated_and_reclaim(second) != Status::ok || led.phase() != TxPhase::free) return 9;
    auto c = led.submit(frame, 0, 10, TxFault::fail);
    if (!c.ok() || led.poll(*c.get()) != Status::driver_fault || led.phase() != TxPhase::quarantined ||
        led.last_success() != first || led.recorded_pixel(0) != Rgb8{1, 2, 3} ||
        led.stop_simulated_and_reclaim(*c.get()) != Status::ok) return 10;
    auto d = led.submit(frame, 0, 3, TxFault::drop);
    if (!d.ok() || led.poll(*d.get()) != Status::busy || clock.advance(3) != Status::ok ||
        led.poll(*d.get()) != Status::timeout || led.stop_simulated_and_reclaim(*d.get()) != Status::ok) return 11;
    auto e = led.submit(std::span<const Rgb8>(frame).first(1), 1, 5, TxFault::none);
    if (!e.ok() || led.poll(*d.get()) != Status::conflict || clock.advance(1) != Status::ok ||
        led.poll(*e.get()) != Status::ok || led.recorded_size() != 1 ||
        led.recorded_pixel(0) != frame[0] || led.recorded_pixel(1) || led.last_success() != *e.get()) return 12;
    auto late = led.submit(frame, 1, 2, TxFault::none);
    if (!late.ok() || led.poll(TxToken{2, late.get()->slot, late.get()->sequence}) != Status::conflict ||
        clock.advance(3) != Status::ok || led.poll(*late.get()) != Status::timeout ||
        led.stop_simulated_and_reclaim(*late.get()) != Status::ok) return 13;
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    if (led.submit(frame, max, 1, TxFault::none).status() != Status::resource_limit ||
        led.submit(frame, 0, max, TxFault::none).status() != Status::resource_limit ||
        led.phase() != TxPhase::free || led.last_success() != *e.get()) return 14;
    VirtualLed<3> invalid(0, clock);
    if (invalid.submit(frame, 1, 2, TxFault::none).status() != Status::invalid || invalid.last_success()) return 15;
    if (!scale<30>() || !scale<150>() || !scale<300>() || !scale<1000>()) return 16;
    std::puts("virtual LED: 15 assertion groups + 4 frame scales (1480 pixels) PASS");
}
