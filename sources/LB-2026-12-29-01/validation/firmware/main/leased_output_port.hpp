#pragma once

#include "luma/platform/callback_fence.hpp"
#include "luma/platform/native_output_inbox.hpp"
#include "luma/platform/output_wire_driver.hpp"
#include "luma/resources/exclusive_lease.hpp"

namespace luma::app {

// Application-only composition. Backend and issuer outlive this port; owner
// task serializes all methods except deliver. Native backend owns physical
// reservation, continuous waveform, cutoff and actual proof observations.
template<class Issuer,class Backend>
class LeasedOutputPort final {
    using Status=contracts::Status;
    using Token=contracts::TxToken;
    using Handle=resources::ReservationHandle;
public:
    LeasedOutputPort(Issuer& issuer,Backend& backend,Handle lease,std::uint64_t epoch,std::uint32_t slot) noexcept
        : issuer_(issuer),backend_(backend),lease_(lease),epoch_(epoch),slot_(slot) {}
    LeasedOutputPort(const LeasedOutputPort&)=delete;
    LeasedOutputPort& operator=(const LeasedOutputPort&)=delete;
    [[nodiscard]] bool matches(const Issuer& issuer,std::uint64_t epoch) const noexcept {
        return &issuer_==&issuer && epoch_==epoch;
    }
    [[nodiscard]] std::uint64_t epoch() const noexcept { return epoch_; }
    [[nodiscard]] std::uint64_t lease_generation() const noexcept { return lease_.sequence; }
    [[nodiscard]] bool bound() const noexcept { return bound_; }
    // Sink/context must already exist. Registration failure is ambiguous;
    // retain binding and require detach/physical release proof anyway.
    [[nodiscard]] Status attach(std::uint32_t mask,resources::ResourceCredits minimum) noexcept {
        if (bound_) return Status::conflict;
        if (auto s=issuer_.bind(lease_,mask,minimum,epoch_);s!=Status::ok) return s;
        bound_=true;
        if (fence_.open()!=Status::ok) return Status::driver_fault;
        const auto s=issuer_.use(lease_,[this]() noexcept { return backend_.register_callbacks(epoch_); });
        attached_=s==Status::ok;
        if (!attached_) { fence_.close(); (void)issuer_.revoke(lease_); }
        return s;
    }
    template<class Publish>
    [[nodiscard]] Status deliver(platform::NativeOutputEvent e,Publish&& publish) noexcept {
        static_assert(noexcept(publish(e)));
        if (e.token.epoch!=epoch_ || e.token.slot!=slot_) return Status::conflict;
        return fence_.deliver([&]() noexcept { return e.token.sequence?publish(e):Status::invalid; });
    }
    [[nodiscard]] bool resources_ready() const noexcept {
        return bound_ && attached_ && fence_.healthy() && issuer_.usable(lease_) && backend_.resources_ready();
    }
    [[nodiscard]] std::uint64_t resource_generation() const noexcept { return resources_ready()?lease_.sequence:0; }
    [[nodiscard]] std::uint64_t now_us() const noexcept { return backend_.now_us(); }
    [[nodiscard]] std::uint64_t idle_low_us() const noexcept { return backend_.idle_low_us(); }
    [[nodiscard]] std::uint32_t resolution_hz() const noexcept { return backend_.resolution_hz(); }
    [[nodiscard]] Status start(Token t) noexcept {
        if (!bound_ || detach_requested_ || !matches(t) || t.sequence<=token_.sequence || !settled_) return Status::conflict;
        token_=t; settled_=false; final_=false; stopping_=false;
        return issuer_.use(lease_,[&]() noexcept {
            return resources_ready()?backend_.start(t):Status::resource_limit;
        });
    }
    [[nodiscard]] platform::ChunkHandoff push(Token t,std::span<const platform::WireSymbol> words,bool last) noexcept {
        if (t!=token_ || settled_ || stopping_ || final_ || words.empty()) return {Status::conflict,0};
        platform::ChunkHandoff result{Status::resource_limit,0};
        const auto s=issuer_.use(lease_,[&]() noexcept {
            if (!resources_ready()) return Status::resource_limit;
            result=backend_.push(t,words,last);
            return result.status;
        });
        if (s!=Status::ok) return {s,result.accepted};
        final_=last && result.accepted==words.size();
        return result;
    }
    // Even a vetoed attempt without backend.start must carry an exact token.
    [[nodiscard]] Status request_stop(Token t) noexcept {
        if (!bound_ || detach_requested_ || !matches(t) || t.sequence<token_.sequence || (t!=token_ && !settled_) || (t==token_ && stopping_))
            return Status::conflict;
        token_=t; settled_=false; stopping_=true;
        return backend_.request_stop(t);
    }
    [[nodiscard]] Status verify_completion(Token t) noexcept {
        if (t!=token_ || stopping_ || !final_) return Status::conflict;
        const auto s=issuer_.use(lease_,[&]() noexcept {
            return resources_ready()?backend_.verify_completion(t):Status::resource_limit;
        });
        if (s==Status::ok) settled_=true;
        return s;
    }
    [[nodiscard]] Status verify_stop(Token t) noexcept {
        if (!bound_ || t!=token_ || !stopping_) return Status::conflict;
        const auto s=backend_.verify_stop(t);
        if (s==Status::ok) { settled_=true; final_=false; }
        return s;
    }
    [[nodiscard]] Status request_detach(std::uint64_t epoch) noexcept {
        if (!bound_ || epoch!=epoch_ || !settled_ || detach_requested_) return Status::conflict;
        detach_requested_=true; fence_.close(); (void)issuer_.revoke(lease_);
        return backend_.request_detach(epoch);
    }
    [[nodiscard]] Status verify_detached(std::uint64_t epoch) noexcept {
        if (!bound_ || epoch!=epoch_ || !detach_requested_ || !settled_ || !fence_.drained()) return Status::busy;
        return backend_.verify_detached(epoch);
    }
    // Only after owner.close() and independent physical release/safe-state
    // proof. The external detach proof covers rejected invocations as well.
    [[nodiscard]] Status rollback_unbound() noexcept {
        if (bound_) return Status::conflict;
        return issuer_.rollback_unbound(lease_,[this]() noexcept {
            return backend_.verify_unbound(lease_,epoch_);
        });
    }
    [[nodiscard]] Status release() noexcept {
        if (!bound_) return Status::conflict;
        const auto s=issuer_.release(lease_,[this]() noexcept {
            if (verify_detached(epoch_)!=Status::ok) return Status::busy;
            return backend_.verify_released(epoch_);
        });
        if (s==Status::ok) bound_=false;
        return s;
    }
private:
    [[nodiscard]] bool matches(Token t) const noexcept { return t.epoch==epoch_ && t.slot==slot_ && t.sequence!=0; }
    Issuer& issuer_;
    Backend& backend_;
    const Handle lease_;
    const std::uint64_t epoch_;
    const std::uint32_t slot_;
    platform::CallbackFence fence_;
    Token token_{};
    bool bound_{},attached_{},settled_{true},final_{},stopping_{},detach_requested_{};
};

} // namespace luma::app
