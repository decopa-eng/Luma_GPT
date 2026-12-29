#include "mqtt_preset_publication.hpp"
#include "luma/network/mqtt_bootstrap.hpp"
#include <cstdio>
#include <optional>

using namespace luma::app;
using namespace luma::network;
using luma::contracts::Status;
using luma::contracts::Result;
constexpr auto ok=Status::ok;
static unsigned checks{};
#define CHECK(c) do {++checks;if (!(c)) {std::fprintf(stderr,"check %u failed at %d\n",checks,__LINE__);return 2;}} while(false)
// Interface fixtures, not actual RuntimeRoot/PresetCatalogAccess or a broker.
enum class Transport { mqtt, home_assistant, rest };
struct Peer { Transport transport{Transport::home_assistant};std::uint64_t principal{1},session{10}; };
struct Catalog {std::uint64_t epoch{2},generation{3};bool operator==(const Catalog&) const noexcept=default;};
struct Request {Peer peer;std::uint64_t runtime_epoch{1},expires_us{100};Catalog catalog;std::uint32_t preset_id{};};
struct Stamp {std::uint64_t epoch{1},revision{4},off_fence{5};};
struct Intent {Stamp stamp;bool protection_latched{},terminal_fault{};};
struct Reference {std::uint64_t catalog_epoch{},generation{};std::uint32_t id{};bool empty() const noexcept {return id==0;}};
struct Root {
    Intent state{};bool ready{true},present{true};std::uint32_t selected{7};Catalog catalog{};
    auto intent() const noexcept {return present?std::optional{state}:std::optional<Intent>{};}
    bool selection_report_ready(std::uint64_t epoch) const noexcept {return ready && epoch==state.stamp.epoch;}
    Reference reported_selection(std::uint64_t epoch,std::uint64_t generation) const noexcept {
        return ready && catalog==Catalog{epoch,generation} && selected?Reference{epoch,generation,selected}:Reference{};
    }
};
struct Token {std::string_view bytes;std::string_view view() const noexcept {return bytes;}};
struct Snapshot {
    Catalog catalog;std::uint64_t runtime_epoch;std::uint32_t selected;std::string_view payload;
    std::array<std::string_view,33> options{"Manual","preset-0007","preset-4294967294"};std::size_t count{3};
    std::size_t option_count() const noexcept {return count;}
    Result<Token> option(std::size_t i) const noexcept {return i<options.size()?Result<Token>::success(Token{options[i]}):Result<Token>::failure(Status::invalid);}
    Result<Token> state() const noexcept {return payload.empty()?Result<Token>::failure(Status::invalid):Result<Token>::success(Token{payload});}
};
struct Gate {
    std::uint64_t time{1};bool allowed{true};unsigned calls{},deny_at{};PublicationKind kind{PublicationKind::preset_state};bool topic_allowed{true};
    std::uint64_t now_us() const noexcept {return time;}
    bool permits_publish(const Request& r,PublicationKind k) noexcept {
        ++calls;return allowed && calls!=deny_at && r.peer.principal==1 && r.peer.session==10 && k==kind;
    }
    bool permits_publish(std::uint64_t session,PublicationKind k,std::string_view topic) const noexcept {
        return topic_allowed && session==10 && k==PublicationKind::preset_config && topic=="homeassistant/select/luma-01000000000000000000000000000000/preset/config";
    }
};
struct Access {
    Root& root;Gate& gate;unsigned reads{};Status outcome{ok};bool wrong_stamp{},wrong_selection{},empty_payload{},changed_bytes{},changed_options{};
    void (*during)(Root&,Gate&) noexcept {};
    Result<Snapshot> snapshot_selection(const Root&,Request r) noexcept {
        ++reads;
        if (outcome!=ok) return Result<Snapshot>::failure(outcome);
        if (r.catalog!=root.catalog) return Result<Snapshot>::failure(Status::conflict);
        Snapshot s{root.catalog,r.runtime_epoch,root.selected,root.selected?"preset-0007":"Manual"};
        if(wrong_stamp) ++s.catalog.generation;
        if(wrong_selection) ++s.selected;
        if(empty_payload) s.payload={};
        if(changed_bytes) s.payload="preset-0008";
        if(changed_options) s.options[2]="preset-0008";
        if(during) during(root,gate);
        return Result<Snapshot>::success(std::move(s));
    }
};
struct Port {
    unsigned calls{};PublicationTicket ticket{};PublicationVersion version{};std::array<char,1200> bytes{};std::size_t size{};
    Result<std::uint16_t> publish(PublicationView v) noexcept {
        ++calls;ticket=v.ticket;version=v.version;size=v.payload.size();
        if (size>bytes.size()) return Result<std::uint16_t>::failure(Status::resource_limit);
        for(std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        return Result<std::uint16_t>::success(std::uint16_t{9});
    }
    Result<std::uint16_t> publish(std::string_view topic,PublicationView v) noexcept {
        if(topic!="homeassistant/select/luma-01000000000000000000000000000000/preset/config" || v.kind!=PublicationKind::preset_config || !v.retain || v.qos!=1)
            return Result<std::uint16_t>::failure(Status::invalid);
        return publish(v);
    }
    std::string_view payload() const noexcept {return {bytes.data(),size};}
};
struct Fixture {
    Root root;Gate gate;Access access{root,gate};Request req;MqttPublication<17> lane{100};Port port;
    auto bridge() noexcept {return MqttPresetPublication{root,access,gate,req,lane};}
    Status begin() noexcept {return lane.begin(10,gate.time);}
};
struct DiscoveryFixture {
    Root root;Gate gate;Access access{root,gate};Request req;MqttPublication<1200> lane{100};Port port;const MqttTopics& topics;
    explicit DiscoveryFixture(const MqttTopics& t) noexcept : topics(t) {gate.kind=PublicationKind::preset_config;}
    auto bridge() noexcept {return MqttPresetPublication{root,access,gate,req,lane,PresetDiscoveryWire{topics}};}
    auto routed() noexcept {return MqttTopicPort{topics,gate,port};}
};
static int discovery_tests() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    constexpr std::string_view expected=R"({"name":"Preset","unique_id":"luma-01000000000000000000000000000000-preset","command_topic":"luma/01000000000000000000000000000000/v1/preset/set","state_topic":"luma/01000000000000000000000000000000/v1/preset/state","availability_topic":"luma/01000000000000000000000000000000/v1/availability","payload_available":"online","payload_not_available":"offline","optimistic":false,"retain":false,"qos":1,"device":{"identifiers":["luma-01000000000000000000000000000000"],"name":"Luma Controller","manufacturer":"Luma"},"options":["Manual","preset-0007","preset-4294967294"]})";
    std::array<char,1200> scratch{};Snapshot s{{},1,7,"preset-0007"};
    auto encoded=PresetDiscovery::encode(topics,s,scratch);CHECK(encoded.ok() && *encoded.get()==expected.size());
    CHECK(std::string_view(scratch.data(),*encoded.get())==expected && PresetDiscovery::matches(topics,s,expected));
    CHECK(PresetDiscovery::encode(topics,s,std::span<char>(scratch).first(expected.size())).ok());
    CHECK(PresetDiscovery::encode(topics,s,std::span<char>(scratch).first(expected.size()-1)).status()==Status::resource_limit);
    CHECK(!PresetDiscovery::matches(topics,s,expected.substr(0,expected.size()-1)));
    CHECK(!PresetDiscovery::matches(topics,s,std::string_view(scratch.data(),expected.size()+1)));
    for(auto bad:{"preset-0000","preset-00007","preset-4294967295","preset-9999999999","preset-0","preset-000x","Manual"}) {
        s.options[1]=bad;CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::invalid);
    }
    s.options[1]="preset-0007";s.options[2]="preset-0007";CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::invalid);
    s.options[2]="preset-0006";CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::invalid);
    s.options[2]="preset-4294967294";s.selected=9;CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::conflict);
    s.selected=7;s.options[0]="manual";CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::invalid);
    s.options[0]="Manual";s.count=34;CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::resource_limit);
    s.count=0;CHECK(PresetDiscovery::encode(topics,s,scratch).status()==Status::resource_limit);
    s.count=1;s.selected=0;CHECK(PresetDiscovery::encode(topics,s,scratch).ok());CHECK(!PresetDiscovery::matches(topics,s,expected));
    std::array<std::array<char,18>,32> tokens{};s.count=33;s.selected=UINT32_MAX-1;
    for(std::size_t i=0;i<tokens.size();++i) {
        auto id=UINT32_MAX-32U+static_cast<std::uint32_t>(i);
        CHECK(std::snprintf(tokens[i].data(),tokens[i].size(),"preset-%u",id)==17);s.options[i+1]={tokens[i].data(),17};
    }
    auto maximum=PresetDiscovery::encode(topics,s,scratch);CHECK(maximum.ok());const auto max_bytes=*maximum.get();
    CHECK(PresetDiscovery::matches(topics,s,{scratch.data(),max_bytes}));
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok);scratch.fill('x');
    CHECK(b.send(p)==ok && f.port.payload()==expected && f.access.reads==2);CHECK(b.ack(f.port.ticket,9)==ok && f.access.reads==3);}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok);f.access.changed_options=true;
    CHECK(b.send(p)==Status::conflict && f.port.calls==0 && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok && b.send(p)==ok);f.access.changed_options=true;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok);f.gate.topic_allowed=false;
    CHECK(b.send(p)==Status::unauthorized && f.port.calls==0 && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok && b.send(p)==ok);f.gate.topic_allowed=false;
    CHECK(b.ack(f.port.ticket,9)==Status::unauthorized && !f.lane.active());}
    {auto other=MqttTopics::make({1},"other");CHECK(other.ok());DiscoveryFixture f{*other.get()};auto b=f.bridge();
    CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==Status::unauthorized && f.access.reads==0);}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok && b.send(p)==ok);f.gate.deny_at=f.gate.calls+2;
    CHECK(b.ack(f.port.ticket,9)==Status::unauthorized && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok);f.access.during=[](Root&,Gate& g) noexcept {g.time=100;};
    CHECK(b.send(p)==Status::timeout && f.port.calls==0 && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok && b.send(p)==ok);++f.root.catalog.generation;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {DiscoveryFixture f{topics};auto b=f.bridge();auto p=f.routed();CHECK(f.lane.begin(10,1)==ok && b.stage(scratch)==ok);f.root.state.protection_latched=true;
    CHECK(b.send(p)==Status::conflict && f.port.calls==0);}
    {DiscoveryFixture f{topics};auto b=f.bridge();CHECK(f.lane.begin(10,1)==ok && b.stage(std::span<char>(scratch).first(8))==Status::resource_limit && !f.lane.pending());}
    {DiscoveryFixture f{topics};MqttPublication<32> lane{100};MqttPresetPublication b{f.root,f.access,f.gate,f.req,lane,PresetDiscoveryWire{topics}};
    CHECK(lane.begin(10,1)==ok && b.stage(scratch)==Status::resource_limit && !lane.pending());}
    std::printf("max discovery=%zu B; config bridge=%zu B; example=%zu B\n",max_bytes,sizeof(DiscoveryFixture{topics}.bridge()),expected.size());
    return 0;
}
// Actual bridge + actual owned lane + topic router; root/access, light bytes,
// native proof and SUBACK/PUBACK are still interface fixtures.
struct BootstrapGate : Gate {
    Root& root;const MqttTopics& topics;
    BootstrapGate(Root& r,const MqttTopics& t) noexcept :root(r),topics(t) {}
    using Gate::permits_publish;
    bool verified(std::uint64_t session,const MqttTopics& t) const noexcept {return session==10 && &t==&topics;}
    bool closed(std::uint64_t) const noexcept {return false;}
    Status fresh(std::uint64_t,PublicationVersion v) const noexcept {
        return root.ready && root.present && !root.state.protection_latched && !root.state.terminal_fault &&
            v==PublicationVersion{root.state.stamp.epoch,root.state.stamp.revision,root.catalog.epoch,root.catalog.generation,root.state.stamp.off_fence,root.selected}?ok:Status::conflict;
    }
    bool permits_publish(std::uint64_t session,PublicationKind k,std::string_view name) const noexcept {
        auto role=MqttTopics::publication_role(k);if(!role.ok()) return false;
        auto topic=topics.topic(*role.get());return topic_allowed && session==10 && topic.ok() && topic.get()->view()==name;
    }
    bool permits_subscribe(std::uint64_t session,TopicRole role,std::string_view name) const noexcept {
        auto topic=topics.topic(role);return session==10 && topic.ok() && topic.get()->view()==name;
    }
};
struct BootstrapPort : Port {
    SubscriptionTicket sub{};
    Result<std::uint16_t> publish(std::string_view,PublicationView v) noexcept {return Port::publish(v);}
    Result<std::uint16_t> subscribe(std::string_view,SubscriptionTicket t,unsigned qos) noexcept {
        sub=t;return qos==1?Result<std::uint16_t>::success(std::uint16_t{9}):Result<std::uint16_t>::failure(Status::invalid);
    }
};
static int bootstrap_bridge_tests() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    for(bool stale:{false,true}) {
        Root root;BootstrapGate gate{root,topics};Access access{root,gate};Request req;BootstrapPort port;
        MqttBootstrap<1200,BootstrapGate> boot{topics,gate,100};std::array<char,1200> scratch{};
        auto validate=[](PublicationView) noexcept {return ok;}; // light/availability fixture only
        constexpr PublicationVersion version{1,4,2,3,5,7};
        auto pub=[&](PublicationKind k,std::string_view bytes,PublicationVersion v) noexcept {
            return boot.stage(10,k,v,bytes,100,gate.time)==ok && boot.send(10,gate.time,validate,port)==ok &&
                boot.ack(port.ticket,9,gate.time,validate)==ok;
        };
        CHECK(boot.begin(10,100,1)==ok && pub(PublicationKind::offline,"offline",{}));
        for(unsigned i=0;i<3;++i) {CHECK(boot.subscribe(10,port)==ok && boot.suback(port.sub,9,1)==ok);}
        CHECK(pub(PublicationKind::light_config,"light config fixture",version));
        gate.kind=PublicationKind::preset_config;
        MqttPresetPublication config{root,access,gate,req,boot,PresetDiscoveryWire{topics}};
        CHECK(config.stage(scratch)==ok && config.send(port)==ok);
        CHECK(port.payload().starts_with("{\"name\":\"Preset\"") && boot.phase()==BootstrapPhase::preset_config);
        if(stale) {access.changed_options=true;CHECK(config.ack(port.ticket,9)==Status::conflict && boot.phase()==BootstrapPhase::close_required && !boot.commands_ready(10));continue;}
        CHECK(config.ack(port.ticket,9)==ok && access.reads==3 && boot.phase()==BootstrapPhase::light_state);
        CHECK(pub(PublicationKind::light_state,"light state fixture",version));gate.kind=PublicationKind::preset_state;
        MqttPresetPublication state{root,access,gate,req,boot};
        CHECK(state.stage()==ok && state.send(port)==ok && port.payload()=="preset-0007");
        CHECK(state.ack(port.ticket,9)==ok && access.reads==6 && boot.phase()==BootstrapPhase::online && !boot.commands_ready(10));
        CHECK(pub(PublicationKind::online,"online",version) && boot.commands_ready(10));
        ++root.state.stamp.off_fence;CHECK(!boot.commands_ready(10) && boot.phase()==BootstrapPhase::close_required);
    }
    return 0;
}
int main() {
    {Fixture f;auto b=f.bridge();CHECK(b.stage()==Status::conflict && f.access.reads==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);
    f.access.during=[](Root&,Gate& g) noexcept {g.time=30;};CHECK(b.send(f.port)==ok);
    f.access.during=nullptr;f.gate.time=20;CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.during=[](Root&,Gate& g) noexcept {g.time=0;};
    CHECK(b.stage()==Status::conflict && !f.lane.active());f.gate.time=2;f.access.during=nullptr;CHECK(b.stage()==Status::conflict);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);CHECK(f.access.reads==1);
    CHECK(b.stage()==Status::busy && f.access.reads==1);CHECK(b.send(f.port)==ok && f.access.reads==2);
    CHECK(f.port.payload()=="preset-0007" && f.port.version==(PublicationVersion{1,4,2,3,5,7}));
    CHECK(b.ack({11,1},9)==Status::conflict && f.lane.pending());CHECK(b.ack(f.port.ticket,8)==Status::conflict && f.lane.pending());
    CHECK(b.ack(f.port.ticket,9)==ok && f.access.reads==3 && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.root.selected=0;
    CHECK(b.send(f.port)==Status::conflict && !f.lane.active() && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);f.root.selected=0;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;f.root.selected=0;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);
    CHECK(f.port.payload()=="Manual" && f.port.version.selected==0 && b.ack(f.port.ticket,9)==ok);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);++f.root.state.stamp.off_fence;
    CHECK(b.send(f.port)==Status::conflict && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);++f.root.state.stamp.revision;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);++f.root.catalog.generation;
    CHECK(b.send(f.port)==Status::conflict && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.access.outcome=Status::busy;
    CHECK(b.send(f.port)==Status::busy && !f.lane.active() && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);f.access.outcome=Status::timeout;
    CHECK(b.ack(f.port.ticket,9)==Status::timeout && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.gate.allowed=false;
    CHECK(b.stage()==Status::unauthorized && f.access.reads==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.gate.allowed=false;
    CHECK(b.send(f.port)==Status::unauthorized && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);f.gate.deny_at=f.gate.calls+2;
    CHECK(b.ack(f.port.ticket,9)==Status::unauthorized && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.gate.deny_at=2;
    CHECK(b.stage()==Status::unauthorized && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.root.state.protection_latched=true;
    CHECK(b.send(f.port)==Status::conflict && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);f.root.ready=false;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.during=[](Root& r,Gate&) noexcept {++r.state.stamp.off_fence;};
    CHECK(b.stage()==Status::conflict && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.during=[](Root& r,Gate&) noexcept {r.selected=0;};
    CHECK(b.stage()==Status::conflict && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.during=[](Root&,Gate& g) noexcept {g.time=100;};
    CHECK(b.stage()==Status::timeout && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);
    f.access.during=[](Root&,Gate& g) noexcept {g.time=100;};CHECK(b.send(f.port)==Status::timeout && f.port.calls==0 && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);
    f.access.during=[](Root&,Gate& g) noexcept {g.time=100;};CHECK(b.ack(f.port.ticket,9)==Status::timeout && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.during=[](Root&,Gate& g) noexcept {g.time=0;};
    CHECK(b.stage()==Status::conflict && !f.lane.pending());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.wrong_stamp=true;CHECK(b.stage()==Status::conflict);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.wrong_selection=true;CHECK(b.stage()==Status::conflict);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);f.access.empty_payload=true;CHECK(b.stage()==Status::invalid);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.access.changed_bytes=true;
    CHECK(b.send(f.port)==Status::conflict && f.port.calls==0);}
    {Fixture f;f.req.peer.transport=Transport::rest;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==Status::unauthorized);}
    {Fixture f;f.req.peer.session=11;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==Status::unauthorized);}
    {Fixture f;f.req.preset_id=7;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==Status::invalid);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.gate.time=100;
    CHECK(b.send(f.port)==Status::timeout && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);const auto ticket=f.port.ticket;
    f.lane.disconnect();CHECK(f.lane.begin(11,2)==ok && b.ack(ticket,9)==Status::conflict);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);f.root.present=false;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok);f.root.state.terminal_fault=true;
    CHECK(b.send(f.port)==Status::conflict && f.port.calls==0);}
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok && b.stage()==ok && b.send(f.port)==ok);++f.root.state.stamp.epoch;
    CHECK(b.ack(f.port.ticket,9)==Status::conflict && !f.lane.active());}
    {Fixture f;MqttPublication<5> short_lane(100);MqttPresetPublication b{f.root,f.access,f.gate,f.req,short_lane};
    CHECK(short_lane.begin(10,1)==ok && b.stage()==Status::resource_limit && !short_lane.pending());}
    const auto old_checks=checks;if (auto rc=discovery_tests();rc) return rc;
    std::printf("%u previous + %u new discovery checks\n",old_checks,checks-old_checks);
    const auto discovery_checks=checks;if (auto rc=bootstrap_bridge_tests();rc) return rc;
    std::printf("%u new bootstrap bridge checks\n",checks-discovery_checks);
    {Fixture f;auto b=f.bridge();CHECK(f.begin()==ok);
     CHECK(f.lane.stage(10,PublicationKind::preset_state,{1,4,2,3,5,7},"preset-0007",99,1)==ok);
     CHECK(b.send(f.port)==Status::conflict && f.port.calls==0 && !f.lane.active());}
    std::printf("%u checks; bridge=%zu bytes; interface fixtures only\n",checks,sizeof(Fixture{}.bridge()));
}
