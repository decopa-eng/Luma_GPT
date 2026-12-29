#include "luma/render/frame_slot.hpp"
#include "luma/control/light_scene_owner.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::control;
using namespace luma::render;
static_assert(!std::is_move_constructible_v<FrameSlot<3>>);
int main() {
    LightIntentOwner intent(1, 100, {1,2,3});
    LightSceneOwner scene(intent);
    FrameSlot<3> slot(1, 0);
    auto expected = [&] { const auto s = intent.snapshot().stamp; return CommandExpectation{s.epoch,s.off_fence,s.revision}; };
    auto live = [&]() -> std::optional<FrameSceneKey> {
        auto s = scene.eligible_lit_scene();
        if (!s) return std::nullopt;
        return FrameSceneKey{s->request_stamp,s->applied_revision};
    };
    auto commit = [&](std::uint8_t brightness) {
        auto p = PreparedLightScene::prepare(intent.snapshot(), brightness);
        return p.ok() ? scene.commit_at_boundary(*p.get()) : p.status();
    };
    std::array<Rgb8,3> input{{{1,2,3},{4,5,6},{7,8,9}}}, out{};
    if (live() || slot.last_outcome() || intent.apply({PowerIntent::on,{},{}},expected()) != Status::ok ||
        commit(80) != Status::ok || !live() || live()->applied_revision != 1) return 1;
    const auto first = *live();
    if (commit(80) != Status::ok || live() != first || commit(70) != Status::ok ||
        live()->applied_revision != 2 || live()->request.revision != first.request.revision) return 2;
    auto altered = *live(); altered.request.off_fence++;
    if (altered == *live()) return 18;
    auto a = slot.prepare(first,input);
    if (!a.ok() || slot.copy_ready(*a.get(),live(),out) != Status::conflict ||
        slot.submit(*a.get(),live()) != Status::conflict || slot.discard_ready(*a.get()) != Status::ok) return 3;
    auto b = slot.prepare(*live(),input);
    if (!b.ok() || slot.prepare(*live(),input).status() != Status::busy) return 4;
    auto token = *b.get(); const auto original = input; input[0] = {90,90,90};
    if (slot.copy_ready(token,live(),out) != Status::ok || out != original ||
        slot.copy_ready(token,live(),std::span<Rgb8>(out).first(1)) != Status::invalid ||
        slot.submit(token,live()) != Status::ok || slot.discard_ready(token) != Status::conflict) return 5;
    if (slot.complete({*a.get(),Status::ok}) != Status::conflict || slot.last_outcome() || slot.completed_for(live())) return 6;
    if (slot.complete({token,Status::ok}) != Status::ok || !slot.completed_for(live()) ||
        slot.completed_for(live())->token != token || slot.complete({token,Status::ok}) != Status::conflict) return 7;
    auto c = slot.prepare(*live(),input);
    if (!c.ok() || slot.submit(*c.get(),live()) != Status::ok || slot.completed_for(live())) return 8;
    if (intent.protect_off() != Status::ok || live() || slot.completed_for(live()) ||
        slot.complete({*c.get(),Status::ok}) != Status::ok || !slot.last_outcome() || slot.completed_for(live())) return 9;
    if (intent.clear_protection_after_local_recovery() != Status::ok || intent.apply({PowerIntent::on,{},{}},expected()) != Status::ok ||
        live() || commit(60) != Status::ok || slot.completed_for(live())) return 10;
    auto d = slot.prepare(*live(),input);
    if (!d.ok() || slot.submit(*d.get(),live()) != Status::ok || slot.timeout(*d.get()) != Status::ok ||
        slot.phase() != TxPhase::quarantined || slot.last_outcome()->status != Status::timeout ||
        slot.complete({*d.get(),Status::ok}) != Status::conflict || slot.prepare(*live(),input).status() != Status::busy ||
        slot.reclaim_after_quiescence(token) != Status::conflict || slot.reclaim_after_quiescence(*d.get()) != Status::ok || slot.completed_for(live())) return 11;
    auto e = slot.prepare(*live(),input);
    if (!e.ok() || slot.submit(*e.get(),live()) != Status::ok || slot.complete({*e.get(),Status::driver_fault}) != Status::driver_fault ||
        slot.last_outcome()->status != Status::driver_fault || slot.completed_for(live()) || slot.reclaim_after_quiescence(*e.get()) != Status::ok) return 12;
    auto foreign = *live(); foreign.request.epoch = 2;
    if (slot.prepare(foreign,input).status() != Status::invalid || slot.prepare(*live(),{}).status() != Status::invalid) return 13;
    auto f = slot.prepare(*live(),input);
    if (!f.ok() || intent.protect_off() != Status::ok || slot.submit(*f.get(),live()) != Status::conflict ||
        slot.copy_ready(*f.get(),live(),out) != Status::conflict || slot.discard_ready(*f.get()) != Status::ok) return 14;
    LightIntentOwner<std::uint8_t> narrow(2,100,{1,2,3}); LightSceneOwner small(narrow);
    const auto s = narrow.snapshot().stamp;
    if (narrow.apply({PowerIntent::on,{},{}},{s.epoch,s.off_fence,s.revision}) != Status::ok) return 15;
    for (unsigned i=1;i<=255;++i) {
        auto p = PreparedLightScene::prepare(narrow.snapshot(),static_cast<std::uint8_t>(i%2+1));
        if (!p.ok() || small.commit_at_boundary(*p.get()) != Status::ok || small.last_committed()->applied_revision != i) return 16;
    }
    auto p = PreparedLightScene::prepare(narrow.snapshot(),3);
    if (!p.ok() || small.commit_at_boundary(*p.get()) != Status::resource_limit || small.eligible_lit_scene() ||
        small.last_committed()->applied_revision != 255 || small.commit_at_boundary(*p.get()) != Status::driver_fault) return 17;
    std::puts("frame slot: 18 assertion groups + 255 applied revisions PASS");
}
