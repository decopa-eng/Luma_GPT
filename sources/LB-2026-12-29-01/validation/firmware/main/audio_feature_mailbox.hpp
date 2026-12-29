#pragma once

#include "luma/contracts/audio_block.hpp"
#include "luma/contracts/result.hpp"
#include <atomic>

namespace luma::app {

// Nonblocking value mailbox: a single CAS per read/write, no spin. Contention
// drops a publication, not a PCM hop. Reader sees one consistent value.
// Caller fences all readers before destruction; close prevents new access.
class AudioFeatureMailbox final {
    using Status=contracts::Status;
    using Features=contracts::AudioWindowFeatures;
    using R=contracts::Result<Features>;
    static constexpr std::uint32_t busy=1,closed=2;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    AudioFeatureMailbox() noexcept = default;
    AudioFeatureMailbox(const AudioFeatureMailbox&)=delete;
    AudioFeatureMailbox& operator=(const AudioFeatureMailbox&)=delete;
    [[nodiscard]] Status publish(Features value) noexcept {
        std::uint32_t expected=0;
        if (!state_.compare_exchange_strong(expected,busy,std::memory_order_acq_rel)) return Status::busy;
        value_=value;
        state_.fetch_and(~busy,std::memory_order_release);
        return Status::ok;
    }
    [[nodiscard]] R read() noexcept {
        std::uint32_t expected=0;
        if (!state_.compare_exchange_strong(expected,busy,std::memory_order_acq_rel)) return R::failure(Status::busy);
        const auto value=value_;
        const auto old=state_.fetch_and(~busy,std::memory_order_acq_rel);
        if ((old&closed) || !value.stamp.epoch) return R::failure(Status::conflict);
        return R::success(Features{value});
    }
    void close() noexcept { state_.fetch_or(closed,std::memory_order_acq_rel); }
    [[nodiscard]] Status clear() noexcept {
        auto expected=closed;
        if (!state_.compare_exchange_strong(expected,closed|busy,std::memory_order_acq_rel)) return Status::busy;
        value_={}; state_.store(closed,std::memory_order_release); return Status::ok;
    }
private:
    std::atomic<std::uint32_t> state_{0};
    Features value_{};
};

} // namespace luma::app
