#pragma once

#include "luma/network/mqtt_topics.hpp"
#include <utility>

namespace luma::network {

// Initial P0 availability only, not steady-state synchronization. Trusted
// Gate and Port are serialized, non-reentrant, bounded cold adapters. Gate
// must prove verified TLS, clean session, exact retained offline LWT and
// authenticated scope for this immutable topic owner, and fresh() must
// validate the entire authoritative light/catalog snapshot (not just intent
// or counters). Neither these callbacks nor host ACKs prove native behavior.
// Native events must carry their original session/ticket, not reconstruct
// identities from current packet IDs. A local failure requires real close
// and retained repair; only confirmed native quiescence permits reuse.
struct SubscriptionTicket {
    std::uint64_t session{};
    TopicRole role{};
    bool operator==(const SubscriptionTicket&) const noexcept = default;
};

enum class BootstrapPhase : std::uint8_t {
    closed, offline, light_sub, preset_sub, birth_sub,
    light_config, preset_config, light_state, preset_state, online,
    ready, close_required
};

template<std::size_t MaxPayload,class Gate>
class MqttBootstrap final {
    using Status=contracts::Status;
    using Phase=BootstrapPhase;
    using Kind=PublicationKind;
    static_assert(noexcept(std::declval<Gate&>().now_us()) &&
                  noexcept(std::declval<Gate&>().verified(std::uint64_t{},std::declval<const MqttTopics&>())) &&
                  noexcept(std::declval<Gate&>().closed(std::uint64_t{})) &&
                  noexcept(std::declval<Gate&>().fresh(std::uint64_t{},PublicationVersion{})) &&
                  noexcept(std::declval<Gate&>().permits_publish(std::uint64_t{},Kind{},std::string_view{})) &&
                  noexcept(std::declval<Gate&>().permits_subscribe(std::uint64_t{},TopicRole{},std::string_view{})));
public:
    MqttBootstrap(const MqttTopics& topics,Gate& gate,std::uint64_t max_ttl,std::uint64_t message_ttl=0) noexcept
        :topics_(topics),gate_(gate),lane_(max_ttl),max_ttl_(max_ttl),message_ttl_(message_ttl) {}
    MqttBootstrap(const MqttTopics&&,Gate&,std::uint64_t,std::uint64_t=0)=delete;
    MqttBootstrap(const MqttBootstrap&)=delete;
    MqttBootstrap& operator=(const MqttBootstrap&)=delete;
    [[nodiscard]] Phase phase() const noexcept {return phase_;}
    [[nodiscard]] bool active() const noexcept {return lane_.active();}
    [[nodiscard]] bool pending() const noexcept {return lane_.pending() || subscription_packet_!=0;}
    [[nodiscard]] std::uint64_t publication_deadline() const noexcept {return lane_.publication_deadline();}
    [[nodiscard]] bool matches_deadline(std::uint64_t session_deadline,std::uint64_t message_deadline) const noexcept {
        return session_deadline==expires_ && message_deadline<=expires_ && message_deadline==lane_.publication_deadline();
    }
    // Sample for trusted scheduling, not a freshness/readiness proof. Reuse
    // the existing session high-water; never introduce an independent clock.
    [[nodiscard]] contracts::Result<std::uint64_t> scheduling_time() noexcept {
        using R=contracts::Result<std::uint64_t>;
        if (!active() || phase_!=Phase::ready || pending()) return R::failure(Status::conflict);
        if (auto s=live();s!=Status::ok) return R::failure(s);
        return R::success(std::uint64_t{last_});
    }
    [[nodiscard]] Status begin(std::uint64_t session,std::uint64_t expires,std::uint64_t now) noexcept {
        if (phase_!=Phase::closed) return Status::busy;
        if (!clock(now) || clock_fault_) return Status::conflict;
        if (!session || session<=session_ || !max_ttl_) return Status::invalid;
        if (now>=expires || expires-now>max_ttl_) return Status::timeout;
        if (!gate_.verified(session,topics_)) return Status::unauthorized;
        if (auto s=lane_.begin(session,now);s!=Status::ok) return s;
        session_=session;expires_=expires;bound_=false;refreshing_=false;version_={};phase_=Phase::offline;
        state_only_=false;repair_used_=false;
        return live();
    }
    // Explicit bounded refresh inside the existing immutable session lease.
    // The old applied snapshot may already be stale. Do not call fresh()
    // here: first send retained offline, then bind a new coherent snapshot.
    // Keep sequence/clock and the already acknowledged subscriptions; never
    // restart the lane or reuse a subscription ticket within this session.
    [[nodiscard]] Status refresh(std::uint64_t session,std::uint64_t now) noexcept {
        if (!active() || session!=session_ || phase_!=Phase::ready || pending()) return Status::conflict;
        if (auto s=check(now);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        if (auto s=scope(Kind::offline);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        const auto handoff=gate_.now_us();
        if (auto s=check(handoff);s!=Status::ok) return s;
        if (auto s=lane_.service(session,handoff);s!=Status::ok) return fail(s);
        bound_=false;version_={};refreshing_=true;phase_=Phase::offline;
        return Status::ok;
    }
    // A typed owner has already observed the new coherent state under the
    // same catalog. No discovery or availability publication is needed.
    // Retain the lane sequence, subscriptions, clock and session expiry.
    [[nodiscard]] Status refresh_states(std::uint64_t session,PublicationVersion version,std::uint64_t now) noexcept {
        if (!active() || session!=session_ || phase_!=Phase::ready || pending() || !bound_) return Status::conflict;
        if (auto s=check(now);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        if (version.runtime_epoch!=version_.runtime_epoch || version.catalog_epoch!=version_.catalog_epoch ||
            version.generation!=version_.generation) return fail(Status::conflict);
        if (auto s=scope(Kind::light_state);s!=Status::ok) return s;
        if (auto s=scope(Kind::preset_state);s!=Status::ok) return s;
        if (auto s=gate_.fresh(session,version);s!=Status::ok) return fail(s);
        if (auto s=live();s!=Status::ok) return s;
        const auto handoff=gate_.now_us();
        if (auto s=check(handoff);s!=Status::ok) return s;
        if (auto s=lane_.service(session,handoff);s!=Status::ok) return fail(s);
        version_=version;state_only_=true;phase_=Phase::light_state;
        return Status::ok;
    }
    // One explicit repair per immutable session, only for a suspended state
    // pair. Offline-first also repairs a previously matched light-state ACK.
    [[nodiscard]] Status repair_states(std::uint64_t session,PublicationVersion version,std::uint64_t now) noexcept {
        if (!active() || session!=session_ || !bound_ || !state_only_ || repair_used_ ||
            (phase_!=Phase::light_state && phase_!=Phase::preset_state)) return Status::conflict;
        if (auto s=check(now);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        if (version.runtime_epoch!=version_.runtime_epoch || version.catalog_epoch!=version_.catalog_epoch ||
            version.generation!=version_.generation) return fail(Status::conflict);
        if (auto s=scope(Kind::offline);s!=Status::ok) return s;
        if (auto s=gate_.fresh(session,version);s!=Status::ok) return fail(s);
        if (auto s=live();s!=Status::ok) return s;
        const auto handoff=gate_.now_us();
        if (auto s=check(handoff);s!=Status::ok) return s;
        if (auto s=lane_.discard_unsent(session,handoff);s!=Status::ok) return fail(s);
        repair_used_=true;state_only_=false;bound_=false;version_={};refreshing_=true;phase_=Phase::offline;
        return Status::ok;
    }
    [[nodiscard]] bool matches_ack(PublicationTicket ticket,std::uint16_t packet) const noexcept {
        return lane_.matches_ack(ticket,packet);
    }
    // Consume an exact terminal native receipt for an obsolete state-only
    // publication, never as a normal fresh ACK. The trusted gate must prove
    // this specific submission cannot be retransmitted after the receipt.
    // No native adapter proof is inferred from packet identity or PUBACK alone.
    [[nodiscard]] Status ack_repair(PublicationTicket ticket,std::uint16_t packet,
            PublicationVersion latest,std::uint64_t now) noexcept {
        if (!matches_ack(ticket,packet)) return Status::conflict;
        if (!active() || !bound_ || !state_only_ || repair_used_ ||
            (phase_!=Phase::light_state && phase_!=Phase::preset_state)) return fail(Status::conflict);
        if (latest.runtime_epoch!=version_.runtime_epoch || latest.catalog_epoch!=version_.catalog_epoch ||
            latest.generation!=version_.generation) return fail(Status::conflict);
        // The sent lane already owns the exact immutable bytes validated at
        // submission. Validate identity, current coherent authority and the
        // external retirement proof, not old snapshot freshness. Never call
        // normal advance() on this path.
        const auto deadline=lane_.publication_deadline();
        auto terminal=[&](PublicationView view) noexcept -> Status {
            if (!expects(view.kind) || view.version!=version_ || view.ticket!=ticket ||
                view.expires_us!=deadline || deadline>expires_) return Status::conflict;
            if (!clock(now)) return Status::conflict;
            const auto role=MqttTopics::publication_role(view.kind);
            if (!role.ok()) return role.status();
            const auto topic=topics_.topic(*role.get());
            if (!topic.ok()) return topic.status();
            if (!gate_.verified(session_,topics_) || !gate_.permits_publish(session_,view.kind,topic.get()->view()))
                return Status::unauthorized;
            if constexpr (requires { gate_.publication_retired(ticket,packet,topic.get()->view()); }) {
                static_assert(noexcept(gate_.publication_retired(ticket,packet,topic.get()->view())));
                if (!gate_.publication_retired(ticket,packet,topic.get()->view())) return Status::conflict;
            } else return Status::conflict;
            if (auto s=gate_.fresh(session_,latest);s!=Status::ok) return s;
            const auto offline=topics_.topic(TopicRole::availability);
            if (!offline.ok()) return offline.status();
            if (!gate_.verified(session_,topics_) || !gate_.permits_publish(session_,Kind::offline,offline.get()->view()))
                return Status::unauthorized;
            if (!clock(gate_.now_us())) return Status::conflict;
            return last_<deadline && last_<expires_?Status::ok:Status::timeout;
        };
        const auto status=lane_.ack(ticket,packet,now,terminal);
        if (status!=Status::ok) return fail(status);
        if (auto s=live();s!=Status::ok) return s;
        if (last_>=deadline) return fail(Status::timeout);
        repair_used_=true;state_only_=false;bound_=false;version_={};refreshing_=true;phase_=Phase::offline;
        return Status::ok;
    }
    // Not a native disconnect. Preserve the old session until actual close
    // and retransmission/callback quiescence are proven by the trusted port.
    void disconnect() noexcept {
        lane_.disconnect();subscription_packet_=0;
        if (phase_!=Phase::closed) phase_=Phase::close_required;
    }
    [[nodiscard]] Status confirm_closed(std::uint64_t session) noexcept {
        if (phase_!=Phase::close_required || session!=session_) return Status::conflict;
        if (!gate_.closed(session)) return Status::busy;
        phase_=Phase::closed;return Status::ok;
    }
    // Same lane interface as MqttPublication: existing cold bridge can stage
    // and validate its own exact bytes without an independent success flag.
    [[nodiscard]] Status stage(std::uint64_t session,Kind kind,PublicationVersion version,
            std::string_view payload,std::uint64_t expires,std::uint64_t now) noexcept {
        if (!active() || session!=session_ || !expects(kind)) return Status::conflict;
        if (pending()) return Status::busy;
        if (expires!=expires_) return Status::invalid;
        if (auto s=check(now);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        if (kind==Kind::offline) {
            if (version!=PublicationVersion{}) return Status::invalid;
        } else {
            if (!version.runtime_epoch || !version.catalog_epoch || !version.generation || version.selected==UINT32_MAX)
                return Status::invalid;
            if (bound_ && version!=version_) return fail(Status::conflict);
            if (auto s=gate_.fresh(session_,version);s!=Status::ok) return fail(s);
        }
        if (auto s=scope(kind);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        // Keep the final handoff sample inside the same high-water fence.
        // The subordinate lane may have observed an older clock value.
        const auto handoff=gate_.now_us();
        if (auto s=check(handoff);s!=Status::ok) return s;
        // The bridge still supplies the immutable session expiry. The
        // admitted message gets a shorter, exact deadline starting at the
        // final handoff, clamped without overflow or session extension.
        const auto message_deadline=message_ttl_ && message_ttl_<expires-handoff?handoff+message_ttl_:expires;
        const auto status=lane_.stage(session,kind,version,payload,message_deadline,handoff);
        if (!lane_.active()) disconnect();
        if (status==Status::ok && kind!=Kind::offline) {version_=version;bound_=true;}
        return status;
    }
    // Pass the raw native port, not a caller-supplied routing adapter. This
    // owner binds the same exact topic at send and matched ACK.
    template<class Validate,class Port>
    [[nodiscard]] Status send(std::uint64_t session,std::uint64_t now,Validate& validate,Port& port) noexcept {
        if (!active() || session!=session_) return Status::conflict;
        if (auto s=check(now);s!=Status::ok) return s;
        auto v=[&](PublicationView view) noexcept {return validate_live(view,validate);};
        // The router performs an additional exact-scope callback after the
        // lane validator. Time may advance there: fence again at the actual
        // native-copy boundary, without clearing borrowed lane bytes.
        static_assert(noexcept(port.publish(std::string_view{},PublicationView{})));
        struct FinalPort {
            MqttBootstrap& owner;Port& native;
            [[nodiscard]] contracts::Result<std::uint16_t> publish(std::string_view topic,PublicationView view) noexcept {
                using R=contracts::Result<std::uint16_t>;
                if (!owner.clock(owner.gate_.now_us())) return R::failure(Status::conflict);
                if (owner.last_>=owner.expires_) return R::failure(Status::timeout);
                if (view.expires_us!=owner.expires_ && owner.last_>=view.expires_us) return R::failure(Status::timeout);
                return native.publish(topic,view);
            }
        } final_port{*this,port};
        MqttTopicPort routed{topics_,gate_,final_port};
        const auto s=lane_.send(session,now,v,routed);
        if (!lane_.active()) disconnect();
        if (s!=Status::ok) return s;
        if (auto status=live();status!=Status::ok) return status;
        if (lane_.publication_deadline()!=expires_ && last_>=lane_.publication_deadline()) return fail(Status::timeout);
        return Status::ok;
    }
    template<class Validate>
    [[nodiscard]] Status ack(PublicationTicket ticket,std::uint16_t packet,std::uint64_t now,Validate& validate) noexcept {
        if (!active() || ticket.session!=session_) return Status::conflict;
        // Only the matched ACK enters this callback. Check its supplied
        // sample against the bootstrap high-water without clearing lane bytes.
        auto v=[&](PublicationView view) noexcept {
            if (!clock(now)) return Status::conflict;
            if (last_>=expires_) return Status::timeout;
            return validate_live(view,validate);
        };
        const auto message_deadline=lane_.publication_deadline();
        const auto s=lane_.ack(ticket,packet,now,v);
        if (!lane_.active()) disconnect();
        if (s!=Status::ok) return s;
        if (auto status=live();status!=Status::ok) return status;
        if (message_deadline!=expires_ && last_>=message_deadline) return fail(Status::timeout);
        advance();return Status::ok;
    }
    template<class Port>
    [[nodiscard]] Status subscribe(std::uint64_t session,Port& port) noexcept {
        if (!active() || session!=session_ || !subscribing()) return Status::conflict;
        if (pending()) return Status::busy;
        if (auto s=live();s!=Status::ok) return s;
        const auto role=sub_role();const auto topic=topics_.topic(role);
        if (!topic.ok()) return fail(topic.status());
        if (!gate_.permits_subscribe(session_,role,topic.get()->view())) return fail(Status::unauthorized);
        if (auto s=live();s!=Status::ok) return s;
        static_assert(noexcept(port.subscribe(topic.get()->view(),SubscriptionTicket{session_,role},1U)));
        auto id=port.subscribe(topic.get()->view(),SubscriptionTicket{session_,role},1U);
        if (!id.ok()) return fail(id.status());
        if (!*id.get()) return fail(Status::driver_fault);
        subscription_packet_=*id.get();return live();
    }
    [[nodiscard]] Status suback(SubscriptionTicket ticket,std::uint16_t packet,unsigned granted_qos) noexcept {
        if (!active() || !subscribing() || !subscription_packet_ || packet!=subscription_packet_ ||
            ticket!=SubscriptionTicket{session_,sub_role()}) return Status::conflict;
        if (auto s=live();s!=Status::ok) return s;
        const auto topic=topics_.topic(ticket.role);
        if (granted_qos!=1 || !topic.ok()) return fail(Status::conflict);
        if (!gate_.permits_subscribe(session_,ticket.role,topic.get()->view())) return fail(Status::unauthorized);
        if (auto s=live();s!=Status::ok) return s;
        subscription_packet_=0;advance();return Status::ok;
    }
    [[nodiscard]] Status service(std::uint64_t session,std::uint64_t now) noexcept {
        if (!active() || session!=session_) return Status::conflict;
        if (auto s=check(now);s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        if (auto s=fresh();s!=Status::ok) return s;
        if (auto s=live();s!=Status::ok) return s;
        const auto handoff=gate_.now_us();
        if (auto s=check(handoff);s!=Status::ok) return s;
        const auto status=lane_.service(session,handoff);
        if (!lane_.active()) disconnect();
        return status;
    }
    // A short-lived bootstrap readiness lease only. The next increment must
    // implement steady-state coalescing/repair; changed snapshot or deadline
    // closes this candidate instead of leaving stale online/command authority.
    [[nodiscard]] bool commands_ready(std::uint64_t session) noexcept {
        return phase_==Phase::ready && session==session_ && service(session,gate_.now_us())==Status::ok;
    }
private:
    [[nodiscard]] bool clock(std::uint64_t now) noexcept {
        if (clock_fault_ || now<last_) {clock_fault_=true;return false;}
        last_=now;return true;
    }
    [[nodiscard]] Status fail(Status s) noexcept {disconnect();return s;}
    [[nodiscard]] Status check(std::uint64_t now) noexcept {
        if (!clock(now)) return fail(Status::conflict);
        if (now>=expires_) return fail(Status::timeout);
        return Status::ok;
    }
    [[nodiscard]] Status live() noexcept {
        if (auto s=check(gate_.now_us());s!=Status::ok) return s;
        if (!gate_.verified(session_,topics_)) return fail(Status::unauthorized);
        return check(gate_.now_us());
    }
    [[nodiscard]] Status fresh() noexcept {
        if (!bound_) return Status::ok;
        const auto s=gate_.fresh(session_,version_);
        return s==Status::ok?s:fail(s);
    }
    [[nodiscard]] Status scope(Kind kind) noexcept {
        const auto role=MqttTopics::publication_role(kind);
        if (!role.ok()) return fail(role.status());
        const auto topic=topics_.topic(*role.get());
        if (!topic.ok()) return fail(topic.status());
        if (!gate_.permits_publish(session_,kind,topic.get()->view())) return fail(Status::unauthorized);
        return Status::ok;
    }
    template<class Validate>
    [[nodiscard]] Status validate_live(PublicationView view,Validate& validate) noexcept {
        static_assert(noexcept(validate(view)));
        // Never mutate the owned lane during its callback: it still holds
        // view's borrowed bytes. Return failures and let the lane fence itself.
        if (!expects(view.kind) || view.ticket.session!=session_ || view.expires_us!=lane_.publication_deadline() || view.expires_us>expires_ ||
            (view.kind!=Kind::offline && (!bound_ || view.version!=version_))) return Status::conflict;
        if (!clock(gate_.now_us())) return Status::conflict;
        if (last_>=expires_) return Status::timeout;
        if (view.expires_us!=expires_ && last_>=view.expires_us) return Status::timeout;
        if (!gate_.verified(session_,topics_)) return Status::unauthorized;
        if (auto s=validate(view);s!=Status::ok) return s;
        if (bound_) {if (auto s=gate_.fresh(session_,version_);s!=Status::ok) return s;}
        const auto role=MqttTopics::publication_role(view.kind);
        if (!role.ok()) return role.status();
        const auto topic=topics_.topic(*role.get());
        if (!topic.ok()) return topic.status();
        if (!gate_.verified(session_,topics_) || !gate_.permits_publish(session_,view.kind,topic.get()->view())) return Status::unauthorized;
        if (!clock(gate_.now_us())) return Status::conflict;
        if (view.expires_us!=expires_ && last_>=view.expires_us) return Status::timeout;
        return last_<expires_?Status::ok:Status::timeout;
    }
    [[nodiscard]] bool expects(Kind kind) const noexcept {
        switch(phase_) {
        case Phase::offline:return kind==Kind::offline;
        case Phase::light_config:return kind==Kind::light_config;
        case Phase::preset_config:return kind==Kind::preset_config;
        case Phase::light_state:return kind==Kind::light_state;
        case Phase::preset_state:return kind==Kind::preset_state;
        case Phase::online:return kind==Kind::online;
        default:return false;
        }
    }
    [[nodiscard]] bool subscribing() const noexcept {
        return phase_==Phase::light_sub || phase_==Phase::preset_sub || phase_==Phase::birth_sub;
    }
    [[nodiscard]] TopicRole sub_role() const noexcept {
        return phase_==Phase::light_sub?TopicRole::light_set:phase_==Phase::preset_sub?TopicRole::preset_set:TopicRole::birth;
    }
    void advance() noexcept {
        if (phase_==Phase::offline && refreshing_) {phase_=Phase::light_config;refreshing_=false;return;}
        if (phase_==Phase::preset_state && state_only_) {phase_=Phase::ready;state_only_=false;return;}
        phase_=static_cast<Phase>(static_cast<unsigned>(phase_)+1U);
    }
    const MqttTopics& topics_;Gate& gate_;MqttPublication<MaxPayload> lane_;
    const std::uint64_t max_ttl_,message_ttl_;
    std::uint64_t session_{},expires_{},last_{};
    PublicationVersion version_{};
    std::uint16_t subscription_packet_{};
    Phase phase_{Phase::closed};bool bound_{},clock_fault_{},refreshing_{},state_only_{},repair_used_{};
};

} // namespace luma::network
