#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/result.hpp"
#include "luma/contracts/final_rgb8.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace luma::render {

// Final PWM code, not user sRGB input. No channel-order or TX authority.
using DutyRgb8 = contracts::FinalRgb8;
// Explicit model inputs in microamperes, not measured device values. Ports
// partition the physical frame in order; shared load is charged once to total.
struct PortBudget {
    std::uint32_t pixels, idle_uA, red_uA, green_uA, blue_uA, limit_uA;
};
struct TotalBudget { std::uint32_t shared_uA, limit_uA; };

template<std::size_t MaxPixels, std::size_t MaxPorts>
requires (MaxPixels > 0 && MaxPixels <= UINT32_MAX && MaxPorts > 0 && MaxPorts <= MaxPixels)
class PowerGovernor final {
    using Status = contracts::Status;
    static constexpr std::uint16_t full = 65535;
public:
    struct Estimate {
        std::uint64_t total_uA{};
        std::array<std::uint64_t, MaxPorts> port_uA{};
        std::size_t ports{};
        bool within_limits{};
    };
    struct Report { Estimate before, after; std::uint16_t scale_unorm16; };
    [[nodiscard]] static constexpr contracts::Result<Estimate> estimate(std::span<const DutyRgb8> frame,
            std::span<const PortBudget> ports, TotalBudget total) noexcept {
        using R = contracts::Result<Estimate>;
        auto e = evaluate(frame, ports, total);
        if (!e.ok()) return R::failure(e.status());
        return R::success(Estimate{e.get()->estimate});
    }
    // Single output owner, stable nonaliasing model/frame, no concurrent edits.
    // Ordinary validation/idle failures leave input unchanged and forbid TX.
    // A failed actual-code verification clears the frame and returns failure;
    // even black may exceed the electrical budget. Caller must veto TX and
    // arrange physical protection/blackout independently, never send stale data.
    [[nodiscard]] static constexpr contracts::Result<Report> limit(std::span<DutyRgb8> frame,
            std::span<const PortBudget> ports, TotalBudget total) noexcept {
        using R = contracts::Result<Report>;
        auto initial = evaluate(frame, ports, total);
        if (!initial.ok()) return R::failure(initial.status());
        if (!initial.get()->idle_fits) return R::failure(Status::resource_limit);
        const auto factor = initial.get()->scale;
        if (factor != full) {
            for (auto& p : frame) p = {scaled(p.r, factor), scaled(p.g, factor), scaled(p.b, factor)};
        }
        // Recompute from the actual final bytes, not the predicted scale.
        auto final = evaluate(frame, ports, total);
        if (!final.ok() || !final.get()->estimate.within_limits) {
            for (auto& p : frame) p = {};
            return R::failure(Status::driver_fault);
        }
        return R::success(Report{initial.get()->estimate, final.get()->estimate, factor});
    }
    // Independent logical OFF helper. Zero codes do not prove zero current or
    // physical darkness and cannot release an in-flight hardware lease.
    [[nodiscard]] static constexpr Status blackout_codes(std::span<DutyRgb8> frame) noexcept {
        if (frame.empty() || frame.size() > MaxPixels) return Status::invalid;
        for (auto& p : frame) p = {};
        return Status::ok;
    }
private:
    struct Evaluation { Estimate estimate{}; std::uint16_t scale{full}; bool idle_fits{true}; };
    static constexpr std::uint64_t ceil_uA(std::uint64_t numerator) noexcept {
        return numerator / 255U + (numerator % 255U != 0 ? 1U : 0U);
    }
    static constexpr std::uint8_t scaled(std::uint8_t code, std::uint16_t factor) noexcept {
        return static_cast<std::uint8_t>(std::uint32_t{code} * factor / full);
    }
    static constexpr void constrain(Evaluation& e, std::uint64_t base, std::uint64_t dynamic,
                                    std::uint32_t limit) noexcept {
        const auto cap = std::uint64_t{limit} * 255U;
        if (base > cap) { e.idle_fits = false; e.scale = 0; return; }
        const auto remaining = cap - base;
        if (dynamic > remaining) {
            // remaining <= UINT32_MAX*255; multiplying by full fits uint64_t.
            const auto factor = static_cast<std::uint16_t>(remaining * full / dynamic);
            if (factor < e.scale) e.scale = factor;
        }
    }
    [[nodiscard]] static constexpr contracts::Result<Evaluation> evaluate(std::span<const DutyRgb8> frame,
            std::span<const PortBudget> ports, TotalBudget total) noexcept {
        using R = contracts::Result<Evaluation>;
        using contracts::checked_add;
        using contracts::checked_mul;
        if (frame.empty() || frame.size() > MaxPixels || ports.empty() || ports.size() > MaxPorts)
            return R::failure(Status::invalid);
        Evaluation e{};
        e.estimate.ports = ports.size();
        e.estimate.within_limits = true;
        std::size_t offset = 0;
        std::uint64_t total_base = std::uint64_t{total.shared_uA} * 255U, total_dynamic = 0;
        for (std::size_t i = 0; i < ports.size(); ++i) {
            const auto& p = ports[i];
            if (p.pixels == 0 || p.pixels > frame.size() - offset || p.idle_uA == 0 ||
                p.red_uA == 0 || p.green_uA == 0 || p.blue_uA == 0) return R::failure(Status::invalid);
            std::uint64_t base{}, dynamic = 0, numerator{};
            if (!checked_mul(std::uint64_t{p.pixels}, std::uint64_t{p.idle_uA} * 255U, base))
                return R::failure(Status::resource_limit);
            for (auto pixel : frame.subspan(offset, p.pixels)) {
                const auto weight = std::uint64_t{p.red_uA} * pixel.r +
                    std::uint64_t{p.green_uA} * pixel.g + std::uint64_t{p.blue_uA} * pixel.b;
                if (!checked_add(dynamic, weight, dynamic)) return R::failure(Status::resource_limit);
            }
            offset += p.pixels;
            if (!checked_add(base, dynamic, numerator) || !checked_add(total_base, base, total_base) ||
                !checked_add(total_dynamic, dynamic, total_dynamic)) return R::failure(Status::resource_limit);
            e.estimate.port_uA[i] = ceil_uA(numerator);
            if (e.estimate.port_uA[i] > p.limit_uA) e.estimate.within_limits = false;
            constrain(e, base, dynamic, p.limit_uA);
        }
        if (offset != frame.size()) return R::failure(Status::invalid);
        std::uint64_t numerator{};
        if (!checked_add(total_base, total_dynamic, numerator)) return R::failure(Status::resource_limit);
        e.estimate.total_uA = ceil_uA(numerator);
        if (e.estimate.total_uA > total.limit_uA) e.estimate.within_limits = false;
        constrain(e, total_base, total_dynamic, total.limit_uA);
        return R::success(Evaluation{e});
    }
};

} // namespace luma::render
