#pragma once

#include "luma/contracts/device_capabilities.hpp"
#include "luma/contracts/scene_preset.hpp"

namespace luma::app::qualification {

// In-memory compile/link qualification only. No driver, persistence, network,
// output permission, product state publication or physical measurement.
struct ProbeReport {
    std::uint64_t checksum, estimated_uA;
    std::uint32_t preset_id, pixels;
    std::uint16_t scale_unorm16;
    constexpr bool operator==(const ProbeReport&) const noexcept = default;
};
inline constexpr std::uint32_t pixels=300;
inline constexpr std::uint64_t reference_elapsed_us=123456789ULL;
// Derived independently from widened scalar mapping/color/current oracle.
inline constexpr ProbeReport reference_report{0x3eddbd750b7b18b1ULL,879236,1,pixels,11336};
[[nodiscard]] contracts::ScenePreset reference_scene() noexcept;
[[nodiscard]] contracts::Result<ProbeReport> run(contracts::ReferenceTarget target,
    std::span<const std::uint8_t> encoded, std::uint64_t elapsed_us) noexcept;

} // namespace luma::app::qualification
