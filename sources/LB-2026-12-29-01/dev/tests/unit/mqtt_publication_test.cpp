#include "luma/network/mqtt_publication.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
using namespace luma::network;
using luma::contracts::Status;
using luma::contracts::Result;
static unsigned checks{};
#define CHECK(x) do {++checks;if (!(x)) {std::fprintf(stderr,"check %u failed at %d\n",checks,__LINE__);return 2;}} while(false)
struct Gate {
    PublicationVersion live{1,2,3,4,5,7};
    std::string_view payload="preset-0007";
    Status policy=Status::ok;
    unsigned calls{};
    Status operator()(PublicationView v) noexcept {
        ++calls;
        if (policy!=Status::ok) return policy;
        return v.version==live && v.payload==payload?Status::ok:Status::conflict;
    }
};
struct Port {
    PublicationTicket ticket{};
    std::array<char,32> bytes{};
    std::size_t size{};
    Status outcome=Status::ok;
    std::uint16_t id=9;
    unsigned calls{};
    Result<std::uint16_t> publish(PublicationView v) noexcept {
        ++calls;ticket=v.ticket;size=v.payload.size();
        if (size>bytes.size() || !v.retain || v.qos!=1) return Result<std::uint16_t>::failure(Status::invalid);
        for (std::size_t i=0;i<size;++i) bytes[i]=v.payload[i];
        if (outcome!=Status::ok) return Result<std::uint16_t>::failure(outcome);
        return Result<std::uint16_t>::success(std::uint16_t{id});
    }
};
int main() {
    MqttPublication<32> out(20); Gate gate; Port port;
    const auto stage=[&](std::uint64_t session,std::uint64_t now,std::uint64_t expires) noexcept {
        return out.stage(session,PublicationKind::preset_state,gate.live,gate.payload,expires,now);
    };
    CHECK(!out.active() && !out.pending());
    CHECK(stage(1,1,10)==Status::conflict);
    CHECK(out.begin(0,1)==Status::invalid);
    CHECK(out.begin(1,1)==Status::ok && out.active());
    CHECK(out.begin(2,1)==Status::busy);
    CHECK(stage(2,1,10)==Status::conflict);
    CHECK(stage(1,1,1)==Status::timeout);
    CHECK(stage(1,1,22)==Status::timeout);
    CHECK(out.stage(1,static_cast<PublicationKind>(255),gate.live,"x",10,1)==Status::invalid);
    CHECK(out.stage(1,PublicationKind::light_cleanup,gate.live,"x",10,1)==Status::invalid);
    CHECK(out.stage(1,PublicationKind::online,gate.live,"offline",10,1)==Status::invalid);
    CHECK(out.stage(1,PublicationKind::offline,gate.live,"online",10,1)==Status::invalid);
    CHECK(out.stage(1,PublicationKind::light_state,gate.live,"",10,1)==Status::invalid);
    CHECK(out.stage(1,PublicationKind::light_config,gate.live,"012345678901234567890123456789012",10,1)==Status::resource_limit);
    CHECK(out.send(1,1,gate,port)==Status::busy);
    char input[]="preset-0007";
    CHECK(out.stage(1,PublicationKind::preset_state,gate.live,input,10,1)==Status::ok);
    input[7]='9';
    CHECK(stage(1,2,10)==Status::busy);
    CHECK(out.ack({1,1},9,2,gate)==Status::conflict);
    CHECK(out.send(2,2,gate,port)==Status::conflict && port.calls==0);
    CHECK(out.send(1,2,gate,port)==Status::ok && port.calls==1 && gate.calls==1);
    CHECK(std::string_view(port.bytes.data(),port.size)==gate.payload);
    const auto first=port.ticket;
    CHECK(out.send(1,2,gate,port)==Status::busy && port.calls==1);
    CHECK(out.ack(first,8,3,gate)==Status::conflict && out.pending());
    CHECK(out.ack({2,first.sequence},9,3,gate)==Status::conflict && out.pending());
    CHECK(out.ack({1,first.sequence+1},9,3,gate)==Status::conflict && out.pending());
    CHECK(out.ack(first,9,3,gate)==Status::ok && !out.pending() && gate.calls==2);
    CHECK(out.ack(first,9,3,gate)==Status::conflict);
    CHECK(stage(1,4,10)==Status::ok && out.send(1,4,gate,port)==Status::ok);
    CHECK(port.ticket!=first && out.ack(first,9,4,gate)==Status::conflict && out.pending());
    ++gate.live.generation;
    CHECK(out.ack(port.ticket,9,4,gate)==Status::conflict && !out.active() && !out.pending());
    CHECK(out.begin(1,4)==Status::invalid && out.begin(2,4)==Status::ok);
    CHECK(stage(2,4,10)==Status::ok);
    ++gate.live.revision;
    const auto sent=port.calls;
    CHECK(out.send(2,5,gate,port)==Status::conflict && port.calls==sent && !out.active());
    CHECK(out.begin(3,5)==Status::ok && stage(3,5,10)==Status::ok);
    gate.policy=Status::unauthorized;
    CHECK(out.send(3,6,gate,port)==Status::unauthorized && port.calls==sent && !out.active());
    gate.policy=Status::ok;
    CHECK(out.begin(4,6)==Status::ok && stage(4,6,10)==Status::ok);
    CHECK(out.send(4,6,gate,port)==Status::ok);
    gate.policy=Status::unauthorized;
    CHECK(out.ack(port.ticket,9,7,gate)==Status::unauthorized && !out.active());
    gate.policy=Status::ok;
    CHECK(out.begin(5,7)==Status::ok && stage(5,7,10)==Status::ok);
    CHECK(out.send(5,10,gate,port)==Status::timeout && !out.active());
    CHECK(out.begin(6,10)==Status::ok && stage(6,10,11)==Status::ok);
    CHECK(out.send(6,10,gate,port)==Status::ok);
    CHECK(out.ack(port.ticket,9,11,gate)==Status::timeout && !out.active());
    CHECK(out.begin(7,11)==Status::ok && stage(7,11,12)==Status::ok);
    CHECK(out.service(8,12)==Status::conflict && out.active());
    CHECK(out.service(7,12)==Status::timeout && !out.active());
    CHECK(out.begin(8,12)==Status::ok && stage(8,12,15)==Status::ok);
    port.outcome=Status::driver_fault;
    CHECK(out.send(8,12,gate,port)==Status::driver_fault && !out.active());
    port.outcome=Status::ok;port.id=0;
    CHECK(out.begin(9,12)==Status::ok && stage(9,12,15)==Status::ok);
    CHECK(out.send(9,12,gate,port)==Status::driver_fault && !out.active());
    port.id=9;
    CHECK(out.begin(10,12)==Status::ok && stage(10,12,15)==Status::ok);
    CHECK(out.send(10,12,gate,port)==Status::ok);
    const auto stale=port.ticket;
    out.disconnect();
    CHECK(!out.active() && !out.pending() && out.begin(10,12)==Status::invalid);
    CHECK(out.begin(11,12)==Status::ok && stage(11,12,15)==Status::ok && out.send(11,12,gate,port)==Status::ok);
    CHECK(out.ack(stale,9,12,gate)==Status::conflict && out.pending());
    CHECK(out.ack(port.ticket,9,12,gate)==Status::ok);
    gate.payload="";
    CHECK(out.stage(11,PublicationKind::preset_cleanup,gate.live,"",15,12)==Status::ok);
    CHECK(out.send(11,12,gate,port)==Status::ok && port.size==0);
    CHECK(out.ack(port.ticket,9,12,gate)==Status::ok);
    gate.payload="offline";
    CHECK(out.stage(11,PublicationKind::offline,gate.live,"offline",15,12)==Status::ok);
    CHECK(out.send(11,12,gate,port)==Status::ok && out.ack(port.ticket,9,12,gate)==Status::ok);
    gate.payload="Manual";
    CHECK(stage(11,12,15)==Status::ok);
    gate.payload="preset-0007";
    CHECK(out.send(11,12,gate,port)==Status::conflict && !out.active());
    CHECK(out.begin(12,12)==Status::ok && stage(12,12,15)==Status::ok);
    CHECK(out.service(12,11)==Status::conflict && !out.active());
    CHECK(out.begin(13,20)==Status::conflict);
    // A locally staged message can be discarded, but its sequence is burned.
    {MqttPublication<32> lane(20);Gate g;Port p;
     CHECK(lane.begin(1,1)==Status::ok);
     CHECK(lane.stage(1,PublicationKind::preset_state,g.live,g.payload,5,1)==Status::ok);
     CHECK(lane.discard_unsent(2,2)==Status::conflict && lane.pending());
     CHECK(lane.discard_unsent(1,2)==Status::ok && lane.active() && !lane.pending() && p.calls==0);
     CHECK(lane.stage(1,PublicationKind::preset_state,g.live,g.payload,5,2)==Status::ok);
     CHECK(lane.send(1,2,g,p)==Status::ok && p.ticket.sequence==2);
     CHECK(lane.discard_unsent(1,2)==Status::conflict && lane.pending());
     CHECK(lane.ack({1,1},9,2,g)==Status::conflict && lane.pending());
     CHECK(lane.ack(p.ticket,9,2,g)==Status::ok);
     CHECK(lane.discard_unsent(1,2)==Status::ok && !lane.pending());
     CHECK(lane.stage(1,PublicationKind::preset_state,g.live,g.payload,5,2)==Status::ok);
     CHECK(lane.discard_unsent(1,5)==Status::timeout && !lane.active());}
    {MqttPublication<32> lane(20);Gate g;
     CHECK(lane.begin(1,3)==Status::ok && lane.stage(1,PublicationKind::preset_state,g.live,g.payload,8,3)==Status::ok);
     CHECK(lane.discard_unsent(1,2)==Status::conflict && !lane.active());
     CHECK(lane.begin(2,3)==Status::conflict);}
    std::printf("%u checks; publication32=%zu publication4096=%zu\n",checks,sizeof(out),sizeof(MqttPublication<4096>));
}
