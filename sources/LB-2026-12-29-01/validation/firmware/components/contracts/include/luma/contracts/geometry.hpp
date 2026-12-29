#pragma once

#include "luma/contracts/result.hpp"

namespace luma::contracts {

enum class Geometry : std::uint8_t { strip, matrix, volume, hub75 };
// Count/offset supplied after wide wire-number validation, before narrowing.
// Qualified capacity is an explicit owner limit, never inferred from SRAM.
[[nodiscard]] constexpr Status validate_segment(Geometry geometry, std::uint32_t capacity,
        std::uint32_t start, std::uint32_t count) noexcept {
    if (geometry != Geometry::strip) return Status::unsupported;
    if (capacity == 0 || count == 0 || start >= capacity || count > capacity - start)
        return Status::invalid;
    return Status::ok;
}

} // namespace luma::contracts
