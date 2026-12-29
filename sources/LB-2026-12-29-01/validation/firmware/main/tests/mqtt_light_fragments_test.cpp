#include "mqtt_light_fragments.hpp"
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
struct Auth {bool live{true};bool permits(const OwnerCommand& c) noexcept {return live && c.peer.principal==1 && c.peer.session==10;}};
struct Mute {Status mute() noexcept {return ok;}};
struct Root {
    using Owner=LightIntentOwner<>;
    using Ledger=luma::resources::ReservationLedger<4>;
    using Commit=LedgerLightCommit<Owner,Ledger>;
    Owner owner{7,200,{1,2,3},300};Auth auth;Ledger ledger{7,{120,40}};Commit commit{owner,ledger,{60,20}};Mute mute;
    ScopedRequestAdmission<2,2,1,Owner,Auth,Commit,Mute> queue{owner,auth,commit,mute,0,100};
    std::uint64_t now{1};unsigned calls{};bool available{true};
    auto intent() const noexcept {return available?std::optional{owner.snapshot()}:std::nullopt;}
    struct Endpoint {Root& root;AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) noexcept {++root.calls;return root.queue.submit(c,id,root.now);}};
    std::optional<Endpoint> endpoint(CommandPeer) noexcept {return available?std::optional<Endpoint>{Endpoint{*this}}:std::nullopt;}
    bool off() noexcept {auto s=owner.snapshot().stamp;return owner.apply({PowerIntent::off,{},{}},{s.epoch,s.off_fence,s.revision})==ok;}
};
struct Gate {
    Root& root;bool live{true},allowed{true};unsigned scopes{},off_at{},expire_at{},deny_at{};
    mutable unsigned clock_reads{};unsigned off_on_clock{};
    std::uint64_t now_us() const noexcept {if(++clock_reads==off_on_clock) (void)root.off();return root.now;}
    bool ready(std::uint64_t session) const noexcept {return live && session==10;}
    bool permits_ingress(std::uint64_t session,TopicRole,std::string_view) noexcept {
        ++scopes;if(scopes==off_at) (void)root.off();if(scopes==expire_at) root.now=100;
        return allowed && session==10 && scopes!=deny_at;
    }
};
template<std::size_t N=256>
struct Fixture {
    Root root;Gate gate{root};MqttLightFragments<N,Root,Gate> ingress;TopicText topic{};
    explicit Fixture(const MqttTopics& t) noexcept :ingress(root,gate,t,{ControlTransport::home_assistant,1,10},7,100) {auto r=t.topic(TopicRole::light_set);topic=*r.get();}
    LightFragmentReceipt push(std::uint64_t seq,std::size_t total,std::size_t offset,std::string_view data) noexcept {return ingress.push(10,seq,topic.view(),false,total,offset,data);}
};
int main() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    constexpr std::string_view full=R"({"state":"ON","brightness":123,"color":{"r":3,"g":2,"b":1},"effect":"candidate-noise"})";
    constexpr std::string_view off=R"({"state":"OFF"})";
    for(std::size_t cut=1;cut<full.size();++cut) {
        Fixture f(topics);auto a=f.push(1,full.size(),0,full.substr(0,cut));
        CHECK(a.status==ok && !a.complete && f.ingress.pending() && f.root.calls==0 && f.root.queue.size()==0);
        auto b=f.push(1,full.size(),cut,full.substr(cut));
        CHECK(b.status==ok && b.complete && !f.ingress.pending() && f.root.calls==1 && f.root.queue.size()==1);
        CHECK(!f.root.owner.snapshot().requested_on && f.root.queue.dispatch(1)==ok && f.root.owner.snapshot().requested_on && f.root.owner.snapshot().preferred_brightness==123 && f.root.owner.snapshot().effect.id==EffectId::noise);
    }
    {Fixture f(topics);std::array<char,1> scratch{};for(std::size_t i=0;i<full.size();++i) {
        scratch[0]=full[i];auto r=f.push(1,full.size(),i,{scratch.data(),1});scratch[0]='x';
        CHECK(r.status==ok && r.complete==(i+1==full.size()));}
     CHECK(f.root.calls==1 && f.root.queue.dispatch(1)==ok && f.root.owner.snapshot().requested_on);}
    {Fixture f(topics);auto r=f.push(1,full.size(),0,full);CHECK(r.status==ok && r.complete);
     CHECK(f.push(1,full.size(),0,full).status==Status::conflict && f.root.calls==1);
     CHECK(f.push(2,off.size(),0,off).status==ok && f.root.calls==2 && f.root.queue.dispatch(1)==Status::conflict);}
    {Fixture f(topics);CHECK(f.push(2,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(1,full.size(),0,full).status==Status::conflict && f.ingress.pending());
     CHECK(f.ingress.push(11,2,f.topic.view(),false,full.size(),5,full.substr(5)).status==Status::unauthorized && f.ingress.pending());
     CHECK(f.push(2,full.size(),5,full.substr(5)).complete && f.root.calls==1);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(1,full.size(),6,full.substr(6)).status==Status::conflict && !f.ingress.pending() && f.root.calls==0);
     CHECK(f.push(1,full.size(),0,full).status==Status::conflict);
     CHECK(f.push(2,full.size(),0,full).status==ok);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==Status::conflict && !f.ingress.pending());}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(1,full.size()+1,5,full.substr(5)).status==Status::conflict && !f.ingress.pending());}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(2,full.size(),0,full).status==Status::conflict && !f.ingress.pending());
     CHECK(f.push(2,full.size(),0,full).status==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),1,full.substr(1)).status==Status::conflict);
     CHECK(f.push(2,257,0,full).status==Status::invalid && f.root.calls==0);
     CHECK(f.push(3,0,0,full).status==Status::invalid);
     CHECK(f.push(4,1,0,full).status==Status::invalid);
     CHECK(f.push(5,full.size(),0,{}).status==Status::invalid);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.push(1,full.size(),SIZE_MAX,full).status==Status::invalid && !f.ingress.pending());}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     CHECK(f.root.off());auto r=f.push(1,full.size(),5,full.substr(5));CHECK(r.status==Status::conflict && !r.complete && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     auto st=f.root.owner.snapshot().stamp;CHECK(f.root.owner.apply({{},42,{}},{st.epoch,st.off_fence,st.revision})==ok);
     CHECK(f.ingress.service()==Status::conflict && !f.ingress.pending() && f.root.calls==0);}
    {Fixture f(topics);f.gate.off_at=1;auto r=f.push(1,full.size(),0,full);CHECK(r.status==Status::conflict && !r.complete && f.root.calls==0);}
    {Fixture f(topics);f.gate.off_at=2;auto r=f.push(1,full.size(),0,full);
     CHECK(r.complete && r.status==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);f.gate.off_at=3;auto r=f.push(1,full.size(),0,full);
     CHECK(r.complete && r.status==Status::conflict && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     f.gate.live=false;CHECK(f.ingress.service()==Status::unauthorized && !f.ingress.pending());
     f.gate.live=true;CHECK(f.push(1,full.size(),0,full).status==Status::conflict);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     auto r=f.ingress.push(10,1,"wrong",false,full.size(),5,full.substr(5));CHECK(r.status==Status::unauthorized && !r.complete && !f.ingress.pending());}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     auto r=f.ingress.push(10,1,f.topic.view(),true,full.size(),5,full.substr(5));CHECK(r.status==Status::invalid && !r.complete && !f.ingress.pending());}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     f.root.now=100;CHECK(f.ingress.service()==Status::timeout && !f.ingress.pending() && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);
     f.root.now=0;CHECK(f.push(1,full.size(),5,full.substr(5)).status==Status::conflict && !f.ingress.pending());
     f.root.now=2;CHECK(f.push(2,full.size(),0,full).status==Status::conflict);}
    {Fixture f(topics);f.gate.expire_at=1;CHECK(f.push(1,full.size(),0,full).status==Status::timeout && f.root.calls==0);}
    {Fixture f(topics);CHECK(f.push(1,full.size(),0,full.substr(0,5)).status==ok);f.ingress.disconnect();
     CHECK(!f.ingress.pending() && f.ingress.service()==Status::conflict && f.push(2,full.size(),0,full).status==Status::conflict);}
    {Fixture f(topics);auto r=f.push(1,1,0,"{");CHECK(r.complete && r.status==Status::invalid && f.root.calls==0);
     CHECK(f.push(1,full.size(),0,full).status==Status::conflict);}
    {Fixture f(topics);CHECK(f.push(UINT64_MAX,full.size(),0,full).status==ok);
     CHECK(f.push(1,full.size(),0,full).status==Status::conflict && f.root.calls==1);}
    {Fixture<4096> f(topics);std::array<char,4096> bytes{};bytes.fill(' ');for(std::size_t i=0;i<full.size();++i) bytes[i]=full[i];
     CHECK(f.push(1,4096,0,{bytes.data(),2048}).status==ok);
     CHECK(f.push(1,4096,2048,{bytes.data()+2048,2048}).status==ok && f.root.calls==1);
     CHECK(f.push(2,4097,0,full).status==Status::invalid);}
    {Fixture f(topics);auto arrival=f.root.owner.snapshot().stamp;CHECK(f.root.off());
     auto r=f.ingress.push_at_arrival(10,1,f.topic.view(),false,full.size(),0,full,arrival);
     CHECK(r.status==Status::conflict && !r.complete && f.root.calls==0 && !f.ingress.pending());}
    {Fixture f(topics);const auto arrival=f.root.owner.snapshot().stamp;
     auto r=f.ingress.push_at_arrival(10,1,f.topic.view(),false,full.size(),0,full.substr(0,5),arrival);
     CHECK(r.status==ok && !r.complete);
     r=f.ingress.push_at_arrival(10,1,f.topic.view(),false,full.size(),5,full.substr(5),arrival);
     CHECK(r.status==ok && r.complete && f.root.calls==1);}
    {Fixture f(topics);const auto arrival=f.root.owner.snapshot().stamp;
     CHECK(f.ingress.push_at_arrival(10,1,f.topic.view(),false,full.size(),0,full.substr(0,5),arrival).status==ok);
     auto wrong=arrival;++wrong.revision;
     auto r=f.ingress.push_at_arrival(10,1,f.topic.view(),false,full.size(),5,full.substr(5),wrong);
     CHECK(r.status==Status::conflict && !r.complete && !f.ingress.pending() && f.root.calls==0);}
    {Fixture f(topics);f.gate.off_on_clock=3;auto r=f.push(1,full.size(),0,full);
     CHECK(r.status==Status::conflict && r.complete && f.root.calls==0);}
    {Fixture f(topics);f.root.available=false;
     auto r=f.ingress.push(10,1,"wrong",false,full.size(),0,full);
     CHECK(r.status==Status::unauthorized && !r.complete && f.root.calls==0);}
    std::printf("%u checks; fragments<256>=%zu B; fragments<4096>=%zu B\n",checks,sizeof(MqttLightFragments<256,Root,Gate>),sizeof(MqttLightFragments<4096,Root,Gate>));
}
