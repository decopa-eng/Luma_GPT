#include "mqtt_native_receive.hpp"
#include <cstdio>
#include <optional>
#include <string_view>
using luma::app::MqttNativeReceive;
using luma::app::NativeMqttData;
using luma::contracts::Status;
using luma::contracts::ControlStamp;
struct Receipt { Status status; bool complete{}; };
struct Owner {
    mutable bool assembly{};
    bool closed_{},flip_first{},flip_tail{},missing_tail{},retire_first{},advance_first{};
    unsigned observed{},forwarded{},discarded{},closed_calls{};
    std::uint64_t floor{};
    MqttNativeReceive* capture{};
    ControlStamp stamp{1,2,3};
    bool closed() const noexcept {return closed_;}
    bool pending() const noexcept {return assembly;}
    std::uint64_t receive_floor() const noexcept {return floor;}
    std::optional<ControlStamp> observe_arrival() noexcept {
        ++observed;
        if (flip_first) assembly=true;
        if (retire_first && capture) capture->close_local();
        if (advance_first) ++floor;
        return stamp;
    }
    std::optional<ControlStamp> pending_arrival() const noexcept {
        const auto original=assembly && !missing_tail?std::optional{stamp}:std::nullopt;
        if (flip_tail) assembly=false;
        return original;
    }
    Status discard_through(std::uint64_t ordinal) noexcept {
        ++discarded;floor=ordinal;assembly=false;return Status::ok;
    }
    Receipt push(std::uint64_t,std::uint64_t ordinal,const char*,int,bool,int total,int offset,
            const char*,int count,ControlStamp) noexcept {
        ++forwarded;
        if (ordinal<floor) return {Status::conflict};
        floor=ordinal;
        if (total!=6 || count!=3 || (offset!=0 && offset!=3)) {assembly=false;return {Status::invalid};}
        if (offset==0) {assembly=true;return {Status::ok,false};}
        if (!assembly) return {Status::conflict};
        assembly=false;return {Status::ok,true};
    }
};
#define CHECK(expr,id) do {if(!(expr)){std::fprintf(stderr,"assertion %u\n",unsigned(id));return int(id);}}while(false)
int main() {
    constexpr std::string_view topic="command", data="abcdef";
    for (unsigned mode=0;mode<8;++mode) {
        Owner owner;MqttNativeReceive receive_owner;owner.capture=&receive_owner;
        NativeMqttData first{10,42,1,{topic.data(),topic.size()},
                {data.data(),3},7,3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {data.data()+3,3},0,3,6,3,false};
        auto push=[&](auto... args) noexcept {return owner.push(args...);};
        auto close=[&]() noexcept {++owner.closed_calls;owner.closed_=true;owner.assembly=false;};
        auto invoke=[&](NativeMqttData event) noexcept {
            return receive_owner.receive(10,true,owner,event,push,close);
        };
        switch (mode) {
        case 0:case 2:case 4:
            owner.flip_first=true;
            if (mode==2) first.data_len=4; // malformed metadata cannot bypass the veto
            if (mode==4) first.session=11; // wrong session must stay inert
            if (mode==4) {
                CHECK(invoke(first).status==Status::unauthorized && owner.forwarded==0 &&
                    owner.observed==0 && !owner.assembly && owner.closed_calls==0,700);
            } else {
                CHECK(invoke(first).status==Status::conflict && owner.forwarded==0 &&
                    owner.observed==1 && owner.floor==0 && owner.closed_calls==1 && !owner.assembly,701+mode);
                CHECK(invoke(first).status==Status::conflict && owner.forwarded==0,702+mode);
            }
            break;
        case 1:case 3:
            CHECK(invoke(first).status==Status::ok && owner.assembly && owner.floor==1,710+mode);
            owner.flip_tail=true;
            if (mode==3) tail.data_len=4; // metadata failure cannot bypass the veto
            CHECK(invoke(tail).status==Status::conflict && owner.forwarded==1 &&
                owner.floor==1 && owner.closed_calls==1 && !owner.assembly,720+mode);
            break;
        case 5:
            CHECK(invoke(first).status==Status::ok && owner.assembly && owner.floor==1,730);
            CHECK(invoke(tail).status==Status::ok && owner.forwarded==2 &&
                owner.floor==1 && owner.closed_calls==0 && !owner.assembly,731);
            break;
        case 6:
            owner.retire_first=true;
            CHECK(invoke(first).status==Status::conflict && receive_owner.callbacks_retired() &&
                owner.forwarded==0 && owner.closed_calls==0 && owner.floor==0,732);
            break;
        case 7:
            owner.advance_first=true;
            CHECK(invoke(first).status==Status::conflict && owner.forwarded==0 &&
                owner.closed_calls==1 && owner.floor==1,733);
            break;
        }
    }
    std::printf("native observation assembly lease: 8 focused groups; owner=%zu B (host only)\n",sizeof(MqttNativeReceive));
}
