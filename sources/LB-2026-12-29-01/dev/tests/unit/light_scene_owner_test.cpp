#include "luma/control/light_scene_owner.hpp"
#include <cstdio>
#include <type_traits>

using namespace luma::contracts;
using namespace luma::control;
static_assert(!std::is_copy_constructible_v<LightSceneOwner<>>);
static_assert(!std::is_move_constructible_v<LightSceneOwner<>>);

int main() {
    LightIntentOwner intent(1, 100, {1, 2, 3});
    LightSceneOwner scene(intent);
    auto expected = [&] { const auto s = intent.snapshot().stamp; return CommandExpectation{s.epoch, s.off_fence, s.revision}; };
    auto off = intent.snapshot();
    unsigned combinations = 0;
    for (unsigned on = 0; on < 2; ++on) {
        for (unsigned preferred = 1; preferred < 256; ++preferred) {
            for (unsigned effective = 0; effective < 256; ++effective) {
                auto sample = off;
                sample.requested_on = on != 0;
                sample.preferred_brightness = static_cast<std::uint8_t>(preferred);
                auto result = PreparedLightScene::prepare(sample, static_cast<std::uint8_t>(effective));
                const bool valid = effective <= preferred && (on != 0 || effective == 0);
                if (result.ok() != valid || result.status() != (valid ? Status::ok : Status::invalid)) return 1;
                ++combinations;
            }
        }
    }
    if (scene.last_committed() || scene.eligible_lit_scene()) return 2;
    auto black = PreparedLightScene::prepare(off, 0);
    if (!black.ok() || scene.commit_at_boundary(*black.get()) != Status::ok ||
        !scene.last_committed() || scene.eligible_lit_scene()) return 3;
    if (intent.apply({PowerIntent::on, {}, {}}, expected()) != Status::ok) return 4;
    auto on = intent.snapshot();
    auto lit = PreparedLightScene::prepare(on, 80);
    if (!lit.ok() || scene.commit_at_boundary(*lit.get()) != Status::ok ||
        !scene.eligible_lit_scene() || scene.last_committed()->effective_brightness != 80) return 5;
    auto tampered = on; tampered.color = {4, 5, 6};
    auto fake = PreparedLightScene::prepare(tampered, 80);
    if (!fake.ok() || scene.commit_at_boundary(*fake.get()) != Status::conflict) return 6;
    if (intent.apply({{}, 90, Rgb8{7, 8, 9}}, expected()) != Status::ok) return 7;
    auto changed = intent.snapshot();
    if (scene.commit_at_boundary(*lit.get()) != Status::conflict ||
        !scene.eligible_lit_scene() || scene.last_committed()->color != Rgb8{1, 2, 3}) return 8;
    auto next = PreparedLightScene::prepare(changed, 90);
    if (!next.ok() || scene.commit_at_boundary(*next.get()) != Status::ok ||
        scene.last_committed()->color != Rgb8{7, 8, 9}) return 9;
    if (scene.commit_at_boundary(*lit.get()) != Status::conflict || !scene.eligible_lit_scene()) return 10;
    if (intent.protect_off() != Status::ok) return 11;
    if (scene.eligible_lit_scene() || scene.commit_at_boundary(*next.get()) != Status::conflict ||
        scene.last_committed()->effective_brightness != 90) return 12;
    if (intent.clear_protection_after_local_recovery() != Status::ok || scene.eligible_lit_scene()) return 13;
    if (intent.apply({PowerIntent::on, {}, {}}, expected()) != Status::ok || scene.eligible_lit_scene()) return 14;
    auto restarted = intent.snapshot();
    auto new_scene = PreparedLightScene::prepare(restarted, 70);
    if (!new_scene.ok() || scene.commit_at_boundary(*new_scene.get()) != Status::ok ||
        !scene.eligible_lit_scene()) return 15;
    auto foreign = restarted; foreign.stamp.epoch = 2;
    auto foreign_scene = PreparedLightScene::prepare(foreign, 70);
    if (!foreign_scene.ok() || scene.commit_at_boundary(*foreign_scene.get()) != Status::conflict) return 16;
    auto terminal = restarted; terminal.terminal_fault = true;
    if (PreparedLightScene::prepare(terminal, 0).status() != Status::driver_fault ||
        scene.last_committed()->effective_brightness != 70) return 17;
    auto invalid = restarted; invalid.protection_latched = true;
    if (PreparedLightScene::prepare(invalid, 70).status() != Status::invalid) return 18;
    if (intent.apply({PowerIntent::off, {}, {}}, expected()) != Status::ok || scene.eligible_lit_scene()) return 19;
    if (intent.apply({PowerIntent::on, {}, {}}, expected()) != Status::ok || scene.eligible_lit_scene()) return 20;
    LightIntentOwner<std::uint8_t> narrow(3, 100, {1, 2, 3});
    LightSceneOwner narrow_scene(narrow);
    auto small_expected = [&] { const auto s = narrow.snapshot().stamp; return CommandExpectation{s.epoch, s.off_fence, s.revision}; };
    if (narrow.apply({PowerIntent::on, {}, {}}, small_expected()) != Status::ok) return 21;
    auto small = PreparedLightScene::prepare(narrow.snapshot(), 100);
    if (!small.ok() || narrow_scene.commit_at_boundary(*small.get()) != Status::ok) return 22;
    for (unsigned i = 0; i < 253; ++i) {
        if (narrow.apply({{}, static_cast<std::uint8_t>(i % 2 == 0 ? 101 : 100), {}}, small_expected()) != Status::ok) return 23;
    }
    if (narrow.apply({{}, 102, {}}, small_expected()) != Status::resource_limit ||
        narrow_scene.eligible_lit_scene() || narrow_scene.commit_at_boundary(*small.get()) != Status::driver_fault) return 24;
    static_assert(!std::is_constructible_v<LightSceneOwner<>, LightIntentOwner<>&&>);
    LightIntentOwner typed(8,100,{});LightSceneOwner typed_scene(typed);
    auto st=typed.snapshot();auto wrong_effect=st;wrong_effect.effect={EffectId::gradient,1,{0,0,255}};
    auto forged=PreparedLightScene::prepare(wrong_effect,0);
    if (!forged.ok() || typed_scene.commit_at_boundary(*forged.get())!=Status::conflict) return 25;
    wrong_effect.effect.schema=2;
    if (PreparedLightScene::prepare(wrong_effect,0).status()!=Status::unsupported) return 26;
    std::printf("light scene owner: %u preparation combinations + 25 assertion groups PASS\n", combinations);
}
