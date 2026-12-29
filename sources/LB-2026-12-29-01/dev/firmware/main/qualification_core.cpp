#include "qualification_core.hpp"
#include "runtime_root.hpp"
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

namespace {
// Scope-local deny-only test adapters. No SDK, network, GPIO, heap,
// actual time, callback registration or physical release proof. Each logical
// clock read is counted separately; any other adapter call is unexpected.
using Parent=resources::ReservationLedger<4>;
using Credits=resources::ResourceCredits;
using Handle=resources::ReservationHandle;
using Ingress=AudioIngress<2>;

struct DenyBackend {
    mutable std::uint32_t clock_reads{}, denied_calls{};
    [[nodiscard]] std::uint64_t now_us() const noexcept {++clock_reads;return 100;}
    [[nodiscard]] Status deny() const noexcept {++denied_calls;return Status::driver_fault;}
    [[nodiscard]] bool resources_ready() const noexcept {++denied_calls;return false;}
    [[nodiscard]] std::uint64_t idle_low_us() const noexcept {++denied_calls;return 0;}
    [[nodiscard]] std::uint32_t resolution_hz() const noexcept {++denied_calls;return 0;}
    Status register_callbacks(std::uint64_t) noexcept {return deny();}
    Status start(TxToken) noexcept {return deny();}
    platform::ChunkHandoff push(TxToken,std::span<const platform::WireSymbol>,bool) noexcept {
        return {deny(),0};
    }
    Status request_stop(TxToken) noexcept {return deny();}
    Status verify_completion(TxToken) noexcept {return deny();}
    Status verify_stop(TxToken) noexcept {return deny();}
    Status request_detach(std::uint64_t) noexcept {return deny();}
    Status verify_detached(std::uint64_t) noexcept {return deny();}
    Status verify_unbound(Handle,std::uint64_t) noexcept {return deny();}
    Status verify_released(std::uint64_t) noexcept {return deny();}
};
struct DenyNative {
    std::uint32_t calls{};
    Status deny() noexcept {++calls;return Status::driver_fault;}
    Status start_audio(AudioCaptureToken,Ingress&) noexcept {return deny();}
    Status request_audio_stop(AudioCaptureToken) noexcept {return deny();}
    Status verify_audio_stopped(AudioCaptureToken) noexcept {return deny();}
    Status verify_audio_released(AudioCaptureToken) noexcept {return deny();}
    Status verify_audio_readers_detached(AudioCaptureToken) noexcept {return deny();}
    Status verify_audio_unbound(Handle,AudioCaptureToken) noexcept {return deny();}
    Status request_cutoff(std::uint64_t) noexcept {return deny();}
    Status verify_cutoff(std::uint64_t) noexcept {return deny();}
    Status verify_quiescent(std::uint64_t) noexcept {return deny();}
    Status verify_worker_idle(std::uint64_t) noexcept {return deny();}
};
struct DenyAuth {
    std::uint32_t calls{};
    bool permits(const OwnerCommand&) noexcept {++calls;return false;}
};
struct DenyVerifier {
    std::uint32_t calls{};
    template<class Proof>
    bool verify_local_consent(const Proof&,LocalConsentScope) noexcept {++calls;return false;}
    bool still_authorized(LocalConsentScope) noexcept {++calls;return false;}
};
struct DenyAllocator {
    Parent& budget;
    const Credits expected;
    const std::size_t graph_bytes;
    std::uint32_t refusals{}, deallocations{};
    bool exact_charges{true};
    void* allocate(std::size_t bytes,std::size_t alignment) noexcept {
        ++refusals;
        exact_charges=exact_charges && budget.used()==expected && bytes==graph_bytes &&
            alignment && (alignment&(alignment-1U))==0;
        return nullptr;
    }
    void deallocate(void*,std::size_t,std::size_t) noexcept {++deallocations;}
};
using ProbeRoot=RuntimeRoot<1,1,48,4,2,2,6,2,4,2,DenyBackend,DenyNative,DenyVerifier,DenyAuth,DenyAllocator,Parent>;
static_assert(ProbeRoot::graph_bytes()>0 && ProbeRoot::graph_bytes()<=UINT32_MAX);
} // namespace

Result<CompositionProbeReport> run_composition_probe() noexcept {
    using R=Result<CompositionProbeReport>;
    // Synthetic one-pixel host-sized graph and logical disjoint owner masks.
    // Masks are contract lease identities, never GPIO selections or qualified
    // physical resource claims. No graph is constructed (allocator denies all).
    ProbeRoot::Config cfg{};
    cfg.capture={100,20};cfg.intent={20,5};cfg.scene={40,10};
    cfg.external_bytes=37;cfg.resident_cycles=100;cfg.led_mask=1;cfg.mic_mask=2;
    cfg.hz=20000000;cfg.gap=200000;cfg.tx_timeout=1000;cfg.command_ttl=100000;
    cfg.scene_ttl=100000;cfg.local_ttl=100000;cfg.model_generation=1;cfg.brightness=100;
    cfg.color={100,200,255};
    const auto resident=ProbeRoot::resident(cfg);
    if (!resident.ok()) return R::failure(resident.status());
    const auto graph_bytes=static_cast<std::uint32_t>(ProbeRoot::graph_bytes());
    std::uint32_t bytes{};
    if (!checked_add(graph_bytes,cfg.external_bytes,bytes) ||
        *resident.get()!=Credits{bytes,cfg.resident_cycles}) return R::failure(Status::driver_fault);
    cfg.envelope=*resident.get();
    Parent parent{91,cfg.envelope};
    RuntimeDomain domain{6};DenyBackend backend;DenyNative native;DenyVerifier verifier;DenyAuth auth;
    DenyAllocator allocator{parent,cfg.envelope,ProbeRoot::graph_bytes()};
    ProbeRoot first{backend,native,verifier,auth,allocator,parent,domain};
    ProbeRoot second{backend,native,verifier,auth,allocator,parent,domain};
    constexpr std::array<render::PortBudget,1> model{{{1,1,255,255,255,1000}}};
    constexpr render::TotalBudget total{0,1000};
    const auto clean=[&]() noexcept {
        return !first.occupied() && !second.occupied() && !first.epoch() && !second.epoch() &&
            !first.endpoint({ControlTransport::rest,1,1}) && !second.endpoint({ControlTransport::mqtt,1,1}) &&
            !first.local_endpoint(1) && !second.local_endpoint(1) && parent.used()==Credits{} &&
            !backend.denied_calls && !native.calls && !auth.calls && !verifier.calls &&
            !allocator.deallocations && allocator.exact_charges;
    };
    const auto invalid=first.start(ProbeRoot::Config{},model,total);
    if (invalid!=Status::invalid || !clean() || backend.clock_reads || allocator.refusals)
        return R::failure(Status::driver_fault);
    auto undersized=cfg;--undersized.envelope.bytes;
    const auto limited=first.start(undersized,model,total);
    if (limited!=Status::resource_limit || !clean() || backend.clock_reads || allocator.refusals)
        return R::failure(Status::driver_fault);
    const auto refused=first.start(cfg,model,total);
    if (refused!=Status::resource_limit || !clean() || backend.clock_reads!=1 || allocator.refusals!=1)
        return R::failure(Status::driver_fault);
    // Reuse the same parent ledger and stable domain with a distinct root:
    // the first denial must have returned both the charge and domain slot.
    const auto retried=second.start(cfg,model,total);
    if (retried!=Status::resource_limit || !clean() || backend.clock_reads!=2 || allocator.refusals!=2)
        return R::failure(Status::driver_fault);
    return R::success(CompositionProbeReport{graph_bytes,resident.get()->bytes,resident.get()->cycles,
        backend.clock_reads,allocator.refusals,backend.denied_calls+native.calls,
        auth.calls+verifier.calls,allocator.deallocations,allocator.exact_charges,
        invalid,limited,refused,retried});
}

} // namespace luma::app::qualification
