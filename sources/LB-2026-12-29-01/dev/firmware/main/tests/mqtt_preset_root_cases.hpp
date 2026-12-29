#pragma once

// Included only by runtime_root_test.cpp's dedicated MQTT integration target,
// after the existing real RefFixture definitions. Host transport fixtures only.
#include "mqtt_preset_publication.hpp"
#include "applied_light_root_cases.hpp"
#include "mqtt_startup_root_cases.hpp"

struct RootMqttGate {
    RefFixture& fixture;
    bool allowed{true};
    std::uint64_t now_us() const noexcept {return fixture.b.now;}
    bool permits_publish(const CatalogRequest& r,luma::network::PublicationKind kind) const noexcept {
        return allowed && r.peer.principal==1 && r.peer.session==10 && r.peer.transport==ha &&
            kind==luma::network::PublicationKind::preset_state;
    }
};
struct RootMqttPort {
    luma::network::PublicationTicket ticket{};
    luma::network::PublicationVersion version{};
    std::array<char,17> bytes{};
    std::size_t size{};
    unsigned calls{};
    Result<std::uint16_t> publish(luma::network::PublicationView v) noexcept {
        ++calls;ticket=v.ticket;version=v.version;size=v.payload.size();
        if (size>bytes.size() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::invalid);
        for (std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
    std::string_view payload() const noexcept {return {bytes.data(),size};}
};
static int mqtt_preset_root_cases() {
    using luma::network::MqttPublication;
    ScenePreset pulse{100,{255,0,0},{}};pulse.effect.id=EffectId::pulse;pulse.effect.period_ms=100;
    const auto bytes=ScenePresetCodec::encode(pulse,1);CHECK(bytes.ok(),243);
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),244);
        CHECK(f.access.create(f.request(0),*bytes.get()).ok() && f.access.create(f.request(0),*bytes.get()).ok(),245);
        auto req=f.request(0);req.peer.transport=ha;
        CHECK(f.access.select_option(f.root,req,"preset-0001").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,246);
        RootMqttGate gate{f};RootMqttPort port;MqttPublication<17> lane{100000};
        MqttPresetPublication bridge{f.root,f.access,gate,req,lane};
        CHECK(lane.begin(10,f.b.now)==ok && bridge.stage()==ok && bridge.send(port)==ok && port.payload()=="preset-0001",247);
        CHECK(bridge.ack(port.ticket,9)==ok && !f.root.intent()->requested_on && port.version.selected==1,248);
        CHECK(bridge.stage()==ok,249);
        const auto before=f.root.intent()->stamp.revision;
        CHECK(f.access.select_option(f.root,req,"preset-0002").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,250);
        CHECK(f.root.intent()->stamp.revision==before && bridge.send(port)==Status::conflict && port.calls==1 && !lane.active(),251);
        CHECK(f.retire(),252);
    }
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),253);
        CHECK(f.access.create(f.request(0),*bytes.get()).ok(),254);
        auto req=f.request(0);req.peer.transport=ha;
        CHECK(f.access.select_option(f.root,req,"preset-0001").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,255);
        RootMqttGate gate{f};RootMqttPort port;MqttPublication<17> lane{100000};
        MqttPresetPublication bridge{f.root,f.access,gate,req,lane};
        CHECK(lane.begin(10,f.b.now)==ok && bridge.stage()==ok && bridge.send(port)==ok,256);
        const auto before=f.root.intent()->stamp.revision;
        CHECK(f.access.select_option(f.root,req,"Manual").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,257);
        CHECK(f.root.intent()->stamp.revision==before && bridge.ack(port.ticket,9)==Status::conflict && !lane.active(),258);
        CHECK(f.retire(),259);
    }
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),260);
        CHECK(f.access.create(f.request(0),*bytes.get()).ok(),261);
        auto req=f.request(0);req.peer.transport=ha;
        CHECK(f.access.select_option(f.root,req,"preset-0001").status==ok && f.root.dispatch()==ok && f.root.commit_scene(0)==ok,262);
        RootMqttGate gate{f};RootMqttPort port;MqttPublication<17> lane{100000};
        MqttPresetPublication bridge{f.root,f.access,gate,req,lane};
        CHECK(lane.begin(10,f.b.now)==ok && bridge.stage()==ok,263);
        f.medium.lost_ack=true;CHECK(f.access.erase(f.request(1)).status()==Status::timeout,264);
        CHECK(bridge.send(port)==Status::busy && port.calls==0 && !lane.active(),265);
        f.medium.lost_ack=false;CHECK(f.store.recover()==ok && f.retire(),266);
    }
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),267);
        auto req=f.request(0);req.peer.transport=ha;
        RootMqttGate gate{f};RootMqttPort port;MqttPublication<17> lane{100000};
        MqttPresetPublication bridge{f.root,f.access,gate,req,lane};
        CHECK(lane.begin(10,f.b.now)==ok,268);
        f.gate.observe_allowed=false;CHECK(bridge.stage()==Status::unauthorized && !lane.pending(),269);
        f.gate.observe_allowed=true;CHECK(bridge.stage()==ok,270);
        gate.allowed=false;CHECK(bridge.send(port)==Status::unauthorized && port.calls==0 && !lane.active(),271);
        CHECK(f.retire(),272);
    }
    {
        RefFixture f;CHECK(f.start()==ok && f.root.step()==ok && f.finish(),273);
        auto req=f.request(0);req.peer.transport=ha;
        RootMqttGate gate{f};MqttPublication<5> lane{100000};
        MqttPresetPublication bridge{f.root,f.access,gate,req,lane};
        CHECK(lane.begin(10,f.b.now)==ok && bridge.stage()==Status::resource_limit && !lane.pending(),274);
        CHECK(f.retire(),275);
    }
    std::puts("33 actual root/catalog MQTT bridge groups (host port only)");
    if (const auto s=applied_light_root_cases();s!=0) return s;
    return startup_root_cases();
}
