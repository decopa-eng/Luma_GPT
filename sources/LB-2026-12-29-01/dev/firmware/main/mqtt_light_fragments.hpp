#pragma once

#include "mqtt_light_ingress.hpp"
#include <type_traits>

namespace luma::app {

struct LightFragmentReceipt {
    contracts::Status status;
    bool complete{}; // complete message passed to ingress; not applied or ACKed
};

// Single serialized owner, one owned assembly buffer. The trusted native
// adapter normalizes every fragment's exact topic/retain/total/offset and
// assigns a strictly increasing receive ordinal (NOT MQTT packet ID).
// No concurrent or reentrant calls. No native fragment or transport proof.
// One immutable session lease; no rebind, no automatic retry. Capacity is
// explicitly admitted by the caller; 4096 is a ceiling, not a target budget.
template<std::size_t Capacity,class Root,class Gate,class Preset>
class MqttLightFragments final {
    static_assert(Capacity>0 && Capacity<=4096);
    using Status=contracts::Status;
    using Role=network::TopicRole;
    static constexpr bool presets=!std::is_same_v<Preset,NoPresetFragmentRoute>;
public:
    MqttLightFragments(Root& root,Gate& gate,const network::MqttTopics& topics,CommandPeer peer,
            std::uint64_t epoch,std::uint64_t expires) noexcept
        requires (!presets)
        :ingress_(root,gate,topics,peer,epoch,expires),preset_{} {}
    MqttLightFragments(Root& root,Gate& gate,const network::MqttTopics& topics,CommandPeer peer,
            std::uint64_t epoch,std::uint64_t expires,Preset preset) noexcept
        requires presets
        :ingress_(root,gate,topics,peer,epoch,expires),preset_(preset) {}
    MqttLightFragments(Root&,Gate&,const network::MqttTopics&&,CommandPeer,std::uint64_t,std::uint64_t,Preset)=delete;
    MqttLightFragments(Root&,Gate&,const network::MqttTopics&&,CommandPeer,std::uint64_t,std::uint64_t)=delete;
    MqttLightFragments(const MqttLightFragments&)=delete;
    MqttLightFragments& operator=(const MqttLightFragments&)=delete;
    [[nodiscard]] bool pending() const noexcept {return total_!=0;}
    // Synchronous capture reads the same owner's ordinal and stamp.
    [[nodiscard]] std::uint64_t receive_floor() const noexcept {return ordinal_;}
    [[nodiscard]] std::optional<contracts::ControlStamp> observe_arrival() noexcept requires presets {
        const auto intent=ingress_.root_.intent();
        if (!intent || intent->stamp.epoch!=ingress_.epoch_) return {};
        return intent->stamp;
    }
    [[nodiscard]] std::optional<contracts::ControlStamp> pending_arrival() const noexcept requires presets {
        if (!pending()) return {};
        return stamp_;
    }
    [[nodiscard]] bool closed() const noexcept {return closed_;}
    void disconnect() noexcept {clear();closed_=true;}
    // Trusted receive high-water fence. Drop assembly without resetting the
    // session, ordinal history, or shared monotonic clock. No wire caller.
    [[nodiscard]] Status discard_through(std::uint64_t ordinal) noexcept {
        if (closed_ || ordinal<ordinal_) return Status::conflict;
        clear();ordinal_=ordinal;return Status::ok;
    }
    // Complete non-command birth on the same trusted receive ordinal stream.
    // Never interleave with, discard, or reinterpret a pending command.
    [[nodiscard]] Status birth_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,std::string_view payload) noexcept requires presets {
        if (session!=ingress_.peer_.session || !session) return Status::unauthorized;
        if (closed_ || !ordinal || ordinal<=ordinal_) return Status::conflict;
        if (pending()) return Status::busy;
        const auto exact=ingress_.topics_.topic(Role::birth);
        if (!exact.ok() || topic!=exact.get()->view()) return Status::unauthorized;
        if (payload!="online") return Status::invalid;
        if (!ingress_.gate_.ready(session)) return Status::unauthorized;
        if (auto s=birth_authority();s!=Status::ok) return s;
        ordinal_=ordinal;return Status::ok;
    }
    // Recheck the deferred birth scope without requiring the old snapshot to
    // remain fresh. The owner independently checks native session and refresh.
    [[nodiscard]] Status birth_authority() noexcept requires presets {
        if (closed_) return Status::conflict;
        sync_catalog_clock();
        auto status=ingress_.time();
        if (status==Status::ok) {
            const auto exact=ingress_.topics_.topic(Role::birth);
            if (!exact.ok() || !ingress_.gate_.permits_ingress(ingress_.peer_.session,Role::birth,exact.get()->view()))
                status=Status::unauthorized;
            else status=ingress_.time();
        }
        publish_clock_floor();
        if (status==Status::timeout || status==Status::conflict) disconnect();
        return status;
    }
    [[nodiscard]] Status service() noexcept {
        if (closed_) return Status::conflict;
        const auto status=service_live();
        publish_clock_floor();
        return status;
    }
private:
    [[nodiscard]] Status service_live() noexcept {
        sync_catalog_clock();
        if (!pending()) return ingress_.time();
        const auto topic=ingress_.topics_.topic(role_);
        if (!topic.ok()) return reject(topic.status()).status;
        auto observed=ingress_.fragment_stamp(ingress_.peer_.session,topic.get()->view(),false,role_);
        if (!observed.ok()) return reject(observed.status()).status;
        if (!same(*observed.get())) return reject(Status::conflict).status;
        return Status::ok;
    }
public:
    [[nodiscard]] LightFragmentReceipt push(std::uint64_t session,std::uint64_t ordinal,std::string_view topic,
            bool retained,std::size_t total,std::size_t offset,std::string_view bytes) noexcept requires (!presets) {
        return push_impl(session,ordinal,topic,retained,total,offset,bytes,{});
    }
    // Buffered delivery supplies the original first-fragment observation
    // on every fragment. It must not be reconstructed at dequeue time.
    [[nodiscard]] LightFragmentReceipt push_at_arrival(std::uint64_t session,std::uint64_t ordinal,std::string_view topic,
            bool retained,std::size_t total,std::size_t offset,std::string_view bytes,contracts::ControlStamp arrival) noexcept {
        return push_impl(session,ordinal,topic,retained,total,offset,bytes,arrival);
    }
    // ESP-MQTT-style continuation may omit the topic. Recover only from
    // this owner's already admitted role, never from a previous message or a
    // new ordinal. Explicit topics still undergo the original exact checks.
    // Native owner supplies captured session/ordinal/retain/arrival metadata.
    [[nodiscard]] LightFragmentReceipt push_native_at_arrival(std::uint64_t session,std::uint64_t ordinal,
            std::string_view topic,bool retained,std::size_t total,std::size_t offset,std::string_view bytes,
            contracts::ControlStamp arrival) noexcept requires presets {
        if (topic.empty() && offset && pending() && !closed_ &&
            session==ingress_.peer_.session && ordinal==ordinal_) {
            const auto exact=ingress_.topics_.topic(role_);
            if (!exact.ok()) return reject(exact.status());
            return push_at_arrival(session,ordinal,exact.get()->view(),retained,total,offset,bytes,arrival);
        }
        return push_at_arrival(session,ordinal,topic,retained,total,offset,bytes,arrival);
    }
private:
    [[nodiscard]] LightFragmentReceipt push_impl(std::uint64_t session,std::uint64_t ordinal,std::string_view topic,
            bool retained,std::size_t total,std::size_t offset,std::string_view bytes,
            std::optional<contracts::ControlStamp> arrival) noexcept {
        if (!session || session!=ingress_.peer_.session) return {Status::unauthorized};
        if (closed_ || !ordinal || ordinal<ordinal_) return {Status::conflict};
        if (ordinal>ordinal_) {
            ordinal_=ordinal;
            if (pending() || offset) return reject(Status::conflict);
        } else if (!pending()) return {Status::conflict};
        const auto receipt=push_live(session,topic,retained,total,offset,bytes,arrival);
        publish_clock_floor();
        return receipt;
    }
    [[nodiscard]] LightFragmentReceipt push_live(std::uint64_t session,std::string_view topic,
            bool retained,std::size_t total,std::size_t offset,std::string_view bytes,
            std::optional<contracts::ControlStamp> arrival) noexcept {
        sync_catalog_clock();
        if (!total || total>Capacity || offset>total || bytes.empty() || bytes.size()>total-offset)
            return reject(Status::invalid);
        if (pending() && (total!=total_ || offset!=used_)) return reject(Status::conflict);
        Role role=Role::light_set;
        if constexpr (presets) {
            const auto exact=ingress_.topics_.topic(Role::preset_set);
            if (exact.ok() && topic==exact.get()->view()) role=Role::preset_set;
        }
        auto observed=ingress_.fragment_stamp(session,topic,retained,role);
        if (!observed.ok()) return reject(observed.status());
        if (arrival && contracts::check_expectation(*observed.get(),{arrival->epoch,arrival->off_fence,arrival->revision})!=Status::ok)
            return reject(Status::conflict);
        if constexpr (presets) {
            if (role==Role::preset_set && total>17) return reject(Status::invalid);
            if (pending() && role!=role_) return reject(Status::conflict);
        }
        if (!pending()) {stamp_=*observed.get();total_=static_cast<std::uint16_t>(total);role_=role;}
        else if (!same(*observed.get())) return reject(Status::conflict);
        for (char c:bytes) buffer_[used_++]=c;
        if (used_!=total_) return {Status::ok,false};
        // Keep the captured first-fragment stamp through the final authority
        // and time checks inside the existing complete-message ingress.
        Status status;
        if constexpr (presets) {
            if (role_==Role::preset_set) {
                preset_.advance_clock_floor(ingress_.last_);
                const auto authorize=[&]() noexcept {
                    sync_catalog_clock();
                    auto live=ingress_.fragment_stamp(session,topic,retained,role_);
                    if (!live.ok()) return live.status();
                    if (!same(*live.get())) return Status::conflict;
                    preset_.advance_clock_floor(ingress_.last_);
                    return Status::ok;
                };
                status=preset_.select(ingress_.root_,ingress_.peer_,ingress_.epoch_,ingress_.expires_,
                    {buffer_.data(),used_},stamp_,authorize);
                sync_catalog_clock();
            } else status=ingress_.submit_impl(session,topic,{buffer_.data(),used_},retained,stamp_);
        } else status=ingress_.submit_impl(session,topic,{buffer_.data(),used_},retained,stamp_);
        clear();return {status,true};
    }
    // Publish only the actually observed high-water, without sampling again.
    // Do this after each live operation, including failure and idle service.
    // The catalog retains its own sticky clock fault; no network status is
    // imposed on local commands. The pre-select floor transfer is still needed
    // before cold callbacks can observe an older clock.
    void publish_clock_floor() noexcept {
        if constexpr (presets) preset_.advance_clock_floor(ingress_.last_);
    }
    // Catalog may observe rollback before the final transport callback.
    // Carry that sticky fault/high-water into the shared transport clock.
    void sync_catalog_clock() noexcept {
        if constexpr (presets) {
            if (preset_.clock_faulted()) ingress_.clock_fault_=true;
            const auto observed=preset_.clock_high_water();
            if (observed>ingress_.last_) ingress_.last_=observed;
        }
    }
    [[nodiscard]] bool same(contracts::ControlStamp stamp) const noexcept {
        return contracts::check_expectation(stamp,{stamp_.epoch,stamp_.off_fence,stamp_.revision})==Status::ok;
    }
    void clear() noexcept {total_=used_=0;stamp_={};}
    [[nodiscard]] LightFragmentReceipt reject(Status s) noexcept {clear();return {s,false};}
    MqttLightIngress<Root,Gate> ingress_;
    [[no_unique_address]] const Preset preset_;
    std::array<char,Capacity> buffer_{};
    contracts::ControlStamp stamp_{};
    std::uint64_t ordinal_{};
    std::uint16_t total_{},used_{};
    bool closed_{};
    Role role_{Role::light_set};
};

} // namespace luma::app
