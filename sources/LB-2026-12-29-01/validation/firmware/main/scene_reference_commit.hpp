#pragma once

#include "owner_command_admission.hpp"
#include "luma/control/light_scene_owner.hpp"

namespace luma::app {

// App-private final publication helper. Call only from the actual owner
// after preparing the inactive scene and admitting its resources. Command
// and pending stamp are owned values captured at successful logical commit,
// not adapter-supplied current state. The caller consumes pending exactly
// once; this helper does not grant a queue/lease or create a replay namespace.
// All policy and clock calls are bounded, synchronous, non-reentrant and in
// the same monotonic owner domain. No IO or native authority implied.
struct NoAdditionalSceneGate {
    [[nodiscard]] contracts::Status operator()(std::uint64_t) const noexcept {return contracts::Status::ok;}
};

template<class Scene,class Auth,class Clock,class Gate=NoAdditionalSceneGate>
[[nodiscard]] contracts::Status commit_preset_scene(Scene& scene,
        const control::PreparedLightScene& prepared,const OwnerCommand& command,
        contracts::ControlStamp pending,Auth& auth,Clock& clock,Gate gate={}) noexcept {
    static_assert(noexcept(gate(std::uint64_t{})));
    using contracts::Status;
    if (command.preset.empty() || !valid_preset_reference(command)) return Status::invalid;
    if (command.epoch!=pending.epoch) return Status::conflict;
    if constexpr (requires { auth.permits_preset(command); }) {
        static_assert(noexcept(auth.permits(command)) && noexcept(auth.permits_preset(command)) && noexcept(clock.now_us()));
        return scene.commit_preset_at_boundary(prepared,pending,command.preset,command.patch,[&]() noexcept {
            const auto before=clock.now_us();
            if (before>=command.expires_us) return Status::timeout;
            if (!auth.permits(command) || !auth.permits_preset(command)) return Status::unauthorized;
            const auto after=clock.now_us();
            if (after<before) return Status::conflict;
            if (after>=command.expires_us) return Status::timeout;
            return gate(after);
        });
    }
    return Status::unauthorized;
}

} // namespace luma::app
