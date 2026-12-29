#include "luma/network/mqtt_bootstrap.hpp"
#include <cstdio>

using namespace luma::network;
using namespace luma::contracts;
constexpr auto ok=Status::ok;
using K=PublicationKind;
using P=BootstrapPhase;
static unsigned checks;
#define CHECK(x) do {++checks;if (!(x)) {std::fprintf(stderr,"check %u line %d\n",checks,__LINE__);return 2;}} while(false)
constexpr PublicationVersion version{4,3,2,1,0,7};
struct Gate {
    mutable std::uint64_t now{1};bool verified_ok{true},closed_ok{},publish_ok{true},subscribe_ok{true},fresh_ok{true};
    bool expire_on_fresh{},rollback_on_fresh{},allow_any_version{};unsigned reads{};
    mutable unsigned clock_reads{};unsigned clock_at{};std::uint64_t clock_value{};
    std::uint64_t now_us() const noexcept {return ++clock_reads==clock_at?clock_value:now;}
    mutable unsigned verified_checks{};unsigned advance_verify_at{};
    bool verified(std::uint64_t s,const MqttTopics& t) const noexcept {
        if (++verified_checks==advance_verify_at) now=11;
        return verified_ok && s>=10 && t.identity()=="01000000000000000000000000000000";
    }
    bool closed(std::uint64_t) const noexcept {return closed_ok;}
    Status fresh(std::uint64_t,PublicationVersion v) noexcept {
        ++reads;if(expire_on_fresh) now=100;if(rollback_on_fresh) now=0;
        return fresh_ok && (allow_any_version || v==version)?ok:Status::conflict;
    }
    unsigned publish_checks{},expire_at{},rollback_at{},advance_at{};
    bool permits_publish(std::uint64_t, K,std::string_view) noexcept {
        ++publish_checks;
        if (publish_checks==expire_at) now=100;
        if (publish_checks==rollback_at) now=0;
        if (publish_checks==advance_at) now=20;
        return publish_ok;
    }
    bool permits_subscribe(std::uint64_t,TopicRole,std::string_view) const noexcept {return subscribe_ok;}
};
struct Port {
    PublicationTicket ticket{};SubscriptionTicket sub{};std::uint16_t packet{9};
    unsigned pubs{},subs{};std::uint64_t deadline{};K kind{};std::array<char,96> topic{};std::size_t len{};bool fail{},zero{};
    std::uint64_t* advance_clock{};
    void copy(std::string_view s) noexcept {len=s.size();for(std::size_t i=0;i<len;++i) topic[i]=s[i];}
    std::string_view name() const noexcept {return {topic.data(),len};}
    Result<std::uint16_t> publish(std::string_view name,PublicationView v) noexcept {
        ++pubs;ticket=v.ticket;kind=v.kind;deadline=v.expires_us;copy(name);
        if (advance_clock) *advance_clock=11;
        if(fail) return Result<std::uint16_t>::failure(Status::driver_fault);
        return Result<std::uint16_t>::success(zero?std::uint16_t{}:packet);
    }
    Result<std::uint16_t> subscribe(std::string_view name,SubscriptionTicket t,unsigned qos) noexcept {
        ++subs;sub=t;copy(name);
        if(fail || qos!=1) return Result<std::uint16_t>::failure(Status::driver_fault);
        return Result<std::uint16_t>::success(zero?std::uint16_t{}:packet);
    }
};
struct Validate {bool allowed{true};unsigned calls{};Status operator()(PublicationView) noexcept {++calls;return allowed?ok:Status::unauthorized;}};
struct Fixture {
    Gate gate;Port port;Validate v;MqttBootstrap<32,Gate> boot;
    explicit Fixture(const MqttTopics& t,std::uint64_t ttl=0):boot(t,gate,100,ttl) {}
    Status begin() noexcept {return boot.begin(10,100,gate.now);}
    Status stage(K kind,std::string_view bytes,PublicationVersion ver=version) noexcept {return boot.stage(10,kind,ver,bytes,100,gate.now);}
    Status send() noexcept {return boot.send(10,gate.now,v,port);}
    Status ack() noexcept {return boot.ack(port.ticket,port.packet,gate.now,v);}
    bool pub(K k,std::string_view s,PublicationVersion ver=version) noexcept {return stage(k,s,ver)==ok && send()==ok && ack()==ok;}
    bool offline() noexcept {return begin()==ok && pub(K::offline,"offline",{});}
    bool subscribe() noexcept {return boot.subscribe(10,port)==ok && boot.suback(port.sub,port.packet,1)==ok;}
    bool subscribed() noexcept {return offline() && subscribe() && subscribe() && subscribe();}
    bool published() noexcept {return subscribed() && pub(K::light_config,"light config") && pub(K::preset_config,"preset config") && pub(K::light_state,"light state") && pub(K::preset_state,"preset-0007");}
};
int main() {
    auto made=MqttTopics::make({1},"homeassistant");CHECK(made.ok());const auto& t=*made.get();
    {Fixture f(t);CHECK(f.boot.phase()==P::closed && !f.boot.commands_ready(10));CHECK(f.begin()==ok);
     CHECK(f.boot.phase()==P::offline && !f.boot.commands_ready(10));CHECK(f.stage(K::online,"online")==Status::conflict);
     CHECK(f.stage(K::offline,"offline",version)==Status::invalid);CHECK(f.stage(K::offline,"offline",{})==ok);
     CHECK(f.boot.subscribe(10,f.port)==Status::conflict);CHECK(f.ack()==Status::conflict);CHECK(f.send()==ok);
     CHECK(f.port.name()=="luma/01000000000000000000000000000000/v1/availability");
     CHECK(f.boot.ack({11,f.port.ticket.sequence},9,1,f.v)==Status::conflict);
     CHECK(f.boot.ack({10,f.port.ticket.sequence+1},9,1,f.v)==Status::conflict);
     CHECK(f.boot.ack(f.port.ticket,8,1,f.v)==Status::conflict && f.boot.pending());CHECK(f.ack()==ok);
     CHECK(f.boot.phase()==P::light_sub && f.boot.subscribe(10,f.port)==ok);auto old=f.port.sub;
     CHECK(f.port.name()=="luma/01000000000000000000000000000000/v1/light/set");
     CHECK(f.boot.suback({11,old.role},9,1)==Status::conflict);CHECK(f.boot.suback(old,8,1)==Status::conflict);
     CHECK(f.boot.suback(old,9,1)==ok && f.boot.phase()==P::preset_sub);
     CHECK(f.boot.subscribe(10,f.port)==ok);CHECK(f.port.name()=="luma/01000000000000000000000000000000/v1/preset/set");
     CHECK(f.boot.suback(old,9,1)==Status::conflict && f.boot.pending());CHECK(f.boot.suback(f.port.sub,9,1)==ok);
     CHECK(f.boot.subscribe(10,f.port)==ok && f.port.name()=="homeassistant/status");CHECK(f.boot.suback(f.port.sub,9,1)==ok);
     CHECK(f.boot.phase()==P::light_config);CHECK(f.stage(K::preset_config,"x")==Status::conflict);
     CHECK(f.pub(K::light_config,"config") && f.port.name()=="homeassistant/light/luma-01000000000000000000000000000000/light/config");
     CHECK(f.pub(K::preset_config,"config") && f.port.name()=="homeassistant/select/luma-01000000000000000000000000000000/preset/config");
     CHECK(f.pub(K::light_state,"state") && f.pub(K::preset_state,"preset-0007"));CHECK(f.boot.phase()==P::online && !f.boot.commands_ready(10));
     CHECK(f.stage(K::online,"online")==ok && f.send()==ok && !f.boot.commands_ready(10));CHECK(f.ack()==ok);
     CHECK(f.boot.phase()==P::ready && f.boot.commands_ready(10) && !f.boot.commands_ready(11));
     CHECK(f.port.pubs==6 && f.port.subs==3);CHECK(f.stage(K::preset_state,"x")==Status::conflict);
     f.gate.fresh_ok=false;CHECK(!f.boot.commands_ready(10) && f.boot.phase()==P::close_required);}
    {Fixture f(t);f.gate.verified_ok=false;CHECK(f.begin()==Status::unauthorized && f.boot.phase()==P::closed);}
    {Fixture f(t);CHECK(f.offline());CHECK(f.boot.subscribe(10,f.port)==ok);CHECK(f.boot.suback(f.port.sub,9,0)==Status::conflict && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.offline());f.gate.subscribe_ok=false;CHECK(f.boot.subscribe(10,f.port)==Status::unauthorized && f.port.subs==0);}
    {Fixture f(t);CHECK(f.offline() && f.boot.subscribe(10,f.port)==ok);f.gate.subscribe_ok=false;CHECK(f.boot.suback(f.port.sub,9,1)==Status::unauthorized && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.offline());f.port.zero=true;CHECK(f.boot.subscribe(10,f.port)==Status::driver_fault && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.offline());f.port.fail=true;CHECK(f.boot.subscribe(10,f.port)==Status::driver_fault && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.offline() && f.boot.subscribe(10,f.port)==ok);f.gate.now=100;CHECK(f.boot.suback(f.port.sub,9,1)==Status::timeout && !f.boot.active());}
    {Fixture f(t);CHECK(f.subscribed());CHECK(f.boot.stage(10,K::light_config,version,"x",101,1)==Status::invalid);
     CHECK(f.stage(K::light_config,"123456789012345678901234567890123")==Status::resource_limit && !f.boot.pending());CHECK(f.pub(K::light_config,"x"));
     auto changed=version;++changed.revision;f.gate.allow_any_version=true;CHECK(f.stage(K::preset_config,"x",changed)==Status::conflict && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.subscribed() && f.stage(K::light_config,"x")==ok);f.gate.fresh_ok=false;CHECK(f.send()==Status::conflict && f.port.pubs==1 && !f.boot.active());}
    {Fixture f(t);CHECK(f.subscribed() && f.stage(K::light_config,"x")==ok && f.send()==ok);f.gate.publish_ok=false;CHECK(f.ack()==Status::unauthorized && !f.boot.active());}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok);f.gate.fresh_ok=false;CHECK(f.send()==Status::conflict && f.port.pubs==5);}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok && f.send()==ok);f.gate.fresh_ok=false;CHECK(f.ack()==Status::conflict && !f.boot.commands_ready(10));}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok);f.gate.expire_on_fresh=true;const auto scopes=f.gate.publish_checks;CHECK(f.send()==Status::timeout && f.port.pubs==5 && f.gate.publish_checks==scopes+1 && !f.boot.commands_ready(10));}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok && f.send()==ok);f.gate.expire_on_fresh=true;CHECK(f.ack()==Status::timeout && !f.boot.commands_ready(10));}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok && f.send()==ok);f.gate.rollback_on_fresh=true;CHECK(f.ack()==Status::conflict && !f.boot.commands_ready(10));f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);f.gate.now=2;CHECK(f.boot.begin(11,100,2)==Status::conflict);}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok && f.send()==ok);f.v.allowed=false;CHECK(f.ack()==Status::unauthorized && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.published() && f.pub(K::online,"online"));f.gate.now=100;CHECK(!f.boot.commands_ready(10) && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.published() && f.pub(K::online,"online"));f.gate.verified_ok=false;auto reads=f.gate.reads;CHECK(!f.boot.commands_ready(10) && f.gate.reads==reads);}
    {Fixture f(t);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok && f.send()==ok);const auto old=f.port.ticket;f.boot.disconnect();
     CHECK(f.boot.begin(11,100,1)==Status::busy);CHECK(f.boot.confirm_closed(11)==Status::conflict);CHECK(f.boot.confirm_closed(10)==Status::busy);
     f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);CHECK(f.begin()==Status::invalid);CHECK(f.boot.begin(11,100,1)==ok);
     CHECK(f.boot.stage(11,K::offline,{},"offline",100,1)==ok && f.boot.send(11,1,f.v,f.port)==ok);
     CHECK(f.boot.ack(old,9,1,f.v)==Status::conflict && f.boot.pending());CHECK(f.ack()==ok && f.boot.phase()==P::light_sub);}
    // After the validator's scope callback, the router repeats scope before
    // the actual copy. Crossing the deadline there must not touch native IO.
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok);
     f.gate.expire_at=f.gate.publish_checks+2;CHECK(f.send()==Status::timeout && f.port.pubs==5 && f.boot.phase()==P::close_required);}
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok);
     f.gate.rollback_at=f.gate.publish_checks+2;CHECK(f.send()==Status::conflict && f.port.pubs==5 && f.boot.phase()==P::close_required);
     f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);f.gate.now=2;CHECK(f.boot.begin(11,100,2)==Status::conflict);}
    // A final handoff sample can regress relative to the bootstrap clock
    // while still being newer than the subordinate lane's last observation.
    for (auto sample:{std::uint64_t{10},std::uint64_t{100}}) {
        Fixture f(t);CHECK(f.subscribed());f.gate.now=20;
        f.gate.clock_at=f.gate.clock_reads+5;f.gate.clock_value=sample;
        CHECK(f.stage(K::light_config,"config")== (sample==10?Status::conflict:Status::timeout));
        CHECK(f.boot.phase()==P::close_required && !f.boot.pending() && f.port.pubs==1);
        f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);
        f.gate.now=101;CHECK(f.boot.begin(11,200,101)== (sample==10?Status::conflict:ok));
    }
    for (auto sample:{std::uint64_t{10},std::uint64_t{100}}) {
        Fixture f(t);CHECK(f.published() && f.pub(K::online,"online"));f.gate.now=20;
        f.gate.clock_at=f.gate.clock_reads+5;f.gate.clock_value=sample;
        CHECK(f.boot.service(10,20)== (sample==10?Status::conflict:Status::timeout));
        CHECK(f.boot.phase()==P::close_required && !f.boot.pending());
        f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);
        f.gate.now=101;CHECK(f.boot.begin(11,200,101)== (sample==10?Status::conflict:ok));
    }
    {Fixture f(t);CHECK(f.published() && f.stage(K::online,"online")==ok);
     f.gate.advance_at=f.gate.publish_checks+2;CHECK(f.send()==ok && f.gate.now==20);
     // Stale packet remains inert; a matched ACK with the same regressed
     // observation must fail even if the next native clock sample recovers.
     CHECK(f.boot.ack(f.port.ticket,8,10,f.v)==Status::conflict && f.boot.pending());
     CHECK(f.boot.ack(f.port.ticket,9,10,f.v)==Status::conflict && f.boot.phase()==P::close_required);
     f.gate.closed_ok=true;CHECK(f.boot.confirm_closed(10)==ok);CHECK(f.boot.begin(11,100,21)==Status::conflict);}
    // An admitted publication expires before the session, including the
    // exact native-copy boundary after the router's repeated scope callback.
    {Fixture f(t,10);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok);
     CHECK(f.boot.publication_deadline()==11);f.gate.now=11;
     CHECK(f.send()==Status::timeout && f.port.pubs==0 && f.boot.phase()==P::close_required);}
    {Fixture f(t,10);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok && f.send()==ok);
     CHECK(f.port.deadline==11);f.gate.now=11;
     CHECK(f.boot.ack(f.port.ticket,8,11,f.v)==Status::conflict && f.boot.pending());
     CHECK(f.ack()==Status::timeout && f.boot.phase()==P::close_required);}
    {Fixture f(t,10);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok && f.send()==ok);
     f.gate.now=11;CHECK(f.boot.service(10,11)==Status::timeout && f.boot.phase()==P::close_required);}
    {Fixture f(t,10);CHECK(f.subscribed());f.gate.now=90;CHECK(f.stage(K::light_config,"config")==ok);
     CHECK(f.boot.publication_deadline()==100 && f.send()==ok && f.port.deadline==100 && f.ack()==ok);}
    {Fixture f(t,10);CHECK(f.published() && f.stage(K::online,"online")==ok);
     f.gate.advance_at=f.gate.publish_checks+2;CHECK(f.send()==Status::timeout && f.port.pubs==5 && f.boot.phase()==P::close_required);}
    {Fixture f(t,10);CHECK(f.published() && f.stage(K::online,"online")==ok && f.send()==ok);
     f.gate.advance_at=f.gate.publish_checks+1;CHECK(f.ack()==Status::timeout && f.boot.phase()==P::close_required);}
    {Gate g;Port p;Validate v;MqttBootstrap<32,Gate> b{t,g,100,UINT64_MAX};
     g.now=UINT64_MAX-3;CHECK(b.begin(10,UINT64_MAX,g.now)==ok);
     CHECK(b.stage(10,K::offline,{},"offline",UINT64_MAX,g.now)==ok && b.publication_deadline()==UINT64_MAX);
     CHECK(b.send(10,g.now,v,p)==ok && p.deadline==UINT64_MAX && b.ack(p.ticket,9,g.now,v)==ok);}
    {Fixture f(t,10);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok);
     f.port.advance_clock=&f.gate.now;
     CHECK(f.send()==Status::timeout && f.port.pubs==1 && f.boot.phase()==P::close_required);}
    {Fixture f(t,10);CHECK(f.begin()==ok && f.stage(K::offline,"offline",{})==ok && f.send()==ok);
     // Expire during the final live check after matched ACK validation.
     f.gate.advance_verify_at=f.gate.verified_checks+3;
     CHECK(f.ack()==Status::timeout && f.boot.phase()==P::close_required);}
    // A matched PUBACK alone is not proof that native retransmits retired.
    {Fixture f(t,10);CHECK(f.published() && f.pub(K::online,"online"));
     f.gate.allow_any_version=true;auto newer=version;++newer.revision;
     CHECK(f.boot.refresh_states(10,newer,1)==ok && f.stage(K::light_state,"light state",newer)==ok && f.send()==ok);
     ++newer.revision;CHECK(f.boot.ack_repair(f.port.ticket,9,newer,1)==Status::conflict && f.boot.phase()==P::close_required);}
    std::printf("%u checks; bootstrap<32>=%zu B, lane<32>=%zu B, bootstrap<1200>=%zu B\n",checks,sizeof(MqttBootstrap<32,Gate>),sizeof(MqttPublication<32>),sizeof(MqttBootstrap<1200,Gate>));
}
