#pragma once

#include "luma/contracts/result.hpp"
#include "luma/contracts/reference_board_profile.hpp"
#include <cstdint>
#include <optional>

namespace luma::contracts {

enum class ReferenceTarget : std::uint8_t { esp32, esp32c3 };

// Datasheet/reference inventory, not available runtime memory or admission limits.
struct NominalResources {
    std::uint32_t flash_bytes;
    std::uint32_t sram_bytes;
    std::uint16_t max_mhz;
    std::uint8_t cores;
};

// One coherent internal-heap observation supplied by the owning platform.
// Epoch identifies the boot/runtime generation; the owner handles freshness.
// DMA largest block is not assumed to belong to the general allocation class.
struct HeapObservation {
    std::uint64_t epoch;
    std::uint32_t internal_free_bytes;
    std::uint32_t general_largest_bytes;
    std::uint32_t dma_largest_bytes;
};

struct QualifiedPins {
    std::uint8_t led, bclk, ws, sd;
};

class DeviceCapabilities final {
public:
    // Generic SoC inventories for portable/legacy fixtures; not physical board IDs.
    [[nodiscard]] static constexpr auto reference(ReferenceTarget target) noexcept;
    // ADR0080: the two physical board IDs share esp32 nominal inventory. No GPIO grant.
    [[nodiscard]] static constexpr auto for_reference_board(ReferenceBoardId id) noexcept;
    [[nodiscard]] constexpr ReferenceTarget target() const noexcept { return target_; }
    [[nodiscard]] constexpr NominalResources nominal() const noexcept { return nominal_; }
    // Fail closed: no candidate or guessed pin numbers reach hardware consumers.
    // A separately qualified board/profile factory belongs to WP05, not this increment.
    [[nodiscard]] constexpr std::optional<QualifiedPins> qualified_pins() const noexcept { return std::nullopt; }
    [[nodiscard]] constexpr std::optional<HeapObservation> heap_observation() const noexcept { return heap_; }
    // Structural validation only; cannot attest hardware, freshness or resource admission.
    [[nodiscard]] constexpr auto with_heap_observation(HeapObservation sample) const noexcept;
private:
    constexpr DeviceCapabilities(ReferenceTarget target, NominalResources nominal) noexcept
        : target_(target), nominal_(nominal) {}
    ReferenceTarget target_;
    NominalResources nominal_;
    std::optional<HeapObservation> heap_;
};

constexpr auto DeviceCapabilities::reference(ReferenceTarget target) noexcept {
        switch (target) {
        case ReferenceTarget::esp32:
            return Result<DeviceCapabilities>::success(DeviceCapabilities(target, {4194304, 532480, 240, 2}));
        case ReferenceTarget::esp32c3:
            return Result<DeviceCapabilities>::success(DeviceCapabilities(target, {4194304, 409600, 160, 1}));
        default: return Result<DeviceCapabilities>::failure(Status::invalid);
        }
    }

constexpr auto DeviceCapabilities::for_reference_board(ReferenceBoardId id) noexcept {
        if (!reference_board_candidate(id)) return Result<DeviceCapabilities>::failure(Status::invalid);
        return reference(ReferenceTarget::esp32);
    }

constexpr auto DeviceCapabilities::with_heap_observation(HeapObservation sample) const noexcept {
        if (sample.epoch == 0 || sample.internal_free_bytes > nominal_.sram_bytes ||
            sample.general_largest_bytes > sample.internal_free_bytes ||
            sample.dma_largest_bytes > sample.internal_free_bytes) {
            return Result<DeviceCapabilities>::failure(Status::invalid);
        }
        auto next = *this;
        next.heap_ = sample;
        return Result<DeviceCapabilities>::success(static_cast<DeviceCapabilities&&>(next));
    }

} // namespace luma::contracts
