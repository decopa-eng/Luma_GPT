#include "mqtt_light_ingress.hpp"
#include "scoped_request_admission.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::control;
using namespace luma::network;
constexpr auto ok=Status::ok;
static unsigned checks{};
#define CHECK(...) do {++checks;if (!(__VA_ARGS__)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)
// Actual owner, scoped admission, common queue and logical ledger commit.
// Root endpoint and native gate are fixtures. No real scene/TX/broker proof.
struct Auth {
    bool allowed{true};
    bool permits(const OwnerCommand& c) noexcept {return allowed && c.peer.principal==1 && c.peer.session==10;}
};
struct Mute {Status mute() noexcept {return Status::ok;}};
struct Root {
    using Ledger=luma::resources::ReservationLedger<4>;
    using Commit=LedgerLightCommit<LightIntentOwner<>,Ledger>;
    LightIntentOwner<> owner{7,200,{1,2,3},300};Auth auth;Ledger ledger{7,{120,40}};Commit commit{owner,ledger,{60,20}};Mute mute;
    ScopedRequestAdmission<2,2,1,LightIntentOwner<>,Auth,Commit,Mute> queue{owner,auth,commit,mute,0,100};
    std::uint64_t now{1};bool available{true};unsigned calls{};std::uint64_t last_id{99};
    auto intent() const noexcept {return available?std::optional{owner.snapshot()}:std::nullopt;}
    struct Endpoint {
        Root& root;CommandPeer peer;
        AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) noexcept {
            ++root.calls;root.last_id=id;
            if(c.peer.principal!=peer.principal || c.peer.session!=peer.session || c.peer.transport!=peer.transport || id) return {Status::invalid};
            return root.queue.submit(c,id,root.now);
        }
    };
    std::optional<Endpoint> endpoint(CommandPeer p) noexcept {return available?std::optional<Endpoint>{Endpoint{*this,p}}:std::nullopt;}
    Status dispatch() noexcept {return queue.dispatch(now);}
};
struct Gate {
    Root& root;bool allowed{true},live{true};unsigned scopes{},ready_checks{};
    unsigned deny_at{},expire_at{},rollback_at{},off_at{},off_ready_at{};
    std::uint64_t now_us() const noexcept {return root.now;}
    bool ready(std::uint64_t session) noexcept {
        if(++ready_checks==off_ready_at) {auto s=root.owner.snapshot().stamp;(void)root.owner.apply({PowerIntent::off,{},{}},{s.epoch,s.off_fence,s.revision});}
        return live && session==10;
    }
    bool permits_ingress(std::uint64_t session,TopicRole,std::string_view) noexcept {
        ++scopes;
        if(scopes==expire_at) root.now=100;
        if(scopes==rollback_at) root.now=0;
        if(scopes==off_at) {auto s=root.owner.snapshot().stamp;(void)root.owner.apply({PowerIntent::off,{},{}},{s.epoch,s.off_fence,s.revision});}
        return allowed && scopes!=deny_at && session==10;
    }
};
using Ingress=MqttLightIngress<Root,Gate>;
struct Fixture {
    Root root;Gate gate{root};Ingress ingress;TopicText light;
    explicit Fixture(const MqttTopics& topics,CommandPeer p={ControlTransport::home_assistant,1,10},std::uint64_t epoch=7) noexcept
        :ingress(root,gate,topics,p,epoch,100),light{} {auto t=topics.topic(TopicRole::light_set);light=*t.get();}
    Status send(std::string_view bytes,bool retained=false) noexcept {return ingress.submit(10,light.view(),bytes,retained);}
};
int main() {
    constexpr EffectSelection current{};
    auto decode=[&](std::string_view s) noexcept {return MqttLightCommand::decode(s,current);};
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    for(auto invalid:{"", "{}", "[]", "null", "{", "{\"state\":\"ON\",}", "{\"state\":\"ON\"}{}", "{\"state\":\"on\"}",
            "{\"state\":\"TOGGLE\"}", "{\"state\":\"ON\",\"state\":\"OFF\"}", "{\"brightness\":-1}", "{\"brightness\":256}",
            "{\"brightness\":01}", "{\"brightness\":1.0}", "{\"brightness\":1e2}", "{\"brightness\":true}", "{\"brightness\":null}",
            "{\"brightness\":999999999999999999999}", "{\"color\":{\"r\":1,\"g\":2}}", "{\"color\":{\"r\":1,\"r\":2,\"b\":3}}",
            "{\"color\":{\"r\":1,\"g\":2,\"b\":256}}", "{\"color\":[1,2,3]}", "{\"color\":{\"r\":1,\"g\":2,\"b\":3,}}",
            "{\"sta\\u0074e\":\"ON\"}", "{\"state\":\"ON\",\"brightness\":1,\"brightness\":2}", "{\"effect\":\"candidate-sol\"}",
            "{\"effect\":\"candidate-unknown\"}", "{\"effect\":\"abcdefghijklmnopqrstuvwxyz1234567\"}", "{\"state\":\"ON\",\"flash\":\"short\"}",
            "{\"state\":\"ON\",\"transition\":1}", "{\"state\":\"OFF\",\"session\":10}", "{\"color\":{\"r\":1,\"g\":2,\"b\":3,\"x\":0}}"}) CHECK(!decode(invalid).ok());
    {auto r=decode(" \r\n { \"color\" : {\"b\":3,\"r\":1,\"g\":2}, \"brightness\":42 }\t");CHECK(r.ok() && !r.get()->power && r.get()->brightness==42 && r.get()->color==Rgb8{1,2,3});}
    {auto r=decode(R"({"state":"ON","brightness":0})");CHECK(r.ok() && r.get()->power==PowerIntent::off && r.get()->brightness==0);}
    for(unsigned v=0;v<=255;++v) {
        std::array<char,64> text{};auto n=std::snprintf(text.data(),text.size(),R"({"brightness":%u})",v);
        auto r=decode({text.data(),static_cast<std::size_t>(n)});CHECK(r.ok() && r.get()->brightness==v && (v? !r.get()->power : r.get()->power==PowerIntent::off));
    }
    constexpr std::string_view full=R"({"state":"ON","brightness":255,"color":{"r":1,"g":2,"b":3},"effect":"candidate-noise"})";
    for(std::size_t n=0;n<full.size();++n) CHECK(!decode(full.substr(0,n)).ok());
    {std::array<char,4097> text{};text.fill(' ');for(std::size_t i=0;i<full.size();++i) text[i]=full[i];CHECK(decode({text.data(),4096}).ok() && !decode({text.data(),4097}).ok());}
    {constexpr std::string_view valid=R"({"state":"OFF"})";std::array<char,32> text{};
     for(std::size_t i=0;i<valid.size();++i) {text[i]=valid[i];}CHECK(!decode({text.data(),valid.size()+1}).ok());}
    for(const auto& def:luma::effects::basic_definitions) {
        std::array<char,80> text{};const auto name=def.descriptor.id;
        const int n=std::snprintf(text.data(),text.size(),R"({"effect":"%.*s"})",static_cast<int>(name.size()),name.data());
        auto r=decode({text.data(),static_cast<std::size_t>(n)});CHECK(r.ok() && r.get()->effect->id==def.selection && validate_effect(*r.get()->effect,300)==ok && !r.get()->power);
        if(def.selection==EffectId::pulse || def.selection==EffectId::noise) CHECK(r.get()->effect->period_ms==1000);
    }
    {EffectSelection e{EffectId::noise,1,{4,5,6},777,9};e.layout={Geometry::strip,2,{{{0,2,1,false,false},{5,3,1,true,false}}}};e.second_style=SegmentStyle{};
     auto same=MqttLightCommand::decode(R"({"effect":"candidate-noise"})",e);CHECK(same.ok() && same.get()->effect==e);
     auto other=MqttLightCommand::decode(R"({"effect":"candidate-pulse"})",e);CHECK(other.ok() && other.get()->effect->layout==e.layout && other.get()->effect->second_style==e.second_style && other.get()->effect->period_ms==1000 && other.get()->effect->seed==0);}
    {Fixture f(topics);CHECK(f.send(R"({"brightness":90,"color":{"r":3,"g":2,"b":1}})")==ok && f.root.queue.size()==1 && f.root.last_id==0);
     CHECK(!f.root.owner.snapshot().requested_on && f.root.owner.snapshot().preferred_brightness==200);
     CHECK(f.root.dispatch()==ok && !f.root.owner.snapshot().requested_on && f.root.owner.snapshot().preferred_brightness==90);
     CHECK(f.send(full)==ok && f.root.dispatch()==ok && f.root.owner.snapshot().requested_on && f.root.owner.snapshot().effect.id==EffectId::noise);
     auto before=f.root.owner.snapshot().stamp;CHECK(f.send(full)==ok && f.root.dispatch()==ok && f.root.owner.snapshot().stamp.revision==before.revision);
     CHECK(f.send(R"({"state":"OFF","brightness":42})")==ok && !f.root.owner.snapshot().requested_on && f.root.owner.snapshot().preferred_brightness==42);}
    {Fixture f(topics);CHECK(f.send(full)==ok && f.send(full)==ok && f.send(full)==Status::busy);
     CHECK(f.send(R"({"brightness":0})")==ok && f.root.queue.size()==2 && !f.root.owner.snapshot().requested_on);
     CHECK(f.root.dispatch()==Status::conflict && f.root.dispatch()==Status::conflict && f.root.owner.snapshot().preferred_brightness==200);}
    {Fixture f(topics);CHECK(f.root.owner.protect_off()==ok);CHECK(f.send(full)==Status::conflict);
     CHECK(f.send(R"({"state":"ON","brightness":0})")==ok && !f.root.owner.snapshot().requested_on);}
    {Fixture f(topics);CHECK(f.send(full,true)==Status::invalid && f.root.calls==0);
     CHECK(f.ingress.submit(11,f.light.view(),full,false)==Status::unauthorized && f.root.calls==0);
     CHECK(f.ingress.submit(10,"wrong",full,false)==Status::unauthorized && f.root.calls==0);
     auto birth=topics.topic(TopicRole::birth);CHECK(f.ingress.submit(10,birth.get()->view(),"online",false)==Status::unsupported && f.root.calls==0);
     auto preset=topics.topic(TopicRole::preset_set);CHECK(f.ingress.submit(10,preset.get()->view(),"Manual",false)==Status::unsupported && f.root.calls==0);
     f.gate.live=false;CHECK(f.send(full)==Status::unauthorized && f.root.calls==0);}
    {Fixture f(topics);f.gate.deny_at=2;CHECK(f.send(full)==Status::unauthorized && f.root.calls==0);}
    {Fixture f(topics);f.gate.expire_at=2;CHECK(f.send(full)==Status::timeout && f.root.calls==0);}
    {Fixture f(topics);f.gate.rollback_at=2;CHECK(f.send(full)==Status::conflict && f.root.calls==0);f.root.now=2;CHECK(f.send(full)==Status::conflict);}
    {Fixture f(topics);f.gate.off_at=2;CHECK(f.send(full)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);f.root.auth.allowed=false;CHECK(f.send(full)==Status::unauthorized && f.root.queue.size()==0);}
    {Fixture f(topics);CHECK(f.send(full)==ok);f.root.auth.allowed=false;CHECK(f.root.dispatch()==Status::unauthorized && !f.root.owner.snapshot().requested_on);}
    {Fixture f(topics);CHECK(f.send(full)==ok);f.root.now=100;CHECK(f.root.dispatch()==Status::timeout && !f.root.owner.snapshot().requested_on);}
    {Fixture f(topics,{ControlTransport::rest,1,10});CHECK(f.send(full)==Status::unauthorized && f.root.calls==0);}
    {Fixture f(topics,{ControlTransport::mqtt,1,10},8);CHECK(f.send(full)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);auto hold=f.root.ledger.reserve({120,40},1,100);CHECK(hold.ok());
     CHECK(f.send(full)==ok && f.root.dispatch()==Status::resource_limit && !f.root.owner.snapshot().requested_on && f.root.owner.snapshot().stamp.revision==0);
     CHECK(f.send(R"({"state":"OFF"})")==ok && f.root.ledger.cancel(*hold.get())==ok);
     CHECK(f.send(full)==ok && f.root.dispatch()==ok && f.root.ledger.used()==luma::resources::ResourceCredits{60,20});
     auto before=f.root.owner.snapshot().stamp;CHECK(f.send(full)==ok && f.root.dispatch()==ok && f.root.owner.snapshot().stamp.revision==before.revision && f.root.ledger.used()==luma::resources::ResourceCredits{60,20});
     CHECK(f.send(R"({"state":"OFF"})")==ok && f.root.commit.retire()==ok && f.root.ledger.used()==luma::resources::ResourceCredits{});}
    {Fixture f(topics);CHECK(f.send(R"({"effect":"candidate-pulse"})")==ok && f.root.dispatch()==ok && !f.root.owner.snapshot().requested_on && f.root.owner.snapshot().effect.period_ms==1000);}
    {Fixture f(topics);CHECK(f.send(R"({"state":"ON","brightness":256})")==Status::invalid && f.root.calls==0 && f.root.owner.snapshot().stamp.revision==0);}
    {Fixture f(topics);f.root.available=false;CHECK(f.send(full)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics,{ControlTransport::mqtt,0,10});CHECK(f.send(full)==Status::unauthorized && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.send(R"({"brightness":99})")==ok && f.send(full)==ok && f.root.dispatch()==ok);
     CHECK(f.root.dispatch()==Status::conflict && !f.root.owner.snapshot().requested_on && f.root.owner.snapshot().preferred_brightness==99);}
    {Fixture f(topics);f.gate.off_at=1;CHECK(f.send(full)==Status::conflict && f.root.calls==0 && f.root.owner.snapshot().stamp.revision==0);}
    {Fixture f(topics);const auto arrival=f.root.owner.snapshot().stamp;
     CHECK(f.ingress.submit_at_arrival(10,f.light.view(),full,false,arrival)==ok && f.root.dispatch()==ok);}
    {Fixture f(topics);const auto arrival=f.root.owner.snapshot().stamp;
     CHECK(f.root.owner.apply({PowerIntent::off,{},{}},{arrival.epoch,arrival.off_fence,arrival.revision})==ok);
     CHECK(f.ingress.submit_at_arrival(10,f.light.view(),full,false,arrival)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);const auto arrival=f.root.owner.snapshot().stamp;
     CHECK(f.root.owner.apply({{},33,{}},{arrival.epoch,arrival.off_fence,arrival.revision})==ok);
     CHECK(f.ingress.submit_at_arrival(10,f.light.view(),full,false,arrival)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);f.gate.off_ready_at=1;CHECK(f.send(full)==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);f.root.available=false;CHECK(f.ingress.submit(10,"wrong",full,false)==Status::unauthorized && f.root.calls==0);}
    {Fixture f(topics);auto stale=f.root.owner.snapshot().stamp;++stale.off_fence;f.gate.allowed=false;
     CHECK(f.ingress.submit_at_arrival(10,f.light.view(),full,false,stale)==Status::unauthorized && f.root.calls==0);}
    std::printf("%u checks; parser=%zu B; ingress=%zu B\n",checks,sizeof(MqttLightCommand),sizeof(Ingress));
}
