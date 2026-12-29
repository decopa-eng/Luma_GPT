#pragma once

#include "basic_effect_wire.hpp"
#include "mqtt_coherent_startup.hpp"
#include "mqtt_preset_publication.hpp"
#include "luma/network/mqtt_light_discovery.hpp"

namespace luma::app {

// Closed typed startup API: no mutable lane, arbitrary bytes, resolver,
// validator or phase advancement supplied by callers. Native port/events
// and authorization remain trusted interfaces, not proven TLS or broker IO.
// This owner must survive until actual close/quiescence and retained repair.
template<std::size_t MaxPayload,class Root,class Access,class NativeGate,class Request>
class MqttInitialPublication final {
    using Status=contracts::Status;
    using Phase=network::BootstrapPhase;
    using Kind=network::PublicationKind;
    using Guard=MqttCoherentGate<Root,Access,NativeGate,Request>;
    using Lane=network::MqttBootstrap<MaxPayload,Guard>;
    using Startup=MqttCoherentStartup<MaxPayload,Root,Access,NativeGate,Request,const BasicEffectWire>;
public:
    MqttInitialPublication(const Root& root,Access& access,NativeGate& native,Request request,
            const network::MqttTopics& topics,std::uint64_t max_ttl,std::uint64_t message_ttl=0) noexcept
        :startup_(root,access,native,request,topics,basic_effect_wire,max_ttl,message_ttl),topics_(topics),
         config_(root,access,startup_.gate(),startup_.lane(),PresetDiscoveryWire{topics}),
         state_(root,access,startup_.gate(),startup_.lane()) {}
    MqttInitialPublication(const Root&,Access&,NativeGate&,Request,const network::MqttTopics&&,std::uint64_t,std::uint64_t=0)=delete;
    MqttInitialPublication(const MqttInitialPublication&)=delete;
    MqttInitialPublication& operator=(const MqttInitialPublication&)=delete;
    [[nodiscard]] Phase phase() noexcept {return startup_.lane().phase();}
    [[nodiscard]] std::uint64_t session() noexcept {return startup_.gate().session();}
    [[nodiscard]] bool pending() noexcept {return startup_.lane().pending();}
    [[nodiscard]] auto scheduling_time() noexcept {return startup_.lane().scheduling_time();}
    [[nodiscard]] Status begin() noexcept {
        auto& g=startup_.gate();return startup_.lane().begin(g.session(),g.deadline(),g.now_us());
    }
    [[nodiscard]] Status bind() noexcept {return startup_.bind();}
    [[nodiscard]] Status refresh() noexcept {return startup_.refresh();}
    [[nodiscard]] Status refresh_states() noexcept {return startup_.refresh_states();}
    [[nodiscard]] Status repair_states() noexcept {return startup_.repair_states();}
    [[nodiscard]] bool matches_ack(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        return startup_.lane().matches_ack(ticket,packet);
    }
    [[nodiscard]] Status ack_repair(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        return startup_.ack_repair(ticket,packet);
    }
    [[nodiscard]] Status service() noexcept {
        auto& g=startup_.gate();return startup_.lane().service(g.session(),g.now_us());
    }
    void disconnect() noexcept {startup_.lane().disconnect();}
    [[nodiscard]] Status confirm_closed(std::uint64_t session) noexcept {return startup_.lane().confirm_closed(session);}
    [[nodiscard]] bool ready() noexcept {return startup_.lane().commands_ready(startup_.gate().session());}
    template<class Port>
    [[nodiscard]] Status subscribe(Port& port) noexcept {return startup_.lane().subscribe(startup_.gate().session(),port);}
    [[nodiscard]] Status suback(network::SubscriptionTicket ticket,std::uint16_t packet,unsigned qos) noexcept {
        return startup_.lane().suback(ticket,packet,qos);
    }
    [[nodiscard]] Status stage(std::span<char> scratch={}) noexcept {
        if (pending()) return Status::busy;
        switch (phase()) {
        case Phase::offline:return stage_bytes(Kind::offline,"offline",{});
        case Phase::light_config: {
            const auto v=startup_.gate().version();if (!v) return Status::conflict;
            auto encoded=network::LightDiscovery::encode(topics_,basic_effect_wire,scratch);
            if (!encoded.ok()) return encoded.status();
            return stage_bytes(Kind::light_config,{scratch.data(),*encoded.get()},*v);
        }
        case Phase::preset_config:return config_.stage(scratch);
        case Phase::light_state:return startup_.stage_light(scratch);
        case Phase::preset_state:return state_.stage();
        case Phase::online: {
            const auto v=startup_.gate().version();if (!v) return Status::conflict;
            return stage_bytes(Kind::online,"online",*v);
        }
        default:return Status::conflict;
        }
    }
    template<class Port>
    [[nodiscard]] Status send(Port& port) noexcept {
        switch (phase()) {
        case Phase::preset_config:return config_.send(port);
        case Phase::preset_state:return state_.send(port);
        case Phase::light_state:return startup_.send_light(port);
        case Phase::offline:case Phase::light_config:case Phase::online: {
            auto validate=[this](network::PublicationView v) noexcept {return validate_fixed(v);};
            auto& g=startup_.gate();return startup_.lane().send(g.session(),g.now_us(),validate,port);
        }
        default:return Status::conflict;
        }
    }
    [[nodiscard]] Status ack(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        switch (phase()) {
        case Phase::preset_config:return config_.ack(ticket,packet);
        case Phase::preset_state:return state_.ack(ticket,packet);
        case Phase::light_state:return startup_.ack_light(ticket,packet);
        case Phase::offline:case Phase::light_config:case Phase::online: {
            auto validate=[this](network::PublicationView v) noexcept {return validate_fixed(v);};
            return startup_.lane().ack(ticket,packet,startup_.gate().now_us(),validate);
        }
        default:return Status::conflict;
        }
    }
private:
    [[nodiscard]] Status stage_bytes(Kind kind,std::string_view payload,network::PublicationVersion version) noexcept {
        auto& g=startup_.gate();return startup_.lane().stage(g.session(),kind,version,payload,g.deadline(),g.now_us());
    }
    [[nodiscard]] Status validate_fixed(network::PublicationView v) noexcept {
        const auto& g=startup_.gate();
        if (v.ticket.session!=g.session() || !startup_.lane().matches_deadline(g.deadline(),v.expires_us)) return Status::conflict;
        if (phase()==Phase::offline)
            return v.kind==Kind::offline && v.version==network::PublicationVersion{} && v.payload=="offline"?Status::ok:Status::conflict;
        const auto version=g.version();if (!version || v.version!=*version) return Status::conflict;
        if (phase()==Phase::light_config)
            return v.kind==Kind::light_config && network::LightDiscovery::matches(topics_,basic_effect_wire,v.payload)?Status::ok:Status::conflict;
        return phase()==Phase::online && v.kind==Kind::online && v.payload=="online"?Status::ok:Status::conflict;
    }
    Startup startup_;
    const network::MqttTopics& topics_;
    MqttPresetPublication<Root,Access,Guard,Request,Lane,PresetDiscoveryWire,true> config_;
    MqttPresetPublication<Root,Access,Guard,Request,Lane,PresetStateWire,true> state_;
};

} // namespace luma::app
