#pragma once

#include "luma/network/mqtt_topics.hpp"
#include <span>

namespace luma::network {

// Bounded P0 JSON schema. Names is an immutable qualified catalog adapter:
// count(), name(i). No dynamic labels, raw JSON or extra capabilities.
class LightDiscovery final {
    using Status=contracts::Status;
    [[nodiscard]] static constexpr bool token(std::string_view s) noexcept {
        if (s.empty() || s.size()>32 || s.front()<'a' || s.front()>'z') return false;
        for (char c:s) if (!((c>='a' && c<='z') || (c>='0' && c<='9') || c=='-')) return false;
        return true;
    }
    template<class Names,class Sink>
    [[nodiscard]] static Status emit(const MqttTopics& topics,const Names& names,Sink sink) noexcept {
        static_assert(noexcept(names.count()) && noexcept(names.name(std::size_t{})));
        const auto count=names.count();
        if (!count || count>128) return Status::resource_limit;
        for (std::size_t i=0;i<count;++i) {
            const auto name=names.name(i);
            if (!token(name)) return Status::invalid;
            for (std::size_t j=0;j<i;++j) if (name==names.name(j)) return Status::invalid;
        }
        auto field=[&](TopicRole role,bool entity) noexcept {
            auto text=entity?topics.entity_id(role):topics.topic(role);
            return text.ok() && sink(text.get()->view());
        };
        if (!sink(R"({"name":"LED Strip","unique_id":")") || !field(TopicRole::light_config,true) ||
            !sink(R"(","schema":"json","command_topic":")") || !field(TopicRole::light_set,false) ||
            !sink(R"(","state_topic":")") || !field(TopicRole::light_state,false) ||
            !sink(R"(","availability_topic":")") || !field(TopicRole::availability,false) ||
            !sink(R"(","payload_available":"online","payload_not_available":"offline","brightness":true,"brightness_scale":255,"supported_color_modes":["rgb"],"effect":true,"optimistic":false,"transition":false,"retain":false,"qos":1,"device":{"identifiers":[")")) return Status::resource_limit;
        {
            const auto id=topics.device_id();
            if (!id.ok() || !sink(id.get()->view())) return Status::resource_limit;
        }
        if (!sink(R"("],"name":"Luma Controller","manufacturer":"Luma"},"effect_list":[)")) return Status::resource_limit;
        for (std::size_t i=0;i<count;++i)
            if ((i && !sink(",")) || !sink("\"") || !sink(names.name(i)) || !sink("\"")) return Status::resource_limit;
        return sink("]}")?Status::ok:Status::resource_limit;
    }
public:
    template<class Names>
    [[nodiscard]] static contracts::Result<std::size_t> encode(const MqttTopics& topics,const Names& names,std::span<char> scratch) noexcept {
        using R=contracts::Result<std::size_t>;
        std::size_t used=0;
        const auto status=emit(topics,names,[&](std::string_view part) noexcept {
            if (part.size()>scratch.size()-used) return false;
            for (char c:part) scratch[used++]=c;
            return true;
        });
        return status==Status::ok?R::success(std::move(used)):R::failure(status);
    }
    template<class Names>
    [[nodiscard]] static bool matches(const MqttTopics& topics,const Names& names,std::string_view payload) noexcept {
        std::size_t used=0;
        const auto status=emit(topics,names,[&](std::string_view part) noexcept {
            if (part.size()>payload.size()-used || payload.substr(used,part.size())!=part) return false;
            used+=part.size();return true;
        });
        return status==Status::ok && used==payload.size();
    }
};

} // namespace luma::network
