#pragma once

#include "preset_catalog_access.hpp"
#include "luma/network/mqtt_topics.hpp"

namespace luma::app {

// Complete-message candidate, one immutable trusted session/catalog lease.
// The owner supplies the actual arrival stamp if events were buffered; no
// payload identity or optimistic state. Native gate/endpoint must be live
// and serialized, including command authorization on later dispatch.
template<class Root,class Access,class Gate>
class MqttPresetIngress final {
    using Status=contracts::Status;
public:
    MqttPresetIngress(Root& root,Access& access,Gate& gate,const network::MqttTopics& topics,CatalogRequest request) noexcept
        :root_(root),access_(access),gate_(gate),topics_(topics),request_(request) {}
    MqttPresetIngress(Root&,Access&,Gate&,const network::MqttTopics&&,CatalogRequest)=delete;
    MqttPresetIngress(const MqttPresetIngress&)=delete;
    MqttPresetIngress& operator=(const MqttPresetIngress&)=delete;
    void disconnect() noexcept {closed_=true;}
    [[nodiscard]] Status submit(std::uint64_t session,std::string_view topic,std::string_view payload,bool retained,
            contracts::ControlStamp arrival) noexcept {
        static_assert(noexcept(gate_.ready(session)) && noexcept(gate_.now_us()) && noexcept(root_.intent()));
        if (closed_) return Status::conflict;
        const auto& p=request_.peer;
        if (!p.principal || !p.session || session!=p.session ||
            (p.transport!=ControlTransport::mqtt && p.transport!=ControlTransport::home_assistant)) return Status::unauthorized;
        if (request_.preset_id || !request_.runtime_epoch || !request_.catalog.epoch || !request_.catalog.generation) return Status::invalid;
        if (auto s=time();s!=Status::ok) return s;
        if (!gate_.ready(session)) return Status::unauthorized;
        const auto role=topics_.ingress(session,topic,payload,retained,gate_);
        if (!role.ok()) return role.status();
        if (*role.get()!=network::TopicRole::preset_set) return Status::unsupported;
        const auto authorize=[&]() noexcept {
            if (!gate_.ready(session) || !gate_.permits_ingress(session,network::TopicRole::preset_set,topic)) return Status::unauthorized;
            return time();
        };
        if (auto s=time();s!=Status::ok) return s;
        return access_.select_option_checked(root_,request_,payload,arrival,authorize).status;
    }
private:
    [[nodiscard]] Status time() noexcept {
        const auto now=gate_.now_us();
        if (clock_fault_ || now<last_) {clock_fault_=true;return Status::conflict;}
        last_=now;return now<request_.expires_us?Status::ok:Status::timeout;
    }
    Root& root_;Access& access_;Gate& gate_;const network::MqttTopics& topics_;
    const CatalogRequest request_;
    std::uint64_t last_{};bool clock_fault_{},closed_{};
};

} // namespace luma::app
