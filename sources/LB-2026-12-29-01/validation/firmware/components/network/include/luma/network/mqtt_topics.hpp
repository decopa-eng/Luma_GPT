#pragma once

#include "luma/network/mqtt_publication.hpp"
#include <initializer_list>

namespace luma::network {

enum class TopicRole : std::uint8_t {
    light_set, preset_set, birth, light_state, preset_state, availability,
    light_config, preset_config
};

// Bounded owned ASCII; no wire/topic input is interpolated except validated
// identity and prefix. Diagnostic and admin roles deliberately absent.
class TopicText final {
public:
    [[nodiscard]] std::string_view view() const & noexcept {return {bytes_.data(),size_};}
    std::string_view view() const && = delete;
private:
    friend class MqttTopics;
    std::array<char,96> bytes_{};
    std::uint8_t size_{};
    [[nodiscard]] bool append(std::string_view s) noexcept {
        if (s.size()>bytes_.size()-size_) return false;
        for (char c:s) bytes_[size_++]=c;
        return true;
    }
};

// Input is the already persisted random ID from a trusted identity owner;
// this class does not generate, persist, repair or authenticate identity.
// Candidate v1 wire representation: exactly 32 lowercase hex digits; a
// single nonempty discovery-prefix segment (1..32 safe ASCII bytes).
class MqttTopics final {
    using Status=contracts::Status;
public:
    using Identity=std::array<std::uint8_t,16>;
    MqttTopics(const MqttTopics&)=default;
    MqttTopics(MqttTopics&&)=default;
    MqttTopics& operator=(const MqttTopics&)=delete;
    MqttTopics& operator=(MqttTopics&&)=delete;
    [[nodiscard]] static auto make(const Identity& id,std::string_view prefix) noexcept;
    [[nodiscard]] std::string_view identity() const & noexcept {return {id_.data(),id_.size()};}
    std::string_view identity() const && = delete;
    [[nodiscard]] contracts::Result<TopicText> device_id() const noexcept {
        TopicText t;
        if (!t.append("luma-") || !t.append(identity())) return overflow();
        return contracts::Result<TopicText>::success(std::move(t));
    }
    [[nodiscard]] contracts::Result<TopicText> entity_id(TopicRole role) const noexcept {
        auto t=device_id();if (!t.ok()) return overflow();
        const auto suffix=role==TopicRole::light_config?"-light":role==TopicRole::preset_config?"-preset":"";
        if (!*suffix) return contracts::Result<TopicText>::failure(Status::invalid);
        if (!t.get()->append(suffix)) return overflow();
        return contracts::Result<TopicText>::success(std::move(*t.get()));
    }
    [[nodiscard]] contracts::Result<TopicText> topic(TopicRole role) const noexcept {
        using R=contracts::Result<TopicText>;
        TopicText t;
        const auto prefix=std::string_view{prefix_.data(),prefix_size_};
        if (role==TopicRole::birth) {
            if (!t.append(prefix) || !t.append("/status")) return overflow();
        } else if (role==TopicRole::light_config || role==TopicRole::preset_config) {
            const bool light=role==TopicRole::light_config;
            if (!t.append(prefix) || !t.append(light?"/light/luma-":"/select/luma-") ||
                !t.append(identity()) || !t.append(light?"/light/config":"/preset/config")) return overflow();
        } else {
            std::string_view tail;
            switch(role) {
            case TopicRole::light_set:tail="/light/set";break;
            case TopicRole::preset_set:tail="/preset/set";break;
            case TopicRole::light_state:tail="/light/state";break;
            case TopicRole::preset_state:tail="/preset/state";break;
            case TopicRole::availability:tail="/availability";break;
            default:return R::failure(Status::invalid);
            }
            if (!t.append("luma/") || !t.append(identity()) || !t.append("/v1") || !t.append(tail)) return overflow();
        }
        return R::success(std::move(t));
    }
    [[nodiscard]] static contracts::Result<TopicRole> publication_role(PublicationKind kind) noexcept {
        using R=contracts::Result<TopicRole>;
        switch(kind) {
        case PublicationKind::light_config:case PublicationKind::light_cleanup:return R::success(TopicRole::light_config);
        case PublicationKind::preset_config:case PublicationKind::preset_cleanup:return R::success(TopicRole::preset_config);
        case PublicationKind::light_state:return R::success(TopicRole::light_state);
        case PublicationKind::preset_state:return R::success(TopicRole::preset_state);
        case PublicationKind::offline:case PublicationKind::online:return R::success(TopicRole::availability);
        }
        return R::failure(Status::invalid);
    }
    // Classify complete inbound messages only. Trusted native gate owns live
    // session, TLS, subscription readiness and topic permission; duplicate
    // metadata is not a request ID. Birth cannot enter a command route.
    // MQTT 3.1.1 live RETAIN clearing cannot be detected here.
    template<class Gate>
    [[nodiscard]] contracts::Result<TopicRole> ingress(std::uint64_t session,std::string_view name,
            std::string_view payload,bool retained,Gate& gate) const noexcept {
        using R=contracts::Result<TopicRole>;
        static_assert(noexcept(gate.permits_ingress(session,TopicRole::light_set,name)));
        if (!session) return R::failure(Status::unauthorized);
        if (name.empty() || name.size()>96 || payload.empty() || payload.size()>4096) return R::failure(Status::invalid);
        for (auto role:{TopicRole::light_set,TopicRole::preset_set,TopicRole::birth}) {
            const auto expected=topic(role);
            if (!expected.ok() || name!=expected.get()->view()) continue;
            if (!gate.permits_ingress(session,role,name)) return R::failure(Status::unauthorized);
            if (role==TopicRole::birth) {
                if (payload!="online") return R::failure(Status::invalid);
            } else if (retained || (role==TopicRole::preset_set && payload.size()>17)) return R::failure(Status::invalid);
            return R::success(std::move(role));
        }
        return R::failure(Status::unauthorized);
    }
private:
    MqttTopics() noexcept=default;
    static contracts::Result<TopicText> overflow() noexcept {return contracts::Result<TopicText>::failure(Status::resource_limit);}
    std::array<char,32> id_{},prefix_{};
    std::uint8_t prefix_size_{};
};

inline auto MqttTopics::make(const Identity& id,std::string_view prefix) noexcept {
    using R=contracts::Result<MqttTopics>;
    bool nonzero=false;
    for (auto b:id) if (b) nonzero=true;
    if (!nonzero || prefix.empty() || prefix.size()>32) return R::failure(Status::invalid);
    for (char c:prefix) {
        if (!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-'))
            return R::failure(Status::invalid);
    }
    MqttTopics t;
    constexpr std::string_view hex="0123456789abcdef";
    for (std::size_t i=0;i<id.size();++i) {
        t.id_[2*i]=hex[id[i]>>4];t.id_[2*i+1]=hex[id[i]&15U];
    }
    for (std::size_t i=0;i<prefix.size();++i) t.prefix_[i]=prefix[i];
    t.prefix_size_=static_cast<std::uint8_t>(prefix.size());
    return R::success(std::move(t));
}

// Existing MqttPublication port adapter: resolve only the exact role topic;
// live authority rechecked immediately before synchronous native copy. Native
// must independently enforce TLS/ACL and genuine ticket-to-PUBACK binding.
// No borrowed topic survives publish. No direct commands/diagnostics publish.
// Gate and Port must not reenter or replace the trusted identity/session.
template<class Gate,class Port>
class MqttTopicPort final {
    using Status=contracts::Status;
public:
    MqttTopicPort(const MqttTopics& topics,Gate& gate,Port& port) noexcept :topics_(topics),gate_(gate),port_(port) {}
    MqttTopicPort(const MqttTopics&&,Gate&,Port&)=delete;
    MqttTopicPort(const MqttTopicPort&)=delete;
    MqttTopicPort& operator=(const MqttTopicPort&)=delete;
    [[nodiscard]] contracts::Result<std::uint16_t> publish(PublicationView view) noexcept {
        using R=contracts::Result<std::uint16_t>;
        static_assert(noexcept(gate_.permits_publish(view.ticket.session,view.kind,std::string_view{})) &&
                      noexcept(port_.publish(std::string_view{},view)));
        if (!view.ticket.session || !view.ticket.sequence) return R::failure(Status::unauthorized);
        const auto role=MqttTopics::publication_role(view.kind);
        if (!role.ok()) return R::failure(role.status());
        const auto topic=topics_.topic(*role.get());
        if (!topic.ok()) return R::failure(topic.status());
        if (!gate_.permits_publish(view.ticket.session,view.kind,topic.get()->view())) return R::failure(Status::unauthorized);
        return port_.publish(topic.get()->view(),view);
    }
private:
    const MqttTopics& topics_;Gate& gate_;Port& port_;
};

} // namespace luma::network
