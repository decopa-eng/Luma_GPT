#pragma once

#include "luma/contracts/control_stamp.hpp"
#include <span>
#include <string_view>

namespace luma::app {

// Synchronous borrowed event. Spans describe independently established
// readable extents, NOT lengths blindly cast from signed SDK metadata.
// A future native adapter must prove those extents, session and serialization.
// Packet id is normalized to zero for QoS0; QoS1 uses a nonzero uint16 id.
struct NativeMqttData {
    std::uint64_t session;
    int packet_id,qos;
    std::span<const char> topic,data;
    int topic_len,data_len,total,offset;
    bool retained;
};

// One command receive boundary for the existing fragment owner. The owner
// retains the ordinal floor and original stamp; this class keeps only the
// identity of an admitted native continuation. No payload, queue or clock.
// An owner lifetime binds to exactly one command ingress route: native or
// legacy externally stamped. Even after an assembly completes, no switching.
class MqttNativeReceive final {
    using Status=contracts::Status;
    using Stamp=contracts::ControlStamp;
public:
    MqttNativeReceive()=default;
    MqttNativeReceive(const MqttNativeReceive&)=delete;
    MqttNativeReceive& operator=(const MqttNativeReceive&)=delete;
    // Every externally stamped command entry must claim legacy ownership
    // before touching the fragment floor. Rejection is strictly inert.
    [[nodiscard]] Status admit_legacy(std::uint64_t expected_session,std::uint64_t event_session) noexcept {
        if (!expected_session || event_session!=expected_session) return Status::unauthorized;
        if (mode_==Mode::native || mode_==Mode::retired) return Status::conflict;
        mode_=Mode::legacy;
        return Status::ok;
    }
    [[nodiscard]] bool native_owned() const noexcept {return mode_==Mode::native;}
    // Local callback retirement is NOT native transport quiescence. A
    // surviving callback must not resurrect a closed session or its packet
    // binding. Only the trusted transport can later prove no callbacks run.
    [[nodiscard]] Status retire(std::uint64_t expected_session,
            std::uint64_t event_session) noexcept {
        if (!expected_session || event_session!=expected_session) return Status::unauthorized;
        if (mode_==Mode::retired) return Status::conflict;
        close_local();return Status::ok;
    }
    void close_local() noexcept {clear();mode_=Mode::retired;}
    [[nodiscard]] bool callbacks_retired() const noexcept {return mode_==Mode::retired;}
    // A complete HA birth event uses the SAME receive floor as commands.
    // The trusted caller dispatches only a complete event for the known HA
    // birth topic; it must not call this for command fragments or other topics.
    // Existing typed birth authority still verifies the exact topic/payload,
    // scopes, clock, pending assembly and refresh state. No copied payload.
    template<class Fragments,class Notify,class Close>
    [[nodiscard]] Status receive_birth(std::uint64_t session,bool active,Fragments& fragments,
            const NativeMqttData& e,Notify notify,Close close_hook) noexcept {
        auto close=terminal_closer(close_hook);
        if (!session || e.session!=session) return Status::unauthorized;
        if (fragments.closed()) {close_local();return Status::conflict;}
        if (mode_==Mode::legacy || mode_==Mode::retired) return Status::conflict;
        if (callback_active_) return Status::busy;
        callback_active_=true;
        CallbackExit on_exit{callback_active_};
        mode_=Mode::native;
        const auto floor=fragments.receive_floor();
        if (floor==UINT64_MAX) {clear();close();return Status::resource_limit;}
        // Preserve EV104: an interleaved birth must not replace an admitted
        // command assembly or its original stamp. Interleaving is not a
        // supported native stream; its adapter must quarantine the event.
        if (fragments.pending()) return Status::busy;
        const auto ordinal=floor+1;
        if (!active) {
            clear();
            const auto dropped=discard_checked(fragments,ordinal,close);
            if (dropped!=Status::ok) return dropped;
            return Status::unauthorized;
        }
        clear();
        if (!birth_metadata(e)) {
            const auto dropped=discard_checked(fragments,ordinal,close);
            if (dropped!=Status::ok) return dropped;
            return Status::invalid;
        }
        // Safe only because metadata verifies signed lengths against the
        // independently established readable spans before constructing views.
        const auto topic=std::string_view{e.topic.data(),static_cast<std::size_t>(e.topic_len)};
        const auto data=std::string_view{e.data.data(),static_cast<std::size_t>(e.data_len)};
        const auto result=notify(session,ordinal,topic,data);
        if (result==Status::ok) {
            // A callback can synchronously revoke/close the owner before it
            // returns. Its reported OK must never revive a retired session.
            if (mode_!=Mode::native) return Status::conflict;
            if (fragments.closed()) {close_local();return Status::conflict;}
            // A successful owner callback must have consumed the exact ordinal.
            // Missing evidence is terminal, never a reusable receive identity.
            if (fragments.receive_floor()!=ordinal || fragments.pending()) {
                close();return Status::conflict;
            }
            return Status::ok;
        }
        // A failing notification might also have synchronously retired the
        // capture owner. Never advance its receive floor after that veto.
        if (mode_!=Mode::native) return Status::conflict;
        if (fragments.closed()) {
            close_local(); // Honor the notifier's error; no second discard/close.
            return result;
        }
        // A failed notification may have enrolled another command or
        // moved the fragment floor before it returned. Discarding now
        // would erase that assembly or rewrite the newer receive ordinal.
        // A legal birth handler may already have consumed *this* ordinal
        // before a later scope/clock check failed, so permit either the
        // pre-notify floor or exactly the issued birth ordinal.
        const auto observed=fragments.receive_floor();
        if (fragments.pending() || (observed!=floor && observed!=ordinal)) {
            clear();close();return Status::conflict;
        }
        const auto dropped=discard_checked(fragments,ordinal,close);
        if (dropped!=Status::ok) return dropped;
        return result;
    }
    template<class Fragments,class Push,class Close>
    [[nodiscard]] auto receive(std::uint64_t session,bool active,Fragments& fragments,
            const NativeMqttData& e,Push push,Close close_hook) noexcept
            -> decltype(push(session,session,nullptr,0,false,0,0,nullptr,0,Stamp{})) {
        auto close=terminal_closer(close_hook);
        using Receipt=decltype(push(session,session,nullptr,0,false,0,0,nullptr,0,Stamp{}));
        if (!session || e.session!=session) return Receipt{Status::unauthorized};
        if (fragments.closed()) {close_local();return Receipt{Status::conflict};}
        if (mode_==Mode::legacy || mode_==Mode::retired) return Receipt{Status::conflict};
        if (callback_active_) return Receipt{Status::busy};
        callback_active_=true;
        CallbackExit on_exit{callback_active_};
        mode_=Mode::native;
        const auto floor=fragments.receive_floor();
        const bool new_ordinal=e.offset==0;
        if (new_ordinal && floor==UINT64_MAX) {
            clear();close();return Receipt{Status::resource_limit};
        }
        const auto ordinal=floor+static_cast<std::uint64_t>(new_ordinal);
        if (!active) {
            // A message observed while suspended is never reconstructed on
            // resume. First events consume the same owner's high-water.
            clear();
            if (new_ordinal || fragments.pending()) {
                if (auto s=discard_checked(fragments,ordinal,close);s!=Status::ok)
                    return Receipt{s};
            }
            return Receipt{Status::unauthorized};
        }
        if (!new_ordinal && !fragments.pending()) {clear();return Receipt{e.offset<0?Status::invalid:Status::conflict};}
        // Capture before the first readiness/scope callback, not at dequeue.
        // Continuations use the original owner-held stamp, never a new one.
        // Remember the original assembly ownership before a synchronous
        // observation hook. The original stamp must not be bound to a
        // different assembly even when the ordinal remains unchanged.
        const bool pending_before=fragments.pending();
        const auto arrival=new_ordinal?fragments.observe_arrival():fragments.pending_arrival();
        // An arrival observer may synchronously fail/revoke the local lease.
        // Do not invoke a command push after that veto, or after an unexpected
        // receive-floor change *during* capture (even if push would reject).
        if (mode_!=Mode::native) {clear();return Receipt{Status::conflict};}
        if (fragments.closed()) {close_local();return Receipt{Status::conflict};}
        if (fragments.pending()!=pending_before) {
            clear();close();return Receipt{Status::conflict};
        }
        if (fragments.receive_floor()!=floor) {
            clear();close();return Receipt{Status::conflict};
        }
        // There is no immutable original ControlStamp to bind if observation
        // failed. Never fabricate an all-zero stamp: a zero-valued scene stamp
        // could accidentally match it. Consume only this owner's ordinal and
        // clear any pending assembly; do not sample arrival again or replay.
        if (!arrival) {
            clear();
            if (const auto dropped=discard_checked(fragments,ordinal,close);dropped!=Status::ok)
                return Receipt{dropped};
            return Receipt{Status::conflict};
        }
        const bool identity=new_ordinal || (native_floor_==floor && native_floor_ &&
            packet_==e.packet_id && qos_==e.qos);
        if (new_ordinal) clear();
        if (!identity || !metadata(e)) {
            clear();
            // Same EV106 malformed-fragment path; no pointer dereference.
            const auto bad=push(session,ordinal,nullptr,0,e.retained,0,0,nullptr,0,*arrival);
            if (mode_!=Mode::native) return Receipt{Status::conflict};
            if (fragments.closed()) {close_local();return Receipt{Status::conflict};}
            // The issuer owns exactly this ordinal. A foreign/reentrant hook
            // must not advance or rewind the receive floor during this push,
            // even when the command payload was rejected as malformed.
            if (fragments.receive_floor()!=ordinal) {
                close();return Receipt{Status::conflict};
            }
            // This callback was deliberately invoked with invalid metadata.
            // It must reject without leaving a pending assembly; a false OK
            // or an advertised complete command is not a safe rejection.
            if (bad.status==Status::ok || bad.complete || fragments.pending()) {
                close();return Receipt{Status::conflict};
            }
            return bad;
        }
        const auto r=push(session,ordinal,e.topic.data(),e.topic_len,e.retained,e.total,e.offset,
            e.data.data(),e.data_len,*arrival);
        // A synchronous security/revoke callback may have closed the owner.
        // Never report OK or bind a continuation after local retirement.
        if (mode_!=Mode::native) return Receipt{Status::conflict};
        if (fragments.closed()) {close_local();return Receipt{Status::conflict};}
        // An accepted fragment may complete immediately (no pending assembly)
        // or stay pending; either way, ownership of the exact ordinal must
        // survive the synchronous push/authorization callback. Do not save a
        // stale packet binding or report success if that callback altered the
        // receive floor behind the issuer's back.
        if (fragments.receive_floor()!=ordinal) {
            close();return Receipt{Status::conflict};
        }
        // The receipt's complete flag describes a message delivered to
        // ingress, not a physical LED/HA acknowledgment. Still, the existing
        // fragment owner must agree about the assembly lifetime: success is
        // either incomplete+pending or complete+not-pending. Any failure must
        // leave no pending assembly, even if a faulty callback said otherwise.
        // Otherwise a stale first-fragment stamp/packet could survive an
        // apparently rejected message and be resumed under another event.
        const bool pending=fragments.pending();
        if ((r.status==Status::ok && r.complete==pending) ||
                (r.status!=Status::ok && pending)) {
            clear();close();return Receipt{Status::conflict};
        }
        if (r.status==Status::ok && pending) {
            native_floor_=ordinal;packet_=static_cast<std::uint16_t>(e.packet_id);qos_=static_cast<std::uint8_t>(e.qos);
        } else clear();
        return r;
    }
private:
    // Every terminal close revokes this same-domain capture BEFORE invoking
    // the external close hook, which may be inert or synchronously reentrant.
    // Its execution is not native unsubscribe/STOP/drain/quiescence proof.
    // Keep the existing close() call sites and typed error results, including
    // the checked-discard path; no extra persistent member/queue/clock.
    template<class Close>
    [[nodiscard]] auto terminal_closer(Close& close_hook) noexcept {
        return [this,&close_hook]() noexcept {
            close_local();
            close_hook();
        };
    }
    // Check actual discard ownership, not only its success return. Every
    // successful discard must advance to exactly the issued receive ordinal
    // AND clear the previous command assembly. No second issuer/queue/clock.
    // This is a synchronous same-domain postcondition, not a cross-task lock
    // or a claim of native transport quiescence.
    template<class Fragments,class Close>
    [[nodiscard]] Status discard_checked(Fragments& fragments,std::uint64_t ordinal,
            Close& close) noexcept {
        const auto result=fragments.discard_through(ordinal);
        if (mode_!=Mode::native) return Status::conflict;
        if (fragments.closed()) {close_local();return Status::conflict;}
        if (result!=Status::ok) {close();return result;}
        if (fragments.receive_floor()!=ordinal || fragments.pending()) {
            close();return Status::conflict;
        }
        return Status::ok;
    }
    // Short synchronous ownership lease; this guards against accidental
    // nested callbacks from a scope/clock hook. Not a cross-task lock,
    // interrupt primitive or native transport in-flight drain certificate.
    struct CallbackExit {
        bool& active;
        explicit CallbackExit(bool& value) noexcept : active(value) {}
        ~CallbackExit() noexcept { active=false; }
        CallbackExit(const CallbackExit&)=delete;
        CallbackExit& operator=(const CallbackExit&)=delete;
    };
    [[nodiscard]] static bool birth_metadata(const NativeMqttData& e) noexcept {
        // EV104 accepts only the exact six-byte `online` hint. The existing
        // birth authority validates the payload contents and exact topic.
        return ((e.qos==0 && e.packet_id==0) ||
                (e.qos==1 && e.packet_id>0 && e.packet_id<=UINT16_MAX)) &&
            e.offset==0 && e.total==6 && e.data_len==6 &&
            e.topic_len>0 && e.topic_len<=96 &&
            static_cast<std::size_t>(e.topic_len)<=e.topic.size() &&
            static_cast<std::size_t>(e.data_len)<=e.data.size();
    }
    enum class Mode : std::uint8_t { unbound, legacy, native, retired };
    [[nodiscard]] static bool metadata(const NativeMqttData& e) noexcept {
        return ((e.qos==0 && e.packet_id==0) || (e.qos==1 && e.packet_id>0 && e.packet_id<=UINT16_MAX)) &&
            e.topic_len>=0 && e.topic_len<=96 && static_cast<std::size_t>(e.topic_len)<=e.topic.size() &&
            e.total>0 && e.offset>=0 && e.offset<=e.total && e.data_len>0 && e.data_len<=e.total-e.offset &&
            static_cast<std::size_t>(e.data_len)<=e.data.size();
    }
    void clear() noexcept {native_floor_=0;packet_=0;qos_=0;}
    Mode mode_{};
    bool callback_active_{};
    std::uint64_t native_floor_{}; // identity binding, not a second issuer
    std::uint16_t packet_{};
    std::uint8_t qos_{};
};

} // namespace luma::app
