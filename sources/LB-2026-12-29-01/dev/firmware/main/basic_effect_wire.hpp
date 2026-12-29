#pragma once

#include "luma/effects/basic_effects.hpp"

namespace luma::app {

// Candidate wire names come from the actual engine registry, not display
// labels or a second hand-maintained list. These internal candidate-* IDs
// are NOT a released public ABI. Lookup alone grants no command admission.
struct BasicEffectWire final {
    [[nodiscard]] static constexpr std::size_t count() noexcept {return effects::basic_definitions.size();}
    [[nodiscard]] static constexpr std::string_view name(std::size_t index) noexcept {
        return index<count()?effects::basic_definitions[index].descriptor.id:std::string_view{};
    }
    [[nodiscard]] constexpr std::string_view operator()(contracts::EffectId id) const noexcept {
        for (const auto& entry:effects::basic_definitions) if (entry.selection==id) return entry.descriptor.id;
        return {};
    }
    [[nodiscard]] static constexpr contracts::Result<contracts::EffectId> decode(std::string_view token) noexcept {
        using R=contracts::Result<contracts::EffectId>;
        if (!effects::token(token)) return R::failure(contracts::Status::invalid);
        for (const auto& entry:effects::basic_definitions)
            if (entry.descriptor.id==token) return R::success(contracts::EffectId{entry.selection});
        return R::failure(contracts::Status::unsupported);
    }
};
// Current universal basic effects require only one pixel. Future effects
// with other admission requirements must not be automatically advertised.
static_assert([] {
    for (const auto& entry:effects::basic_definitions) if (entry.descriptor.min_pixels!=1) return false;
    return effects::valid_catalog(effects::basic_catalog);
}());
inline constexpr BasicEffectWire basic_effect_wire{};

} // namespace luma::app
