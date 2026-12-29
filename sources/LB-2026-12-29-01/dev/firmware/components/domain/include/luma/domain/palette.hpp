#pragma once

#include "luma/domain/linear_color.hpp"
#include "luma/contracts/result.hpp"
#include <span>

namespace luma::domain {

struct PaletteStop { std::uint16_t position; LinearRgb16 color; };
// Candidate bounded, owned linear-light palette. Explicit endpoints, no wrap.
class Palette final {
public:
    static constexpr std::size_t capacity = 8;
    [[nodiscard]] static constexpr auto create(std::span<const PaletteStop> stops) noexcept;
    [[nodiscard]] constexpr LinearRgb16 sample(std::uint16_t position) const noexcept {
        for (std::size_t i = 1; i < size_; ++i) {
            const auto& hi = stops_[i];
            if (position <= hi.position) {
                const auto& lo = stops_[i-1];
                const auto width = std::uint32_t{hi.position} - lo.position;
                const auto offset = std::uint32_t{position} - lo.position;
                // Exact rational interpolation: only one rounding per channel.
                const auto channel = [=](std::uint16_t a, std::uint16_t b) {
                    return static_cast<std::uint16_t>((std::uint32_t{a} * (width-offset) +
                        std::uint32_t{b} * offset + width/2U) / width);
                };
                return {channel(lo.color.r,hi.color.r),channel(lo.color.g,hi.color.g),channel(lo.color.b,hi.color.b)};
            }
        }
        return stops_[size_-1].color; // invariant: final stop is 65535
    }
private:
    constexpr explicit Palette(std::span<const PaletteStop> stops) noexcept : size_(stops.size()) {
        for (std::size_t i=0;i<size_;++i) stops_[i]=stops[i];
    }
    std::array<PaletteStop,capacity> stops_{};
    std::size_t size_;
};
constexpr auto Palette::create(std::span<const PaletteStop> stops) noexcept {
    using R = contracts::Result<Palette>;
    if (stops.size()<2 || stops.size()>capacity || stops.front().position!=0 || stops.back().position!=65535)
        return R::failure(contracts::Status::invalid);
    for (std::size_t i=1;i<stops.size();++i)
        if (stops[i].position<=stops[i-1].position) return R::failure(contracts::Status::invalid);
    return R::success(Palette(stops));
}

} // namespace luma::domain
