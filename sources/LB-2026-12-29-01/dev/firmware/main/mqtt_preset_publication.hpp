#pragma once

#include "luma/network/mqtt_preset_discovery.hpp"
#include <type_traits>

namespace luma::app {

// App-private cold bridge for one retained preset state or discovery publication. Root and
// Access are the actual RuntimeRoot/PresetCatalogAccess interfaces; the trusted
// transport gate binds the request's peer.session to a live clean MQTT session
// and exact preset state/config publish scope. The immutable request is not wire data.
// All calls share the serialized owner boundary; no callback may reenter or
// mutate the catalog/root. No borrowed snapshot, token or bytes survive a call.
// Keep this bridge/request for the entire stage/send/ACK transaction. A failed
// send/ACK fences the lane; native disconnect and retained repair are separate.
struct PresetStateWire final {
    static constexpr auto kind=network::PublicationKind::preset_state;
    template<class Gate>
    [[nodiscard]] bool permits(Gate&,std::uint64_t) const noexcept {return true;}
    template<class Snapshot>
    [[nodiscard]] contracts::Status prepare(const Snapshot&,std::string_view token,
            std::span<char>,std::string_view& out) const noexcept {out=token;return contracts::Status::ok;}
    template<class Snapshot>
    [[nodiscard]] bool matches(const Snapshot&,std::string_view token,std::string_view payload) const noexcept {
        return payload==token;
    }
};

// The immutable topic owner must outlive the entire discovery transaction.
// Scratch is only borrowed by stage; send and ACK compare fragments directly.
class PresetDiscoveryWire final {
public:
    static constexpr auto kind=network::PublicationKind::preset_config;
    explicit PresetDiscoveryWire(const network::MqttTopics& topics) noexcept : topics_(topics) {}
    PresetDiscoveryWire(const network::MqttTopics&&)=delete;
    template<class Gate>
    [[nodiscard]] bool permits(Gate& gate,std::uint64_t session) const noexcept {
        static_assert(noexcept(gate.permits_publish(session,kind,std::string_view{})));
        const auto topic=topics_.topic(network::TopicRole::preset_config);
        return topic.ok() && gate.permits_publish(session,kind,topic.get()->view());
    }
    template<class Snapshot>
    [[nodiscard]] contracts::Status prepare(const Snapshot& snapshot,std::string_view,
            std::span<char> scratch,std::string_view& out) const noexcept {
        auto encoded=network::PresetDiscovery::encode(topics_,snapshot,scratch);
        if (!encoded.ok()) return encoded.status();
        out={scratch.data(),*encoded.get()};return contracts::Status::ok;
    }
    template<class Snapshot>
    [[nodiscard]] bool matches(const Snapshot& snapshot,std::string_view,std::string_view payload) const noexcept {
        return network::PresetDiscovery::matches(topics_,snapshot,payload);
    }
private:
    const network::MqttTopics& topics_;
};

template<class Root,class Access,class Gate,class Request,class Lane,class Wire=PresetStateWire,bool SharedRequest=false>
class MqttPresetPublication final {
    using Status=contracts::Status;
public:
    // Standalone callers still own an immutable request by value. The
    // shared form can only bind to its long-lived gate's immutable request,
    // not a caller-provided lvalue or temporary. Both retain their clock.
    MqttPresetPublication(const Root& root,Access& access,Gate& gate,Request request,Lane& lane,Wire wire={}) noexcept
        requires (!SharedRequest)
        : root_(root),access_(access),gate_(gate),request_(request),lane_(lane),wire_(wire) {}
    MqttPresetPublication(const Root& root,Access& access,Gate& gate,Lane& lane,Wire wire={}) noexcept
        requires SharedRequest
        : root_(root),access_(access),gate_(gate),request_(gate.request()),lane_(lane),wire_(wire) {
        static_assert(std::is_same_v<decltype(gate.request()),const Request&> && noexcept(gate.request()));
    }
    MqttPresetPublication(const MqttPresetPublication&)=delete;
    MqttPresetPublication& operator=(const MqttPresetPublication&)=delete;

    [[nodiscard]] Status stage(std::span<char> scratch={}) noexcept {
        if (!lane_.active()) return Status::conflict;
        if (lane_.pending()) return Status::busy;
        std::string_view payload;
        const auto status=observe([&](const auto& snapshot,std::string_view token) noexcept {
            return wire_.prepare(snapshot,token,scratch,payload);
        },[&](network::PublicationVersion v,std::uint64_t now) noexcept {
            return lane_.stage(request_.peer.session,Wire::kind,v,payload,request_.expires_us,now);
        });
        if (clock_fault_) lane_.disconnect();
        return status;
    }
    template<class Port>
    [[nodiscard]] Status send(Port& port) noexcept {
        auto validator=[this](network::PublicationView v) noexcept {return validate(v);};
        return lane_.send(request_.peer.session,gate_.now_us(),validator,port);
    }
    [[nodiscard]] Status ack(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        if (ticket.session!=request_.peer.session) return Status::conflict;
        auto validator=[this](network::PublicationView v) noexcept {return validate(v);};
        return lane_.ack(ticket,packet,gate_.now_us(),validator);
    }
private:
    [[nodiscard]] Status validate(network::PublicationView view) noexcept {
        if (view.kind!=Wire::kind || view.ticket.session!=request_.peer.session ||
            !lane_.matches_deadline(request_.expires_us,view.expires_us)) return Status::conflict;
        return observe([&](const auto& snapshot,std::string_view token) noexcept {
            return wire_.matches(snapshot,token,view.payload)?Status::ok:Status::conflict;
        },[&](network::PublicationVersion v,std::uint64_t) noexcept {
            return view.version==v?Status::ok:Status::conflict;
        });
    }
    [[nodiscard]] bool permitted() noexcept {
        using Transport=decltype(request_.peer.transport);
        return request_.peer.principal && request_.peer.session &&
            (request_.peer.transport==Transport::mqtt || request_.peer.transport==Transport::home_assistant) &&
            gate_.permits_publish(request_,Wire::kind) && wire_.permits(gate_,request_.peer.session);
    }
    template<class Prepare,class Consume>
    [[nodiscard]] Status observe(Prepare prepare,Consume consume) noexcept {
        static_assert(noexcept(gate_.now_us()) && noexcept(gate_.permits_publish(request_,Wire::kind)) &&
                      noexcept(access_.snapshot_selection(root_,request_)));
        if (request_.preset_id || !request_.runtime_epoch || !request_.catalog.epoch || !request_.catalog.generation)
            return Status::invalid;
        if (!permitted()) return Status::unauthorized;
        const auto now=gate_.now_us();
        if (!clock(now)) return Status::conflict;
        if (now>=request_.expires_us) return Status::timeout;
        if (!root_.selection_report_ready(request_.runtime_epoch)) return Status::conflict;
        const auto before=root_.intent();
        if (!before || before->stamp.epoch!=request_.runtime_epoch || before->protection_latched || before->terminal_fault)
            return Status::conflict;
        // The access owner performs the actual authorized cold catalog read,
        // verifies the ready generation, and returns committed association.
        auto snapshot=access_.snapshot_selection(root_,request_);
        if (!snapshot.ok()) return snapshot.status();
        const auto& s=*snapshot.get();
        if (s.runtime_epoch!=request_.runtime_epoch || s.catalog!=request_.catalog) return Status::conflict;
        auto token=s.state();
        if (!token.ok()) return token.status();
        if (auto status=prepare(s,token.get()->view());status!=Status::ok) return status;
        if (!permitted()) return Status::unauthorized;
        const auto after_time=gate_.now_us();
        if (!clock(after_time)) return Status::conflict;
        if (after_time>=request_.expires_us) return Status::timeout;
        const auto after=root_.intent();
        if (!after || after->stamp.epoch!=before->stamp.epoch || after->stamp.revision!=before->stamp.revision ||
            after->stamp.off_fence!=before->stamp.off_fence || after->protection_latched || after->terminal_fault ||
            !root_.selection_report_ready(request_.runtime_epoch)) return Status::conflict;
        const auto selected=root_.reported_selection(s.catalog.epoch,s.catalog.generation);
        if ((s.selected==0 && !selected.empty()) || (s.selected!=0 && (selected.empty() || selected.id!=s.selected ||
            selected.catalog_epoch!=s.catalog.epoch || selected.generation!=s.catalog.generation)) ||
            !root_.selection_report_ready(request_.runtime_epoch)) return Status::conflict;
        // Requested intent is used only as a fence, never as applied light state.
        return consume(network::PublicationVersion{s.runtime_epoch,after->stamp.revision,s.catalog.epoch,
            s.catalog.generation,after->stamp.off_fence,s.selected},after_time);
    }
    [[nodiscard]] bool clock(std::uint64_t now) noexcept {
        if (clock_fault_ || now<last_) {clock_fault_=true;return false;}
        last_=now;return true;
    }
    static_assert(!std::is_reference_v<Request> && !std::is_const_v<Request>);
    using RequestStorage=std::conditional_t<SharedRequest,const Request&,const Request>;
    const Root& root_;Access& access_;Gate& gate_;RequestStorage request_;Lane& lane_;
    [[no_unique_address]] const Wire wire_;
    std::uint64_t last_{};bool clock_fault_{};
};

} // namespace luma::app
