#pragma once

#include "runtime_scheduler.hpp"
#include "local_consent_authority.hpp"
#include "ledger_light_commit.hpp"
#include "scoped_request_admission.hpp"
#include "scene_reference_commit.hpp"
#include "luma/control/light_scene_owner.hpp"

namespace luma::app {

// Owner task facade. Native callbacks still use the exact port/output sink;
// adapters only get submit, never the owned intent/scene/ledger commit objects.
// All references outlive this composition. No native identity or allocator
// attestation is implied. Renderer supplies final codes, not user RGB codes.
template<std::size_t Queue,std::size_t Normal,std::size_t SafetyRecords,
         class Output,class Port,class Interlock,class Authority,class Auth,class Ledger,bool PresetReferences=false>
class RuntimeControl final {
    using Status=contracts::Status;
    using Intent=control::LightIntentOwner<>;
    using Scheduler=RuntimeScheduler<Output,Port,Interlock>;
    using Handle=resources::ReservationHandle;
    using Live=std::optional<render::OutputAdmission>;
    struct Pending {OwnerCommand command; contracts::ControlStamp stamp;};
    struct StoredPending {StoredOwnerCommand command; contracts::ControlStamp stamp;};
    struct Commit {
        RuntimeControl& self;
        static constexpr bool supports_preset_reference=PresetReferences;
        static constexpr bool supports_manual_reference=PresetReferences;
        [[nodiscard]] Status apply(Intent& owner,const OwnerCommand& c,contracts::CommandExpectation e,
                                   std::uint64_t) noexcept {
            if (!self.ready()) return Status::conflict;
            if (!self.auth_.permits(c) || !permits_preset_reference<Commit>(self.auth_,c)) return Status::unauthorized;
            if (!self.ready()) return Status::conflict;
            if (c.operation==CommandOperation::preset_manual && self.pending_) return Status::busy;
            const auto s=self.logical_.apply(owner,c,e,self.port_.now_us());
            if (s==Status::ok) self.pending_=StoredPending{StoredOwnerCommand(c),owner.snapshot().stamp};
            return s;
        }
    };
    struct SceneTransaction {
        bool& active;
        explicit SceneTransaction(bool& flag) noexcept : active(flag) {active=true;}
        ~SceneTransaction() {active=false;}
        SceneTransaction(const SceneTransaction&)=delete;
        SceneTransaction& operator=(const SceneTransaction&)=delete;
    };
    struct Mute {RuntimeControl& self; [[nodiscard]] Status mute() noexcept {return self.mute_local();}};
public:
    RuntimeControl(Output& output,Port& port,Interlock& safety,Authority& authority,Scheduler& scheduler,
                   Auth& auth,Ledger& ledger,std::uint64_t epoch,std::uint64_t origin,
                   std::uint64_t command_ttl,std::uint64_t scene_ttl,std::uint64_t model_generation,
                   resources::ResourceCredits intent_cost,resources::ResourceCredits scene_cost,
                   std::uint8_t brightness,contracts::Rgb8 color) noexcept
        : output_(output),port_(port),safety_(safety),authority_(authority),scheduler_(scheduler),auth_(auth),ledger_(ledger),
          intent_(epoch,brightness,color,Output::pixel_capacity()),scene_(intent_),logical_(intent_,ledger,intent_cost),commit_{*this},mute_{*this},
          gateway_(intent_,auth,commit_,mute_,origin,command_ttl),scene_cost_(scene_cost),scene_ttl_(scene_ttl),
          model_generation_(model_generation),bound_(ledger.incarnation()==epoch && safety.matches_ledger(ledger) && scheduler.matches_consent(authority) && scheduler.bind_control(this,output,port,safety,epoch)) {}
    RuntimeControl(const RuntimeControl&)=delete;
    RuntimeControl& operator=(const RuntimeControl&)=delete;
    [[nodiscard]] bool bound() const noexcept {return bound_;}
    [[nodiscard]] auto intent() const noexcept {return intent_.snapshot();}
    [[nodiscard]] auto last_scene() const noexcept {return scene_.last_committed();}
    [[nodiscard]] auto last_committed_selection() const noexcept {return scene_.last_committed_selection();}
    [[nodiscard]] contracts::PresetReference reported_selection(std::uint64_t epoch,std::uint64_t generation) const noexcept {
        return scene_.reported_selection(epoch,generation);
    }
    [[nodiscard]] std::size_t queued() const noexcept {return gateway_.size();}
    [[nodiscard]] Live live() const noexcept {
        const auto s=scene_.eligible_lit_scene();
        if (!bound_ || !s || !live_ || !output_.armed() || port_.now_us()>=live_->expires_us) return {};
        if (live_->scene!=render::FrameSceneKey{s->request_stamp,s->applied_revision}) return {};
        return live_;
    }
    [[nodiscard]] AdmissionReceipt submit(OwnerCommand c,std::uint64_t id) noexcept {
        if (!bound_) return {Status::conflict};
        const bool normal=(c.operation==CommandOperation::light || c.operation==CommandOperation::preset_manual) && c.patch.power!=contracts::PowerIntent::off && c.patch.brightness!=0;
        if (normal && (scene_transaction_ || !ready())) return {Status::conflict};
        const auto before=intent_.snapshot().stamp.off_fence;
        auto r=gateway_.submit(c,id,port_.now_us());
        if (intent_.snapshot().stamp.off_fence!=before) blackout();
        if (intent_.snapshot().terminal_fault) fail_closed();
        return r;
    }
    [[nodiscard]] Status dispatch() noexcept {
        if (scene_transaction_) return Status::busy;
        if (!ready()) return Status::conflict;
        const auto s=gateway_.dispatch(port_.now_us());
        if (logical_.faulted() || intent_.snapshot().terminal_fault) fail_closed();
        return s;
    }
    // Local proof only; this method is not a transport operation. Caller owns
    // unbound claim cleanup; native stop/release/reader proof remains external.
    template<class Proof>
    [[nodiscard]] Status start_local(const Proof& proof,LocalConsentScope scope) noexcept {
        if (scene_transaction_) return Status::busy;
        if (!ready()) return Status::conflict;
        auto g=authority_.issue(proof,scope,port_.now_us());
        if (!g.ok()) return g.status();
        return authority_.start_capture(scheduler_,*g.get(),scope.mask,scope.minimum,port_.now_us());
    }
    [[nodiscard]] Status mute_local() noexcept {
        return bound_?authority_.mute(safety_):Status::conflict;
    }
    void protect() noexcept {if (bound_) fail_closed();}
    // Metadata retirement only after the real scheduler's held runtime proof.
    // Never free scene credits on a timeout, fault or bare stop request.
    [[nodiscard]] Status retire_after_runtime() noexcept {
        if (scene_transaction_) return Status::busy;
        if (!bound_ || scheduler_.faulted()) return Status::conflict;
        if (scheduler_.phase()!=RuntimePhase::retired || !scheduler_.released() ||
            output_.phase()!=contracts::TxPhase::free || output_.driver_phase()!=contracts::TxPhase::free) return Status::busy;
        close_intent();
        if (scene_credit_) {
            if (ledger_.release(*scene_credit_)!=Status::ok) return Status::driver_fault;
            scene_credit_.reset();
        }
        return logical_.retire();
    }
    // Commit only between frames: no ready, driver-owned or quarantined TX.
    // Busy retains pending command until expiry; any rejected transaction
    // consumes it. Scene reservation is logical metadata, not DMA allocation.
    [[nodiscard]] Status commit_scene(std::uint8_t effective) noexcept {
        return commit_scene_with(effective,[](control::LightIntentSnapshot) noexcept {return Status::ok;},
            [](control::AppliedLightScene) noexcept {},[]() noexcept {});
    }
    // Trusted owner-only synchronous hooks. Prepare owns the inactive effect
    // slot while old scene credit is held; publish is infallible and destroys
    // the old prepared state before old credit can be released.
    struct NoAdditionalRootGate { bool operator()() const noexcept {return true;} };
    template<class Prepare,class Publish,class Discard,class RootGate=NoAdditionalRootGate>
    [[nodiscard]] Status commit_scene_with(std::uint8_t effective,Prepare&& prepare,Publish&& publish,Discard&& discard,RootGate root_ready={}) noexcept {
        static_assert(noexcept(prepare(control::LightIntentSnapshot{})) && noexcept(discard()) && noexcept(root_ready()));
        if constexpr (requires {publish(control::AppliedLightScene{},std::uint64_t{});}) {
            static_assert(noexcept(publish(control::AppliedLightScene{},std::uint64_t{})));
        } else {static_assert(noexcept(publish(control::AppliedLightScene{})));}
        if (scene_transaction_) return Status::busy;
        SceneTransaction transaction(scene_transaction_);
        if (!ready()) return Status::conflict;
        if (!pending_) return Status::busy;
        const Pending p{pending_->command.expand(),pending_->stamp};
        const auto s=intent_.snapshot();
        const auto now=port_.now_us();
        if (now>=p.command.expires_us) {pending_.reset();return Status::timeout;}
        if (contracts::check_expectation(s.stamp,{p.stamp.epoch,p.stamp.off_fence,p.stamp.revision})!=Status::ok) {
            pending_.reset();return Status::conflict;
        }
        if (output_.phase()!=contracts::TxPhase::free || output_.driver_phase()!=contracts::TxPhase::free || output_.blackout_pending()) return Status::busy;
        pending_.reset();
        if (!auth_.permits(p.command)) return Status::unauthorized;
        if (!permits_preset_reference<Commit>(auth_,p.command)) return Status::unauthorized;
        if (!ready()) return Status::conflict;
        if (p.command.operation==CommandOperation::preset_manual) {
            if constexpr (PresetReferences) {
                return scene_.clear_preset_reference(p.stamp,[&]() noexcept {
                    const auto before=port_.now_us();
                    if (!auth_.permits(p.command) || !permits_preset_reference<Commit>(auth_,p.command)) return Status::unauthorized;
                    if (!root_ready() || !ready() || output_.phase()!=contracts::TxPhase::free ||
                        output_.driver_phase()!=contracts::TxPhase::free || output_.blackout_pending()) return Status::conflict;
                    const auto after=port_.now_us();
                    if (after<before || before<now) return Status::conflict;
                    return after>=p.command.expires_us?Status::timeout:Status::ok;
                });
            }
            return Status::unauthorized;
        }
        if (!output_.armed() && s.requested_on && p.command.patch.power!=contracts::PowerIntent::on) return Status::conflict;
        auto prepared=control::PreparedLightScene::prepare(s,effective);
        if (!prepared.ok()) return prepared.status();
        // No automatic ON after a zero-effective scene or an expired admission.
        if (s.requested_on && !effective) return Status::invalid;
        std::uint64_t expiry{};
        const auto fresh=port_.now_us();
        if (fresh>=p.command.expires_us) return Status::timeout;
        if (!scene_cost_.bytes || !scene_cost_.cycles || !model_generation_ || !scene_ttl_ ||
            !contracts::checked_add(fresh,scene_ttl_,expiry)) return Status::resource_limit;
        auto staged=ledger_.reserve(scene_cost_,fresh,p.command.expires_us);
        if (!staged.ok()) return staged.status();
        const auto h=*staged.get();
        if (h.incarnation!=s.stamp.epoch) return cancel(h,Status::conflict);
        const auto reject=[&](Status r) noexcept {discard();return cancel(h,r);};
        if (auto r=prepare(s);r!=Status::ok) return reject(r);
        if (!ready()) return reject(Status::conflict);
        if (!auth_.permits(p.command)) return reject(Status::unauthorized);
        if (!ready()) return reject(Status::conflict);
        auto committed_at=port_.now_us();
        if (committed_at<fresh) return reject(Status::conflict);
        if (auto r=ledger_.commit(h,committed_at);r!=Status::ok) return reject(r);
        const auto commit_scene=[&]() noexcept {
            if (!root_ready() || !ready()) return Status::conflict;
            if (p.command.preset.empty()) return scene_.commit_at_boundary(*prepared.get());
            if constexpr (PresetReferences) {
                return commit_preset_scene(scene_,*prepared.get(),p.command,p.stamp,auth_,port_,[&](std::uint64_t authorized_at) noexcept {
                    if (!root_ready() || !ready() || output_.phase()!=contracts::TxPhase::free ||
                        output_.driver_phase()!=contracts::TxPhase::free || output_.blackout_pending()) return Status::conflict;
                    const auto final_now=port_.now_us();
                    if (final_now<authorized_at || final_now<committed_at) return Status::conflict;
                    if (final_now>=p.command.expires_us || final_now>=expiry) return Status::timeout;
                    committed_at=final_now;
                    return Status::ok;
                });
            }
            return Status::unauthorized;
        };
        if (auto r=commit_scene();r!=Status::ok) {
            discard();
            if (ledger_.release(h)!=Status::ok) {fail_closed();return Status::driver_fault;}
            return r;
        }
        if constexpr (requires {publish(control::AppliedLightScene{},std::uint64_t{});})
            publish(*scene_.last_committed(),committed_at);
        else publish(*scene_.last_committed());
        const auto old=scene_credit_;scene_credit_=h;
        if (old && ledger_.release(*old)!=Status::ok) {quarantine_=old;fail_closed();return Status::driver_fault;}
        // Publication is already historical. A safety event during a trusted
        // hook must still veto rearm; never roll back a published owner value.
        if (!root_ready() || !ready()) {blackout();return Status::conflict;}
        if (!s.requested_on) {live_.reset();return Status::ok;}
        const auto scene=scene_.eligible_lit_scene();
        if (!scene || output_.blackout_pending() || port_.now_us()>=expiry) {blackout();return Status::conflict;}
        live_=render::OutputAdmission{{scene->request_stamp,scene->applied_revision},model_generation_,port_.lease_generation(),expiry};
        if (!output_.armed()) {
            const auto r=scheduler_.arm(*live_);
            if (r!=Status::ok) {blackout();return r;}
        }
        return Status::ok;
    }
    // Cold reconciliation borrows the actual scene owner only within this
    // guarded owner call. No queued or pending work may be overtaken.
    template<class Access,class Request,class RootGate>
    [[nodiscard]] Status reconcile_selection(Access& access,Request request,RootGate root_ready) noexcept {
        if constexpr (!PresetReferences) return Status::unsupported;
        if (scene_transaction_ || pending_ || gateway_.size()) return Status::busy;
        SceneTransaction transaction(scene_transaction_);
        const auto boundary=[&]() noexcept {
            return root_ready() && ready() && !pending_ && !gateway_.size() &&
                output_.phase()==contracts::TxPhase::free && output_.driver_phase()==contracts::TxPhase::free && !output_.blackout_pending();
        };
        if (!boundary()) return Status::conflict;
        const auto stamp=intent_.snapshot().stamp;
        const auto before=port_.now_us();
        return access.reconcile_selection(scene_,request,[&](const Request& r,const contracts::LightPatch& patch) noexcept {
            const OwnerCommand command{r.peer,CommandOperation::light,r.runtime_epoch,r.expires_us,stamp.revision,patch,
                {r.catalog.epoch,r.catalog.generation,r.preset_id}};
            if (!auth_.permits(command)) return Status::unauthorized;
            if (!boundary()) return Status::conflict;
            const auto after=port_.now_us();
            if (after<before) return Status::conflict;
            return after>=r.expires_us?Status::timeout:Status::ok;
        });
    }
    [[nodiscard]] auto poll() noexcept {
        using R=contracts::Result<render::FrameTicket>;
        if (scene_transaction_) return R::failure(Status::busy);
        if (!ready()) return R::failure(Status::conflict);
        return scheduler_.poll(live());
    }
    [[nodiscard]] Status prepare(render::FrameTicket ticket,render::OutputAdmission source,
                                 std::span<const contracts::FinalRgb8> codes) noexcept {
        if (scene_transaction_) return Status::busy;
        if (!bound_) return Status::conflict;
        return scheduler_.prepare(ticket,source,codes,live());
    }
    template<class Fill>
    [[nodiscard]] Status prepare_generated(render::FrameTicket ticket,render::OutputAdmission source,Fill&& fill) noexcept {
        if (scene_transaction_) return Status::busy;
        if (!ready()) return Status::conflict;
        return scheduler_.prepare_generated(ticket,source,live(),static_cast<Fill&&>(fill));
    }
    [[nodiscard]] Status step() noexcept {
        if (scene_transaction_) return Status::busy;
        if (!bound_) return Status::conflict;
        const auto s=scheduler_.step(live());
        after_step();return s;
    }
    template<class Consumer>
    [[nodiscard]] Status step_modulated(Consumer& consumer) noexcept {
        if (scene_transaction_) return Status::busy;
        if (!bound_) return Status::conflict;
        // Authority/interlock are mandatory; consumer still verifies exact
        // scope on every dispatch. No external caller-provided consent flag.
        const auto s=scheduler_.step_modulated(live(),consumer,true);
        after_step();return s;
    }
private:
    [[nodiscard]] bool ready() noexcept {
        if (!bound_ || closed_) return false;
        if (scheduler_.control_ready()) {
            expire_live();
            return !closed_;
        }
        if (scheduler_.phase()!=RuntimePhase::dormant) close_intent();
        return false;
    }
    void blackout() noexcept {
        pending_.reset();live_.reset();
        if (scheduler_.phase()==RuntimePhase::running) output_.request_blackout();
    }
    // Expired or externally disarmed scene never silently re-arms. Fence off
    // queued commands from that scene, requiring a new explicit ON request.
    void expire_live() noexcept {
        if (!live_ || (output_.armed() && port_.now_us()<live_->expires_us)) return;
        const auto st=intent_.snapshot().stamp;
        const contracts::LightPatch off{contracts::PowerIntent::off,{},{}};
        if (intent_.apply(off,{st.epoch,st.off_fence,st.revision})!=Status::ok) {fail_closed();return;}
        blackout();
    }
    void close_intent() noexcept {
        if (closed_) return;
        closed_=true;gateway_.close_normal_admission();pending_.reset();live_.reset();(void)intent_.protect_off();
    }
    void fail_closed() noexcept {close_intent();scheduler_.protect();}
    [[nodiscard]] Status cancel(Handle h,Status reason) noexcept {
        if (ledger_.cancel(h)==Status::ok) return reason;
        fail_closed();return Status::driver_fault;
    }
    void after_step() noexcept {
        if (scheduler_.phase()!=RuntimePhase::running || scheduler_.faulted()) {close_intent();return;}
        expire_live();
        if (!intent_.snapshot().requested_on && !output_.blackout_pending() &&
            output_.phase()==contracts::TxPhase::free && output_.driver_phase()==contracts::TxPhase::free && scene_credit_) {
            if (ledger_.release(*scene_credit_)!=Status::ok) {fail_closed();return;}
            scene_credit_.reset();
        }
    }
    Output& output_;Port& port_;Interlock& safety_;Authority& authority_;Scheduler& scheduler_;Auth& auth_;Ledger& ledger_;
    Intent intent_;control::LightSceneOwner<> scene_;LedgerLightCommit<Intent,Ledger> logical_;
    Commit commit_;Mute mute_;
    ScopedRequestAdmission<Queue,Normal,SafetyRecords,Intent,Auth,Commit,Mute> gateway_;
    const resources::ResourceCredits scene_cost_;
    const std::uint64_t scene_ttl_,model_generation_;
    const bool bound_;
    std::optional<StoredPending> pending_;
    Live live_;
    std::optional<Handle> scene_credit_,quarantine_;
    bool closed_{},scene_transaction_{};
};

} // namespace luma::app
