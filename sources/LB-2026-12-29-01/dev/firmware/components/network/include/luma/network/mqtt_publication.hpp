#pragma once

#include "luma/contracts/result.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace luma::network {

// Logical topic roles only. The native port must bind them to its own exact
// device/prefix ACL. No command topic or diagnostics lane is exposed here.
enum class PublicationKind : std::uint8_t {
    light_config, preset_config, light_state, preset_state,
    light_cleanup, preset_cleanup, offline, online
};
struct PublicationVersion {
    std::uint64_t runtime_epoch{}, revision{}, catalog_epoch{}, generation{}, fence{};
    std::uint32_t selected{};
    bool operator==(const PublicationVersion&) const noexcept = default;
};
struct PublicationTicket {
    std::uint64_t session{}, sequence{};
    bool operator==(const PublicationTicket&) const noexcept = default;
};
struct PublicationView {
    PublicationTicket ticket;
    PublicationKind kind;
    PublicationVersion version;
    std::uint64_t expires_us;
    std::string_view payload;
    static constexpr bool retain=true;
    static constexpr unsigned qos=1;
};

// Cold, serialized network-owner lane. One admitted payload and one in-flight
// QoS1 message, never two copies in this owner. No native socket/TLS proof.
// Port must copy the view synchronously (never borrow it asynchronously),
// return its exact nonzero packet ID, and not reenter. It must bind native
// callbacks to the original ticket, not manufacture tickets from packet IDs.
// A failed/ambiguous submission or freshness failure fences the entire lane;
// adapter must close the old native session and discard native retransmits
// before beginning a newer verified clean session. This is not availability.
// Validator must recheck live ACL/session, exact authoritative snapshot and
// payload at send and ACK, on the same serialized owner boundary. It must
// not reenter. Neither an ACK nor a version alone establishes freshness.
template<std::size_t MaxPayload>
requires (MaxPayload>0 && MaxPayload<=4096)
class MqttPublication final {
    using Status=contracts::Status;
    enum class Phase : std::uint8_t { idle, staged, sent };
public:
    explicit MqttPublication(std::uint64_t max_ttl) noexcept : max_ttl_(max_ttl) {}
    MqttPublication(const MqttPublication&)=delete;
    MqttPublication& operator=(const MqttPublication&)=delete;
    [[nodiscard]] bool active() const noexcept {return active_;}
    [[nodiscard]] bool pending() const noexcept {return phase_!=Phase::idle;}
    // Read-only preflight: unmatched events cannot consume receive floors or
    // alter the bound coherent observation in the typed repair owner.
    [[nodiscard]] bool matches_ack(PublicationTicket ticket,std::uint16_t packet) const noexcept {
        return active_ && phase_==Phase::sent && ticket==view().ticket && packet==packet_;
    }
    [[nodiscard]] std::uint64_t publication_deadline() const noexcept {return expires_;}
    [[nodiscard]] bool matches_deadline(std::uint64_t session_deadline,std::uint64_t message_deadline) const noexcept {
        return message_deadline==session_deadline && message_deadline==expires_;
    }
    [[nodiscard]] Status begin(std::uint64_t session,std::uint64_t now) noexcept {
        if (!clock(now)) return Status::conflict;
        if (active_) return Status::busy;
        if (!session || session<=session_ || !max_ttl_) return Status::invalid;
        session_=session;sequence_=0;active_=true;return Status::ok;
    }
    void disconnect() noexcept {active_=false;clear();}
    [[nodiscard]] Status stage(std::uint64_t session,PublicationKind kind,PublicationVersion version,
                               std::string_view payload,std::uint64_t expires,std::uint64_t now) noexcept {
        if (!active_ || session!=session_) return Status::conflict;
        if (!clock(now)) return Status::conflict;
        if (pending()) return Status::busy;
        if (now>=expires || expires-now>max_ttl_) return Status::timeout;
        if (!valid(kind,payload)) return Status::invalid;
        if (payload.size()>MaxPayload) return Status::resource_limit;
        if (sequence_==UINT64_MAX) {disconnect();return Status::resource_limit;}
        ++sequence_;kind_=kind;version_=version;expires_=expires;size_=payload.size();
        for (std::size_t i=0;i<size_;++i) bytes_[i]=payload[i];
        phase_=Phase::staged;return Status::ok;
    }
    // Native publish has not been called for staged bytes. Never erase a
    // submitted ticket or rewind the sequence/clock.
    [[nodiscard]] Status discard_unsent(std::uint64_t session,std::uint64_t now) noexcept {
        if (!active_ || session!=session_ || phase_==Phase::sent) return Status::conflict;
        if (auto s=service(session,now);s!=Status::ok) return s;
        clear();return Status::ok;
    }
    template<class Validate,class Port>
    [[nodiscard]] Status send(std::uint64_t session,std::uint64_t now,Validate& validate,Port& port) noexcept {
        static_assert(noexcept(validate(view())) && noexcept(port.publish(view())));
        if (!active_ || session!=session_) return Status::conflict;
        if (!clock(now)) return Status::conflict;
        if (phase_!=Phase::staged) return Status::busy;
        if (now>=expires_) return fail(Status::timeout);
        if (auto s=validate(view());s!=Status::ok) return fail(s);
        auto id=port.publish(view());
        if (!id.ok()) return fail(id.status());
        if (!*id.get()) return fail(Status::driver_fault);
        packet_=*id.get();phase_=Phase::sent;return Status::ok;
    }
    template<class Validate>
    [[nodiscard]] Status ack(PublicationTicket ticket,std::uint16_t packet,std::uint64_t now,Validate& validate) noexcept {
        static_assert(noexcept(validate(view())));
        if (!active_ || phase_!=Phase::sent || ticket!=view().ticket || packet!=packet_) return Status::conflict;
        if (!clock(now)) return Status::conflict;
        if (now>=expires_) return fail(Status::timeout);
        if (auto s=validate(view());s!=Status::ok) return fail(s);
        clear();return Status::ok;
    }
    [[nodiscard]] Status service(std::uint64_t session,std::uint64_t now) noexcept {
        if (!active_ || session!=session_) return Status::conflict;
        if (!clock(now)) return Status::conflict;
        if (pending() && now>=expires_) return fail(Status::timeout);
        return Status::ok;
    }
private:
    [[nodiscard]] static bool valid(PublicationKind kind,std::string_view payload) noexcept {
        switch(kind) {
        case PublicationKind::light_config: case PublicationKind::preset_config:
        case PublicationKind::light_state: case PublicationKind::preset_state: return !payload.empty();
        case PublicationKind::light_cleanup: case PublicationKind::preset_cleanup: return payload.empty();
        case PublicationKind::offline: return payload=="offline";
        case PublicationKind::online: return payload=="online";
        }
        return false;
    }
    [[nodiscard]] PublicationView view() const noexcept {
        return {{session_,sequence_},kind_,version_,expires_,{bytes_.data(),size_}};
    }
    void clear() noexcept {phase_=Phase::idle;size_=0;packet_=0;expires_=0;version_={};}
    [[nodiscard]] Status fail(Status s) noexcept {disconnect();return s;}
    [[nodiscard]] bool clock(std::uint64_t now) noexcept {
        if (clock_fault_ || now<last_) {clock_fault_=true;disconnect();return false;}
        last_=now;return true;
    }
    std::array<char,MaxPayload> bytes_{};
    PublicationVersion version_{};
    const std::uint64_t max_ttl_;
    std::uint64_t session_{},sequence_{},last_{},expires_{};
    std::size_t size_{};
    std::uint16_t packet_{};
    PublicationKind kind_{};
    Phase phase_{};
    bool active_{},clock_fault_{};
};

} // namespace luma::network
