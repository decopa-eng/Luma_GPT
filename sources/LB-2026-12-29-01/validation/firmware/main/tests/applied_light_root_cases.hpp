#pragma once

// Included only by the dedicated MQTT Root test after actual Fixture and
// RefFixture definitions. Uses existing production Root with host drivers.
#include "luma/network/mqtt_light_state.hpp"

static int applied_light_root_cases() {
    // The ordinary root (preset references disabled) must also report light.
    Fixture f;
    CHECK(!f.root.applied_light_report(0).ok(),276);
    CHECK(f.start()==ok,277);
    const auto epoch=f.root.epoch();
    CHECK(!f.root.applied_light_report(epoch).ok(),278);
    CHECK(f.root.step()==ok && f.finish(),279);
    auto dark=f.root.applied_light_report(epoch);
    CHECK(dark.ok() && !dark.get()->lit && !f.root.applied_light_report(epoch+1).ok(),280);
    auto endpoint=f.root.endpoint({rest,1,10});CHECK(endpoint,281);
    CHECK(endpoint->submit(f.cmd(rest,on,0),1).status==ok && f.root.dispatch()==ok,282);
    CHECK(!f.root.applied_light_report(epoch).ok(),283);
    CHECK(f.root.commit_scene(80)==ok,284);
    auto lit=f.root.applied_light_report(epoch);
    CHECK(lit.ok() && lit.get()->lit && lit.get()->lit->effective_brightness==80 && lit.get()->lit->effect==EffectId::solid,285);
    std::array<char,160> scratch{};
    auto name=[](EffectId id) noexcept -> std::string_view {return id==EffectId::solid?"Solid":"";};
    auto n=luma::network::MqttLightState::encode(*lit.get(),name,scratch);
    CHECK(n.ok() && luma::network::MqttLightState::matches(*lit.get(),name,
        R"({"state":"ON","brightness":80,"color_mode":"rgb","color":{"r":100,"g":200,"b":255},"effect":"Solid"})"),286);
    const LightPatch brighter{{},150,{}};
    CHECK(endpoint->submit(f.cmd(rest,brighter,f.root.intent()->stamp.revision),2).status==ok && f.root.dispatch()==ok,287);
    CHECK(!f.root.applied_light_report(epoch).ok(),288);
    CHECK(f.root.commit_scene(90)==ok,289);
    auto next=f.root.applied_light_report(epoch);
    CHECK(next.ok() && next.get()->lit && next.get()->lit->effective_brightness==90 && !same_report(*lit.get(),*next.get()),290);
    CHECK(endpoint->submit(f.cmd(rest,off,f.root.intent()->stamp.revision),3).status==ok,291);
    CHECK(!f.root.applied_light_report(epoch).ok(),292);
    CHECK(f.root.step()==ok && f.finish(),293);
    auto confirmed=f.root.applied_light_report(epoch);
    CHECK(confirmed.ok() && !confirmed.get()->lit && !same_report(*dark.get(),*confirmed.get()),294);
    CHECK(f.root.begin_retire(f.b.now+10000)==ok,295);f.proofs();
    CHECK(f.root.retire_step()==ok && !f.root.applied_light_report(epoch).ok() && f.budget.used()==ResourceCredits{},296);

    // Association-only selection while OFF cannot synthesize an ON report.
    RefFixture p;CHECK(p.start()==ok && p.root.step()==ok && p.finish(),297);
    const auto pulse=ScenePresetCodec::encode(ScenePreset{100,{255,0,0},{}},1);
    CHECK(pulse.ok() && p.access.create(p.request(0),*pulse.get()).ok(),298);
    CHECK(p.select(1,1).status==ok && p.root.dispatch()==ok && p.root.commit_scene(0)==ok,299);
    auto selected=p.root.applied_light_report(p.root.epoch());
    CHECK(selected.ok() && !selected.get()->lit && p.access.reported_selection(p.root).id==1,300);
    CHECK(p.retire(),301);
    std::puts("26 applied light Root groups (host drivers only)");
    return 0;
}
