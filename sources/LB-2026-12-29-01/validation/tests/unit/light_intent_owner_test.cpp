#include "luma/control/light_intent_owner.hpp"
#include "luma/contracts/bounded_queue.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::control;
static_assert(!std::is_copy_constructible_v<LightIntentOwner<>>);
static_assert(!std::is_move_constructible_v<LightIntentOwner<>>);

CommandExpectation expectation(LightIntentSnapshot s, bool native = false) {
    CommandExpectation e{s.stamp.epoch, s.stamp.off_fence, std::nullopt};
    if (native) e.revision = s.stamp.revision;
    return e;
}
bool same(LightIntentSnapshot a, LightIntentSnapshot b) {
    return a.stamp.epoch == b.stamp.epoch && a.stamp.revision == b.stamp.revision &&
        a.stamp.off_fence == b.stamp.off_fence && a.requested_on == b.requested_on &&
        a.preferred_brightness == b.preferred_brightness && a.color == b.color &&
        a.protection_latched == b.protection_latched && a.terminal_fault == b.terminal_fault;
}
int main() {
    constexpr LightPatch on{PowerIntent::on, {}, {}}, off{PowerIntent::off, {}, {}};
    LightIntentOwner<> owner(42, 128, {255,255,255});
    auto start = owner.snapshot();
    if (start.requested_on || start.protection_latched || start.terminal_fault) return 1;
    if (owner.apply({{}, 80, Rgb8{1,2,3}}, expectation(start)) != Status::ok ||
        owner.snapshot().requested_on || owner.snapshot().preferred_brightness != 80 ||
        owner.snapshot().color != Rgb8{1,2,3}) return 2;
    auto staged = owner.snapshot();
    if (owner.apply(on, expectation(start, true)) != Status::conflict || !same(staged, owner.snapshot())) return 3;
    if (owner.apply(on, expectation(staged)) != Status::ok || !owner.snapshot().requested_on) return 4;
    auto active = owner.snapshot();
    if (owner.apply(on, expectation(active)) != Status::ok || !same(active, owner.snapshot())) return 5;
    if (owner.apply({PowerIntent::on, 0, {}}, expectation(active)) != Status::ok ||
        owner.snapshot().requested_on || owner.snapshot().preferred_brightness != 80 ||
        owner.snapshot().stamp.off_fence != active.stamp.off_fence + 1) return 6;
    auto stopped = owner.snapshot();
    if (owner.apply(on, expectation(active)) != Status::conflict || !same(stopped, owner.snapshot())) return 7;
    if (owner.apply({static_cast<PowerIntent>(255), 20, {}}, expectation(stopped)) != Status::invalid ||
        owner.apply({}, expectation(stopped)) != Status::invalid || !same(stopped, owner.snapshot())) return 8;
    if (owner.apply(on, {41, stopped.stamp.off_fence, {}}) != Status::conflict ||
        !same(stopped, owner.snapshot())) return 9;
    if (owner.apply(on, expectation(stopped)) != Status::ok) return 10;
    BoundedQueue<unsigned, 1> normal;
    if (normal.push(1) != Status::ok || normal.push(2) != Status::busy) return 11;
    auto before_protect = owner.snapshot();
    if (owner.protect_off() != Status::ok || owner.snapshot().requested_on ||
        !owner.snapshot().protection_latched || normal.size() != 1) return 12;
    auto latched = owner.snapshot();
    if (owner.apply(on, expectation(latched)) != Status::conflict ||
        owner.apply(on, expectation(before_protect)) != Status::conflict || !same(latched, owner.snapshot())) return 13;
    if (owner.apply({{}, 12, {}}, expectation(latched)) != Status::ok || owner.snapshot().requested_on) return 14;
    auto while_latched = owner.snapshot();
    if (owner.clear_protection_after_local_recovery() != Status::ok || owner.snapshot().requested_on ||
        owner.snapshot().protection_latched || owner.apply(on, expectation(while_latched)) != Status::conflict) return 15;
    auto recovered = owner.snapshot();
    if (owner.clear_protection_after_local_recovery() != Status::ok || !same(recovered, owner.snapshot())) return 16;
    if (owner.apply(on, expectation(recovered)) != Status::ok || !owner.snapshot().requested_on ||
        owner.snapshot().preferred_brightness != 12) return 17;
    LightIntentOwner<> invalid(0, 128, {}), zero(1, 0, {});
    if (!invalid.snapshot().terminal_fault || !zero.snapshot().terminal_fault ||
        invalid.apply(on, expectation(invalid.snapshot())) != Status::driver_fault ||
        zero.clear_protection_after_local_recovery() != Status::driver_fault) return 18;
    LightIntentOwner<std::uint8_t> fence(1, 128, {});
    for (unsigned i=0; i<254; ++i)
        if (fence.apply(off, expectation(fence.snapshot())) != Status::ok) return 19;
    if (fence.snapshot().stamp.off_fence != 254 || fence.snapshot().stamp.revision != 0 ||
        fence.apply(on, expectation(fence.snapshot())) != Status::ok) return 20;
    if (fence.protect_off() != Status::resource_limit || fence.snapshot().requested_on ||
        !fence.snapshot().terminal_fault || !fence.snapshot().protection_latched ||
        fence.snapshot().stamp.off_fence != 255 || fence.snapshot().stamp.revision != 255) return 21;
    if (fence.clear_protection_after_local_recovery() != Status::driver_fault ||
        fence.apply(on, expectation(fence.snapshot())) != Status::driver_fault) return 22;
    LightIntentOwner<std::uint8_t> rev(2, 128, {});
    for (unsigned i=0; i<254; ++i) {
        const LightPatch p{{}, static_cast<std::uint8_t>(i%2+1), {}};
        if (rev.apply(p, expectation(rev.snapshot())) != Status::ok) return 23;
    }
    if (rev.snapshot().stamp.revision != 254 || rev.apply(on, expectation(rev.snapshot())) != Status::resource_limit ||
        rev.snapshot().requested_on || !rev.snapshot().terminal_fault || rev.snapshot().stamp.revision != 255 ||
        rev.snapshot().stamp.off_fence != 255 || rev.snapshot().preferred_brightness != 2) return 24;
    unsigned patch_cases = 0;
    for (unsigned n = 0; n < 256; ++n) {
        const LightPatch p{static_cast<PowerIntent>(n), 20, Rgb8{2,3,4}};
        LightIntentOwner<> probe(3, 128, {});
        const auto initial = probe.snapshot();
        const auto got = probe.apply(p, expectation(initial));
        if (n > 1) {
            if (got != Status::invalid || !same(initial, probe.snapshot())) return 25;
        } else if (got != Status::ok || probe.snapshot().requested_on != (n == 1) ||
                   probe.snapshot().preferred_brightness != 20 || probe.snapshot().color != Rgb8{2,3,4}) return 26;
        ++patch_cases;
    }
    if (patch_cases != 256) return 27;
    std::puts("light intent owner: 27 assertion groups + 508 counter advances + 256 power enum cases PASS");
}
