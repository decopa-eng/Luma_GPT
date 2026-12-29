#pragma once

#include "luma/contracts/geometry.hpp"
#include <array>
#include <limits>
#include <cstdint>
#include <optional>

namespace luma::contracts {

// User input code values, not linear-light rendering values or wire structs.
struct Rgb8 {
    std::uint8_t r, g, b;
    constexpr bool operator==(const Rgb8&) const noexcept = default;
};
// Stable internal IDs; serialization/migration is a separate contract.
// Version 1: primary color comes from LightPatch::color, Gradient adds an
// endpoint color. Solid requires canonical zero endpoint. Animated effects
// require an explicit cycle/keyframe period and canonical seed.
enum class EffectId : std::uint8_t { solid=1, gradient=2, pulse=3, noise=4 };
inline constexpr std::uint16_t min_effect_period_ms=100, max_effect_period_ms=60000;
inline constexpr std::uint32_t max_effect_seed=2147483647U;
// Zero segments denotes the whole admitted strip. Explicit ranges are sorted,
// disjoint, and gaps are black. Unused entries are canonical zero values.
struct SegmentRange {
    std::uint32_t start{}, count{}, group{};
    bool reverse{}, mirror{};
    constexpr bool operator==(const SegmentRange&) const noexcept = default;
};
struct SegmentLayout {
    Geometry geometry{Geometry::strip};
    std::uint8_t size{};
    std::array<SegmentRange,2> ranges{};
    constexpr bool operator==(const SegmentLayout&) const noexcept = default;
};
[[nodiscard]] constexpr Status validate_layout(const SegmentLayout& l,std::uint32_t capacity) noexcept {
    if (l.geometry!=Geometry::strip) return Status::unsupported;
    if (!capacity || l.size>l.ranges.size()) return Status::invalid;
    std::uint32_t end=0;
    for (std::size_t i=0;i<l.ranges.size();++i) {
        const auto& r=l.ranges[i];
        if (i>=l.size) {if (r!=SegmentRange{}) return Status::invalid;continue;}
        if (validate_segment(l.geometry,capacity,r.start,r.count)!=Status::ok ||
            !r.group || r.group>r.count || r.start<end) return Status::invalid;
        end=r.start+r.count; // validated against capacity before addition
    }
    return Status::ok;
}
struct PalettePoint {
    std::uint16_t position{};
    Rgb8 color{};
    constexpr bool operator==(const PalettePoint&) const noexcept = default;
};
// Internal candidate command cap; domain palette supports up to eight stops.
// Empty means the existing two-color Gradient. Explicit palette owns all
// stops, replaces that ramp and requires a canonical zero end_color.
struct PaletteSelection {
    std::uint8_t size{};
    std::array<PalettePoint,4> stops{};
    constexpr bool operator==(const PaletteSelection&) const noexcept = default;
};
[[nodiscard]] constexpr Status validate_palette(const PaletteSelection& p) noexcept {
    if (p.size>p.stops.size() || p.size==1) return Status::invalid;
    if (p.size && (p.stops.front().position!=0 || p.stops[p.size-1U].position!=65535)) return Status::invalid;
    for (std::size_t i=0;i<p.stops.size();++i) {
        if (i>=p.size) {if (p.stops[i]!=PalettePoint{}) return Status::invalid;}
        else if (i && p.stops[i].position<=p.stops[i-1].position) return Status::invalid;
    }
    return Status::ok;
}
// Optional second-range style. The first range keeps the existing effect
// fields and LightPatch::color; absent override means shared style.
struct SegmentStyle {
    EffectId id{EffectId::solid};
    std::uint8_t schema{1};
    Rgb8 primary{},end_color{};
    std::uint32_t seed{};
    std::uint16_t period_ms{};
    PaletteSelection palette{};
    constexpr bool operator==(const SegmentStyle&) const noexcept = default;
};
struct EffectSelection {
    EffectId id{EffectId::solid};
    std::uint8_t schema{1};
    Rgb8 end_color{};
    std::uint16_t period_ms{};
    std::uint32_t seed{};
    SegmentLayout layout{};
    PaletteSelection palette{};
    std::optional<SegmentStyle> second_style{};
    constexpr bool operator==(const EffectSelection&) const noexcept = default;
};
template<class Style>
[[nodiscard]] constexpr Status validate_style(const Style& e) noexcept {
    if (e.schema!=1 || (e.id!=EffectId::solid && e.id!=EffectId::gradient && e.id!=EffectId::pulse && e.id!=EffectId::noise)) return Status::unsupported;
    if (e.id==EffectId::solid && e.end_color!=Rgb8{}) return Status::invalid;
    const bool animated=e.id==EffectId::pulse || e.id==EffectId::noise;
    if (animated ? (e.period_ms<min_effect_period_ms || e.period_ms>max_effect_period_ms) : e.period_ms!=0) return Status::invalid;
    if (e.id==EffectId::noise ? e.seed>max_effect_seed : e.seed!=0) return Status::invalid;
    if (auto s=validate_palette(e.palette);s!=Status::ok) return s;
    if (e.palette.size && (e.id!=EffectId::gradient || e.end_color!=Rgb8{})) return Status::invalid;
    return Status::ok;
}
[[nodiscard]] constexpr Status validate_effect(const EffectSelection& e,std::uint32_t capacity=std::numeric_limits<std::uint32_t>::max()) noexcept {
    if (auto s=validate_style(e);s!=Status::ok) return s;
    if (auto s=validate_layout(e.layout,capacity);s!=Status::ok) return s;
    if (e.second_style) {
        if (e.layout.size!=2) return Status::invalid;
        return validate_style(*e.second_style);
    }
    return Status::ok;
}
enum class PowerIntent : std::uint8_t { off, on };
struct LightPatch {
    std::optional<PowerIntent> power;
    std::optional<std::uint8_t> brightness;
    std::optional<Rgb8> color;
    std::optional<EffectSelection> effect{};
};

// Adapters must check integer ranges BEFORE narrowing and reject unsupported
// fields. This is a bounded internal subset, not the complete command schema.
[[nodiscard]] constexpr Status validate_light_patch(const LightPatch& patch,std::uint32_t capacity=std::numeric_limits<std::uint32_t>::max()) noexcept {
    if (!patch.power && !patch.brightness && !patch.color && !patch.effect) return Status::invalid;
    if (patch.power && *patch.power != PowerIntent::off && *patch.power != PowerIntent::on)
        return Status::invalid;
    return patch.effect?validate_effect(*patch.effect,capacity):Status::ok;
}

} // namespace luma::contracts
