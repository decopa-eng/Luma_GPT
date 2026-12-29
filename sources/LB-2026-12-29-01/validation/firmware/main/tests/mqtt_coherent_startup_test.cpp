#include "mqtt_coherent_startup.hpp"
#include "mqtt_preset_publication.hpp"
#include "applied_light_observation.hpp"
#include "luma/control/light_scene_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::control;
using namespace luma::network;
constexpr auto ok=Status::ok;
using K=PublicationKind;
using P=BootstrapPhase;
static unsigned checks{};
#define CHECK(...) do {++checks;if (!(__VA_ARGS__)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)
// Actual intent/scene owner, wire and lane; Root/catalog/native interfaces are fixtures.
enum class Transport {mqtt,home_assistant,rest};
struct Peer {Transport transport{Transport::home_assistant};std::uint64_t principal{1},session{10};};
struct Catalog {std::uint64_t epoch{2},generation{3};bool operator==(const Catalog&) const noexcept=default;};
struct Request {Peer peer;std::uint64_t runtime_epoch{7},expires_us{100};Catalog catalog;std::uint32_t preset_id{};};
struct Key {ControlStamp request;std::uint64_t applied_revision;};
struct Admission {Key scene;std::uint64_t model_generation,resource_generation,expires_us;};
struct Root {
    LightIntentOwner<> owner{7,200,{1,2,3}};LightSceneOwner<> scene{owner};
    std::optional<Admission> admission;bool armed{},blackout{true},ready{true};std::uint64_t now{1};
    std::uint32_t selected{};Catalog catalog{};
    auto intent() const noexcept {return std::optional{owner.snapshot()};}
    bool selection_report_ready(std::uint64_t e) const noexcept {return ready && e==7;}
    PresetReference reported_selection(std::uint64_t e,std::uint64_t g) const noexcept {
        return ready && selected && catalog==Catalog{e,g}?PresetReference{e,g,selected}:PresetReference{};
    }
    Result<AppliedLightReport> applied_light_report(std::uint64_t e) const noexcept {
        if (!selection_report_ready(e)) return Result<AppliedLightReport>::failure(Status::conflict);
        return observe_applied_light(owner.snapshot(),scene.last_committed(),admission,armed,blackout,now);
    }
    bool lit(std::uint8_t effective) noexcept {
        auto s=owner.snapshot().stamp;
        if (owner.apply({PowerIntent::on,{},{}},{s.epoch,s.off_fence,s.revision})!=ok) return false;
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
    Root& root;IdList ids;Status outcome{ok};unsigned reads{};bool wrong_stamp{},wrong_selected{};
    void (*during)(Root&) noexcept {};
    Result<Selection> snapshot_selection(const Root&,Request r) noexcept {
        ++reads;if(outcome!=ok) return Result<Selection>::failure(outcome);
        if (root.catalog!=r.catalog) return Result<Selection>::failure(Status::conflict);
        Selection s{root.catalog,r.runtime_epoch,ids,root.selected};
        if(wrong_stamp) ++s.catalog.generation;
        if(wrong_selected) s.selected=7;
        if(during) during(root);
        return Result<Selection>::success(std::move(s));
    }
};
struct Native {
    Root& root;bool allowed{true},topic_allowed{true},session_ok{true},closed_ok{},subs_allowed{true};K denied{K::light_cleanup};
    unsigned request_checks{};unsigned deny_at{};
    std::uint64_t now_us() const noexcept {return root.now;}
    bool verified(std::uint64_t s,const MqttTopics&) const noexcept {return s==10 && session_ok;}
    bool closed(std::uint64_t) const noexcept {return closed_ok;}
    bool permits_publish(const Request& r,K k) noexcept {++request_checks;return allowed && r.peer.principal==1 && k!=denied && request_checks!=deny_at;}
    bool permits_publish(std::uint64_t,K,std::string_view) const noexcept {return topic_allowed;}
    bool permits_subscribe(std::uint64_t,TopicRole,std::string_view) const noexcept {return subs_allowed;}
};
struct Resolve {std::string_view name{"Solid"};std::string_view operator()(EffectId) const noexcept {return name;}};
struct Port {
    PublicationTicket ticket{};SubscriptionTicket sub{};unsigned pubs{},subs{};std::array<char,1200> bytes{};std::size_t size{};bool fail{};
    Result<std::uint16_t> publish(std::string_view topic,PublicationView v) noexcept {
        ++pubs;ticket=v.ticket;size=v.payload.size();
        if(fail || size>bytes.size() || topic.empty() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::driver_fault);
        for(std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
    Result<std::uint16_t> subscribe(std::string_view,SubscriptionTicket t,unsigned qos) noexcept {
        ++subs;sub=t;return qos==1?Result<std::uint16_t>::success(std::uint16_t{9}):Result<std::uint16_t>::failure(Status::invalid);
    }
    std::string_view payload() const noexcept {return {bytes.data(),size};}
};
using Startup=MqttCoherentStartup<1200,Root,Access,Native,Request,Resolve>;
struct Fixture {
    Root root;Access access{root,{}};Native native{root};Resolve names;Port port;Request req;const MqttTopics& topics;
    Startup startup;std::array<char,1200> scratch{};
    explicit Fixture(const MqttTopics& t,Request r={}) noexcept :req(r),topics(t),startup(root,access,native,req,t,names,100) {}
    auto& lane() noexcept {return startup.lane();}
    auto& gate() noexcept {return startup.gate();}
    bool pub(K k,std::string_view text,PublicationVersion v={}) noexcept {
        auto validate=[](PublicationView) noexcept {return ok;}; // availability/light config fixture only
        return lane().stage(10,k,v,text,100,root.now)==ok && lane().send(10,root.now,validate,port)==ok && lane().ack(port.ticket,9,root.now,validate)==ok;
    }
    bool subscribed() noexcept {
        if(lane().begin(10,100,1)!=ok || !pub(K::offline,"offline")) return false;
        for(unsigned i=0;i<3;++i) if(lane().subscribe(10,port)!=ok || lane().suback(port.sub,9,1)!=ok) return false;
        return true;
    }
    bool bound() noexcept {return subscribed() && startup.bind()==ok;}
    bool configured() noexcept {
        if(!bound() || !pub(K::light_config,"light config fixture",*gate().version())) return false;
        MqttPresetPublication config{root,access,gate(),req,lane(),PresetDiscoveryWire{topics}};
        return config.stage(scratch)==ok && config.send(port)==ok && config.ack(port.ticket,9)==ok;
    }
    bool staged() noexcept {return configured() && startup.stage_light(scratch)==ok;}
    bool sent() noexcept {return staged() && startup.send_light(port)==ok;}
};
int main() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    {Fixture f(topics);CHECK(f.startup.bind()==Status::conflict && !f.gate().version());CHECK(f.subscribed());
     CHECK(f.gate().fresh(10,{})==Status::conflict && f.startup.stage_light(f.scratch)==Status::conflict);
     CHECK(f.startup.bind()==ok && f.startup.bind()==Status::busy);
     auto version=*f.gate().version();CHECK(version==PublicationVersion{7,0,2,3,0,0});
     CHECK(f.gate().fresh(10,version)==ok && f.gate().fresh(11,version)==Status::conflict);
     CHECK(!f.gate().permits_publish(10,K::light_state,"wrong") && !f.gate().permits_subscribe(10,TopicRole::light_state,"wrong"));
     auto wrong=f.req;++wrong.peer.principal;CHECK(!f.gate().permits_publish(wrong,K::light_state));
     CHECK(f.pub(K::light_config,"config",version));
     MqttPresetPublication config{f.root,f.access,f.gate(),f.req,f.lane(),PresetDiscoveryWire{topics}};
     CHECK(config.stage(f.scratch)==ok && config.send(f.port)==ok && config.ack(f.port.ticket,9)==ok);
     CHECK(f.startup.stage_light(std::span<char>(f.scratch).first(14))==Status::resource_limit && !f.lane().pending());
     CHECK(f.startup.stage_light(f.scratch)==ok);f.scratch.fill('x');
     CHECK(f.startup.stage_light(f.scratch)==Status::busy && f.startup.send_light(f.port)==ok && f.port.payload()==R"({"state":"OFF"})");
     CHECK(f.startup.ack_light({11,f.port.ticket.sequence},9)==Status::conflict && f.lane().pending());
     CHECK(f.startup.ack_light(f.port.ticket,8)==Status::conflict && f.lane().pending());
     CHECK(f.startup.ack_light(f.port.ticket,9)==ok && f.lane().phase()==P::preset_state);
     MqttPresetPublication state{f.root,f.access,f.gate(),f.req,f.lane()};
     CHECK(state.stage()==ok && state.send(f.port)==ok && f.port.payload()=="Manual" && state.ack(f.port.ticket,9)==ok);
     CHECK(f.pub(K::online,"online",version) && f.lane().commands_ready(10));
     f.access.ids.ids[1]=11;CHECK(!f.lane().commands_ready(10) && f.lane().phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.root.lit(120) && f.sent());
     CHECK(f.port.payload()==R"({"state":"ON","brightness":120,"color_mode":"rgb","color":{"r":1,"g":2,"b":3},"effect":"Solid"})");
     CHECK(f.startup.ack_light(f.port.ticket,9)==ok);}
    {Fixture f(topics);CHECK(f.root.lit(120) && f.staged());auto before=f.port.pubs;CHECK(f.root.lit(130));
     CHECK(f.startup.send_light(f.port)==Status::conflict && f.port.pubs==before && f.lane().phase()==P::close_required);}
    {Fixture f(topics);CHECK(f.root.lit(120) && f.sent() && f.root.lit(130));CHECK(f.startup.ack_light(f.port.ticket,9)==Status::conflict && !f.lane().active());}
    {Fixture f(topics);CHECK(f.staged());f.access.ids.ids[1]=11;auto before=f.port.pubs;CHECK(f.startup.send_light(f.port)==Status::conflict && f.port.pubs==before);}
    {Fixture f(topics);CHECK(f.sent());f.access.ids.ids[1]=11;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::conflict && !f.lane().active());}
    {Fixture f(topics);CHECK(f.staged());f.access.ids.count=1;CHECK(f.startup.send_light(f.port)==Status::conflict);}
    {Fixture f(topics);CHECK(f.staged());f.root.selected=7;CHECK(f.startup.send_light(f.port)==Status::conflict);}
    {Fixture f(topics);CHECK(f.sent());f.access.outcome=Status::busy;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::busy && !f.lane().active());}
    {Fixture f(topics);CHECK(f.staged());f.native.denied=K::light_state;CHECK(f.startup.send_light(f.port)==Status::unauthorized && !f.lane().active());}
    {Fixture f(topics);CHECK(f.staged());f.native.denied=K::preset_config;CHECK(f.startup.send_light(f.port)==Status::unauthorized && !f.lane().active());}
    {Fixture f(topics);CHECK(f.sent());f.native.subs_allowed=false;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::unauthorized && !f.lane().active());}
    {Fixture f(topics);CHECK(f.sent());f.native.topic_allowed=false;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::unauthorized);}
    {Fixture f(topics);CHECK(f.sent());f.native.session_ok=false;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::unauthorized);}
    {Fixture f(topics);CHECK(f.root.lit(120) && f.staged());f.names.name="Other";CHECK(f.startup.send_light(f.port)==Status::conflict);}
    {Fixture f(topics);CHECK(f.root.lit(120) && f.sent());f.names.name="Other";CHECK(f.startup.ack_light(f.port.ticket,9)==Status::conflict);}
    {Fixture f(topics);CHECK(f.staged());f.root.now=100;CHECK(f.startup.send_light(f.port)==Status::timeout && !f.lane().active());}
    {Fixture f(topics);CHECK(f.sent());f.root.now=0;CHECK(f.startup.ack_light(f.port.ticket,9)==Status::conflict && !f.lane().active());}
    {Fixture f(topics);CHECK(f.staged());f.port.fail=true;CHECK(f.startup.send_light(f.port)==Status::driver_fault && f.lane().phase()==P::close_required);
     CHECK(f.lane().confirm_closed(10)==Status::busy);f.native.closed_ok=true;CHECK(f.lane().confirm_closed(10)==ok);CHECK(f.lane().begin(11,100,1)==Status::unauthorized);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.count=33;CHECK(f.startup.bind()==Status::resource_limit);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.ids[1]=7;CHECK(f.startup.bind()==Status::invalid);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.ids[0]=0;CHECK(f.startup.bind()==Status::invalid);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.ids[1]=UINT32_MAX;CHECK(f.startup.bind()==Status::invalid);}
    {Fixture f(topics);CHECK(f.subscribed());f.root.selected=11;CHECK(f.startup.bind()==Status::conflict);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.wrong_selected=true;CHECK(f.startup.bind()==Status::conflict);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.wrong_stamp=true;CHECK(f.startup.bind()==Status::conflict);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.during=[](Root& r) noexcept {(void)r.lit(120);};CHECK(f.startup.bind()==Status::conflict);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.during=[](Root& r) noexcept {r.now=100;};CHECK(f.startup.bind()==Status::timeout);}
    {Fixture f(topics);CHECK(f.subscribed());f.native.deny_at=f.native.request_checks+2;CHECK(f.startup.bind()==Status::unauthorized);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.during=[](Root& r) noexcept {r.now=0;};CHECK(f.startup.bind()==Status::conflict);f.access.during=nullptr;f.root.now=2;CHECK(f.startup.bind()==Status::conflict);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.count=0;CHECK(f.startup.bind()==ok);}
    {Fixture f(topics);CHECK(f.subscribed());f.access.ids.count=32;for(std::size_t i=0;i<32;++i) f.access.ids.ids[i]=static_cast<std::uint32_t>(i+1);CHECK(f.startup.bind()==ok);}
    {Request r;r.peer.transport=Transport::rest;Fixture f(topics,r);CHECK(f.lane().begin(10,100,1)==Status::unauthorized && f.access.reads==0);}
    {Fixture f(topics);CHECK(!f.startup.gate().retired_publication({10,1},9,"unused"));}
    std::printf("%u checks; coherent gate=%zu B; startup=%zu B\n",checks,sizeof(MqttCoherentGate<Root,Access,Native,Request>),sizeof(Startup));
}
