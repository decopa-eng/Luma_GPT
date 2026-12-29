#pragma once

#include "runtime_control.hpp"
#include "applied_light_observation.hpp"
#include "restartable_audio_port.hpp"
#include "audio_feature_consumer.hpp"
#include "luma/effects/basic_effects.hpp"
#include "luma/contracts/scene_preset.hpp"
#include <memory>
#include <new>

namespace luma::app {

// One application lifetime domain, outside all replaceable runtime graphs.
// Holds the exclusive root slot and monotonic runtime/capture high-water mark.
// Protection notification is sticky across root objects in this domain.
class RuntimeDomain final {
    template<std::size_t,std::size_t,std::uint16_t,std::uint32_t,std::uint32_t,
             std::size_t,std::size_t,std::size_t,std::size_t,std::size_t,
             class,class,class,class,class,class,bool> friend class RuntimeRoot;
public:
    explicit RuntimeDomain(std::uint64_t seed) noexcept : epochs_(seed) {}
    RuntimeDomain(const RuntimeDomain&)=delete;
    RuntimeDomain& operator=(const RuntimeDomain&)=delete;
private:
    [[nodiscard]] bool acquire(const void* owner) noexcept {
        if (owner_ || protection_.load(std::memory_order_acquire)) return false;
        owner_=owner;return true;
    }
    void release(const void* owner) noexcept {if (owner_==owner) owner_=nullptr;}
    EpochIssuer epochs_;
    const void* owner_{};
    std::atomic<std::uint32_t> protection_{0};
};

// Stable supervisor, owned by the one application task. Its lifetime extends
// through every endpoint and native invocation; never destroy it while occupied.
// Backend/native/auth/verifier/allocator/budget/domain outlive supervisor.
// Allocator is bounded, synchronous, non-reentrant: allocate(size,alignment)
// returns null or suitably aligned storage; deallocate is infallible after
// destruction. Native proof must hold through destruction, not just one poll.
// The parent budget charges an envelope, the inner ledger subdivides it;
// they are NOT additive measurements. Persistent supervisor/adapter storage
// outside the envelope must be charged separately by the system owner.
template<std::size_t Pixels,std::size_t Ports,std::uint16_t Chunk,
         std::uint32_t Inbox,std::uint32_t Drain,std::size_t Hops,std::size_t Slots,
         std::size_t Queue,std::size_t Normal,std::size_t SafetyRecords,
         class Backend,class Native,class Verifier,class Auth,class Allocator,class ParentBudget,bool PresetReferences=false>
class RuntimeRoot final {
    using Status=contracts::Status;
    using Credits=resources::ResourceCredits;
    using Handle=resources::ReservationHandle;
    using Ledger=resources::ReservationLedger<Slots>;
    using Issuer=resources::ExclusiveLeaseTable<Slots,std::uint64_t,true>;
    using Audio=RestartableAudioPort<AudioIngress<Hops>,Native>;
    using Authority=LocalConsentAuthority<Verifier>;
    using Safety=MaintenanceInterlock<Issuer,Audio,Authority>;
    using Consumer=AudioFeatureConsumer<Audio,Safety>;
    using Port=LeasedOutputPort<Issuer,Backend>;
    using Output=OutputOwner<Pixels,Ports,Chunk,Inbox,Drain,Port>;
    using Scheduler=RuntimeScheduler<Output,Port,Safety>;
    using Control=RuntimeControl<Queue,Normal,SafetyRecords,Output,Port,Safety,Authority,Auth,Ledger,PresetReferences>;
public:
    struct Config {
        Credits envelope, capture, intent, scene;
        std::uint32_t external_bytes, resident_cycles, led_mask, mic_mask, hz;
        std::uint64_t gap, tx_timeout, command_ttl, scene_ttl, local_ttl, model_generation;
        std::uint8_t brightness;
        contracts::Rgb8 color;
        // Explicit trusted configuration; zero age disables modulation.
        render::AudioModulationConfig modulation{};
        std::uint64_t audio_age_us{};
    };
private:
    struct Graph {
        const Config cfg;
        const std::uint64_t epoch;
        Ledger ledger;
        Issuer issuer;
        Audio audio;
        Authority authority;
        Safety safety;
        std::optional<Port> port;
        std::optional<Output> output;
        std::optional<Scheduler> scheduler;
        std::optional<Control> control;
        std::optional<LocalConsentScope> pending;
        std::optional<LocalConsentScope> capture;
        std::optional<Consumer> consumer;
        std::optional<render::OutputAdmission> consumer_scene;
        // Two small prepared metadata slots, never two pixel buffers. Both
        // are resident in the Graph envelope, with old/new logical credits.
        std::array<std::optional<effects::PreparedBasicEffect>,2> effects;
        std::size_t active_effect{};
        std::optional<render::FrameSceneKey> effect_key;
        std::uint64_t effect_origin_us{};
        std::uint64_t retire_deadline{},retire_observed{};
        bool pending_startable{};
        Graph(const Config& c,std::uint64_t e,std::uint64_t now,Native& n,Verifier& v) noexcept
            : cfg(c),epoch(e),ledger(e,c.envelope),issuer(ledger,c.led_mask|c.mic_mask),audio(n,e,c.capture),
              authority(v,e,c.local_ttl,now),safety(issuer,audio,e,authority) {}
    };
    // One producer at a time. Stable gate protects the graph pointer, even
    // rejected invocations after retirement. Old-epoch callbacks are rejected.
    static constexpr std::uint32_t running=1,closed=2,fault=4;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    class TransportEndpoint final {
        friend class RuntimeRoot;
        RuntimeRoot* root_;
        const std::uint64_t epoch_;
        const CommandPeer peer_;
        TransportEndpoint(RuntimeRoot& r,std::uint64_t e,CommandPeer peer) noexcept : root_(&r),epoch_(e),peer_(peer) {}
    public:
        // Owner-task only; native network tasks must enqueue typed commands.
        // Epoch/transport binding is not authentication; live Auth still runs.
        [[nodiscard]] AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) const noexcept {
            if (c.epoch!=epoch_ || c.peer.transport!=peer_.transport || c.peer.principal!=peer_.principal ||
                c.peer.session!=peer_.session) return {Status::conflict};
            return root_->submit(epoch_,c,id);
        }
        // Decode data only on the owner task. The resulting normal light
        // command still passes endpoint binding, live auth, TTL, replay and
        // the existing resource/scene transaction. No power or mic operation.
        [[nodiscard]] AdmissionReceipt submit_preset(std::span<const std::uint8_t> bytes,
                std::uint64_t expires,std::optional<std::uint64_t> revision,std::uint64_t id) const noexcept {
            // Format validation is bounded; real output capacity is checked
            // by the common owner after authorization.
            auto p=contracts::ScenePresetCodec::decode(bytes,std::numeric_limits<std::uint32_t>::max());
            if (!p.ok()) return {p.status()};
            return submit({peer_,CommandOperation::light,epoch_,expires,revision,p.get()->patch()},id);
        }
    };
    class LocalEndpoint final {
        friend class RuntimeRoot;
        RuntimeRoot* root_;
        const std::uint64_t epoch_,session_;
        LocalEndpoint(RuntimeRoot& r,std::uint64_t e,std::uint64_t s) noexcept : root_(&r),epoch_(e),session_(s) {}
    public:
        // Trusted local event adapter only. The scope is not the proof.
        [[nodiscard]] auto prepare(std::uint64_t event) const noexcept {return root_->prepare_local(epoch_,session_,event);}
        template<class Proof>
        [[nodiscard]] Status start(const Proof& proof) const noexcept {return root_->start_local(epoch_,session_,proof);}
        [[nodiscard]] Status mute() const noexcept {return root_->mute_local(epoch_);}
    };
    RuntimeRoot(Backend& b,Native& n,Verifier& v,Auth& a,Allocator& alloc,ParentBudget& budget,RuntimeDomain& domain) noexcept
        : backend_(b),native_(n),verifier_(v),auth_(a),allocator_(alloc),budget_(budget),domain_(domain) {}
    static_assert(noexcept(std::declval<Allocator&>().allocate(std::size_t{},std::size_t{})) &&
                  noexcept(std::declval<Allocator&>().deallocate(nullptr,std::size_t{},std::size_t{})));
    RuntimeRoot(const RuntimeRoot&)=delete;
    RuntimeRoot& operator=(const RuntimeRoot&)=delete;
    [[nodiscard]] static constexpr std::size_t graph_bytes() noexcept {return sizeof(Graph);}
    [[nodiscard]] static constexpr auto resident(const Config& c) noexcept {
        // Include all optional storage, padding, local pending metadata and
        // actual resident audio storage exactly once, plus external costs.
        return runtime_credits<Graph>(c.external_bytes,c.resident_cycles);
    }
    [[nodiscard]] bool occupied() const noexcept {return charge_.has_value();}
    [[nodiscard]] std::uint64_t epoch() const noexcept {return graph_?graph_->epoch:0;}
    // Issued by trusted composition to an authenticated adapter; endpoint
    // binding itself does not prove ACL or session liveness.
    [[nodiscard]] std::optional<TransportEndpoint> endpoint(CommandPeer peer) noexcept {
        const auto t=peer.transport;
        if (!graph_ || !graph_->control || graph_->scheduler->phase()!=RuntimePhase::running || !peer.principal || !peer.session ||
            (t!=ControlTransport::rest && t!=ControlTransport::websocket && t!=ControlTransport::mqtt && t!=ControlTransport::home_assistant)) return {};
        return TransportEndpoint(*this,graph_->epoch,peer);
    }
    [[nodiscard]] std::optional<LocalEndpoint> local_endpoint(std::uint64_t session) noexcept {
        if (!graph_ || !graph_->control || !session) return {};
        return LocalEndpoint(*this,graph_->epoch,session);
    }
    [[nodiscard]] Status start(const Config& c,std::span<const render::PortBudget> model,render::TotalBudget total) noexcept {
        if (occupied() || domain_.protection_.load(std::memory_order_acquire)) return Status::conflict;
        if (!c.led_mask || !c.mic_mask || (c.led_mask&c.mic_mask) || !c.hz || !c.gap || !c.tx_timeout ||
            !c.command_ttl || !c.scene_ttl || !c.local_ttl || !c.model_generation || !c.brightness ||
            !c.capture.bytes || !c.capture.cycles || !c.intent.bytes || !c.intent.cycles || !c.scene.bytes || !c.scene.cycles) return Status::invalid;
        if (c.audio_age_us && !render::AudioModulator(c.modulation).configured()) return Status::invalid;
        auto cost=resident(c);
        if (!cost.ok() || cost.get()->bytes>c.envelope.bytes || cost.get()->cycles>c.envelope.cycles) return Status::resource_limit;
        const auto now=backend_.now_us();std::uint64_t expires{};
        if (!contracts::checked_add(now,std::uint64_t{1},expires)) return Status::resource_limit;
        if (!domain_.acquire(this)) return Status::conflict;
        auto e=domain_.epochs_.next();if (!e.ok()) {domain_.release(this);return e.status();}
        auto h=budget_.reserve(c.envelope,now,expires);if (!h.ok()) {domain_.release(this);return h.status();}
        if (auto s=budget_.commit(*h.get(),now);s!=Status::ok) {
            if (budget_.cancel(*h.get())==Status::ok) {domain_.release(this);return s;}
            charge_=*h.get();signal_protection();return Status::driver_fault;
        }
        charge_=*h.get();
        void* mem=allocator_.allocate(sizeof(Graph),alignof(Graph));
        if (!mem) return release_charge(Status::resource_limit);
        if (reinterpret_cast<std::uintptr_t>(mem)%alignof(Graph)) {
            allocator_.deallocate(mem,sizeof(Graph),alignof(Graph));return release_charge(Status::invalid);
        }
        graph_=::new(mem) Graph(c,*e.get(),now,native_,verifier_);
        auto& g=*graph_;
        auto led=g.issuer.claim(c.led_mask,*cost.get(),now,expires);
        if (!led.ok()) {destroy_graph();return release_charge(led.status());} // no native attach yet
        g.port.emplace(g.issuer,backend_,*led.get(),g.epoch,3);
        g.output.emplace(*g.port,g.epoch,1,2,3,now,c.hz,led.get()->sequence,Output::storage_bytes());
        g.scheduler.emplace(*g.output,*g.port,g.safety,g.epoch,now,c.gap,c.tx_timeout);
        g.control.emplace(*g.output,*g.port,g.safety,g.authority,*g.scheduler,auth_,g.ledger,g.epoch,now,
            c.command_ttl,c.scene_ttl,c.model_generation,c.intent,c.scene,c.brightness,c.color);
        // Failure before any native callback registration is synchronous.
        if (!g.control->bound()) {destroy_graph();return release_charge(Status::conflict);}
        constexpr auto counted=sizeof(Output)+sizeof(Port)+sizeof(Scheduler)+sizeof(Audio);
        static_assert(sizeof(Graph)>=counted && sizeof(Graph)-counted<=UINT32_MAX);
        std::uint32_t external{};
        if (!contracts::checked_add(c.external_bytes,static_cast<std::uint32_t>(sizeof(Graph)-counted),external)) {
            destroy_graph();return release_charge(Status::resource_limit);
        }
        if (domain_.protection_.load(std::memory_order_acquire)) {destroy_graph();return release_charge(Status::conflict);}
        gate_.store(0,std::memory_order_release); // publish initialized graph before registration
        const auto s=g.scheduler->activate(c.led_mask,external,c.resident_cycles);
        if (s!=Status::ok) {g.control->protect();close_gate();return s;} // ambiguous native attach: retain graph AND charge
        const auto installed=g.scheduler->install_model(c.model_generation,model,total);
        if (installed!=Status::ok || !healthy()) {g.control->protect();close_gate();return installed==Status::ok?Status::driver_fault:installed;}
        return Status::ok;
    }
    // Trusted native entry; never exposes the graph or owner objects.
    [[nodiscard]] Status deliver(platform::NativeOutputEvent e) noexcept {
        std::uint32_t expected=0;
        if (!gate_.compare_exchange_strong(expected,running,std::memory_order_acq_rel)) {
            if (expected==running) gate_.fetch_or(fault,std::memory_order_acq_rel);
            return Status::conflict;
        }
        auto& g=*graph_; // acquired publication; destruction requires closed+drained
        const auto s=e.token.epoch==g.epoch?g.port->deliver(e,[&](platform::NativeOutputEvent v) noexcept {return g.output->publish(v);}):Status::conflict;
        gate_.fetch_and(~running,std::memory_order_acq_rel);return s;
    }
    // Independent physical protection remains mandatory; sticky notification
    // on the stable supervisor cannot be lost across runtime replacement.
    void signal_protection() noexcept {domain_.protection_.store(1,std::memory_order_release);}
    [[nodiscard]] Status step() noexcept {
        if (!graph_) return Status::conflict;
        (void)healthy();auto& g=*graph_;cleanup_pending(g);
        const auto live=g.control->live();
        // Bind a single resident consumer to an exact currently authorized
        // capture and committed scene. Never carry smoothing across epochs.
        if (g.cfg.audio_age_us && live && g.capture &&
            g.safety.accepts_audio(g.capture->token,g.capture->lease,g.audio)) {
            if (!g.consumer || g.consumer_scene!=live) {
                g.consumer.emplace(g.audio,g.safety,g.capture->token,g.capture->lease,*live,g.cfg.modulation,g.cfg.audio_age_us);
                g.consumer_scene=live;
            }
            return g.control->step_modulated(*g.consumer);
        }
        g.consumer.reset();g.consumer_scene.reset();
        return g.control->step();
    }
    [[nodiscard]] Status dispatch() noexcept {return healthy()?graph_->control->dispatch():Status::conflict;}
    [[nodiscard]] Status commit_scene(std::uint8_t effective) noexcept {
        if (!healthy()) return Status::conflict;
        auto& g=*graph_;const auto next=1U-g.active_effect;
        static_assert(Pixels>0 && Pixels<=UINT32_MAX);
        const auto r=g.control->commit_scene_with(effective,[&](const control::LightIntentSnapshot& s) noexcept {
            auto p=effects::PreparedBasicEffect::prepare_scene(s.effect,static_cast<std::uint32_t>(Pixels),s.color);
            if (!p.ok()) return p.status();
            g.effects[next].emplace(std::move(*p.get()));return Status::ok;
        },[&](const control::AppliedLightScene& s,std::uint64_t committed_at) noexcept {
            g.effects[g.active_effect].reset();g.active_effect=next;
            const render::FrameSceneKey key{s.request_stamp,s.applied_revision};
            if (g.effect_key!=key) g.effect_origin_us=committed_at;
            g.effect_key=key;
        },[&]() noexcept {g.effects[next].reset();},[&]() noexcept {return healthy();});
        if (!healthy() && r==Status::ok) return Status::conflict;
        return r;
    }
    [[nodiscard]] auto intent() const noexcept {
        using S=control::LightIntentSnapshot;
        return graph_?std::optional<S>{graph_->control->intent()}:std::optional<S>{};
    }
    // Cold observation on the serialized owner task, not a transport endpoint.
    // Read authorization and publication lifetime belong to the outer adapter.
    // Logical applied/eligible light is not TX or optical illumination proof.
    [[nodiscard]] contracts::Result<contracts::AppliedLightReport> applied_light_report(std::uint64_t runtime_epoch) const noexcept {
        using R=contracts::Result<contracts::AppliedLightReport>;
        const auto ready=[&]() noexcept {
            return runtime_epoch && graph_ && graph_->epoch==runtime_epoch &&
                graph_->control && graph_->control->bound() && graph_->output && graph_->scheduler &&
                graph_->scheduler->phase()==RuntimePhase::running && !graph_->scheduler->faulted() &&
                !domain_.protection_.load(std::memory_order_acquire) &&
                !(gate_.load(std::memory_order_acquire)&(closed|fault));
        };
        if (!ready()) return R::failure(Status::conflict);
        const auto& g=*graph_;const auto& out=*g.output;
        const auto before=backend_.now_us();
        const auto intent=g.control->intent();
        const auto scene=g.control->last_scene();
        const auto live=g.control->live();
        const auto now=backend_.now_us();
        if (now<before || out.phase()==contracts::TxPhase::quarantined ||
            out.driver_phase()==contracts::TxPhase::quarantined) return R::failure(Status::conflict);
        if (intent.requested_on && (!live || !g.effects[g.active_effect] || g.effect_key!=live->scene))
            return R::failure(Status::conflict);
        const bool blackout_complete=!out.blackout_pending() &&
            out.phase()==contracts::TxPhase::free && out.driver_phase()==contracts::TxPhase::free;
        auto report=observe_applied_light(intent,scene,live,out.armed() && !out.blackout_pending(),blackout_complete,now);
        if (!ready()) return R::failure(Status::conflict);
        return report;
    }
    // Owner-task observation only; catalog owner must supply its current ready
    // stamp, and the transport still owns read authorization/publication.
    // No endpoint exposes this method or asserts physical light state.
    [[nodiscard]] bool selection_report_ready(std::uint64_t runtime_epoch) const noexcept {
        if constexpr (!PresetReferences) return false;
        return graph_ && graph_->epoch==runtime_epoch && graph_->control && graph_->scheduler->phase()==RuntimePhase::running &&
            !graph_->scheduler->faulted() && !domain_.protection_.load(std::memory_order_acquire) &&
            !(gate_.load(std::memory_order_acquire)&(closed|fault));
    }
    [[nodiscard]] contracts::PresetReference reported_selection(std::uint64_t epoch,std::uint64_t generation) const noexcept {
        if (!selection_report_ready(this->epoch())) return {};
        return graph_->control->reported_selection(epoch,generation);
    }
    // Trusted owner call only; endpoints never expose reconciliation.
    template<class Access,class Request>
    [[nodiscard]] Status reconcile_selection(Access& access,Request request) noexcept {
        if constexpr (!PresetReferences) return Status::unsupported;
        if (!healthy() || request.runtime_epoch!=graph_->epoch) return Status::conflict;
        return graph_->control->reconcile_selection(access,request,[&]() noexcept {return healthy();});
    }
    [[nodiscard]] auto live() const noexcept {return graph_?graph_->control->live():std::optional<render::OutputAdmission>{};}
    // Render only the historical scene matching the current live admission,
    // not the newest pending intent. Prepared state is owned by the graph.
    [[nodiscard]] Status render_frame() noexcept {
        if (!healthy()) return Status::conflict;
        auto& g=*graph_;auto& c=*g.control;
        const auto live=c.live();const auto scene=c.last_scene();
        if (!live || !scene || live->scene!=render::FrameSceneKey{scene->request_stamp,scene->applied_revision}) return Status::conflict;
        if (g.output->phase()!=contracts::TxPhase::free || g.output->driver_phase()!=contracts::TxPhase::free) return Status::busy;
        const auto& effect=g.effects[g.active_effect];
        if (!effect || g.effect_key!=live->scene) return Status::conflict;
        const auto weight=static_cast<std::uint16_t>(std::uint32_t{scene->effective_brightness}*257U);
        auto t=c.poll();if (!t.ok()) return t.status();
        const auto elapsed=t.get()->start_us>=g.effect_origin_us?t.get()->start_us-g.effect_origin_us:0;
        return c.prepare_generated(*t.get(),*live,[&](std::span<contracts::FinalRgb8> out) noexcept {
            return effect->render_scene(out.size(),[&](std::size_t i,domain::LinearRgb16 p) noexcept {
                const auto scaled=domain::scale(p,weight);
                out[i]={domain::quantize_linear(scaled.r),domain::quantize_linear(scaled.g),domain::quantize_linear(scaled.b)};
            },elapsed);
        });
    }
    [[nodiscard]] std::optional<render::PacingStats> pacing_stats() const noexcept {
        return graph_ && graph_->output?std::optional<render::PacingStats>{graph_->output->pacing_stats()}:std::nullopt;
    }

private:
    // Trusted local adapter reserves an exact scope before authenticating it.
    // One pending claim maximum. Failed proof/expiry/mute consumes this attempt;
    // absence rollback is separately polled, never assumed from the failure.
    [[nodiscard]] contracts::Result<LocalConsentScope> prepare_local(std::uint64_t epoch,std::uint64_t session,std::uint64_t event) noexcept {
        using R=contracts::Result<LocalConsentScope>;
        if (!graph_ || epoch!=graph_->epoch || !healthy() || !graph_->scheduler->control_ready()) return R::failure(Status::conflict);
        auto& g=*graph_;cleanup_pending(g);
        if (g.pending) return R::failure(Status::busy);
        const auto now=backend_.now_us();std::uint64_t expiry{};
        if (!session || !event || !contracts::checked_add(now,g.cfg.local_ttl,expiry)) return R::failure(Status::invalid);
        auto e=domain_.epochs_.next();if (!e.ok()) return R::failure(e.status());
        auto h=g.issuer.claim(g.cfg.mic_mask,g.cfg.capture,now,expiry);if (!h.ok()) return R::failure(h.status());
        g.pending=LocalConsentScope{session,event,g.authority.generation(),{g.epoch,*e.get()},*h.get(),g.cfg.mic_mask,g.cfg.capture,expiry};
        g.pending_startable=true;return R::success(LocalConsentScope{*g.pending});
    }
    template<class Proof>
    [[nodiscard]] Status start_local(std::uint64_t epoch,std::uint64_t session,const Proof& proof) noexcept {
        if (!graph_ || epoch!=graph_->epoch || !healthy() || !graph_->scheduler->control_ready()) return Status::conflict;
        auto& g=*graph_;cleanup_pending(g);
        if (!g.pending || !g.pending_startable || g.pending->local_session!=session) return Status::conflict;
        g.pending_startable=false;
        const auto s=g.control->start_local(proof,*g.pending);
        if (s==Status::ok) {g.consumer.reset();g.consumer_scene.reset();g.capture=g.pending;}
        cleanup_pending(g);return s;
    }
    [[nodiscard]] Status mute_local(std::uint64_t epoch) noexcept {
        if (!graph_ || epoch!=graph_->epoch) return Status::conflict;
        auto& g=*graph_;g.pending_startable=false;
        const auto s=g.control->mute_local();cleanup_pending(g);return s;
    }
public:
    [[nodiscard]] Status begin_retire(std::uint64_t deadline) noexcept {
        if (!healthy()) return Status::conflict;
        auto& g=*graph_;const auto s=g.scheduler->request_maintenance(deadline,true);
        if (s==Status::ok) {g.retire_deadline=deadline;g.retire_observed=backend_.now_us();}
        if (g.scheduler->phase()==RuntimePhase::draining) {g.pending_startable=false;close_gate();cleanup_pending(g);}
        return s;
    }
    // One bounded progress attempt. Faults retain the occupied slot/envelope;
    // no destructive recovery or automatic restart in this contract.
    [[nodiscard]] Status retire_step() noexcept {
        if (!graph_) return Status::conflict;
        auto& g=*graph_;(void)healthy();cleanup_pending(g);
        if (g.scheduler->phase()==RuntimePhase::draining) {
            const auto s=g.control->step();if (s!=Status::busy) return s;
            if (auto r=g.scheduler->enter_maintenance();r!=Status::ok) return r;
        }
        if (g.scheduler->phase()==RuntimePhase::maintenance) {
            if (auto r=g.scheduler->retire();r!=Status::ok) return r;
        }
        if (g.scheduler->phase()!=RuntimePhase::retired || g.scheduler->faulted()) return Status::conflict;
        close_gate();
        if (!retire_clock(g)) return Status::timeout;
        if ((gate_.load(std::memory_order_acquire)&running)!=0 || g.pending) return Status::busy;
        if (auto s=g.control->retire_after_runtime();s!=Status::ok) return s;
        if (g.ledger.used()!=Credits{} || g.safety.verify_cutoff(g.epoch)!=Status::ok ||
            g.safety.verify_audio_stopped(g.epoch)!=Status::ok || g.safety.verify_quiescent(g.epoch)!=Status::ok ||
            native_.verify_worker_idle(g.epoch)!=Status::ok) return Status::busy;
        if (!healthy()) return Status::driver_fault;
        if (!retire_clock(g)) return Status::timeout;
        destroy_graph();return release_charge(Status::ok);
    }
private:
    [[nodiscard]] bool retire_clock(Graph& g) noexcept {
        const auto now=backend_.now_us();
        if (!g.retire_deadline || now<g.retire_observed || now>=g.retire_deadline) {g.control->protect();return false;}
        g.retire_observed=now;return true;
    }
    [[nodiscard]] bool healthy() noexcept {
        if (!graph_) return false;
        if (domain_.protection_.load(std::memory_order_acquire) || (gate_.load(std::memory_order_acquire)&fault)) {
            graph_->control->protect();close_gate();return false;
        }
        if (graph_->scheduler->faulted()) {close_gate();return false;}
        return true;
    }
    [[nodiscard]] AdmissionReceipt submit(std::uint64_t e,OwnerCommand c,std::uint64_t id) noexcept {
        if (!graph_ || e!=graph_->epoch) return {Status::conflict};
        (void)healthy();
        auto r=graph_->control->submit(c,id);
        // Historical receipt is not another mute. Actual authority
        // generation change also invalidates a pending claim on stop failure.
        if (c.operation==CommandOperation::mic_mute) {
            if (r.status==Status::ok && !r.duplicate) graph_->pending_startable=false;
            cleanup_pending(*graph_);
        }
        return r;
    }
    void cleanup_pending(Graph& g) noexcept {
        if (!g.pending) return;
        const auto s=*g.pending;
        if (g.safety.audio_binding_matches(s.token,s.lease,g.audio)) {g.pending.reset();return;}
        if (g.pending_startable && g.authority.generation()==s.expected_generation &&
            backend_.now_us()<s.expires_us && g.scheduler->phase()==RuntimePhase::running) return;
        g.pending_startable=false;
        if (g.safety.rollback_audio_claim({s.token,s.lease,0,s.expires_us})==Status::ok) g.pending.reset();
    }
    void close_gate() noexcept {gate_.fetch_or(closed,std::memory_order_acq_rel);}
    void destroy_graph() noexcept {
        auto* p=graph_;std::destroy_at(p);graph_=nullptr;
        allocator_.deallocate(p,sizeof(Graph),alignof(Graph)); // charge still held
    }
    [[nodiscard]] Status release_charge(Status result) noexcept {
        if (budget_.release(*charge_)!=Status::ok) return Status::driver_fault;
        charge_.reset();domain_.release(this);return result;
    }
    Backend& backend_;Native& native_;Verifier& verifier_;Auth& auth_;Allocator& allocator_;ParentBudget& budget_;RuntimeDomain& domain_;
    Graph* graph_{};
    std::optional<Handle> charge_;
    std::atomic<std::uint32_t> gate_{closed};
};

} // namespace luma::app
