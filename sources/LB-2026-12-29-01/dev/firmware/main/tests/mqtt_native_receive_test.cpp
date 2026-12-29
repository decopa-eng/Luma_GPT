#include "mqtt_native_receive.hpp"
#include <cstdio>
#include <string_view>

using namespace luma::app;
using namespace luma::contracts;
struct Receipt {Status status;bool complete{};};
// Narrow interface fixture, NOT RuntimeRoot, SDK or broker evidence.
struct Fragments {
    std::uint64_t floor{};
    ControlStamp current{1,2,3},original{},forwarded{};
    bool assembling{},shut{},change_on_push{},no_intent{},malformed{};
    bool missing_pending_stamp{},arrival_close{},arrival_retire{},arrival_advance{},arrival_wrap{};
    enum class DropFault : std::uint8_t { none, skip, overrun, rewind, pending, fail, retire };
    DropFault drop_fault{};
    MqttNativeReceive* retire_owner{};
    unsigned reads{},pushes{},discards{},closes{};
    int used{},total{};
    bool closed() const noexcept {return shut;}
    bool pending() const noexcept {return assembling;}
    std::uint64_t receive_floor() const noexcept {return floor;}
    std::optional<ControlStamp> observe_arrival() noexcept {
        ++reads;
        if (arrival_close) shut=true;
        if (arrival_retire && retire_owner) retire_owner->close_local();
        if (arrival_advance) ++floor;
        if (arrival_wrap) floor=UINT64_MAX;
        return no_intent?std::nullopt:std::optional{current};
    }
    std::optional<ControlStamp> pending_arrival() const noexcept {
        return assembling && !missing_pending_stamp?std::optional{original}:std::nullopt;
    }
    Status discard_through(std::uint64_t n) noexcept {
        ++discards;
        switch (drop_fault) {
        case DropFault::skip: return Status::ok;
        case DropFault::overrun: floor=n+1;assembling=false;return Status::ok;
        case DropFault::rewind: floor=0;assembling=false;return Status::ok;
        case DropFault::pending: floor=n;assembling=true;return Status::ok;
        case DropFault::fail: return Status::resource_limit;
        case DropFault::retire:
            if (retire_owner) retire_owner->close_local();
            floor=n;assembling=false;return Status::ok;
        default: floor=n;assembling=false;return Status::ok;
        }
    }
    Receipt reject(Status s) noexcept {assembling=false;return {s};}
    Receipt push(std::uint64_t,std::uint64_t n,const char* topic,int topic_len,bool retained,int size,int offset,
            const char* data,int count,ControlStamp stamp) noexcept {
        ++pushes;forwarded=stamp;
        malformed=!size && !count && !topic && !data;
        if (change_on_push) ++current.off_fence;
        if (n>floor) {floor=n;if (assembling || offset) return reject(Status::conflict);}
        else if (!assembling) return reject(Status::conflict);
        if (malformed || retained || size>256) return reject(Status::invalid);
        if (check_expectation(current,{stamp.epoch,stamp.off_fence,stamp.revision})!=Status::ok) return reject(Status::conflict);
        if (!assembling) {if (!topic_len) return reject(Status::invalid);original=stamp;used=0;total=size;assembling=true;}
        if (used!=offset || total!=size) return reject(Status::conflict);
        used+=count;
        if (used==total) {assembling=false;return {Status::ok,true};}
        return {Status::ok};
    }
};
#define CHECK(x,n) do {if (!(x)) {std::fprintf(stderr,"assertion %d\n",n);return n;}} while(false)
int main() {
    constexpr std::string_view name="command",payload="abcdef";
    for (unsigned mode=0;mode<29;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData first{10,42,1,{name.data(),name.size()},{payload.data(),3},7,3,6,0,false};
        NativeMqttData next{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        auto receive=[&](const NativeMqttData& e,bool active=true) noexcept {
            return capture.receive(10,active,f,e,[&](auto... args) noexcept {return f.push(args...);},
                [&]() noexcept {++f.closes;f.shut=true;f.assembling=false;});
        };
        if (mode==0) {
            CHECK(receive(first).status==Status::ok && f.pending() && f.floor==1 && f.reads==1,1);
            CHECK(receive(next).complete && f.floor==1 && f.reads==1 && !f.pending(),2);
            CHECK(receive(first).status==Status::ok && f.floor==2 && f.reads==2,3); // packet id reused
        } else if (mode==1) {
            CHECK(receive(first).status==Status::ok,4);
            next.session=11;CHECK(receive(next).status==Status::unauthorized && f.pending() && f.pushes==1 && f.reads==1,5);
            next.session=10;CHECK(receive(next).complete,6);
        } else if (mode==2 || mode==3 || mode==4 || mode==5 || mode==6) {
            CHECK(receive(first).status==Status::ok,7);
            if (mode==2) ++next.packet_id;
            if (mode==3) {next.qos=0;next.packet_id=0;}
            if (mode==4) next.data=next.data.first(2);
            if (mode==5) next.offset=-1;
            if (mode==6) next.topic_len=1;
            CHECK(receive(next).status==Status::invalid && !f.pending() && f.floor==1 && f.malformed,8);
            CHECK(receive(next).status==(mode==5?Status::invalid:Status::conflict) && f.pushes==2,9);
        } else if (mode==7) {
            f.change_on_push=true;
            CHECK(receive(first).status==Status::conflict && f.forwarded.off_fence==3 && f.current.off_fence==4 && f.reads==1,10);
        } else if (mode==8) {
            CHECK(receive(first).status==Status::ok,11);++f.current.revision;
            CHECK(receive(next).status==Status::conflict && f.forwarded.revision==2 && f.reads==1,12);
        } else if (mode==9) {
            CHECK(receive(first,false).status==Status::unauthorized && f.floor==1 && f.reads==0 && f.pushes==0,13);
            CHECK(receive(next).status==Status::conflict && f.floor==1,14);
            CHECK(receive(first).status==Status::ok && f.floor==2,15);
        } else if (mode==10) {
            CHECK(receive(first).status==Status::ok,16);
            CHECK(receive(next,false).status==Status::unauthorized && !f.pending() && f.floor==1,17);
            CHECK(receive(next).status==Status::conflict,18);
        } else if (mode==11) {
            f.floor=UINT64_MAX;
            CHECK(receive(first).status==Status::resource_limit && f.closes==1 && f.floor==UINT64_MAX && f.reads==0,19);
            CHECK(receive(first).status==Status::conflict && f.closes==1,20);
        } else if (mode==12) {
            first.packet_id=65536;
            CHECK(receive(first).status==Status::invalid && f.floor==1 && f.malformed,21);
        } else if (mode==13) {
            first.qos=0;first.packet_id=0;next.qos=0;next.packet_id=0;
            CHECK(receive(first).status==Status::ok && receive(next).complete,22);
        } else if (mode==14) {
            CHECK(receive(first).status==Status::ok,23);
            CHECK(receive(first).status==Status::conflict && f.floor==2 && !f.pending(),24);
            CHECK(receive(next).status==Status::conflict,25);
        } else if (mode==15) {
            f.no_intent=true;
            CHECK(receive(first).status==Status::conflict && f.floor==1 && f.pushes==0 && f.discards==1,26);
        } else if (mode==16) {
            first.topic_len=8;
            CHECK(receive(first).status==Status::invalid && f.malformed && f.floor==1,27);
        } else if (mode==17) {
            CHECK(receive(first).status==Status::ok,28);
            CHECK(f.discard_through(5)==Status::ok,29);
            CHECK(receive(next).status==Status::conflict && f.floor==5,30);
            CHECK(receive(first).status==Status::ok && f.floor==6,31);
        } else if (mode==18) {
            CHECK(capture.admit_legacy(10,10)==Status::ok,32);
            CHECK(receive(first).status==Status::conflict && !f.pending() && f.floor==0 && f.reads==0 && f.pushes==0,33);
            CHECK(capture.admit_legacy(10,10)==Status::ok,34);
        } else if (mode==19) {
            CHECK(receive(first).status==Status::ok && capture.native_owned(),35);
            CHECK(capture.admit_legacy(10,10)==Status::conflict && f.pending() && f.floor==1 && f.pushes==1,36);
            CHECK(receive(next).complete && capture.admit_legacy(10,10)==Status::conflict,37);
        } else if (mode==20) {
            CHECK(receive(first,false).status==Status::unauthorized && capture.native_owned() && f.floor==1,38);
            CHECK(capture.admit_legacy(10,10)==Status::conflict && f.floor==1 && f.pushes==0,39);
        } else if (mode==21) {
            CHECK(capture.admit_legacy(10,11)==Status::unauthorized && !capture.native_owned() && f.floor==0,40);
            CHECK(capture.admit_legacy(0,0)==Status::unauthorized && !capture.native_owned(),41);
            CHECK(receive(first).status==Status::ok && f.pending() && f.floor==1,42);
            CHECK(capture.admit_legacy(10,11)==Status::unauthorized && capture.native_owned() && f.pending(),43);
            CHECK(receive(next).complete && f.floor==1,44);
        } else if (mode==22) {
            CHECK(!capture.callbacks_retired() && capture.retire(10,11)==Status::unauthorized &&
                !capture.callbacks_retired() && f.floor==0,45);
            CHECK(receive(first).status==Status::ok && f.pending() && f.floor==1,46);
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired(),47);
            CHECK(receive(next).status==Status::conflict && f.pending() && f.floor==1 && f.pushes==1,48);
        } else if (mode==23) {
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired() && f.floor==0,49);
            CHECK(receive(first).status==Status::conflict && f.floor==0 && f.pushes==0 && f.reads==0,50);
            CHECK(capture.admit_legacy(10,10)==Status::conflict,51);
            CHECK(capture.retire(10,10)==Status::conflict && capture.callbacks_retired(),52);
        } else if (mode==24) {
            CHECK(capture.retire(0,0)==Status::unauthorized && !capture.callbacks_retired(),53);
            CHECK(capture.retire(10,0)==Status::unauthorized && !capture.callbacks_retired(),54);
            CHECK(receive(first).status==Status::ok && f.pending(),55);
            capture.close_local();CHECK(capture.callbacks_retired() && f.pending(),56);
            CHECK(receive(next).status==Status::conflict && f.pushes==1 && f.floor==1,57);
        } else if (mode==25) {
            CHECK(capture.admit_legacy(10,10)==Status::ok,58);
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired(),59);
            CHECK(capture.admit_legacy(10,10)==Status::conflict && f.floor==0,60);
            CHECK(receive(first).status==Status::conflict && f.floor==0,61);
        } else if (mode==26) {
            CHECK(receive(first,false).status==Status::unauthorized && f.floor==1,62);
            CHECK(capture.retire(10,11)==Status::unauthorized && !capture.callbacks_retired(),63);
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired() && f.floor==1,64);
            CHECK(receive(first).status==Status::conflict && f.floor==1,65);
        } else if (mode==27) {
            CHECK(receive(first).status==Status::ok && f.floor==1,66);
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired(),67);
            CHECK(capture.retire(10,11)==Status::unauthorized && capture.callbacks_retired(),68);
            CHECK(receive(first).status==Status::conflict && f.reads==1 && f.floor==1,69);
        } else {
            capture.close_local();CHECK(capture.callbacks_retired(),70);
            CHECK(receive(next).status==Status::conflict && f.floor==0 && f.pushes==0,71);
            CHECK(capture.admit_legacy(10,10)==Status::conflict,72);
        }
    }
    // EV108: real production capture helper, complete HA birth uses the SAME
    // command receive floor; this is a narrow fixture, not an ESP-MQTT broker.
    constexpr std::string_view birth_topic="homeassistant/status",online="online";
    for (unsigned mode=0;mode<25;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData birth{10,42,1,{birth_topic.data(),birth_topic.size()},
            {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,true};
        NativeMqttData command{10,73,1,{name.data(),name.size()},
            {payload.data(),3},static_cast<int>(name.size()),3,6,0,false};
        NativeMqttData tail{10,73,1,{}, {payload.data()+3,3},0,3,6,3,false};
        unsigned notices{};Status callback_status=Status::ok;bool suppress_consume=false;
        bool callback_close=false;
        auto notify=[&](std::uint64_t session,std::uint64_t ordinal,std::string_view topic,
                std::string_view bytes) noexcept {
            ++notices;
            if (session!=10 || topic!=birth_topic || bytes!="online") return Status::unauthorized;
            if (callback_close) {f.shut=true;return Status::timeout;}
            if (callback_status!=Status::ok) return callback_status;
            if (!suppress_consume) f.floor=ordinal;
            return Status::ok;
        };
        auto on_birth=[&](NativeMqttData event,bool active=true) noexcept {
            return capture.receive_birth(10,active,f,event,notify,
                [&]() noexcept {++f.closes;f.shut=true;f.assembling=false;});
        };
        auto on_command=[&](const NativeMqttData& e,bool active=true) noexcept {
            return capture.receive(10,active,f,e,[&](auto... args) noexcept {return f.push(args...);},
                [&]() noexcept {++f.closes;f.shut=true;f.assembling=false;});
        };
        switch(mode) {
        case 0:
            CHECK(on_birth(birth)==Status::ok && f.floor==1 && notices==1 && capture.native_owned(),100);
            CHECK(on_command(command).status==Status::ok && f.floor==2 && f.assembling && f.reads==1,101);
            CHECK(on_command(tail).complete && f.floor==2,102);
            CHECK(on_birth(birth)==Status::ok && f.floor==3 && notices==2,103);
            break;
        case 1:
            birth.qos=0;birth.packet_id=0;birth.retained=false;
            CHECK(on_birth(birth)==Status::ok && notices==1 && f.floor==1,104);break;
        case 2:
            birth.session=11;
            CHECK(on_birth(birth)==Status::unauthorized && f.floor==0 && notices==0 && !capture.native_owned(),105);
            birth.session=10;
            CHECK(on_birth(birth)==Status::ok && f.floor==1,106);break;
        case 3:
            CHECK(on_birth(birth,false)==Status::unauthorized && f.floor==1 && notices==0 && capture.native_owned(),107);
            CHECK(on_birth(birth)==Status::ok && f.floor==2 && notices==1,108);break;
        case 4:
            CHECK(on_command(command).status==Status::ok && f.assembling && f.floor==1,109);
            CHECK(on_birth(birth)==Status::busy && f.assembling && f.floor==1 && notices==0,110);
            CHECK(on_command(tail).complete && f.floor==1,111);
            CHECK(on_birth(birth)==Status::ok && f.floor==2,112);break;
        case 5:
            CHECK(capture.admit_legacy(10,10)==Status::ok,113);
            CHECK(on_birth(birth)==Status::conflict && notices==0 && f.floor==0,114);break;
        case 6:
            f.floor=UINT64_MAX;
            CHECK(on_birth(birth)==Status::resource_limit && f.closes==1 && notices==0 && f.floor==UINT64_MAX,115);
            CHECK(on_birth(birth)==Status::conflict,116);break;
        case 7:
            birth.topic=birth.topic.first(3);
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0 && f.discards==1,117);
            CHECK(on_command(command).status==Status::ok && f.floor==2,118);break;
        case 8:
            birth.data=birth.data.first(3);
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,119);break;
        case 9:
            birth.offset=1;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,120);break;
        case 10:
            birth.total=7;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,121);break;
        case 11:
            birth.qos=1;birth.packet_id=0;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,122);break;
        case 12:
            birth.qos=2;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,123);break;
        case 13:
            callback_status=Status::unauthorized;
            CHECK(on_birth(birth)==Status::unauthorized && f.floor==1 && f.discards==1 && notices==1,124);
            CHECK(on_birth(birth)==Status::unauthorized && f.floor==2 && notices==2,125);break;
        case 14:
            suppress_consume=true;
            CHECK(on_birth(birth)==Status::conflict && f.closes==1 && notices==1 && f.floor==0,126);
            CHECK(on_command(command).status==Status::conflict,127);break;
        case 15:
            callback_close=true;
            CHECK(on_birth(birth)==Status::timeout && f.shut && f.floor==0 && notices==1,128);break;
        case 16:
            birth.topic_len=0;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,129);
            birth.topic_len=static_cast<int>(birth_topic.size());
            CHECK(on_birth(birth)==Status::ok && f.floor==2,130);break;
        case 17:
            birth.packet_id=70000;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,131);
            CHECK(capture.admit_legacy(10,10)==Status::conflict && f.floor==1,132);break;
        case 18: {
            constexpr std::string_view wrong_topic="homeassistant/unknown";
            birth.topic={wrong_topic.data(),wrong_topic.size()};
            birth.topic_len=static_cast<int>(wrong_topic.size());
            CHECK(on_birth(birth)==Status::unauthorized && f.floor==1 && notices==1,133);
            birth.topic={birth_topic.data(),birth_topic.size()};
            birth.topic_len=static_cast<int>(birth_topic.size());
            CHECK(on_birth(birth)==Status::ok && f.floor==2 && notices==2,134);
            break;
        }
        case 19: {
            constexpr std::string_view wrong_payload="onlino";
            birth.data={wrong_payload.data(),wrong_payload.size()};
            CHECK(on_birth(birth)==Status::unauthorized && f.floor==1 && notices==1,135);
            birth.data={online.data(),online.size()};
            CHECK(on_birth(birth)==Status::ok && f.floor==2 && notices==2,136);
            break;
        }
        case 20:
            birth.topic_len=97;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,137);break;
        case 21:
            birth.data_len=-1;
            CHECK(on_birth(birth)==Status::invalid && f.floor==1 && notices==0,138);break;
        case 22:
            CHECK(on_birth(birth)==Status::ok && f.floor==1 && notices==1,139);
            CHECK(capture.retire(10,11)==Status::unauthorized && capture.native_owned(),140);
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired(),141);
            CHECK(on_birth(birth)==Status::conflict && f.floor==1 && notices==1,142);break;
        case 23:
            CHECK(capture.retire(10,10)==Status::ok && capture.callbacks_retired(),143);
            CHECK(on_birth(birth)==Status::conflict && notices==0 && f.floor==0,144);
            CHECK(capture.admit_legacy(10,10)==Status::conflict,145);break;
        default:
            CHECK(on_birth(birth,false)==Status::unauthorized && f.floor==1,146);
            capture.close_local();CHECK(capture.callbacks_retired(),147);
            CHECK(on_birth(birth)==Status::conflict && f.floor==1 && notices==0,148);break;
        }
    }
    // EV110: synchronous callback lease must exclude accidental nested native
    // callbacks and must not report success after a synchronous local revoke.
    // Uses the actual production header, but still not an actual Root/SDK test.
    for (unsigned mode=0;mode<10;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData command{10,42,1,{name.data(),name.size()},
            {payload.data(),3},7,3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        NativeMqttData birth{10,73,1,{birth_topic.data(),birth_topic.size()},
            {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,true};
        unsigned push_calls{},birth_calls{};
        Status nested=Status::ok;
        auto close=[&]() noexcept {++f.closes;f.shut=true;f.assembling=false;};
        auto plain_push=[&](auto... args) noexcept {++push_calls;return f.push(args...);};
        auto plain_birth=[&](std::uint64_t, std::uint64_t ordinal,
                std::string_view, std::string_view) noexcept {
            ++birth_calls;f.floor=ordinal;return Status::ok;
        };
        auto receive_plain=[&](const NativeMqttData& e) noexcept {
            return capture.receive(10,true,f,e,plain_push,close);
        };
        auto birth_plain=[&]() noexcept {return capture.receive_birth(10,true,f,birth,plain_birth,close);};
        if (mode==0 || mode==1 || mode==2 || mode==3 || mode==6) {
            auto pushing=[&](auto... args) noexcept {
                if (mode==0) nested=receive_plain(command).status;
                if (mode==1) nested=birth_plain();
                if (mode==2) capture.close_local();
                if (mode==3) {auto wrong=command;wrong.session=11;nested=receive_plain(wrong).status;}
                if (mode==6) nested=capture.retire(10,10);
                return plain_push(args...);
            };
            const auto first=capture.receive(10,true,f,command,pushing,close);
            if (mode==0 || mode==1) {
                CHECK(nested==Status::busy && first.status==Status::ok && f.floor==1 &&
                    push_calls==1 && birth_calls==0 && f.reads==1 && f.pending(),200+static_cast<int>(mode));
                CHECK(receive_plain(tail).complete && f.floor==1 && push_calls==2,208+static_cast<int>(mode));
            } else if (mode==3) {
                CHECK(nested==Status::unauthorized && first.status==Status::ok && f.pending() && f.floor==1,203);
                CHECK(receive_plain(tail).complete,213);
            } else {
                CHECK(first.status==Status::conflict && capture.callbacks_retired() &&
                    f.floor==1 && push_calls==1,204+static_cast<int>(mode));
                CHECK(receive_plain(tail).status==Status::conflict && f.floor==1 && push_calls==1,214+static_cast<int>(mode));
            }
        } else if (mode==4 || mode==5) {
            auto notifying=[&](std::uint64_t session,std::uint64_t ordinal,
                    std::string_view topic,std::string_view bytes) noexcept {
                ++birth_calls;
                if (mode==4) nested=receive_plain(command).status;
                else nested=birth_plain();
                return plain_birth(session,ordinal,topic,bytes);
            };
            CHECK(capture.receive_birth(10,true,f,birth,notifying,close)==Status::ok &&
                nested==Status::busy && f.floor==1 && push_calls==0 && birth_calls==2,220+static_cast<int>(mode));
            CHECK(receive_plain(command).status==Status::ok && f.floor==2 && f.pending(),230+static_cast<int>(mode));
        } else if (mode==7) {
            auto notifying=[&](std::uint64_t session,std::uint64_t ordinal,
                    std::string_view topic,std::string_view bytes) noexcept {
                ++birth_calls;capture.close_local();
                return plain_birth(session,ordinal,topic,bytes);
            };
            CHECK(capture.receive_birth(10,true,f,birth,notifying,close)==Status::conflict &&
                capture.callbacks_retired() && f.floor==1 && birth_calls==2,240);
            CHECK(receive_plain(command).status==Status::conflict && f.floor==1 && push_calls==0,241);
        } else if (mode==8) {
            command.data_len=4; // independently established extent is 3.
            auto closing_bad=[&](auto... args) noexcept {
                capture.close_local();return plain_push(args...);
            };
            const auto got=capture.receive(10,true,f,command,closing_bad,close);
            CHECK(got.status==Status::conflict && capture.callbacks_retired() &&
                f.floor==1 && f.malformed && push_calls==1,242);
            CHECK(receive_plain(command).status==Status::conflict && f.floor==1 && push_calls==1,243);
        } else {
            auto notifying=[&](std::uint64_t, std::uint64_t,
                    std::string_view, std::string_view) noexcept {
                ++birth_calls;capture.close_local();return Status::unauthorized;
            };
            CHECK(capture.receive_birth(10,true,f,birth,notifying,close)==Status::conflict &&
                capture.callbacks_retired() && birth_calls==1 && f.floor==0 && f.discards==0,244);
            CHECK(receive_plain(command).status==Status::conflict && f.floor==0,245);
        }
    }
    // EV111: the callback's receive-floor readback is a postcondition for
    // every command push, including a completed command and malformed path.
    // Model deliberately compromised synchronous downstream hooks; this
    // does NOT claim the real Root/SDK can be driven in this isolated fixture.
    for (unsigned mode=0;mode<10;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData first{10,42,1,{name.data(),name.size()},
            {payload.data(),3},static_cast<int>(name.size()),3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        if (mode==2 || mode==3) {first.total=3;first.data_len=3;}
        if (mode==5 || mode==7) first.data_len=4; // positive metadata reject
        auto push=[&](auto... args) noexcept {
            const auto r=f.push(args...);
            const bool change=(mode<=5 || (mode>=8 && f.pushes==2));
            if (change) {
                if (mode==1 || mode==3 || mode==9) f.floor=0;
                else if (mode==4) f.floor=UINT64_MAX;
                else ++f.floor;
            }
            return r;
        };
        auto close=[&]() noexcept {++f.closes;f.shut=true;f.assembling=false;};
        auto receive=[&](const NativeMqttData& e) noexcept {
            return capture.receive(10,true,f,e,push,close);
        };
        if (mode>=8) {
            CHECK(receive(first).status==Status::ok && f.floor==1 && f.pending() &&
                f.closes==0 && f.pushes==1,246+static_cast<int>(mode));
            CHECK(receive(tail).status==Status::conflict && f.closes==1 &&
                f.shut && f.pushes==2 && !f.pending(),256+static_cast<int>(mode));
        } else if (mode<=5) {
            CHECK(receive(first).status==Status::conflict && f.closes==1 &&
                f.shut && f.pushes==1 && !f.pending(),266+static_cast<int>(mode));
            CHECK(receive(first).status==Status::conflict && f.pushes==1 && f.closes==1,
                276+static_cast<int>(mode));
            if (mode==5) CHECK(f.malformed,286);
        } else if (mode==6) {
            CHECK(receive(first).status==Status::ok && f.floor==1 && f.pending(),287);
            CHECK(receive(tail).complete && f.floor==1 && f.closes==0,288);
        } else {
            CHECK(receive(first).status==Status::invalid && f.floor==1 &&
                f.malformed && f.closes==0,289);
        }
    }
    // EV112: a successful discard return is not evidence that a command
    // assembly was cleared or the fragment owner's receive ordinal reached
    // the exact issued value. Verify both for birth and suspended commands.
    // This is an adversarial narrow fixture, not actual native Root/SDK.
    for (unsigned mode=0;mode<16;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData command{10,42,1,{name.data(),name.size()},
            {payload.data(),3},7,3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        NativeMqttData birth{10,73,1,{birth_topic.data(),birth_topic.size()},
            {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,true};
        unsigned notify_calls{};
        auto close=[&]() noexcept {++f.closes;f.shut=true;f.assembling=false;};
        auto pushing=[&](auto... args) noexcept {return f.push(args...);};
        auto notifying=[&](std::uint64_t,std::uint64_t,std::string_view,std::string_view) noexcept {
            ++notify_calls;return Status::unauthorized;
        };
        auto command_receive=[&](const NativeMqttData& e,bool active) noexcept {
            return capture.receive(10,active,f,e,pushing,close);
        };
        auto birth_receive=[&](const NativeMqttData& e,bool active) noexcept {
            return capture.receive_birth(10,active,f,e,notifying,close);
        };
        using D=Fragments::DropFault;
        if (mode==0 || mode==5 || mode==8 || mode==11) f.drop_fault=D::skip;
        if (mode==1 || mode==6 || mode==9) f.drop_fault=D::overrun;
        if (mode==2 || mode==7) f.drop_fault=D::pending;
        if (mode==3 || mode==10) f.drop_fault=D::rewind;
        if (mode==4 || mode==12) f.drop_fault=D::fail;
        if (mode==13) {f.drop_fault=D::retire;f.retire_owner=&capture;}
        if (mode<=4) {
            CHECK(birth_receive(birth,false)==(mode==4?Status::resource_limit:Status::conflict) &&
                f.discards==1 && f.closes==1 && f.shut && notify_calls==0,300+static_cast<int>(mode));
            CHECK(birth_receive(birth,true)==Status::conflict && f.discards==1,310+static_cast<int>(mode));
        } else if (mode==5 || mode==6) {
            birth.total=7;
            CHECK(birth_receive(birth,true)==Status::conflict && f.discards==1 &&
                f.shut && f.closes==1 && notify_calls==0,320+static_cast<int>(mode));
        } else if (mode==7 || mode==8) {
            CHECK(birth_receive(birth,true)==Status::conflict && f.discards==1 &&
                f.shut && f.closes==1 && notify_calls==1,330+static_cast<int>(mode));
        } else if (mode>=9 && mode<=12) {
            CHECK(command_receive(command,false).status==
                (mode==12?Status::resource_limit:Status::conflict) &&
                f.discards==1 && f.shut && f.closes==1 && f.reads==0 && f.pushes==0,
                340+static_cast<int>(mode));
        } else if (mode==13) {
            CHECK(birth_receive(birth,false)==Status::conflict &&
                capture.callbacks_retired() && f.discards==1 && f.closes==0,
                350);
            CHECK(birth_receive(birth,false)==Status::conflict && f.discards==1,351);
        } else if (mode==14) {
            CHECK(command_receive(command,true).status==Status::ok && f.pending() && f.floor==1,352);
            CHECK(command_receive(tail,false).status==Status::unauthorized &&
                !f.pending() && f.floor==1 && f.discards==1 && f.closes==0,353);
            CHECK(command_receive(tail,true).status==Status::conflict && f.discards==1,354);
        } else {
            CHECK(birth_receive(birth,false)==Status::unauthorized && f.floor==1 &&
                f.discards==1 && f.closes==0 && notify_calls==0,355);
            birth.total=7;
            CHECK(birth_receive(birth,true)==Status::invalid && f.floor==2 &&
                f.discards==2 && f.closes==0 && notify_calls==0,356);
            birth.total=6;
            CHECK(birth_receive(birth,true)==Status::unauthorized && f.floor==3 &&
                f.discards==3 && f.closes==0 && notify_calls==1,357);
        }
    }
    // EV113: receipt/assembly postcondition against an untrusted *behavior*
    // from the synchronous downstream hook, on the SAME production boundary.
    // The real MqttLightFragments owner has a `LightFragmentReceipt::complete`
    // contract: complete means delivered to ingress, not physically applied.
    // A false receipt cannot leave a stale packet/first-fragment owner live.
    for (unsigned mode=0;mode<20;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData first{10,42,1,{name.data(),name.size()},
            {payload.data(),3},7,3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        const bool complete_first=mode>=6 && mode<=10;
        const bool malformed_first=mode>=11 && mode<=14;
        const bool continuation=mode>=15;
        if (complete_first) first.total=3;
        if (malformed_first) first.data_len=4; // signed metadata exceeds span
        unsigned callback_calls{};
        auto push=[&](auto... args) noexcept {
            ++callback_calls;
            auto r=f.push(args...);
            if (!continuation || callback_calls==2) {
                switch(mode) {
                case 1:case 5: r.complete=true;break;
                case 2: r.status=Status::unauthorized;break;
                case 3: r.status=Status::invalid;break;
                case 4:case 8:case 10:case 14:case 17:
                    f.assembling=(mode!=4);break;
                case 7:case 15: r.complete=false;break;
                case 9:case 18: r.status=Status::invalid;break;
                case 19: r.status=Status::invalid;f.assembling=true;break;
                case 12: r.status=Status::ok;break;
                case 13: r.complete=true;break;
                default: break;
                }
            }
            return r;
        };
        auto close=[&]() noexcept {++f.closes;f.shut=true;f.assembling=false;};
        auto receive=[&](const NativeMqttData& e) noexcept {
            return capture.receive(10,true,f,e,push,close);
        };
        if (continuation) {
            const auto first_receipt=receive(first);
            CHECK(first_receipt.status==Status::ok && !first_receipt.complete &&
                f.floor==1 && f.pending() && f.closes==0 && callback_calls==1,
                400+static_cast<int>(mode));
        }
        const auto result=receive(continuation?tail:first);
        const bool accepted=(mode==0 || mode==6 || mode==16);
        const bool allowed_error=(mode==9 || mode==11 || mode==18);
        if (accepted) {
            CHECK(result.status==Status::ok && f.closes==0 && !f.shut &&
                result.complete==(!f.pending()) && f.floor==1,
                420+static_cast<int>(mode));
            if (mode==0) {
                CHECK(receive(tail).status==Status::ok && !f.pending() && f.closes==0,
                    450);
            }
        } else if (allowed_error) {
            CHECK(result.status==Status::invalid && f.closes==0 && !f.shut &&
                f.floor==1 && !f.pending(),460+static_cast<int>(mode));
            if (mode==11) CHECK(f.malformed && callback_calls==1,471);
        } else {
            CHECK(result.status==Status::conflict && f.closes==1 && f.shut &&
                !f.pending() && f.floor==1,480+static_cast<int>(mode));
            const auto prev_calls=callback_calls;
            CHECK(receive(first).status==Status::conflict && f.closes==1 &&
                callback_calls==prev_calls,510+static_cast<int>(mode));
        }
    }
    // EV114: missing immutable arrival must never be replaced with Stamp{}.
    // A zero-valued root stamp makes the former fallback falsely acceptable.
    // Separate post-observation retirement/ordinal checks prohibit a push
    // after synchronous closure or concurrent-domain mutation.
    for (unsigned mode=0;mode<24;++mode) {
        Fragments f;MqttNativeReceive capture;
        NativeMqttData first{10,42,1,{name.data(),name.size()},
            {payload.data(),3},7,3,6,0,false};
        NativeMqttData tail{10,42,1,{}, {payload.data()+3,3},0,3,6,3,false};
        auto close=[&]() noexcept {++f.closes;f.shut=true;f.assembling=false;};
        auto push=[&](auto...args) noexcept {return f.push(args...);};
        auto receive=[&](const NativeMqttData& e,bool active=true) noexcept {
            return capture.receive(10,active,f,e,push,close);
        };
        if (mode<=9) {
            f.no_intent=true;
            if (mode==1 || mode==9) f.current={0,0,0};
            if (mode==2) f.drop_fault=Fragments::DropFault::skip;
            if (mode==3) f.drop_fault=Fragments::DropFault::overrun;
            if (mode==4) f.drop_fault=Fragments::DropFault::rewind;
            if (mode==5) f.drop_fault=Fragments::DropFault::pending;
            if (mode==6) f.drop_fault=Fragments::DropFault::fail;
            if (mode==7) {f.drop_fault=Fragments::DropFault::retire;f.retire_owner=&capture;}
            if (mode==8) f.floor=UINT64_MAX-1;
            const auto result=receive(first);
            CHECK(result.status==(mode==6?Status::resource_limit:Status::conflict) &&
                f.pushes==0 && f.reads==1 && f.discards==1,
                600+static_cast<int>(mode));
            if (mode>=2 && mode<=6) {
                CHECK(f.closes==1 && f.shut && !f.pending(),610+static_cast<int>(mode));
            } else if (mode==7) {
                CHECK(capture.callbacks_retired() && f.closes==0 && f.floor==1,617);
                CHECK(receive(first).status==Status::conflict && f.reads==1,618);
            } else if (mode==8) {
                CHECK(f.floor==UINT64_MAX && f.closes==0,619);
                CHECK(receive(first).status==Status::resource_limit && f.closes==1,620);
            } else if (mode==9) {
                f.no_intent=false;f.current={1,2,3};
                CHECK(receive(first).status==Status::ok && f.floor==2 && f.pending() &&
                    f.pushes==1 && f.reads==2,621);
            } else {
                CHECK(f.floor==1 && !f.pending() && f.closes==0,622+static_cast<int>(mode));
                CHECK(receive(tail).status==Status::conflict && f.pushes==0,626+static_cast<int>(mode));
            }
        } else if (mode<=16) {
            CHECK(receive(first).status==Status::ok && f.pending() && f.floor==1,630+static_cast<int>(mode));
            f.missing_pending_stamp=true;
            if (mode==11) f.drop_fault=Fragments::DropFault::skip;
            if (mode==12) f.drop_fault=Fragments::DropFault::overrun;
            if (mode==13) f.drop_fault=Fragments::DropFault::fail;
            if (mode==14) {f.drop_fault=Fragments::DropFault::retire;f.retire_owner=&capture;}
            const auto result=receive(tail);
            CHECK(result.status==(mode==13?Status::resource_limit:Status::conflict) &&
                f.pushes==1 && f.discards==1 && f.reads==1,640+static_cast<int>(mode));
            if (mode==11 || mode==12 || mode==13) {
                CHECK(f.closes==1 && f.shut,650+static_cast<int>(mode));
            } else if (mode==14) {
                CHECK(capture.callbacks_retired() && f.closes==0 && !f.pending(),654);
            } else {
                CHECK(!f.pending() && f.floor==1 && f.closes==0,660+static_cast<int>(mode));
                if (mode==15) {
                    f.missing_pending_stamp=false;
                    CHECK(receive(first).status==Status::ok && f.floor==2 && f.pushes==2,665);
                }
            }
        } else if (mode<=20) {
            if (mode==17) {f.arrival_retire=true;f.retire_owner=&capture;}
            if (mode==18) f.arrival_close=true;
            if (mode==19) f.arrival_advance=true;
            if (mode==20) f.arrival_wrap=true;
            const auto result=receive(first);
            CHECK(result.status==Status::conflict && f.pushes==0 && f.reads==1 && f.discards==0,
                670+static_cast<int>(mode));
            if (mode==17) CHECK(capture.callbacks_retired() && f.closes==0,677);
            if (mode==18) CHECK(f.shut && f.closes==0 && f.floor==0,678);
            if (mode==19) CHECK(f.floor==1 && f.closes==1 && f.shut,679);
            if (mode==20) CHECK(f.floor==UINT64_MAX && f.closes==1 && f.shut,680);
        } else if (mode==21) {
            f.no_intent=true;
            first.session=11;
            CHECK(receive(first).status==Status::unauthorized && f.discards==0 &&
                f.pushes==0 && f.reads==0 && f.floor==0,681);
            first.session=10;
            CHECK(receive(first).status==Status::conflict && f.discards==1 && f.floor==1,682);
        } else if (mode==22) {
            f.no_intent=true;
            CHECK(receive(first,false).status==Status::unauthorized && f.discards==1 &&
                f.reads==0 && f.pushes==0 && f.floor==1,683);
        } else {
            f.no_intent=true;
            CHECK(receive(first).status==Status::conflict && f.floor==1 && f.discards==1,684);
            f.no_intent=false;
            CHECK(receive(first).status==Status::ok && f.floor==2 && f.reads==2 &&
                f.pushes==1 && f.pending() && f.closes==0,685);
            CHECK(receive(tail).complete && !f.pending() && f.pushes==2,686);
        }
    }
    std::printf("production native receive capture interface: 29 command + 25 birth + 10 callback-lease + 10 floor-exact + 16 discard-lease + 20 receipt-coherence + 24 arrival-lease groups, cursor=%zu event=%zu bytes (host only)\n",sizeof(MqttNativeReceive),sizeof(NativeMqttData));
}
