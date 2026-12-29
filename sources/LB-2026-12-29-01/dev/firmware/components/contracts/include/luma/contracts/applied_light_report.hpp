#pragma once

#include "luma/contracts/control_stamp.hpp"
#include "luma/contracts/light_patch.hpp"

namespace luma::contracts {

// Owned cold projection of logical applied light, never optical evidence.
// Absent lit value means confirmed logical OFF, not missing observation.
// Failure to establish OFF or ON must instead return Result failure.
struct AppliedLitReport {
    std::uint64_t applied_revision;
    std::uint8_t effective_brightness;
    Rgb8 color;
    EffectId effect;
    constexpr bool operator==(const AppliedLitReport&) const noexcept = default;
};
struct AppliedLightReport {
    ControlStamp stamp;
    std::optional<AppliedLitReport> lit;
};
[[nodiscard]] constexpr bool same_report(const AppliedLightReport& a,const AppliedLightReport& b) noexcept {
    return check_expectation(a.stamp,{b.stamp.epoch,b.stamp.off_fence,b.stamp.revision})==Status::ok && a.lit==b.lit;
}

} // namespace luma::contracts
