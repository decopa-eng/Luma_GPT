#pragma once

#include <cstdint>
#include <optional>
#include <memory>
#include <type_traits>
#include <utility>

namespace luma::contracts {

// Internal status codes; never serialize enum object representation.
enum class Status : std::uint8_t {
    ok, invalid, unauthorized, conflict, busy, resource_limit,
    unsupported, timeout, driver_fault
};

// A successful result owns a value; failures never contain one. Use Status
// directly for operations without a value. No throwing value() accessor.
template<class T>
requires (std::is_object_v<T> && !std::is_array_v<T> &&
          std::is_same_v<T, std::remove_cv_t<T>> &&
          std::is_nothrow_move_constructible_v<T> &&
          std::is_nothrow_destructible_v<T>)
class [[nodiscard]] Result final {
public:
    [[nodiscard]] static constexpr Result success(T&& value) noexcept {
        return Result(std::move(value));
    }
    [[nodiscard]] static constexpr Result failure(Status status) noexcept {
        switch (status) {
        case Status::unauthorized: case Status::conflict: case Status::busy:
        case Status::resource_limit: case Status::unsupported:
        case Status::timeout: case Status::driver_fault:
            return Result(status, ErrorTag{});
        default: return Result(Status::invalid, ErrorTag{});
        }
    }
    Result(const Result&) = delete;
    Result& operator=(const Result&) = delete;
    Result& operator=(Result&&) = delete;
    constexpr Result(Result&& other) noexcept
        : value_(std::move(other.value_)), status_(other.status_) {
        other.value_.reset();
        other.status_ = Status::invalid;
    }
    [[nodiscard]] constexpr Status status() const noexcept { return status_; }
    [[nodiscard]] constexpr bool ok() const noexcept { return value_.has_value(); }
    // Borrow is valid only until this result is moved or destroyed.
    [[nodiscard]] constexpr T* get() & noexcept {
        return value_ ? std::addressof(*value_) : nullptr;
    }
    [[nodiscard]] constexpr const T* get() const & noexcept {
        return value_ ? std::addressof(*value_) : nullptr;
    }
    T* get() && = delete;
    const T* get() const && = delete;
private:
    explicit constexpr Result(T&& value) noexcept
        : value_(std::in_place, std::move(value)), status_(Status::ok) {}
    struct ErrorTag {};
    explicit constexpr Result(Status status, ErrorTag) noexcept : status_(status) {}
    std::optional<T> value_;
    Status status_;
};

} // namespace luma::contracts
