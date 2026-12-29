#pragma once

#include <concepts>
#include <limits>
#include <type_traits>

namespace luma::contracts {

template<class T>
concept UnsignedInteger = std::unsigned_integral<T> &&
    !std::same_as<std::remove_cv_t<T>, bool> &&
    std::same_as<T, std::remove_cv_t<T>>;

// On failure, leave the caller's output unchanged. No allocation or exceptions.
template<UnsignedInteger T>
[[nodiscard]] constexpr bool checked_add(T a, T b, T& out) noexcept {
    if (b > std::numeric_limits<T>::max() - a) return false;
    out = static_cast<T>(a + b);
    return true;
}

template<UnsignedInteger T>
[[nodiscard]] constexpr bool checked_mul(T a, T b, T& out) noexcept {
    if (a != 0 && b > std::numeric_limits<T>::max() / a) return false;
    out = static_cast<T>(a * b);
    return true;
}

// Any positive alignment is supported; zero is invalid. Avoid n + alignment - 1.
template<UnsignedInteger T>
[[nodiscard]] constexpr bool checked_align_up(T n, T alignment, T& out) noexcept {
    if (alignment == 0) return false;
    const T remainder = static_cast<T>(n % alignment);
    if (remainder == 0) { out = n; return true; }
    return checked_add(n, static_cast<T>(alignment - remainder), out);
}

} // namespace luma::contracts
