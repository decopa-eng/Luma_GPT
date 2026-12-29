#pragma once

#include "luma/network/mqtt_topics.hpp"
#include <span>

namespace luma::network {

// Deterministic JSON for the P0 preset select only. Snapshot is the owned
// authorized option list from the application, not raw MQTT input. A sink
// consumes each fragment synchronously; false aborts, never publishes partial
// JSON. No mutable labels or caller-controlled JSON/topic fragments.
class PresetDiscovery final {
    using Status=contracts::Status;
    template<class Snapshot,class Sink>
    [[nodiscard]] static Status emit(const MqttTopics& topics,const Snapshot& snapshot,Sink sink) noexcept {
        const auto count=snapshot.option_count();
        if (!count || count>33) return Status::resource_limit;
        auto field=[&](TopicRole role,bool entity) noexcept {
            auto text=entity?topics.entity_id(role):topics.topic(role);
            return text.ok() && sink(text.get()->view());
        };
        if (!sink(R"({"name":"Preset","unique_id":")") || !field(TopicRole::preset_config,true) ||
            !sink(R"(","command_topic":")") || !field(TopicRole::preset_set,false) ||
            !sink(R"(","state_topic":")") || !field(TopicRole::preset_state,false) ||
            !sink(R"(","availability_topic":")") || !field(TopicRole::availability,false) ||
            !sink(R"(","payload_available":"online","payload_not_available":"offline","optimistic":false,"retain":false,"qos":1,"device":{"identifiers":[")")) return Status::resource_limit;
        {
            auto device=topics.device_id();
            if (!device.ok() || !sink(device.get()->view())) return Status::resource_limit;
        }
        if (!sink(R"("],"name":"Luma Controller","manufacturer":"Luma"},"options":[)")) return Status::resource_limit;
        std::uint32_t previous=0;
        bool selected=snapshot.selected==0;
        for (std::size_t i=0;i<count;++i) {
            auto option=snapshot.option(i);
            if (!option.ok()) return option.status();
            const auto token=option.get()->view();
            if (!i) {if (token!="Manual") return Status::invalid;}
            else {
                const auto id=decimal(token);
                if (!id || id<=previous) return Status::invalid;
                previous=id;
                if (id==snapshot.selected) selected=true;
            }
            if ((i && !sink(",")) || !sink("\"") || !sink(token) || !sink("\"")) return Status::resource_limit;
        }
        if (!selected) return Status::conflict;
        return sink("]}")?Status::ok:Status::resource_limit;
    }
    [[nodiscard]] static std::uint32_t decimal(std::string_view token) noexcept {
        if (token.size()<11 || token.size()>17 || !token.starts_with("preset-") ||
            (token.size()>11 && token[7]=='0')) return 0;
        std::uint64_t id=0;
        for (auto c:token.substr(7)) {
            if (c<'0' || c>'9') return 0;
            id=id*10U+static_cast<unsigned>(c-'0');
        }
        return id<UINT32_MAX?static_cast<std::uint32_t>(id):0;
    }
public:
    // Caller scratch may contain partial bytes on failure. A successful size
    // is the only publication authority; scratch is never retained.
    template<class Snapshot>
    [[nodiscard]] static contracts::Result<std::size_t> encode(const MqttTopics& topics,const Snapshot& snapshot,
            std::span<char> scratch) noexcept {
        using R=contracts::Result<std::size_t>;
        std::size_t used=0;
        const auto status=emit(topics,snapshot,[&](std::string_view part) noexcept {
            if (part.size()>scratch.size()-used) return false;
            for (char c:part) scratch[used++]=c;
            return true;
        });
        return status==Status::ok?R::success(std::move(used)):R::failure(status);
    }
    // Stream the exact same JSON against immutable outbox bytes. No second
    // full-size discovery buffer needed for send/ACK revalidation.
    template<class Snapshot>
    [[nodiscard]] static bool matches(const MqttTopics& topics,const Snapshot& snapshot,std::string_view payload) noexcept {
        std::size_t used=0;
        const auto status=emit(topics,snapshot,[&](std::string_view part) noexcept {
            if (part.size()>payload.size()-used || payload.substr(used,part.size())!=part) return false;
            used+=part.size();return true;
        });
        return status==Status::ok && used==payload.size();
    }
};

} // namespace luma::network
