#pragma once

#include <cstdint>
#include <optional>

namespace luma::contracts {

// Physical reference board IDs, not separate ESP-IDF targets or product tiers.
enum class ReferenceBoardId : std::uint8_t { dev01, dev02 };
enum class ChipFamily : std::uint8_t { esp32, esp32c3, unknown };

// Untrusted observations. Matching is only a consistency check; it does NOT
// grant GPIO, flash/OTA, secret provisioning, electrical output, or release.
struct ChipFlashProbe {
    ChipFamily family;
    std::uint16_t revision_full;  // 300=v3.0, 301=v3.1
    std::uint32_t flash_bytes;
    std::uint32_t jedec;          // 0x00MMDDDD; no manufacturer-name inference
    std::uint32_t crystal_khz;
};

struct BoardCandidate {
    ReferenceBoardId id;
    ChipFlashProbe reported;
};

[[nodiscard]] constexpr std::optional<BoardCandidate>
reference_board_candidate(ReferenceBoardId id) noexcept {
    switch (id) {
    case ReferenceBoardId::dev01:
        return BoardCandidate{id, {ChipFamily::esp32, 301, 4194304U, 0x852016U, 40000U}};
    case ReferenceBoardId::dev02:
        return BoardCandidate{id, {ChipFamily::esp32, 300, 4194304U, 0xd84016U, 40000U}};
    default:
        return std::nullopt;
    }
}

[[nodiscard]] constexpr bool reported_probe_matches(ReferenceBoardId id,
                                                      ChipFlashProbe probe) noexcept {
    const auto candidate = reference_board_candidate(id);
    if (!candidate) return false;
    const auto ref = candidate->reported;
    return probe.family == ref.family && probe.revision_full == ref.revision_full &&
           probe.flash_bytes == ref.flash_bytes && probe.jedec == ref.jedec &&
           probe.crystal_khz == ref.crystal_khz;
}

struct ImageRevisionBounds {
    ChipFamily target;
    std::uint16_t minimum_full;
    std::uint16_t maximum_full;
};

// Structural image-header predicate, not a signature, board-profile, flash,
// efuse or boot validation. A qualified owner must check all those separately.
[[nodiscard]] constexpr bool image_revision_candidate_for(ReferenceBoardId id,
                                                           ImageRevisionBounds image) noexcept {
    const auto candidate = reference_board_candidate(id);
    if (!candidate || image.target != ChipFamily::esp32 ||
        image.minimum_full < 300 || image.maximum_full < image.minimum_full) return false;
    const auto rev = candidate->reported.revision_full;
    return image.minimum_full <= rev && rev <= image.maximum_full;
}

[[nodiscard]] constexpr bool common_image_revision_candidate(ImageRevisionBounds image) noexcept {
    return image_revision_candidate_for(ReferenceBoardId::dev01, image) &&
           image_revision_candidate_for(ReferenceBoardId::dev02, image);
}

} // namespace luma::contracts
