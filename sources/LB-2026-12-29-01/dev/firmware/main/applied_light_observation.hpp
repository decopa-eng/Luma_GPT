#pragma once

#include "luma/contracts/applied_light_report.hpp"

namespace luma::app {

// Serialized owner-task projection of the real intent, committed scene and
// output admission. Intent is a fence only. The caller owns output/driver
// proof, the root lifetime and final protection check. No transport policy
// is granted here, and no physical illumination is asserted.
template<class Intent,class Scene,class Admission>
[[nodiscard]] contracts::Result<contracts::AppliedLightReport> observe_applied_light(
        const Intent& intent,const std::optional<Scene>& scene,const std::optional<Admission>& live,
        bool armed,bool blackout_complete,std::uint64_t now) noexcept {
    using namespace contracts;
    using R=Result<AppliedLightReport>;
    if (!intent.stamp.epoch || intent.protection_latched || intent.terminal_fault)
        return R::failure(Status::conflict);
    if (!intent.requested_on) {
        if (armed || live || !blackout_complete) return R::failure(Status::busy);
        // OFF has no fabricated applied color/effect/brightness preference.
        return R::success(AppliedLightReport{intent.stamp,{}});
    }
    if (!armed || !scene || !live || !scene->applied_revision || !scene->effective_brightness ||
        scene->effective_brightness>intent.preferred_brightness ||
        !live->model_generation || !live->resource_generation) return R::failure(Status::conflict);
    if (now>=live->expires_us) return R::failure(Status::timeout);
    const auto stamp=scene->request_stamp;
    // Conservative: no reporting the old committed scene as the new intent.
    // Require exact current revision as well as epoch and OFF fence.
    if (check_expectation(intent.stamp,{stamp.epoch,stamp.off_fence,stamp.revision})!=Status::ok ||
        check_expectation(live->scene.request,{stamp.epoch,stamp.off_fence,stamp.revision})!=Status::ok ||
        live->scene.applied_revision!=scene->applied_revision ||
        intent.color!=scene->color || intent.effect!=scene->effect) return R::failure(Status::conflict);
    if (auto s=validate_effect(scene->effect);s!=Status::ok) return R::failure(s);
    return R::success(AppliedLightReport{stamp,AppliedLitReport{scene->applied_revision,
        scene->effective_brightness,scene->color,scene->effect.id}});
}

} // namespace luma::app
