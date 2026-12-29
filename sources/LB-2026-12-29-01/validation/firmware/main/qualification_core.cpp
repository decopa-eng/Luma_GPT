#include "qualification_core.hpp"
#include "luma/contracts/preset_catalog.hpp"
#include "luma/effects/basic_effects.hpp"
#include "luma/render/power_governor.hpp"

static_assert(__cplusplus == 202002L, "qualification must use C++20");
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(__cpp_rtti) || defined(__GXX_RTTI)
#error "qualification requires exceptions and RTTI disabled"
#endif

namespace luma::app::qualification {
using namespace contracts;

ScenePreset reference_scene() noexcept {
    ScenePreset scene{231,{255,0,0},{EffectId::gradient,1,{0,0,255}}};
    scene.effect.layout={Geometry::strip,2,{{{3,117,7,true,true},{141,159,8,true,false}}}};
    scene.effect.second_style=SegmentStyle{EffectId::noise,1,{0,255,0},{0,0,255},42,100,{}};
    return scene;
}

Result<ProbeReport> run(ReferenceTarget target,std::span<const std::uint8_t> encoded,
        std::uint64_t elapsed_us) noexcept {
    using R=Result<ProbeReport>;
    using Catalog=PresetCatalog<3>;
    using Governor=render::PowerGovernor<pixels,1>;
    auto device=DeviceCapabilities::reference(target);
    if (!device.ok()) return R::failure(device.status());
    // Do not turn an inventory into a GPIO/admission grant.
    if (device.get()->qualified_pins() || device.get()->nominal().flash_bytes!=4194304U)
        return R::failure(Status::conflict);
    auto catalog=Catalog::empty(); // ephemeral fixture only, never recovery
    auto id=Catalog::create(catalog,encoded,pixels);
    if (!id.ok()) return R::failure(id.status());
    auto scene=Catalog::lookup(catalog,*id.get(),pixels);
    if (!scene.ok()) return R::failure(scene.status());
    const auto patch=scene.get()->patch();
    if (patch.power || !patch.brightness || !*patch.brightness) return R::failure(Status::conflict);
    auto prepared=effects::PreparedBasicEffect::prepare_scene(scene.get()->effect,pixels,scene.get()->color);
    if (!prepared.ok()) return R::failure(prepared.status());
    std::array<FinalRgb8,pixels> frame{};
    const auto brightness=static_cast<std::uint16_t>(std::uint32_t{scene.get()->brightness}*257U);
    const auto rendered=prepared.get()->render_scene(frame.size(),[&](std::size_t i,domain::LinearRgb16 p) noexcept {
        const auto scaled=domain::scale(p,brightness);
        frame[i]={domain::quantize_linear(scaled.r),domain::quantize_linear(scaled.g),domain::quantize_linear(scaled.b)};
    },elapsed_us);
    if (rendered!=Status::ok) return R::failure(rendered);
    // Deliberately artificial coefficients: no board, PSU or strip claim.
    constexpr std::array ports{render::PortBudget{pixels,100,20000,20000,20000,1000000}};
    constexpr render::TotalBudget total{5000,900000};
    auto limited=Governor::limit(frame,ports,total);
    if (!limited.ok()) return R::failure(limited.status());
    if (!limited.get()->after.within_limits) return R::failure(Status::driver_fault);
    // Deterministic non-cryptographic checksum of actual limited bytes.
    std::uint64_t checksum=14695981039346656037ULL;
    for (auto p:frame) for (auto byte:{p.r,p.g,p.b}) checksum=(checksum^byte)*1099511628211ULL;
    return R::success(ProbeReport{checksum,limited.get()->after.total_uA,*id.get(),pixels,limited.get()->scale_unorm16});
}

} // namespace luma::app::qualification
