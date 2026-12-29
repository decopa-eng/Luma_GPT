#pragma once

#include "luma/contracts/checked_arithmetic.hpp"
#include "luma/contracts/control_stamp.hpp"
#include "luma/contracts/light_patch.hpp"
#include <cstdint>
#include <limits>

namespace luma::control {

// Copy of requested logical intent only; never applied output, TX, durability
// or optical evidence. Publication between tasks needs a separate protocol.
struct LightIntentSnapshot {
    contracts::ControlStamp stamp;
    bool requested_on;
    std::uint8_t preferred_brightness;
    contracts::Rgb8 color;
    bool protection_latched;
    bool terminal_fault;
    contracts::EffectSelection effect{};
};

// Single task only. A narrow pure owner increment: caller is trusted local
// integration code, responsible for authorization/revalidation, resource
// admission and protection scheduling. Never expose directly to transports.
// Boot is always OFF. No automatic recovery, physical IO or persistent writes.
// Counter template permits exhaustion tests; production candidate uint64_t.
template<contracts::UnsignedInteger Counter = std::uint64_t>
requires (sizeof(Counter) <= sizeof(std::uint64_t) && std::numeric_limits<Counter>::max() >= 3)
class LightIntentOwner final {
    using Status = contracts::Status;
public:
    LightIntentOwner(std::uint64_t epoch, std::uint8_t initial_brightness,
                     contracts::Rgb8 initial_color,std::uint32_t capacity=std::numeric_limits<std::uint32_t>::max()) noexcept
        : state_{{epoch, 0, 0}, false, initial_brightness, initial_color,
                 epoch == 0 || initial_brightness == 0, epoch == 0 || initial_brightness == 0},capacity_(capacity) {}
    LightIntentOwner(const LightIntentOwner&) = delete;
    LightIntentOwner& operator=(const LightIntentOwner&) = delete;
    [[nodiscard]] LightIntentSnapshot snapshot() const noexcept { return state_; }

    [[nodiscard]] Status validate_patch(const contracts::LightPatch& patch) const noexcept {
        return contracts::validate_light_patch(patch,capacity_);
    }
    [[nodiscard]] Status apply(const contracts::LightPatch& patch,
                               contracts::CommandExpectation expected) noexcept {
        if (state_.terminal_fault) return Status::driver_fault;
        const auto validation = validate_patch(patch);
        if (validation != Status::ok) return validation;
        const auto freshness = contracts::check_expectation(state_.stamp, expected);
        if (freshness != Status::ok) return freshness;
        if (state_.protection_latched && patch.power == contracts::PowerIntent::on)
            return Status::conflict;
        auto next = state_;
        if (patch.brightness && *patch.brightness != 0) next.preferred_brightness = *patch.brightness;
        if (patch.color) next.color = *patch.color;
        if (patch.effect) next.effect = *patch.effect;
        const bool off = patch.power == contracts::PowerIntent::off || patch.brightness == 0;
        if (off) next.requested_on = false;
        else if (patch.power == contracts::PowerIntent::on) next.requested_on = true;
        return publish(next, off);
    }

    // Separate from normal queue/expectations. Caller must schedule this first
    // and request independent physical protection; logical OFF is not a cutoff.
    [[nodiscard]] Status protect_off() noexcept {
        if (state_.terminal_fault) return Status::driver_fault;
        auto next = state_;
        next.requested_on = false;
        next.protection_latched = true;
        return publish(next, true);
    }

    // Only for trusted local recovery AFTER external authorization and health
    // checks. No remote adapter may invoke this method. Clearing never turns ON.
    [[nodiscard]] Status clear_protection_after_local_recovery() noexcept {
        if (state_.terminal_fault) return Status::driver_fault;
        if (!state_.protection_latched) return Status::ok;
        auto next = state_;
        next.requested_on = false;
        next.protection_latched = false;
        return publish(next, true);
    }
private:
    [[nodiscard]] Status publish(LightIntentSnapshot next, bool advance_fence) noexcept {
        const bool changed = next.requested_on != state_.requested_on ||
            next.preferred_brightness != state_.preferred_brightness || next.color != state_.color || next.effect != state_.effect ||
            next.protection_latched != state_.protection_latched;
        constexpr auto max = std::numeric_limits<Counter>::max();
        // Reserve max as a terminal sentinel, never used by a normal commit.
        // Force OFF+latch, preserve preferences, publish a distinct fault stamp
        // and prohibit further mutations. A new unique epoch/owner is required.
        if ((changed && state_.stamp.revision >= max - 1U) ||
            (advance_fence && state_.stamp.off_fence >= max - 1U)) {
            state_.stamp.revision = max;
            state_.stamp.off_fence = max;
            state_.requested_on = false;
            state_.protection_latched = true;
            state_.terminal_fault = true;
            return Status::resource_limit;
        }
        if (changed) ++next.stamp.revision;
        if (advance_fence) ++next.stamp.off_fence;
        state_ = next;
        return Status::ok;
    }
    LightIntentSnapshot state_;
    const std::uint32_t capacity_;
};

} // namespace luma::control
