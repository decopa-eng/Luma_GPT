#pragma once

#include "mqtt_initial_publication.hpp"
#include "mqtt_command_fragments.hpp"
#include "mqtt_native_receive.hpp"

namespace luma::app {

// Explicit caller-selected candidate timing; zero retains the old bounded
// session-only publication deadline / disables automatic polling respectively.
// Neither number is a qualified target budget or a release default.
struct MqttSessionTiming {
    std::uint64_t publication_ttl_us{},refresh_interval_us{};
};

// Serialized bootstrap and explicit bounded refresh composition. One immutable peer/catalog/deadline
// binds publication and checked command assembly. A successful final online
// ACK is necessary, not sufficient: reobserve the coherent startup lease and
// live native authority at ingress. Changed snapshots close unless a trusted
// owner explicitly starts refresh before the old lease is checked. Not native
// close proof or general steady-state availability.
// Native adapter must separately revoke queued-command authority on disconnect.
// Gate callbacks are same-domain, bounded, serialized and non-reentrant;
// readiness reobservations are cold-path work, not a per-frame operation.
template<std::size_t MaxPayload,std::size_t Capacity,class Root,class Access,class NativeGate>
class MqttStartupCommands final {
    using Status=contracts::Status;
    using Phase=network::BootstrapPhase;
    using Startup=MqttInitialPublication<MaxPayload,Root,Access,NativeGate,CatalogRequest>;
    struct IngressGate {
        Startup& startup;
        NativeGate& native;
        [[nodiscard]] std::uint64_t now_us() const noexcept {return native.now_us();}
        [[nodiscard]] bool ready(std::uint64_t session) noexcept {
            if (!native_ready(session)) return false;
            return startup.ready() && native_ready(session);
        }
        [[nodiscard]] bool native_ready(std::uint64_t session) noexcept {
            if (native.ready(session)) return true;
            startup.disconnect();return false;
        }
        [[nodiscard]] bool permits_ingress(std::uint64_t session,network::TopicRole role,std::string_view topic) noexcept {
            return native.permits_ingress(session,role,topic);
        }
    };
    using Fragments=MqttCommandFragments<Capacity,Root,Access,IngressGate>;
public:
    MqttStartupCommands(Root& root,Access& access,NativeGate& native,CatalogRequest request,
            const network::MqttTopics& topics,std::uint64_t max_ttl,MqttSessionTiming timing={}) noexcept
        :startup_(root,access,native,request,topics,max_ttl,timing.publication_ttl_us),gate_{startup_,native},
         fragments_(root,gate_,topics,request.peer,request.runtime_epoch,request.expires_us,{access,request.catalog}),
         refresh_interval_(timing.refresh_interval_us) {}
    MqttStartupCommands(Root&,Access&,NativeGate&,CatalogRequest,const network::MqttTopics&&,std::uint64_t,MqttSessionTiming={})=delete;
    MqttStartupCommands(const MqttStartupCommands&)=delete;
    MqttStartupCommands& operator=(const MqttStartupCommands&)=delete;
    [[nodiscard]] Phase phase() noexcept {return startup_.phase();}
    [[nodiscard]] bool fragment_pending() const noexcept {return fragments_.pending();}
    // Serialized, synchronous native capture path. Native owner must use
    // this exclusively for DATA and carry its floor through refresh/repair.
    // Borrowed spans are not retained; no callback or native session proof.
    [[nodiscard]] std::uint64_t native_receive_floor() const noexcept {return fragments_.receive_floor();}
    [[nodiscard]] LightFragmentReceipt receive_native_data(const NativeMqttData& e) noexcept {
        const auto push=[this](auto... args) noexcept {return push_native_data_checked(args...);};
        return native_receive_.receive(startup_.session(),phase()==Phase::ready && !refreshing_,
            fragments_,e,push,[this]() noexcept {disconnect();});
    }
    [[nodiscard]] Status begin() noexcept {return fragments_.closed()?Status::conflict:fence(startup_.begin());}
    [[nodiscard]] Status bind() noexcept {
        const auto s=fence(startup_.bind());
        if (refreshing_ && s!=Status::ok && phase()==Phase::light_config) disconnect();
        return s;
    }
    // Trusted serialized native owner must supply its receive high-water at
    // both boundaries. No command observed during refresh is replayable after
    // resume. This does not extend the session lease or prove native capture.
    [[nodiscard]] Status refresh(std::uint64_t arrival_floor) noexcept {
        if (refreshing_ || phase()!=Phase::ready) return Status::conflict;
        if (!gate_.native_ready(startup_.session())) return fence(Status::unauthorized);
        if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}
        const auto s=fence(startup_.refresh());
        if (s==Status::ok) {refreshing_=true;birth_pending_=false;}
        else disconnect();
        return s;
    }
    // Normal applied-state refresh: no availability or discovery writes.
    // Coalesce observations before binding. The trusted caller still fences
    // buffered ingress even on an unchanged-state no-op. If state changes
    // after binding, existing freshness checks fail closed; no blind retry.
    [[nodiscard]] Status refresh_states(std::uint64_t arrival_floor) noexcept {
        if (refreshing_ || phase()!=Phase::ready) return Status::conflict;
        if (!gate_.native_ready(startup_.session())) return fence(Status::unauthorized);
        if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}
        const auto s=fence(startup_.refresh_states());
        if (s==Status::ok) refreshing_=phase()!=Phase::ready;
        else disconnect();
        return s;
    }
    // Explicit trusted repair before a stale send/service check. Keep ingress
    // suspended; never cancel an outstanding native publication.
    [[nodiscard]] Status repair_states(std::uint64_t arrival_floor) noexcept {
        if (!refreshing_ || (phase()!=Phase::light_state && phase()!=Phase::preset_state)) return Status::conflict;
        if (!gate_.native_ready(startup_.session())) return fence(Status::unauthorized);
        if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}
        const auto s=fence(startup_.repair_states());
        if (s==Status::ok) {cadence_cycle_=false;birth_pending_=false;} // caller drives full refresh
        else disconnect();
        return s;
    }
    // Explicit receipt for repair only. An unmatched callback is inert,
    // including its supplied floor. An exact but unproven receipt closes.
    [[nodiscard]] Status ack_repair(network::PublicationTicket ticket,std::uint16_t packet,
            std::uint64_t arrival_floor) noexcept {
        if (!refreshing_ || !startup_.matches_ack(ticket,packet) ||
            (phase()!=Phase::light_state && phase()!=Phase::preset_state)) return Status::conflict;
        if (!gate_.native_ready(startup_.session())) return fence(Status::unauthorized);
        if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}
        const auto s=fence(startup_.ack_repair(ticket,packet));
        if (s==Status::ok) {cadence_cycle_=false;birth_pending_=false;}
        else disconnect();
        return s;
    }
    [[nodiscard]] Status resume(std::uint64_t arrival_floor) noexcept {
        if (!refreshing_ || phase()!=Phase::ready) return Status::conflict;
        if (!gate_.ready(startup_.session())) {disconnect();return Status::conflict;}
        if (auto s=fragments_.discard_through(arrival_floor);s!=Status::ok) {disconnect();return s;}
        refreshing_=false;cadence_cycle_=false;return Status::ok;
    }
    // SDK-shaped complete birth shares the native command capture's issuer.
    // Signed length and independently proven borrowed extents are checked
    // before constructing views, then EV104 authority/coalescing is reused.
    // The native caller MUST dispatch only a fully normalized HA birth event.
    [[nodiscard]] Status receive_native_birth(const NativeMqttData& e) noexcept {
        const auto notify=[this](std::uint64_t session,std::uint64_t ordinal,
                std::string_view topic,std::string_view payload) noexcept {
            return birth_checked(session,ordinal,topic,payload);
        };
        return native_receive_.receive_birth(startup_.session(),phase()==Phase::ready && !refreshing_,
            fragments_,e,notify,[this]() noexcept {disconnect();});
    }
    // The existing trusted externally ordinal-stamped birth path is retained
    // for non-native adapters; it may not bypass an already-native owner.
    [[nodiscard]] Status birth_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,std::string_view payload) noexcept {
        if (!refresh_interval_) return Status::invalid;
        if (phase()!=Phase::ready || refreshing_) return Status::unauthorized;
        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return route;
        return birth_checked(session,ordinal,topic,payload);
    }
private:
    [[nodiscard]] Status birth_checked(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,std::string_view payload) noexcept {
        if (!refresh_interval_) return Status::invalid;
        if (phase()!=Phase::ready || refreshing_) return Status::unauthorized;
        const auto s=fence(fragments_.birth_at_arrival(session,ordinal,topic,payload));
        if (fragments_.closed()) {disconnect();return s;}
        if (s!=Status::ok) return s;
        if (!gate_.native_ready(session)) return fence(Status::unauthorized);
        auto now=startup_.scheduling_time();
        if (!now.ok()) return fence(now.status());
        birth_pending_=true;return Status::ok;
    }
public:
    [[nodiscard]] Status stage(std::span<char> scratch={}) noexcept {return fence(startup_.stage(scratch));}
    template<class Port> [[nodiscard]] Status send(Port& port) noexcept {return fence(startup_.send(port));}
    [[nodiscard]] Status ack(network::PublicationTicket t,std::uint16_t packet) noexcept {return fence(startup_.ack(t,packet));}
    template<class Port> [[nodiscard]] Status subscribe(Port& port) noexcept {return fence(startup_.subscribe(port));}
    [[nodiscard]] Status suback(network::SubscriptionTicket t,std::uint16_t packet,unsigned qos) noexcept {
        return fence(startup_.suback(t,packet,qos));
    }
    [[nodiscard]] Status service() noexcept {
        if (auto s=fence(startup_.service());s!=Status::ok) return s;
        if (phase()!=Phase::ready) return Status::ok;
        if (!gate_.native_ready(startup_.session())) return fence(Status::unauthorized);
        if (refreshing_) return Status::ok;
        const auto status=fragments_.service();
        if (status!=Status::ok) disconnect();
        return status;
    }
    // Caller-driven cold service, not a new task. At most one refresh bind,
    // one stage/send pair, or one resume per call. Native ACKs remain separate
    // and must carry exact original tickets. Only this path is rate limited;
    // explicit trusted refresh() / refresh_states() retain their old contract.
    // Early ticks use the old freshness checks (may close on a changed state),
    // never treat a cooldown as a lease or skip authority to remain online.
    // Schedule calls at the admitted cadence, not in the render hot path.
    template<class Port> [[nodiscard]] Status service_cadenced(std::uint64_t arrival_floor,
            Port& port,std::span<char> scratch) noexcept {
        if (!refresh_interval_) return Status::invalid;
        if (cadence_cycle_) {
            if (phase()==Phase::ready) return resume(arrival_floor);
            if (phase()!=Phase::light_state && phase()!=Phase::preset_state) return service();
            if (startup_.pending()) return service();
            if (auto s=stage(scratch);s!=Status::ok) {disconnect();return s;}
            const auto s=send(port);
            if (s!=Status::ok) disconnect();
            return s;
        }
        // Do not automatically discard an unfinished command merely to poll.
        // Existing idle/pending service still checks its authority and expiry.
        if (phase()!=Phase::ready || refreshing_ || fragments_.pending()) return service();
        auto now=startup_.scheduling_time();
        if (!now.ok()) return fence(now.status());
        if (polled_ && (*now.get()-last_poll_)<refresh_interval_) return service();
        last_poll_=*now.get();polled_=true;
        if (birth_pending_) {
            // One coalesced notification takes priority at the same rate
            // boundary. Caller drives the existing full offline-first cycle.
            if (auto s=fragments_.birth_authority();s!=Status::ok) {disconnect();return s;}
            return refresh(arrival_floor);
        }
        const auto s=refresh_states(arrival_floor);
        if (s==Status::ok) cadence_cycle_=phase()!=Phase::ready;
        return s;
    }
    // Serializable, session-matched LOCAL callback-retirement request.
    // This does not claim native unsubscribe, socket stop, transport ACK,
    // physical quiescence or safe destruction. confirm_closed(session) still
    // requires the gate's separately verified native quiescence proof.
    [[nodiscard]] Status retire_native_callbacks(std::uint64_t session) noexcept {
        if (const auto status=native_receive_.retire(startup_.session(),session);
            status!=Status::ok) return status;
        disconnect();return Status::ok;
    }
    [[nodiscard]] bool native_callbacks_retired() const noexcept {
        return native_receive_.callbacks_retired();
    }
    // Every local close latches native ingress, even if the transport still
    // has a queued or in-flight callback. No reset/reseed on refresh/resume.
    void disconnect() noexcept {
        native_receive_.close_local();fragments_.disconnect();startup_.disconnect();
        cadence_cycle_=false;birth_pending_=false;
    }
    [[nodiscard]] Status confirm_closed(std::uint64_t session) noexcept {return startup_.confirm_closed(session);}
    [[nodiscard]] LightFragmentReceipt push_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,bool retained,std::size_t total,std::size_t offset,std::string_view bytes,
            contracts::ControlStamp arrival) noexcept {
        if (phase()!=Phase::ready || refreshing_) return {Status::unauthorized};
        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return {route};
        const auto r=fragments_.push_at_arrival(session,ordinal,topic,retained,total,offset,bytes,arrival);
        (void)fence(r.status);return r;
    }
    // Native event boundary: only continuation topic omission is normalized.
    // First-fragment arrival is still captured by the trusted native owner;
    // no reconstruction of a current ControlStamp at dequeue time.
    [[nodiscard]] LightFragmentReceipt push_native_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,bool retained,std::size_t total,std::size_t offset,std::string_view bytes,
            contracts::ControlStamp arrival) noexcept {
        if (phase()!=Phase::ready || refreshing_) return {Status::unauthorized};
        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return {route};
        const auto r=fragments_.push_native_at_arrival(session,ordinal,topic,retained,total,offset,bytes,arrival);
        (void)fence(r.status);return r;
    }
    // Signed native event lengths must be validated before constructing views.
    // Non-null pointers still require caller-owned readable extents for this
    // synchronous call. Session/ordinal/arrival are trusted capture metadata.
    [[nodiscard]] LightFragmentReceipt push_native_data_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            const char* topic,int topic_len,bool retained,int total,int offset,const char* data,int data_len,
            contracts::ControlStamp arrival) noexcept {
        if (phase()!=Phase::ready || refreshing_) return {Status::unauthorized};
        if (const auto route=native_receive_.admit_legacy(startup_.session(),session);route!=Status::ok) return {route};
        return push_native_data_checked(session,ordinal,topic,topic_len,retained,total,offset,data,data_len,arrival);
    }
private:
    // The native capture owner enters here without calling the legacy entry.
    [[nodiscard]] LightFragmentReceipt push_native_data_checked(std::uint64_t session,std::uint64_t ordinal,
            const char* topic,int topic_len,bool retained,int total,int offset,const char* data,int data_len,
            contracts::ControlStamp arrival) noexcept {
        if (phase()!=Phase::ready || refreshing_) return {Status::unauthorized};
        if (topic_len<0 || topic_len>96 || (topic_len && !topic) ||
            total<=0 || static_cast<std::size_t>(total)>Capacity || offset<0 || offset>total ||
            data_len<=0 || !data || data_len>total-offset) {
            // Use the existing invalid-fragment path: preserve stale identity
            // rejection, consume a new ordinal, clear a current assembly.
            const auto r=fragments_.push_at_arrival(session,ordinal,{},retained,0,0,{},arrival);
            (void)fence(r.status);return r;
        }
        const auto name=topic_len?std::string_view{topic,static_cast<std::size_t>(topic_len)}:std::string_view{};
        const auto r=fragments_.push_native_at_arrival(session,ordinal,name,retained,static_cast<std::size_t>(total),
            static_cast<std::size_t>(offset),{data,static_cast<std::size_t>(data_len)},arrival);
        (void)fence(r.status);return r;
    }
    [[nodiscard]] Status fence(Status status) noexcept {
        if (phase()==Phase::close_required) {
            native_receive_.close_local();fragments_.disconnect();
            cadence_cycle_=false;birth_pending_=false;
        }
        return status;
    }
    Startup startup_;
    IngressGate gate_;
    Fragments fragments_;
    MqttNativeReceive native_receive_;
    const std::uint64_t refresh_interval_;
    std::uint64_t last_poll_{};
    bool refreshing_{},polled_{},cadence_cycle_{},birth_pending_{};
};

} // namespace luma::app
