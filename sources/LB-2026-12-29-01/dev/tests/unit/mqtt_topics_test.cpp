#include "luma/network/mqtt_topics.hpp"
#include <cstdio>
using namespace luma::network;
using luma::contracts::Status;
using luma::contracts::Result;
static unsigned checks{};
#define CHECK(c) do {++checks;if (!(c)) {std::fprintf(stderr,"check %u failed at %d\n",checks,__LINE__);return 2;}} while(false)
static bool eq(Result<TopicText> r,std::string_view s) noexcept {return r.ok() && r.get()->view()==s;}
static bool is(Result<TopicRole> r,TopicRole role) noexcept {return r.ok() && *r.get()==role;}
struct Gate {
    std::uint64_t live=8;
    bool read=true,write=true;
    std::string_view denied{};
    bool permits_ingress(std::uint64_t session,TopicRole,std::string_view name) const noexcept {
        return read && session==live && name!=denied;
    }
    bool permits_publish(std::uint64_t session,PublicationKind,std::string_view name) const noexcept {
        return write && session==live && name!=denied;
    }
};
struct Port {
    std::array<char,96> topic{};
    std::size_t size{};
    PublicationTicket ticket{};
    unsigned calls{};
    Result<std::uint16_t> publish(std::string_view name,PublicationView v) noexcept {
        ++calls;ticket=v.ticket;size=name.size();
        if (size>topic.size() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::invalid);
        for (std::size_t i=0;i<size;++i) topic[i]=name[i];
        return Result<std::uint16_t>::success(std::uint16_t{7});
    }
    std::string_view name() const noexcept {return {topic.data(),size};}
};
int main() {
    MqttTopics::Identity id{0x01,0x23,0x45,0x67,0x89,0xab,0xcd,0xef,0x10,0x32,0x54,0x76,0x98,0xba,0xdc,0xfe};
    constexpr std::string_view hex="0123456789abcdef1032547698badcfe";
    constexpr std::string_view set="luma/0123456789abcdef1032547698badcfe/v1/preset/set";
    constexpr std::string_view light="luma/0123456789abcdef1032547698badcfe/v1/light/set";
    constexpr std::string_view state="luma/0123456789abcdef1032547698badcfe/v1/preset/state";
    constexpr std::string_view config="homeassistant/select/luma-0123456789abcdef1032547698badcfe/preset/config";
    CHECK(MqttTopics::make({},"homeassistant").status()==Status::invalid);
    CHECK(MqttTopics::make(id,"").status()==Status::invalid);
    CHECK(MqttTopics::make(id,"012345678901234567890123456789012").status()==Status::invalid);
    for(auto invalid:{"a/b","#","+","$SYS","a b","a.b","a\n","\xc3\xa9"})
        CHECK(MqttTopics::make(id,invalid).status()==Status::invalid);
    CHECK(MqttTopics::make(id,std::string_view{"a\0b",3}).status()==Status::invalid);
    auto made=MqttTopics::make(id,"homeassistant");CHECK(made.ok());
    const auto& t=*made.get();CHECK(t.identity()==hex);
    CHECK(eq(t.device_id(),"luma-0123456789abcdef1032547698badcfe"));
    CHECK(eq(t.entity_id(TopicRole::light_config),"luma-0123456789abcdef1032547698badcfe-light"));
    CHECK(eq(t.entity_id(TopicRole::preset_config),"luma-0123456789abcdef1032547698badcfe-preset"));
    CHECK(t.entity_id(TopicRole::birth).status()==Status::invalid);
    CHECK(eq(t.topic(TopicRole::preset_set),set));CHECK(eq(t.topic(TopicRole::light_set),light));
    CHECK(eq(t.topic(TopicRole::preset_state),state));CHECK(eq(t.topic(TopicRole::light_state),"luma/0123456789abcdef1032547698badcfe/v1/light/state"));
    CHECK(eq(t.topic(TopicRole::availability),"luma/0123456789abcdef1032547698badcfe/v1/availability"));
    CHECK(eq(t.topic(TopicRole::preset_config),config));
    CHECK(eq(t.topic(TopicRole::light_config),"homeassistant/light/luma-0123456789abcdef1032547698badcfe/light/config"));
    CHECK(eq(t.topic(TopicRole::birth),"homeassistant/status"));
    CHECK(t.topic(static_cast<TopicRole>(255)).status()==Status::invalid);
    auto alt=MqttTopics::make(id,"a123456789012345678901234567890_");CHECK(alt.ok());
    CHECK(eq(alt.get()->topic(TopicRole::preset_config),"a123456789012345678901234567890_/select/luma-0123456789abcdef1032547698badcfe/preset/config"));
    CHECK(eq(alt.get()->topic(TopicRole::preset_set),set));CHECK(alt.get()->identity()==t.identity());
    id[0]=0xff;auto other=MqttTopics::make(id,"homeassistant");CHECK(other.ok() && other.get()->identity()!=t.identity());
    Gate gate;Port port;MqttTopicPort adapter{t,gate,port};
    CHECK(is(t.ingress(8,set,"Manual",false,gate),TopicRole::preset_set));
    CHECK(is(t.ingress(8,light,"{\"state\":\"OFF\"}",false,gate),TopicRole::light_set));
    CHECK(is(t.ingress(8,"homeassistant/status","online",true,gate),TopicRole::birth));
    CHECK(t.ingress(8,"homeassistant/status","offline",false,gate).status()==Status::invalid);
    CHECK(t.ingress(8,set,"Manual",true,gate).status()==Status::invalid);
    CHECK(t.ingress(8,light,"{}",true,gate).status()==Status::invalid);
    CHECK(t.ingress(8,set,"",false,gate).status()==Status::invalid);
    CHECK(t.ingress(8,set,"012345678901234567",false,gate).status()==Status::invalid);
    std::array<char,4097> big{};CHECK(t.ingress(8,light,{big.data(),big.size()},false,gate).status()==Status::invalid);
    CHECK(t.ingress(8,state,"Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(8,std::string_view{"a\0b",3},"Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(8,{big.data(),97},"Manual",false,gate).status()==Status::invalid);
    CHECK(t.ingress(8,"","Manual",false,gate).status()==Status::invalid);
    CHECK(t.ingress(8,config,"Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(8,"luma/+/v1/preset/set","Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(8,"luma/0123456789abcdef1032547698badcfe/v1/preset/set/","Manual",false,gate).status()==Status::unauthorized);
    CHECK(other.get()->ingress(8,set,"Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(0,set,"Manual",false,gate).status()==Status::unauthorized);
    CHECK(t.ingress(7,set,"Manual",false,gate).status()==Status::unauthorized);
    gate.denied=set;CHECK(t.ingress(8,set,"Manual",false,gate).status()==Status::unauthorized);gate.denied={};
    gate.read=false;CHECK(t.ingress(8,light,"{}",false,gate).status()==Status::unauthorized);gate.read=true;
    CHECK(is(MqttTopics::publication_role(PublicationKind::light_cleanup),TopicRole::light_config));
    CHECK(is(MqttTopics::publication_role(PublicationKind::preset_cleanup),TopicRole::preset_config));
    CHECK(is(MqttTopics::publication_role(PublicationKind::offline),TopicRole::availability));
    CHECK(is(MqttTopics::publication_role(PublicationKind::online),TopicRole::availability));
    CHECK(MqttTopics::publication_role(static_cast<PublicationKind>(255)).status()==Status::invalid);
    MqttPublication<17> lane{20};PublicationVersion v{1,2,3,4,5,0};
    auto validate=[](PublicationView) noexcept {return Status::ok;};
    CHECK(lane.begin(8,1)==Status::ok);
    CHECK(lane.stage(8,PublicationKind::preset_state,v,"Manual",10,1)==Status::ok);
    CHECK(lane.send(8,2,validate,adapter)==Status::ok && port.name()==state && port.calls==1);
    CHECK(lane.ack(port.ticket,7,2,validate)==Status::ok);
    CHECK(lane.stage(8,PublicationKind::preset_cleanup,v,"",10,2)==Status::ok);
    CHECK(lane.send(8,2,validate,adapter)==Status::ok && port.name()==config && port.calls==2);
    CHECK(lane.ack(port.ticket,7,2,validate)==Status::ok);
    CHECK(lane.stage(8,PublicationKind::preset_state,v,"Manual",10,2)==Status::ok);
    gate.denied=state;CHECK(lane.send(8,3,validate,adapter)==Status::unauthorized && !lane.active() && port.calls==2);
    gate.denied={};CHECK(lane.begin(9,3)==Status::ok);
    CHECK(lane.stage(9,PublicationKind::preset_state,v,"Manual",10,3)==Status::ok);
    CHECK(lane.send(9,3,validate,adapter)==Status::unauthorized && !lane.active() && port.calls==2);
    gate.live=10;gate.write=false;CHECK(lane.begin(10,3)==Status::ok);
    CHECK(lane.stage(10,PublicationKind::preset_state,v,"Manual",10,3)==Status::ok);
    CHECK(lane.send(10,3,validate,adapter)==Status::unauthorized && !lane.active() && port.calls==2);
    gate.live=11;gate.write=true;
    CHECK(lane.begin(11,4)==Status::ok);
    struct Expected {PublicationKind kind;std::string_view payload,topic;};
    const std::array<Expected,5> roles{{
        {PublicationKind::light_config,"{}","homeassistant/light/luma-0123456789abcdef1032547698badcfe/light/config"},
        {PublicationKind::preset_config,"{}",config},
        {PublicationKind::light_state,"{}","luma/0123456789abcdef1032547698badcfe/v1/light/state"},
        {PublicationKind::light_cleanup,"","homeassistant/light/luma-0123456789abcdef1032547698badcfe/light/config"},
        {PublicationKind::offline,"offline","luma/0123456789abcdef1032547698badcfe/v1/availability"}
    }};
    for(const auto& e:roles) {
        CHECK(lane.stage(11,e.kind,v,e.payload,10,4)==Status::ok);
        CHECK(lane.send(11,4,validate,adapter)==Status::ok && port.name()==e.topic);
        CHECK(lane.ack(port.ticket,7,4,validate)==Status::ok);
    }
    CHECK(lane.stage(11,PublicationKind::online,v,"online",10,4)==Status::ok);
    CHECK(lane.send(11,4,validate,adapter)==Status::ok && port.name()=="luma/0123456789abcdef1032547698badcfe/v1/availability");
    CHECK(lane.ack(port.ticket,7,4,validate)==Status::ok);
    const auto sent=port.calls;
    CHECK(adapter.publish({{11,0},PublicationKind::preset_state,v,10,"Manual"}).status()==Status::unauthorized);
    CHECK(adapter.publish({{0,1},PublicationKind::preset_state,v,10,"Manual"}).status()==Status::unauthorized);
    CHECK(adapter.publish({{11,1},static_cast<PublicationKind>(255),v,10,"Manual"}).status()==Status::invalid && port.calls==sent);
    std::printf("%u checks; topics=%zu text=%zu adapter=%zu bytes\n",checks,sizeof(t),sizeof(TopicText),sizeof(adapter));
}
