#include "mqtt_initial_publication.hpp"
#include "applied_light_observation.hpp"
#include "luma/control/light_scene_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::control;
using namespace luma::network;
constexpr auto ok=Status::ok;
using P=BootstrapPhase;
using K=PublicationKind;
static unsigned checks{};
#define CHECK(...) do {++checks;if (!(__VA_ARGS__)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)
// Real intent/scene owners and basic effects; Root/Access/native proof fixtures.
enum class Transport {mqtt,home_assistant,rest};
struct Peer {Transport transport{Transport::home_assistant};std::uint64_t principal{1},session{10};};
struct Catalog {std::uint64_t epoch{2},generation{3};bool operator==(const Catalog&) const noexcept=default;};
struct Request {Peer peer;std::uint64_t runtime_epoch{7},expires_us{100};Catalog catalog;std::uint32_t preset_id{};};
struct Key {ControlStamp request;std::uint64_t applied_revision;};
struct Admission {Key scene;std::uint64_t model_generation,resource_generation,expires_us;};
struct Root {
    LightIntentOwner<> owner{7,200,{1,2,3}};LightSceneOwner<> scene{owner};
    std::optional<Admission> admission;bool armed{},blackout{true},ready{true};std::uint64_t now{1};
    auto intent() const noexcept {return std::optional{owner.snapshot()};}
    bool selection_report_ready(std::uint64_t e) const noexcept {return ready && e==7;}
    PresetReference reported_selection(std::uint64_t,std::uint64_t) const noexcept {return {};}
    Result<AppliedLightReport> applied_light_report(std::uint64_t e) const noexcept {
        if (!selection_report_ready(e)) return Result<AppliedLightReport>::failure(Status::conflict);
        return observe_applied_light(owner.snapshot(),scene.last_committed(),admission,armed,blackout,now);
    }
    bool lit(std::uint8_t effective,EffectSelection effect={}) noexcept {
        auto s=owner.snapshot().stamp;
        if (owner.apply({PowerIntent::on,{},{},effect},{s.epoch,s.off_fence,s.revision})!=ok) return false;
        auto prepared=PreparedLightScene::prepare(owner.snapshot(),effective);
        if (!prepared.ok() || scene.commit_at_boundary(*prepared.get())!=ok) return false;
        const auto applied=scene.last_committed();if (!applied) return false;
        armed=true;blackout=false;admission=Admission{{applied->request_stamp,applied->applied_revision},1,1,100};return true;
    }
};
struct Token {std::array<char,18> bytes{};std::size_t size{};std::string_view view() const noexcept {return {bytes.data(),size};}};
static Result<Token> token(std::uint32_t id) noexcept {
    Token t;const int n=id?std::snprintf(t.bytes.data(),t.bytes.size(),"preset-%04u",id):std::snprintf(t.bytes.data(),t.bytes.size(),"Manual");
    if (n<=0 || static_cast<std::size_t>(n)>=t.bytes.size()) return Result<Token>::failure(Status::invalid);
    t.size=static_cast<std::size_t>(n);return Result<Token>::success(std::move(t));
}
struct IdList {std::array<std::uint32_t,32> ids{7,9};std::uint8_t count{2};};
struct Selection {
    Catalog catalog;std::uint64_t runtime_epoch;IdList options;std::uint32_t selected;
    std::size_t option_count() const noexcept {return std::size_t{options.count}+1;}
    Result<Token> option(std::size_t i) const noexcept {return i<option_count() && i<=options.ids.size()?token(i?options.ids[i-1]:0):Result<Token>::failure(Status::invalid);}
    Result<Token> state() const noexcept {return token(selected);}
};
struct Access {
    IdList ids;Status outcome{ok};
    Result<Selection> snapshot_selection(const Root&,Request r) noexcept {
        return outcome==ok?Result<Selection>::success(Selection{r.catalog,r.runtime_epoch,ids,0}):Result<Selection>::failure(outcome);
    }
};
struct Native {
    Root& root;bool session_ok{true},closed_ok{},subs_allowed{true};K denied{K::light_cleanup};
    std::uint64_t now_us() const noexcept {return root.now;}
    bool verified(std::uint64_t s,const MqttTopics&) const noexcept {return s==10 && session_ok;}
    bool closed(std::uint64_t) const noexcept {return closed_ok;}
    bool permits_publish(const Request& r,K k) const noexcept {return r.peer.principal==1 && k!=denied;}
    bool permits_publish(std::uint64_t,K k,std::string_view) const noexcept {return k!=denied;}
    bool permits_subscribe(std::uint64_t,TopicRole,std::string_view) const noexcept {return subs_allowed;}
};
struct Port {
    PublicationTicket ticket{};SubscriptionTicket sub{};unsigned pubs{},subs{};K kind{};
    std::array<char,1200> bytes{};std::size_t size{};std::array<char,96> topic{};std::size_t topic_size{};bool fail{};
    Result<std::uint16_t> publish(std::string_view t,PublicationView v) noexcept {
        ++pubs;ticket=v.ticket;kind=v.kind;size=v.payload.size();topic_size=t.size();
        if(fail || size>bytes.size() || topic_size>topic.size() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::driver_fault);
        for(std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        for(std::size_t i=0;i<topic_size;++i) topic[i]=t[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
    Result<std::uint16_t> subscribe(std::string_view,SubscriptionTicket t,unsigned qos) noexcept {
        ++subs;sub=t;return qos==1?Result<std::uint16_t>::success(std::uint16_t{9}):Result<std::uint16_t>::failure(Status::invalid);
    }
    std::string_view payload() const noexcept {return {bytes.data(),size};}
    std::string_view topic_view() const noexcept {return {topic.data(),topic_size};}
};
using Startup=MqttInitialPublication<1200,Root,Access,Native,Request>;
template<class T> concept HasRawLane=requires(T& t){t.lane();};
template<class T> concept HasRawGate=requires(T& t){t.gate();};
static_assert(!HasRawLane<Startup> && !HasRawGate<Startup>);
struct Fixture {
    Root root;Access access{};Native native{root};Port port;Startup startup;std::array<char,1200> scratch{};
    explicit Fixture(const MqttTopics& t,Request request={}) noexcept :startup(root,access,native,request,t,100) {}
    bool pub() noexcept {
        return startup.stage(scratch)==ok && startup.send(port)==ok && startup.ack(port.ticket,9)==ok;
    }
    bool subscribed() noexcept {
        if(startup.begin()!=ok || !pub()) return false;
        for(unsigned i=0;i<3;++i) if(startup.subscribe(port)!=ok || startup.suback(port.sub,9,1)!=ok) return false;
        return true;
    }
    bool bound() noexcept {return subscribed() && startup.bind()==ok;}
    bool configured() noexcept {return bound() && pub() && pub();}
    bool online_staged() noexcept {return configured() && pub() && pub() && startup.stage()==ok;}
};
// Independent gate checks the actual reference received, not just its bytes.
// Shared bridges must borrow this exact immutable owner and keep clock state.
struct SharedGate {
    Root& root;const MqttTopics& topics;const Request owned{};
    unsigned exact_checks{};
    const Request& request() const & noexcept {return owned;}
    const Request& request() const &&=delete;
    std::uint64_t now_us() const noexcept {return root.now;}
    bool permits_publish(const Request& r,K) noexcept {++exact_checks;return &r==&owned;}
    bool permits_publish(std::uint64_t session,K kind,std::string_view topic) const noexcept {
        auto role=MqttTopics::publication_role(kind);
        if (!role.ok()) return false;
        auto expected=topics.topic(*role.get());
        return session==owned.peer.session && expected.ok() && expected.get()->view()==topic;
    }
};
using SharedLane=MqttPublication<1200>;
using SharedConfig=MqttPresetPublication<Root,Access,SharedGate,Request,SharedLane,PresetDiscoveryWire,true>;
using SharedState=MqttPresetPublication<Root,Access,SharedGate,Request,SharedLane,PresetStateWire,true>;
using OwnedConfig=MqttPresetPublication<Root,Access,SharedGate,Request,SharedLane,PresetDiscoveryWire>;
using OwnedState=MqttPresetPublication<Root,Access,SharedGate,Request,SharedLane>;
static_assert(std::is_constructible_v<SharedState,const Root&,Access&,SharedGate&,SharedLane&>);
static_assert(!std::is_constructible_v<SharedState,const Root&,Access&,SharedGate&,Request,SharedLane&>);
static_assert(!std::is_constructible_v<SharedState,const Root&,Access&,SharedGate&&,SharedLane&>);
static_assert(!std::is_move_constructible_v<Startup>);
using InitialGuard=MqttCoherentGate<Root,Access,Native,Request>;
using InitialLane=MqttBootstrap<1200,InitialGuard>;
using InitialBase=MqttCoherentStartup<1200,Root,Access,Native,Request,const BasicEffectWire>;
using InitialConfig=MqttPresetPublication<Root,Access,InitialGuard,Request,InitialLane,PresetDiscoveryWire,true>;
using InitialState=MqttPresetPublication<Root,Access,InitialGuard,Request,InitialLane,PresetStateWire,true>;
static_assert(std::is_same_v<decltype(std::declval<const InitialGuard&>().request()),const Request&>);
struct Names {
    std::array<std::string_view,3> entries{"solid","pulse","noise"};std::size_t size{3};
    std::size_t count() const noexcept {return size;}
    std::string_view name(std::size_t i) const noexcept {return i<entries.size()?entries[i]:std::string_view{};}
};
int main() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    const auto other=MqttTopics::make({2},"homeassistant");CHECK(other.ok());
    std::array<char,1200> scratch{};
    constexpr std::string_view expected=R"({"name":"LED Strip","unique_id":"luma-01000000000000000000000000000000-light","schema":"json","command_topic":"luma/01000000000000000000000000000000/v1/light/set","state_topic":"luma/01000000000000000000000000000000/v1/light/state","availability_topic":"luma/01000000000000000000000000000000/v1/availability","payload_available":"online","payload_not_available":"offline","brightness":true,"brightness_scale":255,"supported_color_modes":["rgb"],"effect":true,"optimistic":false,"transition":false,"retain":false,"qos":1,"device":{"identifiers":["luma-01000000000000000000000000000000"],"name":"Luma Controller","manufacturer":"Luma"},"effect_list":["candidate-solid","candidate-gradient","candidate-pulse","candidate-noise"]})";
    auto n=LightDiscovery::encode(topics,basic_effect_wire,scratch);CHECK(n.ok() && *n.get()==expected.size());
    CHECK(std::string_view(scratch.data(),*n.get())==expected && LightDiscovery::matches(topics,basic_effect_wire,expected));
    CHECK(!LightDiscovery::matches(*other.get(),basic_effect_wire,expected));
    CHECK(!LightDiscovery::matches(topics,basic_effect_wire,expected.substr(0,expected.size()-1)));
    CHECK(!LightDiscovery::matches(topics,basic_effect_wire,{scratch.data(),expected.size()+1}));
    CHECK(LightDiscovery::encode(topics,basic_effect_wire,std::span<char>(scratch).first(expected.size())).ok());
    for(std::size_t len=0;len<expected.size();++len) {
        scratch.fill('~');auto r=LightDiscovery::encode(topics,basic_effect_wire,std::span<char>(scratch).first(len));
        CHECK(r.status()==Status::resource_limit && scratch[len]=='~');
    }
    {Names names;CHECK(LightDiscovery::encode(topics,names,scratch).ok());
     names.size=0;CHECK(LightDiscovery::encode(topics,names,scratch).status()==Status::resource_limit);
     names.size=129;CHECK(LightDiscovery::encode(topics,names,scratch).status()==Status::resource_limit);
     names.size=3;names.entries[1]="solid";CHECK(LightDiscovery::encode(topics,names,scratch).status()==Status::invalid);
     for(auto bad:{"","1solid","x\"y","x\\y","x\ny","Solid","abcdefghijklmnopqrstuvwxyz1234567"}) {
        names.entries[1]=bad;CHECK(LightDiscovery::encode(topics,names,scratch).status()==Status::invalid);}}
    CHECK(basic_effect_wire.count()==4 && basic_effect_wire.name(4).empty());
    CHECK(basic_effect_wire.decode("Solid").status()==Status::invalid && basic_effect_wire.decode("candidate-unknown").status()==Status::unsupported);
    CHECK(basic_effect_wire(static_cast<EffectId>(255)).empty());
    CHECK(basic_effect_wire.decode("candidate-sol").status()==Status::unsupported);
    for(const auto& def:luma::effects::basic_definitions) {
        const auto name=basic_effect_wire(def.selection);auto id=basic_effect_wire.decode(name);
        CHECK(id.ok() && *id.get()==def.selection && name==def.descriptor.id);
        EffectSelection selection{};selection.id=def.selection;
        if (selection.id==EffectId::pulse || selection.id==EffectId::noise) selection.period_ms=1000;
        auto prepared=luma::effects::PreparedBasicEffect::prepare_scene(selection,3,{1,2,3});CHECK(prepared.ok());
        std::array<luma::domain::LinearRgb16,3> out{};
        CHECK(prepared.get()->render_scene(out.size(),[&](std::size_t i,luma::domain::LinearRgb16 c) noexcept {out[i]=c;})==ok);
        Fixture f(topics);CHECK(f.root.lit(120,selection) && f.configured());
        CHECK(f.startup.stage(f.scratch)==ok && f.startup.send(f.port)==ok && f.port.kind==K::light_state);
        auto state=f.root.applied_light_report(7);auto resolver=basic_effect_wire;
        CHECK(state.ok() && MqttLightState::matches(*state.get(),resolver,f.port.payload()) && f.port.payload().find(name)!=std::string_view::npos);
        CHECK(f.startup.ack(f.port.ticket,9)==ok && f.pub() && f.pub() && f.startup.ready());
    }
    {Fixture f(topics);CHECK(!f.startup.ready() && f.startup.stage()==Status::conflict && f.startup.bind()==Status::conflict);
     CHECK(f.subscribed() && f.startup.phase()==P::light_config && f.startup.stage(f.scratch)==Status::conflict);
     CHECK(f.startup.bind()==ok && f.startup.bind()==Status::busy);
     CHECK(f.startup.stage(std::span<char>(f.scratch).first(expected.size()-1))==Status::resource_limit && !f.startup.pending());
     CHECK(f.startup.stage(f.scratch)==ok && f.startup.stage(f.scratch)==Status::busy);f.scratch.fill('x');
     CHECK(f.startup.send(f.port)==ok && f.port.payload()==expected && f.port.kind==K::light_config);
     auto topic=topics.topic(TopicRole::light_config);CHECK(topic.ok() && f.port.topic_view()==topic.get()->view());
     CHECK(f.startup.ack(f.port.ticket,8)==Status::conflict && f.startup.pending() && !f.startup.ready());
     CHECK(f.startup.ack(f.port.ticket,9)==ok && f.startup.phase()==P::preset_config);
     CHECK(f.pub() && f.port.kind==K::preset_config && f.port.payload().find("Manual")!=std::string_view::npos);
     CHECK(f.pub() && f.port.kind==K::light_state && f.port.payload()==R"({"state":"OFF"})");
     CHECK(f.pub() && f.port.kind==K::preset_state && f.port.payload()=="Manual" && !f.startup.ready());
     CHECK(f.pub() && f.port.kind==K::online && f.port.payload()=="online" && f.startup.ready() && f.port.pubs==6 && f.port.subs==3);
     f.access.ids.ids[1]=11;CHECK(!f.startup.ready() && f.startup.phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.bound() && f.startup.stage(f.scratch)==ok);auto before=f.port.pubs;
     f.access.ids.ids[1]=11;CHECK(f.startup.send(f.port)==Status::conflict && f.port.pubs==before && f.startup.phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.bound() && f.startup.stage(f.scratch)==ok && f.startup.send(f.port)==ok);
     f.native.denied=K::light_config;CHECK(f.startup.ack(f.port.ticket,9)==Status::unauthorized && f.startup.phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.bound() && f.startup.stage(f.scratch)==ok);f.root.now=100;
     CHECK(f.startup.send(f.port)==Status::timeout && f.startup.phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.online_staged());f.native.subs_allowed=false;auto before=f.port.pubs;
     CHECK(f.startup.send(f.port)==Status::unauthorized && f.port.pubs==before && !f.startup.ready());}
    {Fixture f(topics);CHECK(f.online_staged() && f.startup.send(f.port)==ok);f.root.ready=false;
     CHECK(f.startup.ack(f.port.ticket,9)==Status::conflict && !f.startup.ready());}
    {Fixture f(topics);CHECK(f.bound() && f.startup.stage(f.scratch)==ok);f.port.fail=true;
     CHECK(f.startup.send(f.port)==Status::driver_fault && f.startup.phase()==P::close_required);
     CHECK(f.startup.confirm_closed(10)==Status::busy);f.native.closed_ok=true;CHECK(f.startup.confirm_closed(10)==ok && f.startup.begin()==Status::invalid);}
    {Root root;Access access{};SharedGate gate{root,topics};SharedLane lane{100};Port port;
     MqttTopicPort routed{topics,gate,port};
     SharedConfig config{root,access,gate,lane,PresetDiscoveryWire{topics}};
     SharedState state{root,access,gate,lane};
     CHECK(lane.begin(10,1)==ok && config.stage(scratch)==ok);
     CHECK(config.send(routed)==ok && config.ack(port.ticket,9)==ok && port.kind==K::preset_config);
     root.now=2;CHECK(state.stage()==ok && state.send(routed)==ok && state.ack(port.ticket,9)==ok && port.payload()=="Manual");
     CHECK(gate.exact_checks==12);
     // The same state bridge keeps its monotonic observation state.
     root.now=1;CHECK(state.stage()==Status::conflict && !lane.active());}
    {Request source;Fixture f(topics,source);source.peer.session=11;source.peer.principal=9;
     source.runtime_epoch=88;source.expires_us=1;source.catalog={3,4};source.preset_id=12;
     CHECK(f.configured());CHECK(f.pub() && f.pub() && f.pub() && f.startup.ready());}
    CHECK(sizeof(SharedConfig)<sizeof(OwnedConfig) && sizeof(SharedState)<sizeof(OwnedState));
    CHECK(sizeof(Startup)<=sizeof(InitialBase)+sizeof(InitialConfig)+sizeof(InitialState)+sizeof(void*));
    std::printf("request=%zu B; config owned/shared=%zu/%zu B; state owned/shared=%zu/%zu B\n",
        sizeof(Request),sizeof(OwnedConfig),sizeof(SharedConfig),sizeof(OwnedState),sizeof(SharedState));
    std::printf("%u checks; light discovery=%zu B; startup=%zu B\n",checks,expected.size(),sizeof(Startup));
    std::printf("JSON=%.*s\n",static_cast<int>(expected.size()),expected.data());
}
