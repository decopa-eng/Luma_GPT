#pragma once

#include "luma/contracts/tx_lease.hpp"
#include <array>
#include <atomic>
#include <cstdint>

namespace luma::platform {

enum class NativeEventKind : std::uint8_t { refill, completion, fault, stop_notice };
struct NativeOutputEvent {
    contracts::TxToken token;
    NativeEventKind kind;
    std::uint16_t capacity{};
};

// One serialized producer and one owner consumer. Values only, no callbacks,
// allocation, waits or retained pointers. A notice is NOT hardware proof.
// Overflow/malformed publication permanently poisons the inbox. Owner must
// veto output, quarantine active TX and arrange independent protection;
// do not recreate/destroy until producer and native resources are quiescent.
// No ISR/cache-off qualification follows from host lock-free atomics.
template<std::uint32_t Capacity, std::uint16_t MaxChunk>
requires (Capacity > 0 && Capacity <= 64 && MaxChunk > 0 && MaxChunk <= 64)
class NativeOutputInbox final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    NativeOutputInbox() noexcept = default;
    NativeOutputInbox(const NativeOutputInbox&) = delete;
    NativeOutputInbox& operator=(const NativeOutputInbox&) = delete;
    [[nodiscard]] bool lost() const noexcept { return lost_.load(std::memory_order_acquire)!=0; }
    // Producer only. Release publishes all fields, including 64-bit tokens;
    // consumer does not access a slot until acquiring the write index.
    [[nodiscard]] Status publish(NativeOutputEvent event) noexcept {
        if (lost()) return Status::resource_limit;
        if (!valid(event)) { poison(); return Status::invalid; }
        const auto w=write_.load(std::memory_order_relaxed);
        const auto next=advance(w);
        if (next==read_.load(std::memory_order_acquire)) { poison(); return Status::resource_limit; }
        slots_[w]=event;
        write_.store(next,std::memory_order_release);
        return Status::ok;
    }
    // Owner only. At most one dequeue; a stale event is consumed and returns
    // conflict, never routed to a new transaction. Loss is checked twice.
    // Caller still checks loss before subsequent actions and independently
    // verifies native completion/stop; a later fault cannot undo an action.
    [[nodiscard]] contracts::Result<NativeOutputEvent> take_for(Token active) noexcept {
        using R=contracts::Result<NativeOutputEvent>;
        if (lost()) return R::failure(Status::resource_limit);
        if (!active.epoch || !active.sequence) return R::failure(Status::invalid);
        const auto r=read_.load(std::memory_order_relaxed);
        if (r==write_.load(std::memory_order_acquire)) return R::failure(Status::busy);
        const auto event=slots_[r];
        read_.store(advance(r),std::memory_order_release);
        if (lost()) return R::failure(Status::resource_limit);
        if (event.token!=active) return R::failure(Status::conflict);
        return R::success(NativeOutputEvent{event});
    }
private:
    static constexpr std::uint32_t advance(std::uint32_t i) noexcept { return i==Capacity?0:i+1; }
    static constexpr bool valid(NativeOutputEvent e) noexcept {
        if (!e.token.epoch || !e.token.sequence) return false;
        switch(e.kind) {
        case NativeEventKind::refill: return e.capacity>0 && e.capacity<=MaxChunk;
        case NativeEventKind::completion: case NativeEventKind::fault: case NativeEventKind::stop_notice:
            return e.capacity==0;
        }
        return false;
    }
    void poison() noexcept { lost_.store(1,std::memory_order_release); }
    std::array<NativeOutputEvent,Capacity+1> slots_{};
    std::atomic<std::uint32_t> write_{0}, read_{0}, lost_{0};
};

} // namespace luma::platform
