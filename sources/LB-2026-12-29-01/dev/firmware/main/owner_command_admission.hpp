#pragma once

#include "luma/contracts/control_stamp.hpp"
#include "luma/contracts/compact_light_patch.hpp"
#include "luma/contracts/preset_reference.hpp"
#include <array>
#include <limits>

namespace luma::app {

// Identity comes from the trusted adapter, not JSON/MQTT fields. The verifier
// must check transport identity, live session/ACL/expiry and exact operation.
enum class ControlTransport : std::uint8_t { rest, websocket, mqtt, home_assistant };
enum class CommandOperation : std::uint8_t { light, mic_enable, mic_mute, preset_manual };
struct CommandPeer {
    ControlTransport transport;
    std::uint64_t principal{}, session{};
};
using contracts::PresetReference;
struct OwnerCommand {
    CommandPeer peer;
    CommandOperation operation;
    std::uint64_t epoch{}, expires_us{};
    std::optional<std::uint64_t> revision;
    contracts::LightPatch patch;
    PresetReference preset{};
};

[[nodiscard]] constexpr bool valid_preset_reference(const OwnerCommand& c) noexcept {
    if (c.operation==CommandOperation::preset_manual)
        return c.preset.generation && c.preset.catalog_epoch && !c.preset.id &&
            !(c.patch.power || c.patch.brightness || c.patch.color || c.patch.effect);
    if (c.preset.empty()) return true;
    return c.preset.catalog_epoch && c.preset.generation && c.preset.id &&
        c.preset.id!=std::numeric_limits<std::uint32_t>::max() && c.operation==CommandOperation::light &&
        !c.patch.power && c.patch.brightness && *c.patch.brightness!=0 && c.patch.color && c.patch.effect;
}

// Tagged commands are disabled unless the live authority explicitly supports
// selection provenance and the commit implementation opts in. This is an
// in-memory policy check: no storage/IO. Do not opt in until scene publication
// and commit-time revalidation support the tag.
template<class Commit,class Auth>
[[nodiscard]] bool permits_preset_reference(Auth& auth,const OwnerCommand& c) noexcept {
    if (c.preset.empty()) return c.operation!=CommandOperation::preset_manual;
    if (c.operation==CommandOperation::preset_manual) {
        if constexpr (requires { Commit::supports_manual_reference; }) {
            if constexpr (!Commit::supports_manual_reference) return false;
        } else return false;
    }
    if constexpr (requires { Commit::supports_preset_reference; auth.permits_preset(c); }) {
        static_assert(noexcept(auth.permits_preset(c)));
        if constexpr (Commit::supports_preset_reference) return auth.permits_preset(c);
    }
    return false;
}

// Independently owned queue/replay/pending value; held in private slots.
// Expand before authorization or equality; never compare object bytes.
struct StoredOwnerCommand {
    // Group the preset ID and small command fields with peer identity. This
    // uses ordinary aligned typed fields, not packed structs or object padding.
    struct StoredPeer {
        std::uint64_t principal{},session{};
        std::uint32_t preset_id{};
        ControlTransport transport{};
        CommandOperation operation{};
        bool has_revision{};
        constexpr StoredPeer() noexcept = default;
        explicit constexpr StoredPeer(const OwnerCommand& c) noexcept
            : principal(c.peer.principal),session(c.peer.session),preset_id(c.preset.id),
              transport(c.peer.transport),operation(c.operation),has_revision(c.revision.has_value()) {}
    } peer{};
    std::uint64_t epoch{},expires_us{},revision_value{},catalog_epoch{},catalog_generation{};
    contracts::CompactLightPatch patch{};
    constexpr StoredOwnerCommand() noexcept = default;
    explicit constexpr StoredOwnerCommand(const OwnerCommand& c) noexcept
        : peer(c),epoch(c.epoch),expires_us(c.expires_us),revision_value(c.revision.value_or(0)),
          catalog_epoch(c.preset.catalog_epoch),catalog_generation(c.preset.generation),patch(c.patch) {}
    [[nodiscard]] constexpr OwnerCommand expand() const noexcept {
        return {{peer.transport,peer.principal,peer.session},peer.operation,epoch,expires_us,
            peer.has_revision?std::optional<std::uint64_t>{revision_value}:std::nullopt,patch.expand(),
            {catalog_epoch,catalog_generation,peer.preset_id}};
    }
};

// Owner-only common manual command boundary. No network callbacks enter this
// object directly; trusted adapters serialize validated values to the owner.
// Commit must perform resource reserve/revalidation/atomic logical mutation or
// leave old state intact. Mute and OFF are separate bounded safety lanes.
// No request-ID dedup or arbitrary standard MQTT/HA replay guarantee yet.
template<std::size_t Capacity,class Owner,class Auth,class Commit,class Mute>
requires (Capacity>0)
class OwnerCommandAdmission final {
    using Status=contracts::Status;
    struct Entry { OwnerCommand command; contracts::CommandExpectation expected; };
    struct StoredEntry {StoredOwnerCommand command; std::uint64_t off_fence;};
public:
    OwnerCommandAdmission(Owner& owner,Auth& auth,Commit& commit,Mute& mute,std::uint64_t origin,
                          std::uint64_t max_ttl,std::uint64_t sequence=0) noexcept
        : owner_(owner),auth_(auth),commit_(commit),mute_(mute),last_(origin),max_ttl_(max_ttl),sequence_(sequence) {}
    OwnerCommandAdmission(const OwnerCommandAdmission&)=delete;
    OwnerCommandAdmission& operator=(const OwnerCommandAdmission&)=delete;
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] Status submit(OwnerCommand c,std::uint64_t now) noexcept {
        static_assert(noexcept(auth_.permits(c)));
        if (!known(c.peer) || !auth_.permits(c)) return Status::unauthorized;
        if (c.operation==CommandOperation::mic_enable) return Status::unauthorized;
        if (!valid_preset_reference(c)) return Status::invalid;
        if (!permits_preset_reference<Commit>(auth_,c)) return Status::unauthorized;
        const auto live=owner_.snapshot();
        if (!c.epoch || c.epoch!=live.stamp.epoch) return Status::conflict;
        if (!clock(now)) return Status::conflict;
        if (!max_ttl_ || c.expires_us<=now || c.expires_us-now>max_ttl_) return Status::timeout;
        if (c.operation==CommandOperation::mic_mute) {
            if (c.patch.power || c.patch.brightness || c.patch.color || c.patch.effect) return Status::invalid;
            return mute_local();
        }
        if (c.operation!=CommandOperation::light && c.operation!=CommandOperation::preset_manual) return Status::invalid;
        if (c.operation!=CommandOperation::preset_manual)
            if (auto s=owner_.validate_patch(c.patch);s!=Status::ok) return s;
        if (native(c.peer) && !c.revision) return Status::invalid;
        const contracts::CommandExpectation e{c.epoch,live.stamp.off_fence,c.revision};
        if (auto s=contracts::check_expectation(live.stamp,e);s!=Status::ok) return s;
        // OFF (including zero brightness) is a fixed-size intent mutation,
        // not queued or dependent on new scene credits. Physical cutoff is separate.
        const bool off=c.patch.power==contracts::PowerIntent::off || c.patch.brightness==0;
        if (off) return owner_.apply(c.patch,e);
        if (sealed_) return Status::conflict;
        if (live.protection_latched || live.terminal_fault) return Status::conflict;
        if (size_==Capacity) return Status::busy;
        if (sequence_==std::numeric_limits<std::uint64_t>::max()) { seal();return Status::resource_limit; }
        entries_[tail_]={StoredOwnerCommand(c),e.off_fence}; ++sequence_; tail_=advance(tail_); ++size_;
        return Status::ok;
    }
    // One entry per pump, removed even on failure; never replay it automatically.
    [[nodiscard]] Status dispatch(std::uint64_t now) noexcept {
        if constexpr (!requires { commit_.apply(owner_,OwnerCommand{},contracts::CommandExpectation{},now); })
            static_assert(noexcept(commit_.apply(owner_,OwnerCommand{},contracts::CommandExpectation{})));
        if (!clock(now) || sealed_) return Status::conflict;
        if (!size_) return Status::busy;
        const auto command=entries_[head_].command.expand();
        const Entry entry{command,{command.epoch,entries_[head_].off_fence,command.revision}}; entries_[head_]={}; head_=advance(head_); --size_;
        if (!auth_.permits(entry.command)) return Status::unauthorized;
        if (!permits_preset_reference<Commit>(auth_,entry.command)) return Status::unauthorized;
        if (now>=entry.command.expires_us) return Status::timeout;
        const auto live=owner_.snapshot();
        if (live.protection_latched || live.terminal_fault) return Status::conflict;
        if (auto s=contracts::check_expectation(live.stamp,entry.expected);s!=Status::ok) return s;
        if constexpr (requires { commit_.apply(owner_,entry.command,entry.expected,now); }) {
            static_assert(noexcept(commit_.apply(owner_,entry.command,entry.expected,now)));
            return commit_.apply(owner_,entry.command,entry.expected,now);
        } else {
            return commit_.apply(owner_,entry.command,entry.expected);
        }
    }
    // Trusted owner closes normal admission permanently for this lifetime.
    void close_normal_admission() noexcept { seal(); }
    // Trusted local mute is valid even if the renderer, queue or clock fails.
    [[nodiscard]] Status mute_local() noexcept {
        static_assert(noexcept(mute_.mute()));
        return mute_.mute();
    }
private:
    [[nodiscard]] static bool known(CommandPeer p) noexcept {
        return p.principal && p.session && (p.transport==ControlTransport::rest || p.transport==ControlTransport::websocket ||
            p.transport==ControlTransport::mqtt || p.transport==ControlTransport::home_assistant);
    }
    [[nodiscard]] static bool native(CommandPeer p) noexcept {
        return p.transport==ControlTransport::rest || p.transport==ControlTransport::websocket;
    }
    [[nodiscard]] static constexpr std::size_t advance(std::size_t i) noexcept { return i==Capacity-1?0:i+1; }
    [[nodiscard]] bool clock(std::uint64_t now) noexcept {
        if (now<last_) { seal();return false; }
        last_=now;return true;
    }
    void seal() noexcept {
        sealed_=true;
        for (auto& entry:entries_) entry={};
        head_=tail_=size_=0;
    }
    Owner& owner_; Auth& auth_; Commit& commit_; Mute& mute_;
    std::uint64_t last_;
    const std::uint64_t max_ttl_;
    std::uint64_t sequence_;
    std::array<StoredEntry,Capacity> entries_{};
    std::size_t head_{},tail_{},size_{};
    bool sealed_{};
};

} // namespace luma::app
