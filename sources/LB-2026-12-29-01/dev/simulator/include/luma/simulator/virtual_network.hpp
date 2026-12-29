#pragma once

#include "luma/simulator/virtual_clock.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace luma::simulator {

enum class LinkSignal : std::uint8_t { subscription, discovery_ack, state_ack };
enum class DeliveryFault : std::uint8_t { none, drop };

// Host-only synthetic inbound command delivery. No socket, MQTT parser, TLS,
// ACL or actual PUBACK. Epoch and signals originate from the test harness.
// One owner; clock outlives this object. No borrowed payload survives enqueue.
template<std::size_t Capacity, std::size_t MaxPayload>
requires (Capacity > 0 && MaxPayload > 0 && MaxPayload <= 4096)
class VirtualNetwork final {
    using Status = contracts::Status;
public:
    struct Delivery {
        std::uint64_t epoch{}, expires_us{};
        std::size_t size{};
        bool duplicate{};
        std::array<std::uint8_t, MaxPayload> bytes{};
    };
    explicit VirtualNetwork(const VirtualClock& clock) noexcept : clock_(clock) {}
    VirtualNetwork(const VirtualClock&&) = delete;
    VirtualNetwork(const VirtualNetwork&) = delete;
    VirtualNetwork& operator=(const VirtualNetwork&) = delete;

    [[nodiscard]] Status connect(std::uint64_t epoch) noexcept {
        if (connected_) return Status::busy;
        if (epoch == 0 || epoch <= epoch_) return Status::invalid;
        epoch_ = epoch;
        connected_ = true;
        signals_ = 0;
        return Status::ok;
    }
    void disconnect() noexcept {
        connected_ = false;
        signals_ = 0;
        entries_ = {};
        head_ = tail_ = count_ = 0;
    }
    [[nodiscard]] Status signal(std::uint64_t epoch, LinkSignal event) noexcept {
        if (!connected_ || epoch != epoch_) return Status::conflict;
        switch (event) {
        case LinkSignal::subscription: signals_ |= 1U; break;
        case LinkSignal::discovery_ack: signals_ |= 2U; break;
        case LinkSignal::state_ack: signals_ |= 4U; break;
        default: return Status::invalid;
        }
        return Status::ok;
    }
    [[nodiscard]] bool ready() const noexcept { return connected_ && signals_ == 7; }
    [[nodiscard]] std::size_t size() const noexcept { return count_; }

    // Duplicate flag is metadata, never a unique application request ID.
    // Explicitly retained commands are rejected; live broker RETAIN clearing
    // cannot be detected by this model. Delay and TTL are simulated local times.
    [[nodiscard]] Status enqueue(std::uint64_t epoch, std::span<const std::uint8_t> payload,
            bool retained, bool duplicate, std::uint64_t delay_us, std::uint64_t ttl_us,
            DeliveryFault fault = DeliveryFault::none) noexcept {
        if (!ready() || epoch != epoch_) return Status::conflict;
        if (retained || payload.empty() || payload.size() > MaxPayload || ttl_us == 0 ||
            (fault != DeliveryFault::none && fault != DeliveryFault::drop)) return Status::invalid;
        if (count_ == Capacity) return Status::busy;
        const auto now = clock_.monotonic_us();
        std::uint64_t due{}, expires{};
        if (!contracts::checked_add(now, delay_us, due) || !contracts::checked_add(now, ttl_us, expires))
            return Status::resource_limit;
        Entry entry{};
        entry.delivery.epoch = epoch;
        entry.delivery.expires_us = expires;
        entry.delivery.size = payload.size();
        entry.delivery.duplicate = duplicate;
        for (std::size_t i = 0; i < payload.size(); ++i) entry.delivery.bytes[i] = payload[i];
        entry.due = due;
        entry.fault = fault;
        entries_[tail_] = entry;
        tail_ = next(tail_);
        ++count_;
        return Status::ok;
    }
    // FIFO, one head per call; expiry at equality wins over delivery. Failure
    // never modifies out; timeout/drop consumes the head, not the entire queue.
    [[nodiscard]] Status poll(Delivery& out) noexcept {
        if (!ready()) return Status::conflict;
        if (count_ == 0) return Status::busy;
        const auto& entry = entries_[head_];
        const auto now = clock_.monotonic_us();
        if (now >= entry.delivery.expires_us) { consume(); return Status::timeout; }
        if (now < entry.due) return Status::busy;
        if (entry.fault == DeliveryFault::drop) { consume(); return Status::driver_fault; }
        out = entry.delivery;
        consume();
        return Status::ok;
    }
    // Metadata freshness only, not authentication or OFF-fence revalidation.
    [[nodiscard]] bool eligible(const Delivery& delivery) const noexcept {
        return ready() && delivery.epoch == epoch_ && delivery.size > 0 &&
            delivery.size <= MaxPayload && clock_.monotonic_us() < delivery.expires_us;
    }
private:
    struct Entry { Delivery delivery{}; std::uint64_t due{}; DeliveryFault fault{}; };
    static constexpr std::size_t next(std::size_t i) noexcept { return i == Capacity - 1 ? 0 : i + 1; }
    void consume() noexcept {
        entries_[head_] = {};
        head_ = next(head_);
        --count_;
    }
    const VirtualClock& clock_;
    std::array<Entry, Capacity> entries_{};
    std::uint64_t epoch_{};
    std::size_t head_{}, tail_{}, count_{};
    std::uint8_t signals_{};
    bool connected_{};
};

} // namespace luma::simulator
