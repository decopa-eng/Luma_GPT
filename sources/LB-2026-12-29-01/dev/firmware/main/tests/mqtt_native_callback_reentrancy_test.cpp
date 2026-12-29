#include "mqtt_native_receive.hpp"
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>

using luma::app::MqttNativeReceive;
using luma::app::NativeMqttData;
using luma::contracts::ControlStamp;
using luma::contracts::Status;

// Synchronous adversarial owner, not a native ESP-MQTT transport or actual Root.
struct CallbackOwner {
    std::uint64_t floor{};
    bool pending_{},closed_{};
    unsigned observe_mode{},observations{},discards{};
    bool close_on_discard{};
    [[nodiscard]] std::uint64_t receive_floor() const noexcept {return floor;}
    [[nodiscard]] bool pending() const noexcept {return pending_;}
    [[nodiscard]] bool closed() const noexcept {return closed_;}
    [[nodiscard]] std::optional<ControlStamp> observe_arrival() noexcept {
        ++observations;
        if (observe_mode==1) ++floor; // A foreign issuer took the receive ordinal.
        if (observe_mode==2) pending_=true; // An assembly appeared in a callback.
        if (observe_mode==3) return {}; // No immutable arrival stamp exists.
        if (observe_mode==4) closed_=true; // Owner closes during stamp observation.
        return ControlStamp{1,7,0};
    }
    [[nodiscard]] std::optional<ControlStamp> pending_arrival() const noexcept {
        if (!pending_) return {};
        return ControlStamp{1,7,0};
    }
    [[nodiscard]] Status discard_through(std::uint64_t ordinal) noexcept {
        ++discards;
        if (closed_ || ordinal<floor) return Status::conflict;
        floor=ordinal;pending_=false;
        if (close_on_discard) closed_=true;
        return Status::ok;
    }
};
struct CallbackReceipt { Status status; bool complete{}; };
#define CHECK(test,id) do {++checks;if (!(test)) {std::fprintf(stderr,"assertion %d\n",(id));return (id);}} while(false)

int main() {
    unsigned checks{};
    constexpr std::string_view birth_topic="homeassistant/status", online="online";
    constexpr std::string_view command_topic="luma/light/set", command_data="{}";
    const NativeMqttData birth{10,42,1,{birth_topic.data(),birth_topic.size()},
        {online.data(),online.size()},static_cast<int>(birth_topic.size()),6,6,0,false};
    const NativeMqttData command{10,17,1,{command_topic.data(),command_topic.size()},
        {command_data.data(),command_data.size()},static_cast<int>(command_topic.size()),2,2,0,false};
    // A nested birth must be inert, including its notification and receive floor.
    {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned callbacks{},closes{};Status nested=Status::invalid;
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto inner=[&](std::uint64_t,std::uint64_t ordinal,std::string_view,std::string_view) noexcept {
            ++callbacks;owner.floor=ordinal;return Status::ok;
        };
        auto outer=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            ++callbacks;
            nested=capture.receive_birth(10,true,owner,birth,inner,close);
            owner.floor=ordinal;return Status::ok;
        };
        CHECK(capture.receive_birth(10,true,owner,birth,outer,close)==Status::ok &&
            nested==Status::busy && owner.floor==1 && callbacks==1 && closes==0,1);
        CHECK(capture.receive_birth(10,true,owner,birth,inner,close)==Status::ok &&
            owner.floor==2 && callbacks==2 && closes==0 && capture.native_owned(),2);
    }
    // A birth notification cannot recursively admit a command on that owner.
    {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned pushes{},closes{};CallbackReceipt nested{Status::invalid};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto push=[&](std::uint64_t,std::uint64_t,const char*,int,bool,int,int,
                const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            ++pushes;return {Status::ok,true};
        };
        auto notify=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            nested=capture.receive(10,true,owner,command,push,close);
            owner.floor=ordinal;return Status::ok;
        };
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::ok &&
            nested.status==Status::busy && pushes==0 && owner.floor==1 && closes==0,3);
    }
    // Conversely, a command admission callback cannot nest a birth or consume
    // the next ordinal. A complete command is not a physical ACK.
    {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned notifies{},closes{};Status nested=Status::invalid;
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t,std::string_view,std::string_view) noexcept {
            ++notifies;return Status::ok;
        };
        auto push=[&](std::uint64_t,std::uint64_t ordinal,const char*,int,bool,int,int,
                const char*,int,ControlStamp stamp) noexcept -> CallbackReceipt {
            if (stamp.epoch!=1 || stamp.revision!=7) return {Status::invalid};
            nested=capture.receive_birth(10,true,owner,birth,notify,close);
            owner.floor=ordinal;return {Status::ok,true};
        };
        const auto r=capture.receive(10,true,owner,command,push,close);
        CHECK(r.status==Status::ok && r.complete && nested==Status::busy &&
            owner.floor==1 && notifies==0 && closes==0 && !owner.pending_,4);
    }
    // A synchronous local revoke cannot be undone by a dishonest successful
    // notification, nor may another callback reuse that owner.
    {
        CallbackOwner owner;MqttNativeReceive capture;unsigned closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            owner.floor=ordinal;capture.close_local();return Status::ok;
        };
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            capture.callbacks_retired() && owner.floor==1 && closes==0 && owner.discards==0,5);
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            owner.floor==1 && closes==0,6);
    }
    // An owner closed inside the callback also vetoes OK without any discard.
    {
        CallbackOwner owner;MqttNativeReceive capture;unsigned closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            owner.floor=ordinal;owner.closed_=true;return Status::ok;
        };
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            owner.floor==1 && owner.discards==0 && closes==0,7);
    }
    // The first arrival observer may not alter either assembly ownership or
    // the ordinal. It must not be followed by even a malformed command push.
    for (unsigned mode=1;mode<=3;++mode) {
        CallbackOwner owner;owner.observe_mode=mode;MqttNativeReceive capture;
        unsigned pushes{},closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;owner.pending_=false;};
        auto push=[&](std::uint64_t,std::uint64_t,const char*,int,bool,int,int,
                const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            ++pushes;return {Status::invalid};
        };
        const auto r=capture.receive(10,true,owner,command,push,close);
        CHECK(r.status==Status::conflict && pushes==0 && owner.observations==1,8+static_cast<int>(mode));
        if (mode<3) {
            CHECK(closes==1 && owner.closed_ && owner.discards==0,12+static_cast<int>(mode));
        } else {
            CHECK(closes==0 && !owner.closed_ && owner.discards==1 && owner.floor==1,15);
        }
    }
    // Failed or dishonest command delivery may not leave a resumable pending
    // assembly. Mutating the same ordinal does not make that receipt valid.
    for (unsigned mode=0;mode<2;++mode) {
        CallbackOwner owner;MqttNativeReceive capture;unsigned closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;owner.pending_=false;};
        auto push=[&](std::uint64_t,std::uint64_t ordinal,const char*,int,bool,int,int,
                const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            owner.floor=ordinal;owner.pending_=true;
            return mode==0?CallbackReceipt{Status::invalid}:CallbackReceipt{Status::ok,true};
        };
        const auto r=capture.receive(10,true,owner,command,push,close);
        CHECK(r.status==Status::conflict && closes==1 && owner.closed_ && owner.floor==1,
            16+static_cast<int>(mode));
    }
    // Invalid QoS is rejected through the single malformed-fragment path;
    // it consumes one ordinal but cannot reach admitted command payload logic.
    {
        CallbackOwner owner;MqttNativeReceive capture;unsigned pushes{},closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto push=[&](std::uint64_t,std::uint64_t ordinal,const char* topic,int topic_len,
                bool,int,int,const char* data,int data_len,ControlStamp) noexcept -> CallbackReceipt {
            ++pushes;owner.floor=ordinal;
            return (!topic && !data && topic_len==0 && data_len==0)
                ?CallbackReceipt{Status::invalid}:CallbackReceipt{Status::ok,true};
        };
        auto bad=command;bad.qos=2;
        CHECK(capture.receive(10,true,owner,bad,push,close).status==Status::invalid &&
            pushes==1 && owner.floor==1 && closes==0 && !owner.pending_,18);
        CHECK(capture.admit_legacy(10,10)==Status::conflict && capture.native_owned(),19);
    }
    // No callback is allowed to validate an unproven birth metadata shape.
    // Each invalid first event consumes only its issued receive ordinal.
    for (unsigned mode=0;mode<6;++mode) {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned notifications{},closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t,std::string_view,std::string_view) noexcept {
            ++notifications;return Status::ok;
        };
        auto malformed=birth;
        switch (mode) {
        case 0: malformed.qos=2;break;
        case 1: malformed.packet_id=0;break;
        case 2: malformed.offset=1;break;
        case 3: malformed.total=7;break;
        case 4: malformed.data_len=7;break;
        default: malformed.topic_len=97;break;
        }
        CHECK(capture.receive_birth(10,true,owner,malformed,notify,close)==Status::invalid &&
            notifications==0 && closes==0 && owner.discards==1 && owner.floor==1,
            20+static_cast<int>(mode));
    }
    // A dishonest OK must not silently accept an unconsumed ordinal or a
    // leftover assembly. Both contradictions require owner shutdown.
    for (unsigned mode=0;mode<2;++mode) {
        CallbackOwner owner;MqttNativeReceive capture;unsigned closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;owner.pending_=false;};
        auto liar=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            if (mode==1) {owner.floor=ordinal;owner.pending_=true;}
            return Status::ok;
        };
        CHECK(capture.receive_birth(10,true,owner,birth,liar,close)==Status::conflict &&
            closes==1 && owner.closed_ && owner.discards==0,26+static_cast<int>(mode));
    }
    // Suspended first birth is consumed, never replayed on resume. A fresh
    // valid event owns the next ordinal; no new transport/session is asserted.
    {
        CallbackOwner owner;MqttNativeReceive capture;unsigned notifications{},closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t ordinal,
                std::string_view,std::string_view) noexcept {
            ++notifications;owner.floor=ordinal;return Status::ok;
        };
        CHECK(capture.receive_birth(10,false,owner,birth,notify,close)==Status::unauthorized &&
            owner.floor==1 && owner.discards==1 && notifications==0 && closes==0,28);
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::ok &&
            owner.floor==2 && notifications==1 && closes==0,29);
    }
    // Cross-session birth is inert and a legacy-owned instance cannot change
    // to native midway through the same session.
    {
        CallbackOwner owner;MqttNativeReceive capture;unsigned notifications{},closes{};
        auto close=[&]() noexcept {++closes;owner.closed_=true;};
        auto notify=[&](std::uint64_t,std::uint64_t,
                std::string_view,std::string_view) noexcept {
            ++notifications;return Status::ok;
        };
        auto wrong=birth;wrong.session=11;
        CHECK(capture.receive_birth(10,true,owner,wrong,notify,close)==Status::unauthorized &&
            owner.floor==0 && notifications==0 && closes==0,30);
        CHECK(capture.admit_legacy(10,10)==Status::ok &&
            capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            owner.floor==0 && notifications==0 && closes==0,31);
    }
    // Terminal rejection must retire the local capture owner itself, even
    // when an external close hook only requests transport shutdown. Simulate
    // a faulty/late external reset of the fragment owner: it must not permit
    // another command/birth ordinal on this one-shot capture instance.
    for (unsigned mode=0;mode<4;++mode) {
        CallbackOwner owner;MqttNativeReceive capture;unsigned closes{},pushes{},notifications{};
        auto close=[&]() noexcept {++closes;}; // intentionally does not retire the capture
        auto notify=[&](std::uint64_t,std::uint64_t,std::string_view,
                std::string_view) noexcept {
            ++notifications;return Status::ok; // dishonest success: no ordinal consumed
        };
        auto push=[&](std::uint64_t,std::uint64_t,const char*,int,bool,int,int,
                const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            ++pushes;return {Status::ok,true}; // dishonest success: no ordinal consumed
        };
        if (mode<2) owner.floor=UINT64_MAX;
        const Status got=(mode==0 || mode==2)
            ?capture.receive_birth(10,true,owner,birth,notify,close)
            :capture.receive(10,true,owner,command,push,close).status;
        CHECK(got==(mode<2?Status::resource_limit:Status::conflict) &&
            closes==1 && capture.callbacks_retired() && !owner.closed_,32+static_cast<int>(mode));
        owner.floor=0;
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            closes==1 && !owner.pending_ && owner.floor==0,36+static_cast<int>(mode));
    }
    // A terminal close hook may synchronously reenter. Retirement must be
    // visible before that hook runs, not after it, or nested calls can report
    // only the transient callback-busy state without a durable revocation.
    {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned closes{},notifications{};Status nested=Status::invalid;
        auto notify=[&](std::uint64_t,std::uint64_t,std::string_view,
                std::string_view) noexcept {
            ++notifications;return Status::ok;
        };
        auto close=[&]() noexcept {
            ++closes;
            nested=capture.receive_birth(10,true,owner,birth,notify,
                []() noexcept {});
        };
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            nested==Status::conflict && capture.callbacks_retired() &&
            closes==1 && notifications==1 && owner.floor==0,40);
    }
    // Owner-initiated closure must latch local native retirement even when
    // the external close hook was never invoked and the fragment owner is
    // later erroneously reset. No transport quiescence is implied.
    for (unsigned mode=0;mode<6;++mode) {
        CallbackOwner owner;MqttNativeReceive capture;
        unsigned pushes{},notifies{},closes{};
        auto close=[&]() noexcept {++closes;}; // inert transport hook
        auto notify=[&](std::uint64_t,std::uint64_t ordinal,std::string_view,
                std::string_view) noexcept {
            ++notifies;owner.floor=ordinal;owner.closed_=true;
            return mode==0?Status::ok:Status::invalid;
        };
        auto push=[&](std::uint64_t,std::uint64_t ordinal,const char*,int,
                bool,int,int,const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            ++pushes;owner.floor=ordinal;owner.closed_=true;
            return mode==2?CallbackReceipt{Status::ok,true}:CallbackReceipt{Status::invalid};
        };
        Status got=Status::invalid;
        switch (mode) {
        case 0: case 1:
            got=capture.receive_birth(10,true,owner,birth,notify,close);
            break;
        case 2:
            got=capture.receive(10,true,owner,command,push,close).status;
            break;
        case 3: {
            auto bad=command;bad.qos=2; // malformed-fragment push path
            got=capture.receive(10,true,owner,bad,push,close).status;
            break;
        }
        case 4:
            owner.observe_mode=4;
            got=capture.receive(10,true,owner,command,push,close).status;
            break;
        default:
            owner.close_on_discard=true;
            auto bad=birth;bad.qos=2;
            got=capture.receive_birth(10,true,owner,bad,notify,close);
            break;
        }
        CHECK(got==(mode==1?Status::invalid:Status::conflict) &&
            capture.callbacks_retired() && closes==0 && owner.closed_,
            41+static_cast<int>(mode));
        owner.closed_=false;owner.floor=0;
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            !owner.closed_ && owner.floor==0 && closes==0,
            47+static_cast<int>(mode));
    }
    // An already closed owner must be latched without claiming a new receive
    // ordinal, even if capture had never been bound before the closure.
    {
        CallbackOwner owner;MqttNativeReceive capture;owner.closed_=true;
        unsigned calls{};
        const auto notify=[&](auto...) noexcept {++calls;return Status::ok;};
        const auto close=[&]() noexcept {++calls;};
        CHECK(capture.receive_birth(10,true,owner,birth,notify,close)==Status::conflict &&
            capture.callbacks_retired() && calls==0 && owner.floor==0,53);
    }
    {
        CallbackOwner owner;MqttNativeReceive capture;owner.closed_=true;
        unsigned calls{};
        auto push=[&](std::uint64_t,std::uint64_t,const char*,int,bool,int,int,
                const char*,int,ControlStamp) noexcept -> CallbackReceipt {
            ++calls;return {Status::ok,true};
        };
        auto close=[&]() noexcept {++calls;};
        CHECK(capture.receive(10,true,owner,command,push,close).status==Status::conflict &&
            capture.callbacks_retired() && calls==0 && owner.floor==0,54);
    }
    std::printf("native receive callback reentrancy: %u adversarial checks, owner=%zu B host-only\n",
        checks,sizeof(MqttNativeReceive));
}
