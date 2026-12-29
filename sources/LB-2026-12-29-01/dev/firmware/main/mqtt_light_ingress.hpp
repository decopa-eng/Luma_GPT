#pragma once

#include "basic_effect_wire.hpp"
#include "owner_command_admission.hpp"
#include "luma/network/mqtt_topics.hpp"

namespace luma::app {

// Cold complete-message P0 subset. No heap, recursion, escaped strings,
// floating point, unknown fields, duplicate keys or partial mutations.
// ASCII keys/values only; unsupported JSON shapes fail closed.
class MqttLightCommand final {
    using Status=contracts::Status;
    using Patch=contracts::LightPatch;
    using R=contracts::Result<Patch>;
    using Selection=contracts::EffectSelection;
public:
    [[nodiscard]] static R decode(std::string_view bytes,const Selection& current) noexcept {
        if (bytes.empty() || bytes.size()>4096) return R::failure(Status::invalid);
        MqttLightCommand p{bytes};Patch out{};unsigned seen=0;
        if (!p.take('{')) return R::failure(Status::invalid);
        do {
            auto key=p.token();if (!key || !p.take(':')) return R::failure(Status::invalid);
            const unsigned bit=*key=="state"?1U:*key=="brightness"?2U:*key=="color"?4U:*key=="effect"?8U:0U;
            if (!bit) return R::failure(Status::unsupported);
            if (seen&bit) return R::failure(Status::invalid);
            seen|=bit;
            switch (bit) {
            case 1: {
                auto value=p.token();if (!value) return R::failure(Status::invalid);
                if (*value=="ON") out.power=contracts::PowerIntent::on;
                else if (*value=="OFF") out.power=contracts::PowerIntent::off;
                else return R::failure(Status::invalid);
                break;
            }
            case 2: {
                auto value=p.byte();if (!value) return R::failure(Status::invalid);
                out.brightness=*value;break;
            }
            case 4: {
                auto value=p.rgb();if (!value) return R::failure(Status::invalid);
                out.color=*value;break;
            }
            case 8: {
                auto value=p.token();if (!value) return R::failure(Status::invalid);
                auto effect=selection(*value,current);if (!effect.ok()) return R::failure(effect.status());
                out.effect=*effect.get();break;
            }
            default:return R::failure(Status::invalid);
            }
        } while (p.take(','));
        if (!p.take('}') || !p.end()) return R::failure(Status::invalid);
        // OFF dominates contradictory explicit ON + zero brightness, without
        // losing preferences or allowing an implicit ON from other fields.
        if (out.brightness==0) out.power=contracts::PowerIntent::off;
        if (auto s=contracts::validate_light_patch(out);s!=Status::ok) return R::failure(s);
        return R::success(std::move(out));
    }
private:
    explicit MqttLightCommand(std::string_view bytes) noexcept :rest_(bytes) {}
    void ws() noexcept {
        while (!rest_.empty() && (rest_.front()==' ' || rest_.front()=='\t' || rest_.front()=='\r' || rest_.front()=='\n')) rest_.remove_prefix(1);
    }
    [[nodiscard]] bool end() noexcept {ws();return rest_.empty();}
    [[nodiscard]] bool take(char c) noexcept {
        ws();if (rest_.empty() || rest_.front()!=c) return false;
        rest_.remove_prefix(1);return true;
    }
    [[nodiscard]] std::optional<std::string_view> token() noexcept {
        if (!take('"')) return {};
        std::size_t n=0;
        while (n<rest_.size() && rest_[n]!='"') {
            const char c=rest_[n];
            if (n==32 || c<'!' || c>'~' || c=='\\') return {};
            ++n;
        }
        if (n==rest_.size()) return {};
        const auto value=rest_.substr(0,n);rest_.remove_prefix(n+1);return value;
    }
    [[nodiscard]] std::optional<std::uint8_t> byte() noexcept {
        ws();if (rest_.empty() || rest_.front()<'0' || rest_.front()>'9') return {};
        if (rest_.front()=='0' && rest_.size()>1 && rest_[1]>='0' && rest_[1]<='9') return {};
        unsigned v=0;
        while (!rest_.empty() && rest_.front()>='0' && rest_.front()<='9') {
            v=v*10U+static_cast<unsigned>(rest_.front()-'0');
            if (v>255) return {};
            rest_.remove_prefix(1);
        }
        return static_cast<std::uint8_t>(v);
    }
    [[nodiscard]] std::optional<contracts::Rgb8> rgb() noexcept {
        if (!take('{')) return {};
        contracts::Rgb8 out{};unsigned seen=0;
        do {
            auto key=token();if (!key || !take(':')) return {};
            const unsigned bit=*key=="r"?1U:*key=="g"?2U:*key=="b"?4U:0U;
            if (!bit || (seen&bit)) return {};
            seen|=bit;auto v=byte();if (!v) return {};
            if (bit==1) out.r=*v;else if (bit==2) out.g=*v;else out.b=*v;
        } while (take(','));
        if (seen!=7 || !take('}')) return {};
        return out;
    }
    [[nodiscard]] static contracts::Result<Selection> selection(std::string_view name,const Selection& current) noexcept {
        using E=contracts::Result<Selection>;
        const auto id=BasicEffectWire::decode(name);if (!id.ok()) return E::failure(id.status());
        // Repeated selection preserves exact existing effect parameters.
        if (*id.get()==current.id) return E::success(Selection{current});
        // Explicit candidate switch: preserve layout/independent second style;
        // reset first effect-specific parameters to canonical defaults.
        Selection out{};out.id=*id.get();out.layout=current.layout;out.second_style=current.second_style;
        const auto* descriptor=effects::BasicRegistry::find(name);
        if (!descriptor || descriptor->schema!=1) return E::failure(Status::unsupported);
        for (const auto& p:descriptor->parameters) {
            if (p.id=="period-ms" && p.initial>=0 && p.initial<=UINT16_MAX) out.period_ms=static_cast<std::uint16_t>(p.initial);
            else if (p.id=="seed" && p.initial>=0) out.seed=static_cast<std::uint32_t>(p.initial);
            else return E::failure(Status::unsupported);
        }
        if (auto s=contracts::validate_effect(out);s!=Status::ok) return E::failure(s);
        return E::success(std::move(out));
    }
    std::string_view rest_;
};

// Trusted native adapter creates one immutable peer/epoch/deadline binding.
// Complete messages only, serialized owner task, bounded non-reentrant gate.
// ready(session) must prove live command readiness; initial lease alone is
// not steady-state. Root endpoint still owns live auth and admission/dispatch.
// No payload identity, request ID, direct state mutation or broker response.
struct NoPresetFragmentRoute {};
template<std::size_t Capacity,class Root,class Gate,class Preset=NoPresetFragmentRoute> class MqttLightFragments;

template<class Root,class Gate>
class MqttLightIngress final {
    template<std::size_t,class,class,class> friend class MqttLightFragments;
    using Status=contracts::Status;
public:
    MqttLightIngress(Root& root,Gate& gate,const network::MqttTopics& topics,CommandPeer peer,
            std::uint64_t epoch,std::uint64_t expires) noexcept
        :root_(root),gate_(gate),topics_(topics),peer_(peer),epoch_(epoch),expires_(expires) {}
    MqttLightIngress(Root&,Gate&,const network::MqttTopics&&,CommandPeer,std::uint64_t,std::uint64_t)=delete;
    MqttLightIngress(const MqttLightIngress&)=delete;
    MqttLightIngress& operator=(const MqttLightIngress&)=delete;
    [[nodiscard]] Status submit(std::uint64_t session,std::string_view topic,std::string_view payload,bool retained) noexcept {
        return submit_impl(session,topic,payload,retained,{});
    }
    // Buffered native events must retain the trusted arrival observation.
    // The synchronous submit overload is only for immediate owner delivery.
    [[nodiscard]] Status submit_at_arrival(std::uint64_t session,std::string_view topic,std::string_view payload,bool retained,
            contracts::ControlStamp arrival) noexcept {
        return submit_impl(session,topic,payload,retained,arrival);
    }
private:
    [[nodiscard]] Status submit_impl(std::uint64_t session,std::string_view topic,std::string_view payload,bool retained,
            std::optional<contracts::ControlStamp> expected) noexcept {
        static_assert(noexcept(gate_.ready(session)) && noexcept(gate_.now_us()) && noexcept(root_.intent()) && noexcept(root_.endpoint(peer_)));
        if (!epoch_ || !peer_.principal || !peer_.session || session!=peer_.session ||
            (peer_.transport!=ControlTransport::mqtt && peer_.transport!=ControlTransport::home_assistant)) return Status::unauthorized;
        if (auto s=time();s!=Status::ok) return s;
        // Capture before the first live readiness/scope callback. Do not
        // reinterpret an old command after an intervening OFF or revision.
        const auto intent=root_.intent();
        if (!gate_.ready(session)) return Status::unauthorized;
        auto role=topics_.ingress(session,topic,payload,retained,gate_);
        if (!role.ok()) return role.status();
        if (*role.get()!=network::TopicRole::light_set) return Status::unsupported;
        // Do not reveal owner availability or freshness to a denied route.
        if (!intent || intent->stamp.epoch!=epoch_) return Status::conflict;
        if (expected && contracts::check_expectation(intent->stamp,{expected->epoch,expected->off_fence,expected->revision})!=Status::ok) return Status::conflict;
        auto patch=MqttLightCommand::decode(payload,intent->effect);
        if (!patch.ok()) return patch.status();
        auto endpoint=root_.endpoint(peer_);if (!endpoint) return Status::conflict;
        if (!gate_.ready(session) || !gate_.permits_ingress(session,network::TopicRole::light_set,topic)) return Status::unauthorized;
        const auto after=root_.intent();
        if (!after || contracts::check_expectation(after->stamp,{intent->stamp.epoch,intent->stamp.off_fence,intent->stamp.revision})!=Status::ok) return Status::conflict;
        if (auto s=time();s!=Status::ok) return s;
        const OwnerCommand command{peer_,CommandOperation::light,epoch_,expires_,intent->stamp.revision,*patch.get()};
        static_assert(noexcept(endpoint->submit(command,0)));
        return endpoint->submit(command,0).status;
    }
    // A fragment is not an application command. Capture a live stamp before
    // authorizing the fragment and ensure it stays current across callbacks.
    [[nodiscard]] contracts::Result<contracts::ControlStamp> fragment_stamp(std::uint64_t session,std::string_view topic,bool retained,
            network::TopicRole role=network::TopicRole::light_set) noexcept {
        using R=contracts::Result<contracts::ControlStamp>;
        if (!epoch_ || !peer_.principal || !peer_.session || session!=peer_.session ||
            (peer_.transport!=ControlTransport::mqtt && peer_.transport!=ControlTransport::home_assistant)) return R::failure(Status::unauthorized);
        if (auto s=time();s!=Status::ok) return R::failure(s);
        const auto before=root_.intent();
        const auto exact=topics_.topic(role);
        if (!exact.ok() || topic!=exact.get()->view() || !gate_.ready(session) ||
            !gate_.permits_ingress(session,role,topic)) return R::failure(Status::unauthorized);
        if (retained) return R::failure(Status::invalid);
        if (!before || before->stamp.epoch!=epoch_) return R::failure(Status::conflict);
        const auto after=root_.intent();
        if (!after || contracts::check_expectation(after->stamp,{before->stamp.epoch,before->stamp.off_fence,before->stamp.revision})!=Status::ok) return R::failure(Status::conflict);
        if (auto s=time();s!=Status::ok) return R::failure(s);
        return R::success(contracts::ControlStamp{before->stamp});
    }
    [[nodiscard]] Status time() noexcept {
        const auto now=gate_.now_us();
        if (clock_fault_ || now<last_) {clock_fault_=true;return Status::conflict;}
        last_=now;return now<expires_?Status::ok:Status::timeout;
    }
    Root& root_;Gate& gate_;const network::MqttTopics& topics_;const CommandPeer peer_;
    const std::uint64_t epoch_,expires_;std::uint64_t last_{};bool clock_fault_{};
};

} // namespace luma::app
