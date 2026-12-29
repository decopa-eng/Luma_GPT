#include "applied_light_observation.hpp"
#include "luma/control/light_scene_owner.hpp"
#include "luma/network/mqtt_light_state.hpp"
#include "luma/network/mqtt_publication.hpp"
#include <array>
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::control;
using namespace luma::network;
constexpr auto ok=Status::ok;
static unsigned checks{};
#define CHECK(...) do {++checks;if (!(__VA_ARGS__)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)

// Production intent and scene owners; output admission is a host interface
// fixture, not actual RuntimeRoot, TX, broker or optical evidence.
struct Key {ControlStamp request;std::uint64_t applied_revision;};
struct Admission {Key scene;std::uint64_t model_generation,resource_generation,expires_us;};
struct Fixture {
    LightIntentOwner<> intent{7,200,{1,2,3}};
    LightSceneOwner<> scene{intent};
    std::optional<Admission> admission;
    bool armed{},blackout_complete{true};std::uint64_t now{10};
    Status apply(LightPatch p) noexcept {
        auto s=intent.snapshot().stamp;
        return intent.apply(p,{s.epoch,s.off_fence,s.revision});
    }
    Status commit(std::uint8_t effective) noexcept {
        auto p=PreparedLightScene::prepare(intent.snapshot(),effective);
        if (!p.ok()) return p.status();
        auto s=scene.commit_at_boundary(*p.get());if (s!=ok) return s;
        auto applied=scene.last_committed();if (!applied) return Status::driver_fault;
        if (effective) {armed=true;blackout_complete=false;
            admission=Admission{{applied->request_stamp,applied->applied_revision},1,1,100};}
        return ok;
    }
    bool on() noexcept {return apply({PowerIntent::on,{},{}})==ok && commit(120)==ok;}
    void complete_blackout() noexcept {armed=false;admission.reset();blackout_complete=true;}
    auto report() const noexcept {return observe_applied_light(intent.snapshot(),scene.last_committed(),admission,armed,blackout_complete,now);}
};
struct Names {
    std::string_view override_name{};unsigned calls{};
    std::string_view operator()(EffectId id) noexcept {
        ++calls;if (!override_name.empty()) return override_name;
        switch (id) {
        case EffectId::solid:return "Solid";
        case EffectId::gradient:return "Gradient";
        case EffectId::pulse:return "Pulse";
        case EffectId::noise:return "Noise";
        }
        return {};
    }
};
struct Port {
    PublicationTicket ticket{};unsigned calls{};
    std::array<char,160> bytes{};std::size_t len{};
    Result<std::uint16_t> publish(PublicationView v) noexcept {
        ++calls;ticket=v.ticket;
        if (v.payload.size()>bytes.size() || v.kind!=PublicationKind::light_state || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::invalid);
        len=v.payload.size();for(std::size_t i=0;i<len;++i) bytes[i]=v.payload[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
};
int main() {
    Names names;std::array<char,160> scratch{};
    {Fixture f;auto r=f.report();CHECK(r.ok() && !r.get()->lit && r.get()->stamp.epoch==7);
     auto n=MqttLightState::encode(*r.get(),names,scratch);CHECK(n.ok() && *n.get()==15);
     CHECK(std::string_view(scratch.data(),*n.get())==R"({"state":"OFF"})" && names.calls==0);
     CHECK(MqttLightState::matches(*r.get(),names,R"({"state":"OFF"})"));
     f.blackout_complete=false;CHECK(f.report().status()==Status::busy);
     f.blackout_complete=true;f.armed=true;CHECK(f.report().status()==Status::busy);
     f.armed=false;f.admission=Admission{{{},1},1,1,100};CHECK(f.report().status()==Status::busy);}
    {Fixture f;CHECK(f.apply({PowerIntent::on,{},{}})==ok && f.report().status()==Status::conflict);
     CHECK(f.commit(120)==ok);auto r=f.report();CHECK(r.ok() && r.get()->lit);
     CHECK(r.get()->lit->effective_brightness==120 && r.get()->lit->color==Rgb8{1,2,3} && r.get()->lit->applied_revision==1);
     constexpr std::string_view expected=R"({"state":"ON","brightness":120,"color_mode":"rgb","color":{"r":1,"g":2,"b":3},"effect":"Solid"})";
     auto n=MqttLightState::encode(*r.get(),names,scratch);CHECK(n.ok() && *n.get()==expected.size());
     CHECK(std::string_view(scratch.data(),*n.get())==expected && MqttLightState::matches(*r.get(),names,expected));
     CHECK(MqttLightState::encode(*r.get(),names,std::span<char>(scratch).first(expected.size())).ok());
     CHECK(MqttLightState::encode(*r.get(),names,std::span<char>(scratch).first(expected.size()-1)).status()==Status::resource_limit);
     CHECK(!MqttLightState::matches(*r.get(),names,expected.substr(0,expected.size()-1)));
     CHECK(!MqttLightState::matches(*r.get(),names,std::string_view(scratch.data(),expected.size()+1)));
     CHECK(f.apply({{},100,{}})==ok && f.report().status()==Status::conflict);
     CHECK(f.commit(90)==ok);auto after=f.report();CHECK(after.ok() && after.get()->lit->effective_brightness==90 && !same_report(*r.get(),*after.get()));
     CHECK(f.apply({PowerIntent::off,{},{}})==ok && f.report().status()==Status::busy);
     f.complete_blackout();auto off=f.report();CHECK(off.ok() && !off.get()->lit && !same_report(*after.get(),*off.get()));
     CHECK(f.intent.protect_off()==ok && f.report().status()==Status::conflict);}
    {Fixture f;CHECK(f.on() && f.apply({{},220,{}})==ok && f.report().status()==Status::conflict);}
    {Fixture f;CHECK(f.on());auto r=f.report();CHECK(r.ok() && same_report(*r.get(),*r.get()));
     f.now=100;CHECK(f.report().status()==Status::timeout);f.now=99;CHECK(f.report().ok());
     f.armed=false;CHECK(f.report().status()==Status::conflict);f.armed=true;
     auto good=*f.admission;f.admission.reset();CHECK(f.report().status()==Status::conflict);f.admission=good;
     ++f.admission->scene.request.epoch;CHECK(f.report().status()==Status::conflict);f.admission=good;
     ++f.admission->scene.request.revision;CHECK(f.report().status()==Status::conflict);f.admission=good;
     ++f.admission->scene.request.off_fence;CHECK(f.report().status()==Status::conflict);f.admission=good;
     ++f.admission->scene.applied_revision;CHECK(f.report().status()==Status::conflict);f.admission=good;
     f.admission->model_generation=0;CHECK(f.report().status()==Status::conflict);f.admission=good;
     f.admission->resource_generation=0;CHECK(f.report().status()==Status::conflict);f.admission=good;
     auto intent=f.intent.snapshot();auto scene=f.scene.last_committed();
     auto s=scene;s->color={8,9,10};CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     s=scene;s->effect.id=EffectId::gradient;CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     s=scene;s->effective_brightness=201;CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     s=scene;s->effective_brightness=0;CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     s=scene;s->applied_revision=0;CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     s=scene;s.reset();CHECK(observe_applied_light(intent,s,f.admission,true,false,10).status()==Status::conflict);
     intent.terminal_fault=true;CHECK(observe_applied_light(intent,scene,f.admission,true,false,10).status()==Status::conflict);}
    {Fixture f;CHECK(f.on());auto r=f.report();CHECK(r.ok());auto changed=*r.get();
     changed.lit->effective_brightness=121;CHECK(!same_report(*r.get(),changed));changed=*r.get();
     ++changed.lit->applied_revision;CHECK(!same_report(*r.get(),changed));changed=*r.get();
     ++changed.stamp.off_fence;CHECK(!same_report(*r.get(),changed));changed=*r.get();
     changed.stamp.epoch=0;CHECK(!same_report(changed,changed) && MqttLightState::encode(changed,names,scratch).status()==Status::invalid);
     changed=*r.get();changed.lit->applied_revision=0;CHECK(MqttLightState::encode(changed,names,scratch).status()==Status::invalid);
     changed=*r.get();changed.lit->effective_brightness=0;CHECK(MqttLightState::encode(changed,names,scratch).status()==Status::invalid);
     changed=*r.get();changed.lit->effect=static_cast<EffectId>(99);CHECK(MqttLightState::encode(changed,names,scratch).status()==Status::unsupported);
     for(auto bad:{"x\"y","x\\y","x\ny","abcdefghijklmnopqrstuvwxyz1234567"}) {
        names.override_name=bad;CHECK(MqttLightState::encode(*r.get(),names,scratch).status()==Status::unsupported);
     }
     names.override_name="abcdefghijklmnopqrstuvwxyz123456";CHECK(MqttLightState::encode(*r.get(),names,scratch).ok());names.override_name={};}
    // Independent host formatting oracle over every valid uint8 brightness.
    for (unsigned value=1;value<=255;++value) {
        const auto n=static_cast<std::uint8_t>(value);
        AppliedLightReport report{{7,1,0},AppliedLitReport{1,n,{n,static_cast<std::uint8_t>(255U-value),0},EffectId::solid}};
        std::array<char,160> oracle{};
        const auto len=std::snprintf(oracle.data(),oracle.size(),R"({"state":"ON","brightness":%u,"color_mode":"rgb","color":{"r":%u,"g":%u,"b":0},"effect":"Solid"})",value,value,255U-value);
        auto size=MqttLightState::encode(report,names,scratch);
        CHECK(len>0 && size.ok() && *size.get()==static_cast<std::size_t>(len) &&
            std::string_view(scratch.data(),*size.get())==std::string_view(oracle.data(),static_cast<std::size_t>(len)));
    }
    // Actual lane plus actual owner projection; validator is a test fixture.
    for (bool stale_at_ack:{false,true}) {
        Fixture f;CHECK(f.on());auto report=f.report();CHECK(report.ok());
        auto n=MqttLightState::encode(*report.get(),names,scratch);CHECK(n.ok());
        PublicationVersion v{report.get()->stamp.epoch,report.get()->stamp.revision,1,1,report.get()->stamp.off_fence,0};
        MqttPublication<160> lane{100};Port port;
        CHECK(lane.begin(10,10)==ok && lane.stage(10,PublicationKind::light_state,v,{scratch.data(),*n.get()},100,10)==ok);
        auto validate=[&](PublicationView view) noexcept {
            auto current=f.report();
            return current.ok() && view.kind==PublicationKind::light_state && view.version==v &&
                same_report(*report.get(),*current.get()) && MqttLightState::matches(*current.get(),names,view.payload)?ok:Status::conflict;
        };
        scratch.fill('x');
        if (stale_at_ack) {CHECK(lane.send(10,10,validate,port)==ok && port.calls==1 &&
            MqttLightState::matches(*report.get(),names,{port.bytes.data(),port.len}));}
        CHECK(f.apply({PowerIntent::off,{},{}})==ok);f.complete_blackout();
        if (stale_at_ack) {CHECK(lane.ack(port.ticket,9,10,validate)==Status::conflict && !lane.active());}
        else {CHECK(lane.send(10,10,validate,port)==Status::conflict && port.calls==0 && !lane.active());}
    }
    std::printf("%u checks; report=%zu B; lit report=%zu B\n",checks,sizeof(AppliedLightReport),sizeof(AppliedLitReport));
}
