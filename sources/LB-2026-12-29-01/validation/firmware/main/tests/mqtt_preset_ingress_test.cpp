#include "mqtt_preset_ingress.hpp"
#include "ledger_light_commit.hpp"
#include "luma/control/light_intent_owner.hpp"
#include <cstdio>

using namespace luma::app;
using namespace luma::contracts;
using namespace luma::storage;
using namespace luma::network;
using namespace luma::resources;
using Owner=luma::control::LightIntentOwner<>;
using Cat=PresetCatalog<3>;
using Ledger=ReservationLedger<4>;
constexpr auto ok=Status::ok;
static unsigned checks{};
#define CHECK(...) do {++checks;if (!(__VA_ARGS__)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)

// Real storage/catalog/access, actual common admission and logical commit.
// Native policy, medium, endpoint and committed reference reporting are fixtures.
struct Gate {
    Owner owner{7,200,{1,2,3},300};
    std::uint64_t now{1},runtime_epoch{7};
    bool online{true},scope{true},catalog_ok{true};
    unsigned scopes{},off_at{},deny_at{},expire_at{},rollback_at{};
    bool off() noexcept {const auto s=owner.snapshot().stamp;return owner.apply({PowerIntent::off,{},{}},{s.epoch,s.off_fence,s.revision})==ok;}
    std::uint64_t now_us() const noexcept {return now;}
    std::uint64_t epoch() const noexcept {return runtime_epoch;}
    bool ready(std::uint64_t session) const noexcept {return online && session==10;}
    bool permits_ingress(std::uint64_t session,TopicRole,std::string_view) noexcept {
        ++scopes;if(scopes==off_at) (void)off();if(scopes==expire_at) now=100;if(scopes==rollback_at) now=0;
        return ready(session) && scope && scopes!=deny_at;
    }
    bool permits(const CatalogRequest& r,CatalogAction) const noexcept {return catalog_ok && r.peer.principal==1 && r.peer.session==10;}
    bool write_ready(const CatalogRequest&) const noexcept {return true;}
};
struct Port {
    enum class Event {none,off,revision,deny_native,deny_catalog,expire,rollback};
    Gate& gate;Cat::Bytes data{Cat::empty()};const void* owner{};std::uint64_t generation{1};
    unsigned reads{},writes{};Event event{};bool lost_ack{};
    bool claim(const void* who) noexcept {if(owner) return false;owner=who;return true;}
    void release(const void* who) noexcept {if(owner==who) owner=nullptr;}
    Status read(const void* who,Cat::Bytes& out,std::uint64_t& g) noexcept {
        if(owner!=who) return Status::unauthorized;
        ++reads;out=data;g=generation;
        switch(event) {
        case Event::none:break;
        case Event::off:(void)gate.off();break;
        case Event::revision:{auto s=gate.owner.snapshot().stamp;(void)gate.owner.apply({{},42,{}},{s.epoch,s.off_fence,s.revision});break;}
        case Event::deny_native:gate.scope=false;break;
        case Event::deny_catalog:gate.catalog_ok=false;break;
        case Event::expire:gate.now=100;break;
        case Event::rollback:gate.now=0;break;
        }
        event=Event::none;return ok;
    }
    Status commit(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        if(owner!=who || generation!=expected) return Status::conflict;
        data=next;++generation;++writes;return lost_ack?Status::timeout:ok;
    }
    Status matches(const void* who,std::uint64_t expected,const Cat::Bytes& next) noexcept {
        return owner==who && expected==generation && next==data?ok:Status::driver_fault;
    }
};
using Store=PresetStore<3,Port>;
using Access=PresetCatalogAccess<Store,Gate,4>;
struct Auth {
    Gate& gate;Access& access;
    bool permits(const OwnerCommand& c) const noexcept {return gate.ready(c.peer.session) && gate.scope && c.peer.principal==1;}
    bool permits_preset(const OwnerCommand& c) noexcept {return access.permits_preset(c);}
};
struct Mute {Status mute() noexcept {return ok;}};
struct Commit {
    // Explicit test-only opt-in; product capability stays disabled.
    static constexpr bool supports_preset_reference=true,supports_manual_reference=true;
    LedgerLightCommit<Owner,Ledger> logical;
    PresetReference last{};
    Commit(Owner& owner,Ledger& ledger) noexcept :logical(owner,ledger,{60,20}) {}
    Status apply(Owner& owner,const OwnerCommand& c,CommandExpectation e,std::uint64_t now) noexcept {
        const auto s=logical.apply(owner,c,e,now);if(s==ok) last=c.preset;return s;
    }
};
struct Root {
    Gate& gate;Ledger ledger{7,{120,40}};Auth auth;Commit commit{gate.owner,ledger};Mute mute;
    ScopedRequestAdmission<2,2,1,Owner,Auth,Commit,Mute> queue{gate.owner,auth,commit,mute,0,100};
    bool available{true};unsigned submissions{};OwnerCommand observed{};
    Root(Gate& g,Access& a) noexcept :gate(g),auth{g,a} {}
    auto intent() const noexcept {return available?std::optional{gate.owner.snapshot()}:std::nullopt;}
    struct Endpoint {
        Root& root;CommandPeer peer;
        AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) const noexcept {
            ++root.submissions;root.observed=c;
            if(c.peer.principal!=peer.principal || c.peer.session!=peer.session || c.peer.transport!=peer.transport || id) return {Status::invalid};
            return root.queue.submit(c,id,root.gate.now);
        }
    };
    std::optional<Endpoint> endpoint(CommandPeer p) noexcept {return available?std::optional<Endpoint>{Endpoint{*this,p}}:std::nullopt;}
    Status dispatch() noexcept {return queue.dispatch(gate.now);}
    bool selection_report_ready(std::uint64_t e) const noexcept {return available && e==7;}
    PresetReference reported_selection(std::uint64_t e,std::uint64_t g) const noexcept {
        auto r=commit.last;return r.id && r.catalog_epoch==e && r.generation==g?r:PresetReference{};
    }
};
using Ingress=MqttPresetIngress<Root,Access,Gate>;
constexpr CatalogRequest request{{ControlTransport::home_assistant,1,10},7,100,{11,1},0};
struct Fixture {
    Gate gate;Port port{gate};Store store{port,11,300,1};Access access{store,gate,100};Root root{gate,access};
    Ingress ingress;TopicText topic{};
    explicit Fixture(const MqttTopics& t,CatalogRequest r=request) noexcept :ingress(root,access,gate,t,r) {auto name=t.topic(TopicRole::preset_set);topic=*name.get();}
    bool init() noexcept {
        auto a=ScenePresetCodec::encode({120,{4,5,6},{}},300),b=ScenePresetCodec::encode({80,{7,8,9},{}},300);
        return a.ok() && b.ok() && Cat::create(port.data,*a.get(),300).ok() && Cat::create(port.data,*b.get(),300).ok() && store.recover()==ok;
    }
    Status send(std::string_view s,bool retained=false) noexcept {return ingress.submit(10,topic.view(),s,retained,gate.owner.snapshot().stamp);}
};
int main() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& topics=*made.get();
    // Independent decimal oracle, including padding transitions and max ID.
    for(std::uint32_t i=0;i<65536;++i) {
        std::array<char,18> expected{};const auto n=i?std::snprintf(expected.data(),expected.size(),"preset-%04u",i):std::snprintf(expected.data(),expected.size(),"Manual");
        auto e=PresetOptionToken::encode(i);CHECK(e.ok() && e.get()->view()==std::string_view(expected.data(),static_cast<std::size_t>(n)));
        auto d=PresetOptionToken::decode(e.get()->view());CHECK(d.ok() && *d.get()==i);
    }
    {auto e=PresetOptionToken::encode(UINT32_MAX-1);CHECK(e.ok() && e.get()->view()=="preset-4294967294");CHECK(!PresetOptionToken::encode(UINT32_MAX).ok());}
    {Fixture f(topics);CHECK(f.init());auto reads=f.port.reads;
     for(auto bad:{"", "manual", " Manual", "Manual ", "preset-0", "preset-0000", "preset-00001", "preset-4294967295", "preset-4294967296", "preset-9999999999", "preset-000+", "preset-0001\n"}) CHECK(f.send(bad)==Status::invalid);
     CHECK(f.port.reads==reads && f.root.submissions==0);
     CHECK(f.send("preset-0003")==Status::invalid && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.send("preset-0001")==ok && f.root.queue.size()==1 && f.root.submissions==1);
     CHECK(f.root.observed.preset==PresetReference{11,1,1} && !f.root.observed.patch.power && f.root.observed.revision==0);
     CHECK(!f.gate.owner.snapshot().requested_on && f.gate.owner.snapshot().preferred_brightness==200);
     CHECK(f.root.dispatch()==ok && !f.gate.owner.snapshot().requested_on && f.gate.owner.snapshot().preferred_brightness==120);
     auto snapshot=f.access.snapshot_selection(f.root,request);CHECK(snapshot.ok() && snapshot.get()->selected==1 && snapshot.get()->option_count()==3);
     auto first=snapshot.get()->option(0),selected=snapshot.get()->state();CHECK(first.ok() && first.get()->view()=="Manual" && selected.ok() && selected.get()->view()=="preset-0001");
     const auto old=f.gate.owner.snapshot();const auto used=f.root.ledger.used();const auto reads=f.port.reads;
     CHECK(f.send("Manual")==ok && f.root.observed.operation==CommandOperation::preset_manual && f.root.observed.preset==PresetReference{11,1,0} && f.port.reads==reads);
     CHECK(f.root.dispatch()==ok && f.gate.owner.snapshot().stamp.revision==old.stamp.revision && f.gate.owner.snapshot().preferred_brightness==120 && f.root.ledger.used()==used);
     auto manual=f.access.snapshot_selection(f.root,request);CHECK(manual.ok() && manual.get()->selected==0);}
    {Fixture f(topics);CHECK(f.init());auto s=f.gate.owner.snapshot().stamp;CHECK(f.gate.off());
     auto reads=f.port.reads;CHECK(f.ingress.submit(10,f.topic.view(),"preset-0001",false,s)==Status::conflict && f.port.reads==reads && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.port.event=Port::Event::off;CHECK(f.send("preset-0001")==Status::conflict && f.root.submissions==0 && f.gate.owner.snapshot().stamp.revision==0 && f.gate.owner.snapshot().stamp.off_fence==1);}
    {Fixture f(topics);CHECK(f.init());f.gate.off_at=1;CHECK(f.send("preset-0001")==Status::conflict && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.gate.off_at=2;CHECK(f.send("preset-0001")==Status::conflict && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.gate.off_at=2;CHECK(f.send("Manual")==Status::conflict && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.port.event=Port::Event::revision;CHECK(f.send("preset-0001")==Status::conflict && f.root.submissions==0 && f.gate.owner.snapshot().preferred_brightness==42);}
    {Fixture f(topics);CHECK(f.init());f.port.event=Port::Event::deny_native;CHECK(f.send("preset-0001")==Status::unauthorized && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.port.event=Port::Event::deny_catalog;CHECK(f.send("preset-0001")==Status::unauthorized && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.gate.deny_at=2;CHECK(f.send("Manual")==Status::unauthorized && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.port.event=Port::Event::expire;CHECK(f.send("preset-0001")==Status::timeout && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.gate.expire_at=2;CHECK(f.send("Manual")==Status::timeout && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());f.gate.rollback_at=2;CHECK(f.send("Manual")==Status::conflict && f.root.submissions==0);f.gate.now=2;CHECK(f.send("Manual")==Status::conflict);}
    {Fixture f(topics);CHECK(f.init());const auto reads=f.port.reads;auto s=f.gate.owner.snapshot().stamp;
     CHECK(f.send("preset-0001",true)==Status::invalid && f.port.reads==reads);
     CHECK(f.ingress.submit(11,f.topic.view(),"Manual",false,s)==Status::unauthorized);
     CHECK(f.ingress.submit(10,"wrong","Manual",false,s)==Status::unauthorized);
     auto birth=topics.topic(TopicRole::birth);CHECK(f.ingress.submit(10,birth.get()->view(),"online",false,s)==Status::unsupported);
     auto light=topics.topic(TopicRole::light_set);CHECK(f.ingress.submit(10,light.get()->view(),"Manual",false,s)==Status::unsupported);
     f.gate.online=false;CHECK(f.send("Manual")==Status::unauthorized);f.gate.online=true;
     f.ingress.disconnect();CHECK(f.send("Manual")==Status::conflict && f.root.submissions==0 && f.port.reads==reads);}
    {auto bad=request;bad.catalog.generation=2;Fixture f(topics,bad);CHECK(f.init());CHECK(f.send("preset-0001")==Status::conflict && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());auto encoded=ScenePresetCodec::encode({80,{},{}},300);CHECK(encoded.ok());f.port.lost_ack=true;
     CHECK(f.store.create(request.catalog,*encoded.get()).status()==Status::timeout);
     CHECK(f.send("Manual")==Status::busy && f.send("preset-0001")==Status::busy && f.root.submissions==0);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.send("preset-0001")==ok);f.gate.scope=false;CHECK(f.root.dispatch()==Status::unauthorized && f.gate.owner.snapshot().preferred_brightness==200);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.send("preset-0001")==ok);f.gate.catalog_ok=false;CHECK(f.root.dispatch()==Status::unauthorized && f.gate.owner.snapshot().preferred_brightness==200);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.send("preset-0001")==ok);CHECK(f.gate.off());CHECK(f.root.dispatch()==Status::conflict && f.gate.owner.snapshot().preferred_brightness==200);}
    {Fixture f(topics);CHECK(f.init());auto hold=f.root.ledger.reserve({120,40},1,100);CHECK(hold.ok());CHECK(f.send("preset-0001")==ok && f.root.dispatch()==Status::resource_limit && f.gate.owner.snapshot().preferred_brightness==200);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.send("preset-0001")==ok && f.send("preset-0002")==ok && f.send("Manual")==Status::busy && f.root.queue.size()==2);}
    {Fixture f(topics);CHECK(f.init());CHECK(f.gate.owner.protect_off()==ok);CHECK(f.send("preset-0001")==Status::conflict && f.root.queue.size()==0);}
    {Fixture f(topics);CHECK(f.init());PresetCatalogAccess<Store,Gate> legacy(f.store,f.gate,100);auto allow=[]() noexcept {return ok;};CHECK(legacy.select_option_checked(f.root,request,"preset-0001",f.gate.owner.snapshot().stamp,allow).status==Status::unsupported);}
    std::printf("%u checks; preset ingress=%zu B; actual access<4>=%zu B; store=%zu B\n",checks,sizeof(Ingress),sizeof(Access),sizeof(Store));
}
