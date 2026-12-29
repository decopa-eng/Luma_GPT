#pragma once

#include "luma/contracts/light_patch.hpp"

namespace luma::contracts {

// Internal owned storage only, not an ABI/wire format. Preserve every typed
// field, including invalid enum/range values, without narrowing coordinates.
// No handles, shared storage, allocation or padding-dependent comparisons.
class CompactLightPatch final {
    // Evolving the internal scene schema requires reviewing this codec.
    static_assert(SegmentLayout{}.ranges.size()==2 && PaletteSelection{}.stops.size()==4);
    // Group equally aligned fields instead of storing four padded palette
    // points and the padded SegmentStyle aggregate. Preserve all typed values.
    struct StoredStyle {
        std::uint32_t seed{};
        std::array<std::uint16_t,4> positions{};
        std::uint16_t period{};
        std::array<Rgb8,4> colors{};
        Rgb8 primary{},end{};
        EffectId id{EffectId::solid};
        std::uint8_t schema{1},stop_count{};
        constexpr StoredStyle() noexcept = default;
        explicit constexpr StoredStyle(const SegmentStyle& s) noexcept
            : seed(s.seed),period(s.period_ms),primary(s.primary),end(s.end_color),
              id(s.id),schema(s.schema),stop_count(s.palette.size) {
            for (std::size_t i=0;i<positions.size();++i) {
                positions[i]=s.palette.stops[i].position;colors[i]=s.palette.stops[i].color;
            }
        }
        [[nodiscard]] constexpr SegmentStyle expand() const noexcept {
            SegmentStyle s{id,schema,primary,end,seed,period,{}};
            s.palette.size=stop_count;
            for (std::size_t i=0;i<positions.size();++i) s.palette.stops[i]={positions[i],colors[i]};
            return s;
        }
    };
public:
    constexpr CompactLightPatch() noexcept = default;
    explicit constexpr CompactLightPatch(const LightPatch& p) noexcept {
        if (p.power) {present_|=1U;power_=*p.power;}
        if (p.brightness) {present_|=2U;brightness_=*p.brightness;}
        if (p.color) {present_|=4U;color_=*p.color;}
        if (!p.effect) return;
        present_|=8U;
        const auto& e=*p.effect;
        if (e.second_style) {present_|=16U;second_=StoredStyle(*e.second_style);}
        id_=e.id;schema_=e.schema;end_=e.end_color;period_=e.period_ms;seed_=e.seed;
        geometry_=e.layout.geometry;range_count_=e.layout.size;stop_count_=e.palette.size;
        for (std::size_t i=0;i<2;++i) {
            const auto& r=e.layout.ranges[i];starts_[i]=r.start;counts_[i]=r.count;groups_[i]=r.group;
            if (r.reverse) mapping_|=static_cast<std::uint8_t>(1U<<(2U*i));
            if (r.mirror) mapping_|=static_cast<std::uint8_t>(2U<<(2U*i));
        }
        for (std::size_t i=0;i<4;++i) {positions_[i]=e.palette.stops[i].position;colors_[i]=e.palette.stops[i].color;}
    }
    [[nodiscard]] constexpr LightPatch expand() const noexcept {
        LightPatch p{};
        if (present_&1U) p.power=power_;
        if (present_&2U) p.brightness=brightness_;
        if (present_&4U) p.color=color_;
        if (present_&8U) {
            EffectSelection e{id_,schema_,end_,period_,seed_};
            e.layout.geometry=geometry_;e.layout.size=range_count_;e.palette.size=stop_count_;
            for (std::size_t i=0;i<2;++i)
                e.layout.ranges[i]={starts_[i],counts_[i],groups_[i],(mapping_&(1U<<(2U*i)))!=0,(mapping_&(2U<<(2U*i)))!=0};
            for (std::size_t i=0;i<4;++i) e.palette.stops[i]={positions_[i],colors_[i]};
            if (present_&16U) e.second_style=second_.expand();
            p.effect=e;
        }
        return p;
    }
private:
    StoredStyle second_{};
    std::array<std::uint32_t,2> starts_{},counts_{},groups_{};
    std::uint32_t seed_{};
    std::array<std::uint16_t,4> positions_{};
    std::uint16_t period_{};
    std::array<Rgb8,4> colors_{};
    Rgb8 color_{},end_{};
    std::uint8_t present_{},brightness_{},schema_{},range_count_{},stop_count_{},mapping_{};
    PowerIntent power_{};
    EffectId id_{};
    Geometry geometry_{};
};

} // namespace luma::contracts
