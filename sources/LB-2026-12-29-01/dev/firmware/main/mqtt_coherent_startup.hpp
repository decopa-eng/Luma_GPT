#pragma once

#include "luma/network/mqtt_bootstrap.hpp"
#include "luma/network/mqtt_light_state.hpp"

namespace luma::app {

template<std::size_t MaxPayload,class Root,class Access,class NativeGate,class Request,class Resolve>
class MqttCoherentStartup;

// Single serialized cold owner, one immutable request/session/deadline.
// NativeGate is trusted and must provide actual verified session/scope/close
// proof. Access owns catalog reads and authorization. All callbacks are
// bounded, noexcept, non-reentrant; no concurrent owner mutation. This guard
// binds the advertised catalog IDs and applied logical light, not stored
// preset bodies or physical output. Catalog generation owns body freshness.
template<class Root,class Access,class NativeGate,class Request>
class MqttCoherentGate final {
    using Status=contracts::Status;
    using Kind=network::PublicationKind;
    using Version=network::PublicationVersion;
    struct Snapshot {
        contracts::AppliedLightReport light;
        std::array<std::uint32_t,32> ids{};
        std::uint32_t selected{};
        std::uint8_t count{};
    };
    using R=contracts::Result<Snapshot>;
public:
    MqttCoherentGate(const Root& root,Access& access,NativeGate& gate,Request request,
            const network::MqttTopics& topics) noexcept
        :root_(root),access_(access),gate_(gate),request_(request),topics_(topics) {}
    MqttCoherentGate(const Root&,Access&,NativeGate&,Request,const network::MqttTopics&&)=delete;
    MqttCoherentGate(const MqttCoherentGate&)=delete;
    MqttCoherentGate& operator=(const MqttCoherentGate&)=delete;
    [[nodiscard]] std::uint64_t now_us() const noexcept {return gate_.now_us();}
    [[nodiscard]] bool verified(std::uint64_t session,const network::MqttTopics& topics) const noexcept {
        return valid_request() && session==request_.peer.session && &topics==&topics_ && gate_.verified(session,topics);
    }
    // Optional native evidence, absent by default. The implementation must
    // bind the original receipt and prove no queued retransmit for it.
    [[nodiscard]] bool publication_retired(network::PublicationTicket ticket,std::uint16_t packet,
            std::string_view topic) noexcept {
        if constexpr (requires { gate_.publication_retired(ticket,packet,topic); }) {
            static_assert(noexcept(gate_.publication_retired(ticket,packet,topic)));
            return ticket.session==request_.peer.session && gate_.publication_retired(ticket,packet,topic);
        } else return false;
    }
    [[nodiscard]] bool closed(std::uint64_t session) const noexcept {
        return session==request_.peer.session && gate_.closed(session);
    }
    [[nodiscard]] bool permits_publish(std::uint64_t session,Kind kind,std::string_view topic) noexcept {
        const auto role=network::MqttTopics::publication_role(kind);
        if (!role.ok()) return false;
        const auto expected=topics_.topic(*role.get());
        return expected.ok() && expected.get()->view()==topic && verified(session,topics_) &&
            gate_.permits_publish(request_,kind) && gate_.permits_publish(session,kind,topic);
    }
    [[nodiscard]] bool permits_subscribe(std::uint64_t session,network::TopicRole role,std::string_view topic) noexcept {
        static_assert(noexcept(gate_.permits_subscribe(session,role,topic)));
        if (role!=network::TopicRole::light_set && role!=network::TopicRole::preset_set && role!=network::TopicRole::birth) return false;
        const auto expected=topics_.topic(role);
        return expected.ok() && expected.get()->view()==topic && verified(session,topics_) && gate_.permits_subscribe(session,role,topic);
    }
    // For the existing preset bridge, do not accept a different principal or
    // request even on the same MQTT session.
    [[nodiscard]] bool permits_publish(const Request& r,Kind kind) noexcept {
        const auto role=network::MqttTopics::publication_role(kind);
        if (!role.ok() || r.peer.principal!=request_.peer.principal || r.peer.transport!=request_.peer.transport ||
            r.peer.session!=request_.peer.session || r.runtime_epoch!=request_.runtime_epoch ||
            r.expires_us!=request_.expires_us || r.catalog!=request_.catalog || r.preset_id!=request_.preset_id) return false;
        const auto topic=topics_.topic(*role.get());
        return topic.ok() && permits_publish(r.peer.session,kind,topic.get()->view());
    }
    // One-shot bind. No rebinding after changed/denied/ambiguous state. The
    // owner must close and repair retained state before creating a new owner.
    [[nodiscard]] Status bind() noexcept {
        if (expected_) return Status::busy;
        auto observed=observe();if (!observed.ok()) return observed.status();
        expected_.emplace(std::move(*observed.get()));return Status::ok;
    }
    [[nodiscard]] std::optional<Version> version() const noexcept {
        return expected_?std::optional{version_of(*expected_)}:std::nullopt;
    }
    // Borrow only from the nonmovable gate owned by the typed startup.
    [[nodiscard]] const Request& request() const & noexcept {return request_;}
    const Request& request() const &&=delete;
    [[nodiscard]] std::uint64_t session() const noexcept {return request_.peer.session;}
    [[nodiscard]] std::uint64_t deadline() const noexcept {return request_.expires_us;}
    // Owner-only borrowed snapshot. Must not outlive this immutable guard.
    [[nodiscard]] const contracts::AppliedLightReport* light() const noexcept {
        return expected_?&expected_->light:nullptr;
    }
    [[nodiscard]] Status fresh(std::uint64_t session,Version version) noexcept {
        if (!expected_ || session!=request_.peer.session || version!=version_of(*expected_)) return Status::conflict;
        auto observed=observe();if (!observed.ok()) return observed.status();
        const auto& current=*observed.get();
        if (version_of(current)!=version || !contracts::same_report(current.light,expected_->light) ||
            current.count!=expected_->count || current.ids!=expected_->ids) return Status::conflict;
        return Status::ok;
    }
private:
    template<std::size_t,class,class,class,class,class> friend class MqttCoherentStartup;
    // Called only by the typed owner before an explicit offline refresh.
    // Keep all clock history and the immutable request (including catalog).
    [[nodiscard]] Status refresh_allowed() noexcept {
        if (!expected_) return Status::conflict;
        if (auto s=time();s!=Status::ok) return s;
        if (!all_scopes()) return Status::unauthorized;
        return time();
    }
    void clear_snapshot() noexcept {expected_.reset();}
    // Replace only the latest applied state, never the advertised options.
    // A failed observation leaves the old snapshot untouched. The caller
    // must fence the session on failure before it can accept any commands.
    [[nodiscard]] contracts::Result<bool> prepare_states() noexcept {
        using B=contracts::Result<bool>;
        if (!expected_) return B::failure(Status::conflict);
        auto observed=observe();if (!observed.ok()) return B::failure(observed.status());
        const auto& next=*observed.get();
        if (next.count!=expected_->count || next.ids!=expected_->ids) return B::failure(Status::conflict);
        if (next.selected==expected_->selected && contracts::same_report(next.light,expected_->light))
            return B::success(false);
        expected_.emplace(std::move(*observed.get()));return B::success(true);
    }
    [[nodiscard]] Version version_of(const Snapshot& s) const noexcept {
        return {s.light.stamp.epoch,s.light.stamp.revision,request_.catalog.epoch,request_.catalog.generation,
            s.light.stamp.off_fence,s.selected};
    }
    [[nodiscard]] bool valid_request() const noexcept {
        using Transport=decltype(request_.peer.transport);
        return request_.peer.principal && request_.peer.session && !request_.preset_id && request_.runtime_epoch &&
            request_.catalog.epoch && request_.catalog.generation &&
            (request_.peer.transport==Transport::mqtt || request_.peer.transport==Transport::home_assistant);
    }
    // Readiness depends on all startup scopes, not only the role currently
    // being published. A revoked previous discovery/subscription scope vetoes
    // later online and readiness, even when light-state scope remains valid.
    [[nodiscard]] bool all_scopes() noexcept {
        for (auto kind:{Kind::offline,Kind::light_config,Kind::preset_config,Kind::light_state,Kind::preset_state,Kind::online})
            if (!permits_publish(request_,kind)) return false;
        for (auto role:{network::TopicRole::light_set,network::TopicRole::preset_set,network::TopicRole::birth}) {
            const auto topic=topics_.topic(role);
            if (!topic.ok() || !permits_subscribe(request_.peer.session,role,topic.get()->view())) return false;
        }
        return true;
    }
    [[nodiscard]] Status time() noexcept {
        const auto now=now_us();
        if (clock_fault_ || now<last_) {clock_fault_=true;return Status::conflict;}
        last_=now;return now<request_.expires_us?Status::ok:Status::timeout;
    }
    [[nodiscard]] R observe() noexcept {
        static_assert(noexcept(gate_.now_us()) && noexcept(gate_.verified(request_.peer.session,topics_)) &&
            noexcept(gate_.closed(request_.peer.session)) && noexcept(gate_.permits_publish(request_,Kind::light_state)) &&
            noexcept(gate_.permits_publish(request_.peer.session,Kind::light_state,std::string_view{})) &&
            noexcept(access_.snapshot_selection(root_,request_)) && noexcept(root_.applied_light_report(request_.runtime_epoch)) &&
            noexcept(root_.reported_selection(request_.catalog.epoch,request_.catalog.generation)) &&
            noexcept(root_.selection_report_ready(request_.runtime_epoch)));
        if (!valid_request()) return R::failure(Status::invalid);
        if (auto s=time();s!=Status::ok) return R::failure(s);
        if (!permits_publish(request_,Kind::light_state)) return R::failure(Status::unauthorized);
        auto before=root_.applied_light_report(request_.runtime_epoch);
        if (!before.ok()) return R::failure(before.status());
        if (before.get()->stamp.epoch!=request_.runtime_epoch || !root_.selection_report_ready(request_.runtime_epoch)) return R::failure(Status::conflict);
        auto selection=access_.snapshot_selection(root_,request_);
        if (!selection.ok()) return R::failure(selection.status());
        const auto& s=*selection.get();
        if (s.catalog!=request_.catalog || s.runtime_epoch!=request_.runtime_epoch) return R::failure(Status::conflict);
        Snapshot out{*before.get(),{},s.selected};
        const std::size_t count=s.options.count;
        if (count>out.ids.size() || count>s.options.ids.size()) return R::failure(Status::resource_limit);
        out.count=static_cast<std::uint8_t>(count);
        bool found=s.selected==0;
        for (std::size_t i=0;i<out.count;++i) {
            const auto id=s.options.ids[i];
            if (!id || id==UINT32_MAX || (i && id<=out.ids[i-1])) return R::failure(Status::invalid);
            out.ids[i]=id;found=found || id==s.selected;
        }
        if (!found) return R::failure(Status::conflict);
        if (!all_scopes()) return R::failure(Status::unauthorized);
        const auto after=root_.applied_light_report(request_.runtime_epoch);
        if (!after.ok()) return R::failure(after.status());
        const auto selected=root_.reported_selection(s.catalog.epoch,s.catalog.generation);
        if (!contracts::same_report(*before.get(),*after.get()) || !root_.selection_report_ready(request_.runtime_epoch) ||
            (s.selected==0 ? !selected.empty() : (selected.empty() || selected.id!=s.selected ||
                selected.catalog_epoch!=s.catalog.epoch || selected.generation!=s.catalog.generation))) return R::failure(Status::conflict);
        if (auto status=time();status!=Status::ok) return R::failure(status);
        return R::success(std::move(out));
    }
    const Root& root_;Access& access_;NativeGate& gate_;const Request request_;const network::MqttTopics& topics_;
    std::optional<Snapshot> expected_;std::uint64_t last_{};bool clock_fault_{};
};

// Trusted composition owns both guard and existing bootstrap lane, so the
// light publication cannot accidentally validate a different topic owner or
// snapshot. Other bootstrap roles use the same lane and gate, e.g. existing
// preset bridges. No direct transport endpoint, no second outbox. Retain this
// owner through confirmed native close; external session issuer is monotonic.
template<std::size_t MaxPayload,class Root,class Access,class NativeGate,class Request,class Resolve>
class MqttCoherentStartup final {
    using Guard=MqttCoherentGate<Root,Access,NativeGate,Request>;
    using Status=contracts::Status;
    using Kind=network::PublicationKind;
public:
    MqttCoherentStartup(const Root& root,Access& access,NativeGate& native,Request request,
            const network::MqttTopics& topics,Resolve& resolve,std::uint64_t max_ttl,std::uint64_t message_ttl=0) noexcept
        :guard_(root,access,native,request,topics),lane_(topics,guard_,max_ttl,message_ttl),resolve_(resolve) {}
    MqttCoherentStartup(const Root&,Access&,NativeGate&,Request,const network::MqttTopics&&,Resolve&,std::uint64_t,std::uint64_t=0)=delete;
    MqttCoherentStartup(const MqttCoherentStartup&)=delete;
    MqttCoherentStartup& operator=(const MqttCoherentStartup&)=delete;
    [[nodiscard]] Guard& gate() noexcept {return guard_;}
    [[nodiscard]] auto& lane() noexcept {return lane_;}
    [[nodiscard]] Status bind() noexcept {
        if (lane_.phase()!=network::BootstrapPhase::light_config || lane_.pending()) return Status::conflict;
        return guard_.bind();
    }
    [[nodiscard]] Status refresh() noexcept {
        if (lane_.phase()!=network::BootstrapPhase::ready || lane_.pending()) return Status::conflict;
        if (auto s=guard_.refresh_allowed();s!=Status::ok) {lane_.disconnect();return s;}
        const auto s=lane_.refresh(guard_.session(),guard_.now_us());
        if (s==Status::ok) guard_.clear_snapshot();
        return s;
    }
    [[nodiscard]] Status refresh_states() noexcept {
        if (lane_.phase()!=network::BootstrapPhase::ready || lane_.pending()) return Status::conflict;
        auto changed=guard_.prepare_states();
        if (!changed.ok()) {lane_.disconnect();return changed.status();}
        if (!*changed.get()) return lane_.service(guard_.session(),guard_.now_us());
        const auto status=lane_.refresh_states(guard_.session(),*guard_.version(),guard_.now_us());
        if (status!=Status::ok) lane_.disconnect();
        return status;
    }
    [[nodiscard]] Status repair_states() noexcept {
        auto changed=guard_.prepare_states();
        if (!changed.ok() || !*changed.get()) {
            lane_.disconnect();return changed.ok()?Status::conflict:changed.status();
        }
        const auto s=lane_.repair_states(guard_.session(),*guard_.version(),guard_.now_us());
        if (s==Status::ok) guard_.clear_snapshot();
        else lane_.disconnect();
        return s;
    }
    [[nodiscard]] Status ack_repair(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        if (!lane_.matches_ack(ticket,packet)) return Status::conflict;
        auto changed=guard_.prepare_states();
        if (!changed.ok() || !*changed.get()) {
            lane_.disconnect();return changed.ok()?Status::conflict:changed.status();
        }
        const auto s=lane_.ack_repair(ticket,packet,*guard_.version(),guard_.now_us());
        if (s==Status::ok) guard_.clear_snapshot();
        else lane_.disconnect();
        return s;
    }
    [[nodiscard]] Status stage_light(std::span<char> scratch) noexcept {
        if (lane_.phase()!=network::BootstrapPhase::light_state) return Status::conflict;
        if (lane_.pending()) return Status::busy;
        const auto version=guard_.version();const auto* report=guard_.light();
        if (!version || !report) return Status::conflict;
        if (auto status=guard_.fresh(guard_.session(),*version);status!=Status::ok) {lane_.disconnect();return status;}
        auto n=network::MqttLightState::encode(*report,resolve_,scratch);
        if (!n.ok()) return n.status();
        // Bootstrap stage repeats the full live observation after encoding.
        return lane_.stage(guard_.session(),Kind::light_state,*version,{scratch.data(),*n.get()},guard_.deadline(),guard_.now_us());
    }
    template<class Port>
    [[nodiscard]] Status send_light(Port& port) noexcept {
        if (lane_.phase()!=network::BootstrapPhase::light_state) return Status::conflict;
        auto validator=[this](network::PublicationView v) noexcept {return validate(v);};
        return lane_.send(guard_.session(),guard_.now_us(),validator,port);
    }
    [[nodiscard]] Status ack_light(network::PublicationTicket ticket,std::uint16_t packet) noexcept {
        if (lane_.phase()!=network::BootstrapPhase::light_state) return Status::conflict;
        auto validator=[this](network::PublicationView v) noexcept {return validate(v);};
        return lane_.ack(ticket,packet,guard_.now_us(),validator);
    }
private:
    [[nodiscard]] Status validate(network::PublicationView view) noexcept {
        const auto version=guard_.version();const auto* report=guard_.light();
        // Bootstrap calls guard_.fresh after this byte comparison and checks
        // live exact scope before native send or advancing a matched ACK.
        return version && report && view.kind==Kind::light_state && view.ticket.session==guard_.session() &&
            lane_.matches_deadline(guard_.deadline(),view.expires_us) && view.version==*version &&
            network::MqttLightState::matches(*report,resolve_,view.payload)?Status::ok:Status::conflict;
    }
    Guard guard_;network::MqttBootstrap<MaxPayload,Guard> lane_;Resolve& resolve_;
};

} // namespace luma::app
