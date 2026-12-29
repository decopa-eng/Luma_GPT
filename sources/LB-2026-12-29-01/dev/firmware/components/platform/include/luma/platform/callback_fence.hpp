#pragma once

#include "luma/contracts/result.hpp"
#include <atomic>

namespace luma::platform {

// One-shot callback admission fence. One producer at a time; overlap is a
// sticky fault, not a spin or lock. Context must remain alive until external
// unregister AND all invocations (including rejected ones) have returned.
class CallbackFence final {
    using Status=contracts::Status;
    static constexpr std::uint32_t running=1, closed=2, dormant=4, fault=8;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    CallbackFence() noexcept = default;
    CallbackFence(const CallbackFence&)=delete;
    CallbackFence& operator=(const CallbackFence&)=delete;
    [[nodiscard]] Status open() noexcept {
        auto expected=dormant;
        return state_.compare_exchange_strong(expected,0,std::memory_order_acq_rel)?Status::ok:Status::conflict;
    }
    template<class Publish>
    [[nodiscard]] Status deliver(Publish&& publish) noexcept {
        static_assert(noexcept(publish()));
        std::uint32_t expected=0;
        if (!state_.compare_exchange_strong(expected,running,std::memory_order_acq_rel)) {
            if (expected==running) { state_.fetch_or(fault,std::memory_order_acq_rel); return Status::driver_fault; }
            return Status::conflict;
        }
        const auto s=publish();
        if (s!=Status::ok) state_.fetch_or(fault,std::memory_order_acq_rel);
        state_.fetch_and(~running,std::memory_order_acq_rel);
        return s;
    }
    void close() noexcept { state_.fetch_or(closed,std::memory_order_acq_rel); }
    [[nodiscard]] bool drained() const noexcept { return (state_.load(std::memory_order_acquire)&(closed|running))==closed; }
    [[nodiscard]] bool healthy() const noexcept { return (state_.load(std::memory_order_acquire)&(closed|dormant|fault))==0; }
private:
    std::atomic<std::uint32_t> state_{dormant};
};

} // namespace luma::platform
