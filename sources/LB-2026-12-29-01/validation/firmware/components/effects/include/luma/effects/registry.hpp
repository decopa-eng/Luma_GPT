#pragma once

#include "luma/contracts/geometry.hpp"
#include <array>
#include <span>
#include <string_view>

namespace luma::effects {

// Reference integer-only schema. Names are stable internal tokens, not display
// labels. No wire ABI or production IDs are established here.
inline constexpr std::size_t max_id = 32, max_parameters = 8, max_effects = 128;
struct Parameter {
    std::string_view id, unit;
    std::int32_t min, max, initial, step;
};
struct Descriptor {
    std::string_view id, label_key;
    std::uint32_t schema, algorithm, min_pixels, state_bytes, scratch_bytes;
    std::span<const Parameter> parameters;
};
struct Value { std::string_view id; std::int64_t value; };
using Values = std::array<std::int32_t, max_parameters>;

[[nodiscard]] constexpr bool token(std::string_view s) noexcept {
    if (s.empty() || s.size() > max_id || s.front() < 'a' || s.front() > 'z') return false;
    for (char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}
[[nodiscard]] constexpr bool in_range(const Parameter& p, std::int64_t v) noexcept {
    return p.step > 0 && v >= p.min && v <= p.max &&
        (v - static_cast<std::int64_t>(p.min)) % p.step == 0;
}
[[nodiscard]] constexpr bool valid_catalog(std::span<const Descriptor> entries) noexcept {
    if (entries.empty() || entries.size() > max_effects) return false;
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& e = entries[i];
        if (!token(e.id) || !token(e.label_key) || e.schema == 0 || e.algorithm == 0 ||
            e.min_pixels == 0 || e.parameters.size() > max_parameters) return false;
        for (std::size_t j = 0; j < i; ++j)
            if (entries[j].id == e.id || entries[j].label_key == e.label_key) return false;
        for (std::size_t j = 0; j < e.parameters.size(); ++j) {
            const auto& p = e.parameters[j];
            if (!token(p.id) || !token(p.unit) || !in_range(p, p.initial) || !in_range(p, p.max)) return false;
            for (std::size_t k = 0; k < j; ++k) if (e.parameters[k].id == p.id) return false;
        }
    }
    return true;
}

// Catalog has static lifetime and is validated at instantiation. Request spans
// are borrowed only during validation; returned values own their storage.
template<const auto& Catalog>
class Registry final {
    static_assert(valid_catalog(Catalog), "invalid effect catalog");
public:
    [[nodiscard]] static constexpr const Descriptor* find(std::string_view id) noexcept {
        if (!token(id)) return nullptr;
        for (const auto& entry : Catalog) if (entry.id == id) return &entry;
        return nullptr;
    }
    [[nodiscard]] static constexpr std::span<const Descriptor> entries() noexcept { return Catalog; }
    [[nodiscard]] static constexpr contracts::Result<Values> validate(std::string_view id,
            std::uint32_t schema, contracts::Geometry geometry, std::uint32_t capacity,
            std::uint32_t start, std::uint32_t count, std::span<const Value> input) noexcept {
        using contracts::Status;
        using R = contracts::Result<Values>;
        const auto shape = contracts::validate_segment(geometry, capacity, start, count);
        if (shape != Status::ok) return R::failure(shape);
        const auto* e = find(id);
        if (!e || schema != e->schema) return R::failure(Status::unsupported);
        if (count < e->min_pixels || input.size() > e->parameters.size()) return R::failure(Status::invalid);
        Values values{};
        std::array<bool, max_parameters> seen{};
        for (std::size_t i = 0; i < e->parameters.size(); ++i) values[i] = e->parameters[i].initial;
        for (const auto& item : input) {
            if (!token(item.id)) return R::failure(Status::invalid);
            std::size_t i = 0;
            while (i < e->parameters.size() && e->parameters[i].id != item.id) ++i;
            if (i == e->parameters.size() || seen[i] || !in_range(e->parameters[i], item.value))
                return R::failure(Status::invalid);
            seen[i] = true;
            values[i] = static_cast<std::int32_t>(item.value);
        }
        return R::success(Values{values});
    }
};

} // namespace luma::effects
