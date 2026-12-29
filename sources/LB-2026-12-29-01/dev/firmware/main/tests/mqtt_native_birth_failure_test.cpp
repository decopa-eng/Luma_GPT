#include "mqtt_native_receive.hpp"
#include <cstdint>
#include <cstdio>
#include <string_view>

using luma::app::MqttNativeReceive;
using luma::app::NativeMqttData;
using luma::contracts::Status;

// Narrow adversarial interface owner. Not actual MqttLightFragments, Root,
// native SDK, network ACK or real receive concurrency.
struct Owner {
    std::uint64_t floor{};
    bool pending_{}, closed_{};
    unsigned discards{}, closes{}, notifications{};
    bool discard_fault{};
    [[nodiscard]] std::uint64_t receive_floor() const noexcept {return floor;}
    [[nodiscard]] bool pending() const noexcept {return pending_;}
    [[nodiscard]] bool closed() const noexcept {return closed_;}
    [[nodiscard]] Status discard_through(std::uint64_t ordinal) noexcept {
        ++discards;
        if (discard_fault) return Status::resource_limit;
        if (closed_ || ordinal<floor) return Status::conflict;
        floor=ordinal;pending_=false;return Status::ok;
    }
};
#define CHECK(x,n) do {if (!(x)) {std::fprintf(stderr,"assertion %d\n",(n)); return (n);}} while(false)

int main() {
    constexpr std::string_view topic="homeassistant/status", online="online";
    for (unsigned mode=0;mode<20;++mode) {
        Owner owner;MqttNativeReceive capture;
        NativeMqttData event{10,42,1,{topic.data(),topic.size()},
            {online.data(),online.size()},static_cast<int>(topic.size()),6,6,0,false};
        bool active=true;
        if (mode==12 || mode==13) owner.floor=7;
        if (mode==14) event.data_len=7;
        if (mode==15) active=false;
        if (mode==16) owner.pending_=true;
        if (mode==17) event.session=11;
        if (mode==18) owner.floor=UINT64_MAX;
        if (mode==19) owner.discard_fault=true;
        auto notify=[&](std::uint64_t session,std::uint64_t ordinal,
                std::string_view candidate,std::string_view value) noexcept {
            ++owner.notifications;
            if (session!=10 || candidate!=topic || value!=online) return Status::invalid;
            switch (mode) {
            case 0: return Status::unauthorized;            // no ordinal consumed
            case 1: owner.floor=ordinal;return Status::invalid; // consumed by handler
            case 2: owner.floor=ordinal+1;return Status::invalid; // unexpected next event
            case 3: owner.pending_=true;return Status::busy; // a new assembly appeared
            case 4: owner.floor=ordinal;owner.pending_=true;return Status::timeout;
            case 5: owner.floor=UINT64_MAX;return Status::timeout;
            case 6: capture.close_local();return Status::timeout;
            case 7: owner.closed_=true;return Status::invalid;
            case 8: owner.floor=ordinal;return Status::ok;
            case 9: return Status::ok; // dishonest success: didn't advance
            case 10: owner.floor=ordinal;owner.pending_=true;return Status::ok;
            case 11: owner.floor=ordinal+1;owner.pending_=true;return Status::busy;
            case 12: owner.floor=6;return Status::invalid; // rewind from initial floor 7
            case 13: return Status::invalid; // nonzero floor but legitimate failure
            default: return Status::invalid;
            }
        };
        auto close=[&]() noexcept {++owner.closes;owner.closed_=true;owner.pending_=false;};
        const auto result=capture.receive_birth(10,active,owner,event,notify,close);
        if (mode==2 || mode==3 || mode==4 || mode==5 || mode==11 || mode==12) {
            const auto before=(mode==12?std::uint64_t{6}:mode==5?UINT64_MAX:
                mode==2||mode==11?std::uint64_t{2}:mode==4?std::uint64_t{1}:std::uint64_t{0});
            CHECK(result==Status::conflict && owner.discards==0 && owner.closes==1 &&
                owner.closed_ && owner.floor==before,100+static_cast<int>(mode));
            CHECK(capture.receive_birth(10,true,owner,event,notify,close)==Status::conflict &&
                owner.notifications==1 && owner.discards==0,140+static_cast<int>(mode));
        } else if (mode==0 || mode==1 || mode==13) {
            CHECK(result==(mode==0?Status::unauthorized:Status::invalid) &&
                owner.discards==1 && owner.closes==0 && owner.floor==(mode==13?8u:1u),
                160+static_cast<int>(mode));
        } else if (mode==6) {
            CHECK(result==Status::conflict && capture.callbacks_retired() &&
                owner.discards==0 && owner.closes==0,180);
        } else if (mode==7) {
            CHECK(result==Status::invalid && owner.closed_ && owner.discards==0 &&
                owner.closes==0,181);
        } else if (mode==8) {
            CHECK(result==Status::ok && owner.discards==0 && owner.floor==1 &&
                owner.closes==0,182);
        } else if (mode==9 || mode==10) {
            CHECK(result==Status::conflict && owner.discards==0 &&
                owner.closes==1 && owner.closed_,184+static_cast<int>(mode));
        } else if (mode==14 || mode==15) {
            CHECK(result==(mode==14?Status::invalid:Status::unauthorized) &&
                owner.notifications==0 && owner.discards==1 && owner.floor==1 &&
                owner.closes==0,190+static_cast<int>(mode));
        } else if (mode==16) {
            CHECK(result==Status::busy && owner.discards==0 && owner.notifications==0 &&
                owner.pending_ && owner.closes==0,192);
        } else if (mode==17) {
            CHECK(result==Status::unauthorized && owner.discards==0 &&
                owner.notifications==0 && owner.closes==0 && owner.floor==0,193);
        } else if (mode==18) {
            CHECK(result==Status::resource_limit && owner.discards==0 &&
                owner.closes==1 && owner.notifications==0 && owner.floor==UINT64_MAX,194);
        } else if (mode==19) {
            CHECK(result==Status::resource_limit && owner.discards==1 &&
                owner.closes==1 && owner.notifications==1,195);
        }
    }
    std::printf("native birth notifier callback safety: 20 direct cases, owner=%zu B host-only\n",
        sizeof(MqttNativeReceive));
}
