#pragma once

#include "luma/control/light_intent_owner.hpp"
#include "luma/contracts/preset_reference.hpp"
#include <optional>

namespace luma::control {

// Logical configuration only, not a frame, durable generation or TX evidence.
// request_stamp identifies source intent; applied_revision identifies this commit.
struct AppliedLightScene {
    contracts::ControlStamp request_stamp;
    std::uint8_t effective_brightness;
    contracts::Rgb8 color;
    std::uint64_t applied_revision;
    contracts::EffectSelection effect{};
};

// Cold owner-task observation. Keep the existing per-frame scene value
// unchanged; preference and association travel in one committed aggregate.
struct AppliedSceneSelection {
    AppliedLightScene scene;
    contracts::PresetReference preset{};
    std::uint8_t preferred_brightness{};
};

// Prepared value owns no leases or pixels. Resource preparation is external.
class PreparedLightScene final {
public:
    [[nodiscard]] static constexpr auto prepare(LightIntentSnapshot intent,
                                               std::uint8_t effective) noexcept;
private:
    template<contracts::UnsignedInteger Counter>
    requires (sizeof(Counter) <= sizeof(std::uint64_t) && std::numeric_limits<Counter>::max() >= 3)
    friend class LightSceneOwner;
    constexpr PreparedLightScene(LightIntentSnapshot intent, std::uint8_t effective) noexcept
        : intent_(intent), effective_(effective) {}
    LightIntentSnapshot intent_;
    std::uint8_t effective_;
};

constexpr auto PreparedLightScene::prepare(LightIntentSnapshot intent, std::uint8_t effective) noexcept {
    using contracts::Status;
    using R = contracts::Result<PreparedLightScene>;
    if (intent.stamp.epoch == 0 || intent.preferred_brightness == 0 ||
        (intent.protection_latched && intent.requested_on)) return R::failure(Status::invalid);
    if (intent.terminal_fault) return R::failure(Status::driver_fault);
    if (auto s=contracts::validate_effect(intent.effect);s!=Status::ok) return R::failure(s);
    if (effective > intent.preferred_brightness || (!intent.requested_on && effective != 0))
        return R::failure(Status::invalid);
    return R::success(PreparedLightScene(intent, effective));
}

// Single owner task, one runtime epoch. Intent owner must outlive this object.
// Read live intent directly, never accept an adapter-supplied current snapshot.
// Call only at the actual frame boundary
// after the trusted gateway/owner has revalidated permission and resources.
// This class cannot attest either prerequisite, or publish across tasks.
template<contracts::UnsignedInteger Counter = std::uint64_t>
requires (sizeof(Counter) <= sizeof(std::uint64_t) && std::numeric_limits<Counter>::max() >= 3)
class LightSceneOwner final {
public:
    explicit LightSceneOwner(const LightIntentOwner<Counter>& intent) noexcept : intent_(intent) {}
    LightSceneOwner(const LightIntentOwner<Counter>&&) = delete;
    LightSceneOwner(const LightSceneOwner&) = delete;
    LightSceneOwner& operator=(const LightSceneOwner&) = delete;

    // Ordinary commands retain an existing association only when the full
    // requested preferences still match. Effective safety cap and ON/OFF
    // are excluded from this comparison. Never infer an ID from equality.
    [[nodiscard]] contracts::Status commit_at_boundary(const PreparedLightScene& prepared) noexcept {
        contracts::PresetReference selection{};
        const auto& p=prepared.intent_;
        if (committed_ && p.preferred_brightness==committed_->preferred_brightness &&
            p.color==committed_->scene.color && p.effect==committed_->scene.effect) selection=committed_->preset;
        return commit_impl(prepared,selection);
    }
    // Explicit trusted Manual command clears association without changing
    // the scene or animation key. Transport admission remains external.
    [[nodiscard]] contracts::Status commit_manual_at_boundary(const PreparedLightScene& prepared) noexcept {
        return commit_impl(prepared,{});
    }
    // Association-only Manual: no render publication, revision, power, or
    // renewal of the existing scene admission. Even an OFF historical scene
    // can lose its association. The live intent stamp fences the request.
    template<class Permit>
    [[nodiscard]] contracts::Status clear_preset_reference(contracts::ControlStamp pending,Permit&& permit) noexcept {
        using contracts::Status;
        static_assert(noexcept(permit()));
        const auto fresh=[&]() noexcept {
            const auto current=intent_.snapshot();
            return !exhausted_ && !current.protection_latched && !current.terminal_fault &&
                contracts::check_expectation(current.stamp,{pending.epoch,pending.off_fence,pending.revision})==Status::ok;
        };
        if (!fresh()) return Status::conflict;
        const auto allowed=permit();
        if (allowed!=Status::ok) return allowed;
        if (!fresh()) return Status::conflict;
        if (committed_) committed_->preset={};
        return Status::ok;
    }
    // A tagged pending command must carry the exact stamp captured after
    // logical commit. The synchronous non-reentrant permit is fresh policy,
    // not a cached grant; after it returns commit_impl rereads live intent.
    // Caller owns the one-shot pending lifetime, TX boundary and reservation.
    template<class Permit>
    [[nodiscard]] contracts::Status commit_preset_at_boundary(const PreparedLightScene& prepared,
            contracts::ControlStamp pending,contracts::PresetReference selection,
            const contracts::LightPatch& patch,Permit&& permit) noexcept {
        using contracts::Status;
        static_assert(noexcept(permit()));
        if (!selection.catalog_epoch || !selection.generation || !selection.id ||
            selection.id==std::numeric_limits<std::uint32_t>::max() || patch.power ||
            !patch.brightness || !*patch.brightness || !patch.color || !patch.effect) return Status::invalid;
        const auto& p=prepared.intent_;
        if (p.protection_latched || p.terminal_fault) return Status::conflict;
        if (contracts::check_expectation(p.stamp,{pending.epoch,pending.off_fence,pending.revision})!=Status::ok ||
            p.preferred_brightness!=*patch.brightness || p.color!=*patch.color || p.effect!=*patch.effect)
            return Status::conflict;
        if (auto s=permit();s!=Status::ok) return s;
        return commit_impl(prepared,selection);
    }
    // Cold reconciliation of the same already applied preset, never a new
    // selection or render commit. The caller supplies exact current catalog
    // content and fresh policy under the exclusive owner domain. No reentry.
    template<class Permit>
    [[nodiscard]] contracts::Status reconcile_preset_reference(const AppliedSceneSelection& expected,
            contracts::PresetReference next,const contracts::LightPatch& patch,Permit&& permit) noexcept {
        using contracts::Status;
        static_assert(noexcept(permit()));
        const auto old=expected.preset;
        if (!old.catalog_epoch || !old.generation || !old.id || old.id==UINT32_MAX ||
            next.catalog_epoch!=old.catalog_epoch || next.id!=old.id || next.generation<=old.generation ||
            patch.power || !patch.brightness || !patch.color || !patch.effect) return Status::invalid;
        if (expected.preferred_brightness!=*patch.brightness || expected.scene.color!=*patch.color ||
            expected.scene.effect!=*patch.effect) return Status::conflict;
        const auto fresh=[&]() noexcept {
            if (exhausted_ || !committed_) return false;
            const auto& c=*committed_;
            const auto& e=expected.scene;
            const auto current=intent_.snapshot();
            const auto stamp=e.request_stamp;
            return c.preset==old && c.preferred_brightness==expected.preferred_brightness &&
                c.scene.applied_revision==e.applied_revision && c.scene.effective_brightness==e.effective_brightness &&
                c.scene.color==e.color && c.scene.effect==e.effect &&
                contracts::check_expectation(c.scene.request_stamp,{stamp.epoch,stamp.off_fence,stamp.revision})==Status::ok &&
                contracts::check_expectation(current.stamp,{stamp.epoch,stamp.off_fence,stamp.revision})==Status::ok &&
                !current.protection_latched && !current.terminal_fault &&
                current.preferred_brightness==expected.preferred_brightness && current.color==e.color && current.effect==e.effect;
        };
        if (!fresh()) return Status::conflict;
        if (auto authorized=permit();authorized!=Status::ok) return authorized;
        if (!fresh()) return Status::conflict;
        committed_->preset=next;
        return Status::ok;
    }
    // Current ready catalog stamp must be obtained from its exclusive owner.
    // A stale/missing generation reports Manual (empty), never a dangling ID.
    // No storage IO and no assertion of optical state or transport availability.
    [[nodiscard]] contracts::PresetReference reported_selection(std::uint64_t catalog_epoch,
            std::uint64_t generation) const noexcept {
        if (!committed_ || !catalog_epoch || !generation || committed_->preset.catalog_epoch!=catalog_epoch ||
            committed_->preset.generation!=generation) return {};
        return committed_->preset;
    }
private:
    [[nodiscard]] contracts::Status commit_impl(const PreparedLightScene& prepared,
            contracts::PresetReference selection) noexcept {
        const auto current = intent_.snapshot();
        using contracts::Status;
        const auto& old = prepared.intent_;
        if (current.stamp.epoch == 0) return Status::invalid;
        if (current.terminal_fault || exhausted_) return Status::driver_fault;
        const auto fresh = contracts::check_expectation(current.stamp,
            {old.stamp.epoch, old.stamp.off_fence, old.stamp.revision});
        if (fresh != Status::ok) return fresh;
        // Reject inconsistent trusted snapshots even if their stamps match.
        if (current.requested_on != old.requested_on || current.preferred_brightness != old.preferred_brightness ||
            current.color != old.color || current.effect != old.effect || current.protection_latched != old.protection_latched)
            return Status::conflict;
        if (committed_ && (current.stamp.revision < committed_->scene.request_stamp.revision ||
                           current.stamp.off_fence < committed_->scene.request_stamp.off_fence))
            return Status::conflict;
        if (committed_ && current.stamp.revision == committed_->scene.request_stamp.revision &&
            current.stamp.off_fence == committed_->scene.request_stamp.off_fence &&
            prepared.effective_ == committed_->scene.effective_brightness && current.color == committed_->scene.color && current.effect == committed_->scene.effect)
        {
            // Association-only change is one owner-task publication, but
            // deliberately retains the visual frame/animation identity.
            committed_->preset=selection;
            return Status::ok;
        }
        if (applied_revision_ == std::numeric_limits<Counter>::max()) {
            exhausted_ = true;
            return Status::resource_limit;
        }
        ++applied_revision_;
        committed_ = AppliedSceneSelection{{current.stamp, prepared.effective_, current.color, applied_revision_, current.effect},
            selection, current.preferred_brightness};
        return Status::ok;
    }

public:
    // Historical logical commit, never evidence of present light or TX.
    [[nodiscard]] std::optional<AppliedLightScene> last_committed() const noexcept {
        if (!committed_) return {};
        return committed_->scene;
    }
    [[nodiscard]] std::optional<AppliedSceneSelection> last_committed_selection() const noexcept {return committed_;}

    // A prior admitted scene may remain eligible during ordinary revision
    // changes. OFF/fault/epoch or fence changes immediately veto it. A null
    // result requires blackout handling by the output owner, not physical OFF.
    [[nodiscard]] std::optional<AppliedLightScene> eligible_lit_scene() const noexcept {
        const auto current = intent_.snapshot();
        if (exhausted_ || !committed_ || current.stamp.epoch != committed_->scene.request_stamp.epoch || current.stamp.epoch == 0 ||
            !current.requested_on || current.protection_latched || current.terminal_fault ||
            current.stamp.off_fence != committed_->scene.request_stamp.off_fence ||
            current.stamp.revision < committed_->scene.request_stamp.revision ||
            committed_->scene.effective_brightness == 0) return std::nullopt;
        return committed_->scene;
    }
private:
    const LightIntentOwner<Counter>& intent_;
    std::optional<AppliedSceneSelection> committed_;
    Counter applied_revision_{};
    bool exhausted_{};
};

} // namespace luma::control
