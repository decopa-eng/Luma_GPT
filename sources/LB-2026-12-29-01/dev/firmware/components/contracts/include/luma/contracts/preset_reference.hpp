#pragma once

#include <cstdint>

namespace luma::contracts {

// Internal selection provenance, never an adapter-supplied authentication token.
// All-zero means an ordinary command; partial identities are invalid.
struct PresetReference {
    std::uint64_t catalog_epoch{}, generation{};
    std::uint32_t id{};
    constexpr bool operator==(const PresetReference&) const noexcept = default;
    [[nodiscard]] constexpr bool empty() const noexcept {return !catalog_epoch && !generation && !id;}
};
} // namespace luma::contracts
