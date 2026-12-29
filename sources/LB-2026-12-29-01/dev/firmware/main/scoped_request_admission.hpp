#pragma once

#include "owner_command_admission.hpp"

namespace luma::app {

// Receipt concerns admission only: ok is NOT applied/durable/TX/optical.
// A retry of a recorded request returns the original admission status.
struct AdmissionReceipt {
    contracts::Status status;
    bool duplicate{}, recorded{};
};

// Adapter-facing composition owns the FIFO; all remote commands use submit.
// REST/WS IDs are bounded internal uint64 values, scoped to authenticated
// principal/session/runtime. Session namespace must be common to REST/WS.
// Deadline must be immutable for retries and set by trusted admission clock.
// Standard MQTT/HA have no request ID. No arbitrary replay/Exactly-once claim.
template<std::size_t Queue,std::size_t Normal,std::size_t Safety,class Owner,class Auth,class Commit,class Mute>
requires (Queue>0 && Normal>0 && Safety>0)
class ScopedRequestAdmission final {
    using Status=contracts::Status;
    struct Record { StoredOwnerCommand command{}; std::uint64_t id{}; Status result{Status::invalid}; };
public:
    ScopedRequestAdmission(Owner& owner,Auth& auth,Commit& commit,Mute& mute,std::uint64_t origin,
                           std::uint64_t max_ttl) noexcept
        : owner_(owner),auth_(auth),gateway_(owner,auth,commit,mute,origin,max_ttl),last_(origin),max_ttl_(max_ttl) {}
    ScopedRequestAdmission(const ScopedRequestAdmission&)=delete;
    ScopedRequestAdmission& operator=(const ScopedRequestAdmission&)=delete;
    [[nodiscard]] std::size_t size() const noexcept {return gateway_.size();}
    [[nodiscard]] AdmissionReceipt submit(OwnerCommand c,std::uint64_t id,std::uint64_t now) noexcept {
        static_assert(noexcept(auth_.permits(c)));
        const auto t=c.peer.transport;
        const bool native=t==ControlTransport::rest || t==ControlTransport::websocket;
        if ((!native && t!=ControlTransport::mqtt && t!=ControlTransport::home_assistant) ||
            !c.peer.principal || !c.peer.session || !auth_.permits(c)) return {Status::unauthorized};
        if (c.operation==CommandOperation::mic_enable) return {Status::unauthorized};
        if (!valid_preset_reference(c)) return {Status::invalid};
        if (!permits_preset_reference<Commit>(auth_,c)) return {Status::unauthorized};
        if (!clock(now)) return {Status::conflict};
        if (!c.epoch || c.epoch!=owner_.snapshot().stamp.epoch) return {Status::conflict};
        if (!max_ttl_ || now>=c.expires_us || c.expires_us-now>max_ttl_) return {Status::timeout};
        if (native!=static_cast<bool>(id)) return {Status::invalid};
        if (!native) return {gateway_.submit(c,now)};
        const bool mute=c.operation==CommandOperation::mic_mute;
        if (mute) {
            if (c.patch.power || c.patch.brightness || c.patch.color || c.patch.effect) return {Status::invalid};
        } else {
            if ((c.operation!=CommandOperation::light && c.operation!=CommandOperation::preset_manual) || !c.revision) return {Status::invalid};
            if (c.operation!=CommandOperation::preset_manual)
                if (auto s=owner_.validate_patch(c.patch);s!=Status::ok) return {s};
        }
        const bool safe=mute || c.patch.power==contracts::PowerIntent::off || c.patch.brightness==0;
        // Search BOTH lanes so changed payload cannot evade dedup by changing
        // an ON into OFF (or vice versa) under the same still-live request ID.
        if (const auto* hit=find(normal_,c,id,now)) return replay(*hit,c);
        if (const auto* hit=find(safety_,c,id,now)) return replay(*hit,c);
        if (!safe && now<untracked_until_) return {Status::busy};
        auto* slot=safe?free_slot(safety_,now):free_slot(normal_,now);
        if (!slot && !safe) return {Status::busy};
        const auto result=gateway_.submit(c,now);
        if (!slot) {
            // Never block an authorized OFF/mute on dedup saturation. The
            // receipt explicitly says unrecorded. Unknown native normal IDs
            // are held until all possible unrecorded safety IDs expire.
            if (c.expires_us>untracked_until_) untracked_until_=c.expires_us;
            return {result};
        }
        if (result==Status::ok || safe) {
            *slot={StoredOwnerCommand(c),id,result};return {result,false,true};
        }
        return {result}; // rejected normal admission may be retried
    }
    [[nodiscard]] Status dispatch(std::uint64_t now) noexcept {
        if (!clock(now)) return Status::conflict;
        return gateway_.dispatch(now);
    }
    [[nodiscard]] Status mute_local() noexcept {return gateway_.mute_local();}
    void close_normal_admission() noexcept {gateway_.close_normal_admission();}
private:
    template<std::size_t N>
    [[nodiscard]] static const Record* find(const std::array<Record,N>& a,const OwnerCommand& c,
                                            std::uint64_t id,std::uint64_t now) noexcept {
        for (const auto& r:a) if (r.id==id && now<r.command.expires_us && r.command.epoch==c.epoch &&
            r.command.peer.principal==c.peer.principal && r.command.peer.session==c.peer.session) return &r;
        return nullptr;
    }
    template<std::size_t N>
    [[nodiscard]] static Record* free_slot(std::array<Record,N>& a,std::uint64_t now) noexcept {
        for (auto& r:a) if (!r.id || now>=r.command.expires_us) return &r;
        return nullptr;
    }
    [[nodiscard]] static AdmissionReceipt replay(const Record& r,const OwnerCommand& c) noexcept {
        const auto old=r.command.expand();
        if (old.preset!=c.preset) return {Status::conflict};
        if (old.operation!=c.operation || old.expires_us!=c.expires_us || old.revision!=c.revision ||
            old.patch.power!=c.patch.power || old.patch.brightness!=c.patch.brightness || old.patch.color!=c.patch.color || old.patch.effect!=c.patch.effect)
            return {Status::conflict};
        return {r.result,true,true};
    }
    [[nodiscard]] bool clock(std::uint64_t now) noexcept {
        if (clock_fault_ || now<last_) {clock_fault_=true;gateway_.close_normal_admission();return false;}
        last_=now;return true;
    }
    Owner& owner_;Auth& auth_;
    OwnerCommandAdmission<Queue,Owner,Auth,Commit,Mute> gateway_;
    std::array<Record,Normal> normal_{};
    std::array<Record,Safety> safety_{};
    std::uint64_t last_;
    const std::uint64_t max_ttl_;
    std::uint64_t untracked_until_{};
    bool clock_fault_{};
};

} // namespace luma::app
