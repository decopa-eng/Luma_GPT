#pragma once

#include <cstdint>

namespace luma::contracts {

// Final PWM codes, not user sRGB, wire order, admission, or TX authority.
struct FinalRgb8 {
    std::uint8_t r, g, b;
    constexpr bool operator==(const FinalRgb8&) const noexcept = default;
};

} // namespace luma::contracts
