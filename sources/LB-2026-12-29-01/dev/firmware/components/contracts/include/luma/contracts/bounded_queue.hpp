#pragma once

#include "luma/contracts/result.hpp"
#include <array>
#include <cstddef>
#include <type_traits>

namespace luma::contracts {

// Single-owner FIFO for small value payloads. No ISR/concurrent access, no
// borrowed data or hardware leases; the caller owns that semantic restriction.
// This is the normal lane, not the reserved protection OFF path.
template<class T, std::size_t Capacity>
requires (Capacity > 0 && std::is_trivial_v<T> && std::is_copy_assignable_v<T> &&
          !std::is_pointer_v<T> && !std::is_member_pointer_v<T>)
class BoundedQueue final {
public:
    BoundedQueue() noexcept = default;
    BoundedQueue(const BoundedQueue&) = delete;
    BoundedQueue& operator=(const BoundedQueue&) = delete;
    [[nodiscard]] constexpr std::size_t size() const noexcept { return count_; }
    [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }

    [[nodiscard]] Status push(const T& value) noexcept {
        if (count_ == Capacity) return Status::busy;
        data_[tail_] = value;
        tail_ = next(tail_);
        ++count_;
        return Status::ok;
    }
    [[nodiscard]] Status pop(T& out) noexcept {
        if (count_ == 0) return Status::busy;
        out = data_[head_];
        data_[head_] = T{};
        head_ = next(head_);
        --count_;
        return Status::ok;
    }
private:
    static constexpr std::size_t next(std::size_t i) noexcept {
        return i == Capacity - 1 ? 0 : i + 1;
    }
    std::array<T, Capacity> data_{};
    std::size_t head_{}, tail_{}, count_{};
};

} // namespace luma::contracts
