#include "luma/simulator/virtual_network.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>
#include <limits>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::simulator;
using luma::control::LightIntentOwner;
using Net = VirtualNetwork<2, 4>;
static_assert(!std::is_move_constructible_v<Net>);
static_assert(!std::is_constructible_v<Net, VirtualClock&&>);

int main() {
    VirtualClock clock;
    Net net(clock);
    Net::Delivery out{};
    std::array<std::uint8_t, 1> a{10}, b{20};
    if (net.ready() || net.connect(0) != Status::invalid || net.poll(out) != Status::conflict ||
        net.enqueue(1, a, false, false, 0, 10) != Status::conflict) return 1;
    if (net.connect(1) != Status::ok || net.connect(2) != Status::busy ||
        net.signal(2, LinkSignal::subscription) != Status::conflict ||
        net.signal(1, static_cast<LinkSignal>(255)) != Status::invalid) return 2;
    if (net.signal(1, LinkSignal::subscription) != Status::ok || net.ready() ||
        net.signal(1, LinkSignal::discovery_ack) != Status::ok || net.ready() ||
        net.enqueue(1, a, false, false, 0, 10) != Status::conflict ||
        net.signal(1, LinkSignal::state_ack) != Status::ok || !net.ready()) return 3;
    if (net.enqueue(1, a, true, false, 0, 10) != Status::invalid || net.size()) return 4;
    std::array<std::uint8_t, 5> oversized{};
    if (net.enqueue(1, oversized, false, false, 0, 10) != Status::invalid ||
        net.enqueue(1, {}, false, false, 0, 10) != Status::invalid ||
        net.enqueue(1, a, false, false, 0, 0) != Status::invalid ||
        net.enqueue(1, a, false, false, 0, 10, static_cast<DeliveryFault>(255)) != Status::invalid || net.size()) return 5;
    if (net.enqueue(1, a, false, false, 5, 10) != Status::ok ||
        net.enqueue(1, b, false, true, 0, 10) != Status::ok ||
        net.enqueue(1, b, false, false, 0, 10) != Status::busy || net.size() != 2) return 6;
    a[0] = 99;
    if (net.poll(out) != Status::busy || out.size != 0 || clock.advance(5) != Status::ok ||
        net.poll(out) != Status::ok || out.bytes[0] != 10 || out.duplicate || !net.eligible(out)) return 7;
    if (net.poll(out) != Status::ok || out.bytes[0] != 20 || !out.duplicate || net.size() ||
        net.poll(out) != Status::busy || out.bytes[0] != 20) return 8;
    auto saved = out;
    if (net.enqueue(1, a, false, false, 5, 5) != Status::ok || clock.advance(5) != Status::ok ||
        net.poll(out) != Status::timeout || net.eligible(saved) || out.bytes[0] != 20 || net.size()) return 9;
    if (net.enqueue(1, a, false, false, 0, 5, DeliveryFault::drop) != Status::ok ||
        net.poll(out) != Status::driver_fault || out.bytes[0] != 20 || net.size()) return 10;
    if (net.enqueue(1, a, false, false, 0, 100) != Status::ok || net.poll(out) != Status::ok ||
        net.enqueue(1, b, false, false, 0, 100) != Status::ok) return 11;
    saved = out;
    net.disconnect();
    if (net.ready() || net.size() || net.eligible(saved) || net.connect(1) != Status::invalid ||
        net.connect(2) != Status::ok || net.signal(1, LinkSignal::state_ack) != Status::conflict || net.eligible(saved)) return 12;
    if (net.signal(2, LinkSignal::subscription) != Status::ok || net.signal(2, LinkSignal::discovery_ack) != Status::ok ||
        net.signal(2, LinkSignal::state_ack) != Status::ok || net.poll(out) != Status::busy ||
        net.enqueue(1, a, false, false, 0, 10) != Status::conflict || net.eligible(saved)) return 13;
    constexpr auto max = std::numeric_limits<std::uint64_t>::max();
    if (net.enqueue(2, a, false, false, max, 10) != Status::resource_limit ||
        net.enqueue(2, a, false, false, 0, max) != Status::resource_limit || net.size()) return 14;
    // Test harness, not an authorized gateway: apply absolute synthetic values.
    // A/B/A replay may be indistinguishable from a legitimate new A.
    // OFF fence must independently veto old work.
    LightIntentOwner owner(7, 128, {1,2,3});
    const auto stamp = owner.snapshot().stamp;
    const CommandExpectation expected{stamp.epoch, stamp.off_fence, std::nullopt};
    a[0] = 10;
    for (unsigned i = 0; i < 3; ++i) {
        if (net.enqueue(2, i == 1 ? b : a, false, i == 2, 0, 10) != Status::ok ||
            net.poll(out) != Status::ok || !net.eligible(out) ||
            owner.apply({{}, out.bytes[0], {}}, expected) != Status::ok) return 15;
    }
    if (owner.snapshot().preferred_brightness != 10 || owner.snapshot().requested_on) return 16;
    if (net.enqueue(2, a, false, true, 0, 10) != Status::ok || owner.protect_off() != Status::ok ||
        net.poll(out) != Status::ok || !net.eligible(out) ||
        owner.apply({PowerIntent::on, {}, {}}, expected) != Status::conflict || owner.snapshot().requested_on) return 17;
    // Flood: fixed capacity, no overwrite, repeated ring wrap; no real timing claim.
    for (unsigned i = 0; i < 10000; ++i) {
        a[0] = static_cast<std::uint8_t>(i % 256);
        if (net.enqueue(2, a, false, false, 0, 10) != Status::ok ||
            net.enqueue(2, b, false, false, 0, 10) != Status::ok ||
            net.enqueue(2, a, false, false, 0, 10) != Status::busy ||
            net.poll(out) != Status::ok || out.bytes[0] != a[0] ||
            net.poll(out) != Status::ok || out.bytes[0] != b[0] || net.size()) return 18;
    }
    std::puts("virtual network: 17 assertion groups + 10000 flood cycles PASS");
}
