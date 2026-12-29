#pragma once

#include "audio_ingress.hpp"
#include "luma/render/audio_modulation.hpp"
#include "luma/render/output_coordinator.hpp"

namespace luma::app {

// Owner-only render bridge; no cross-task issuer read. A trusted renderer
// supplies current output admission, actual armed state and local consent.
// Decision is scoped to one synchronous candidate/dispatch, never queued.
// Context destruction still requires external producer/reader lifetime fence.
template<class Port,class Interlock>
class AudioFeatureConsumer final {
    using Status=contracts::Status;
public:
    struct Decision {
        render::AudioModulation modulation{};
        contracts::AudioStamp stamp{};
        std::uint64_t selected_us{};
    };
    using R=contracts::Result<Decision>;
    AudioFeatureConsumer(Port& port,Interlock& control,AudioCaptureToken token,
                         resources::ReservationHandle lease,render::OutputAdmission scene,
                         render::AudioModulationConfig config,std::uint64_t age) noexcept
        : port_(port),control_(control),token_(token),lease_(lease),scene_(scene),modulator_(config),age_(age) {}
    AudioFeatureConsumer(const AudioFeatureConsumer&)=delete;
    AudioFeatureConsumer& operator=(const AudioFeatureConsumer&)=delete;
    [[nodiscard]] bool matches(const Interlock& control,std::uint64_t epoch) const noexcept {
        return &control_==&control && epoch && token_.runtime_epoch==epoch;
    }
    // Owner only. Do not revoke an unrelated binding from a stale consumer.
    void withdraw_consent() noexcept {
        if (control_.audio_binding_matches(token_,lease_,port_)) {
            port_.privacy_veto(); (void)control_.request_audio_stop(token_.runtime_epoch);
        }
    }
    [[nodiscard]] R select(std::optional<render::OutputAdmission> live,bool armed,
                           bool consent,std::uint64_t now) noexcept {
        if (rendering_) return R::failure(Status::busy);
        if (!consent) withdraw_consent();
        if (!scene_ok(live,armed,now)) {
            (void)modulator_.neutral(now);return R::failure(Status::conflict);
        }
        Decision d{{},{},now};
        if (eligible(consent)) {
            auto r=port_.stream_snapshot(control_,token_,now,age_);
            if (r.ok()) {d.modulation=modulator_.update(*r.get(),token_.capture_epoch,now,age_);d.stamp=r.get()->stamp;}
            else d.modulation=modulator_.neutral(now);
        } else d.modulation=modulator_.neutral(now);
        if (d.modulation.active && !eligible(consent)) d.modulation=modulator_.neutral(now);
        return R::success(Decision{d});
    }
    [[nodiscard]] bool verify(const Decision& d,std::optional<render::OutputAdmission> live,
                              bool armed,bool consent,std::uint64_t now) const noexcept {
        if (!scene_ok(live,armed,now) || now<d.selected_us) return false;
        return !d.modulation.active || (eligible(consent) && d.stamp.epoch==token_.capture_epoch && d.stamp.end_us &&
            now>=d.stamp.end_us && age_ && now-d.stamp.end_us<age_);
    }
    // Sink fills an existing candidate only, never submits. A conflict
    // after rendering requires discarding that candidate.
    template<class Render>
    [[nodiscard]] Status render_frame(std::optional<render::OutputAdmission> live,bool armed,
                                      bool consent,std::uint64_t now,Render&& render_frame) noexcept {
        static_assert(noexcept(render_frame(render::AudioModulation{})));
        if (rendering_) return Status::busy;
        auto d=select(live,armed,consent,now);
        if (!d.ok()) return d.status();
        rendering_=true;
        const auto result=render_frame(d.get()->modulation);
        rendering_=false;
        if (!verify(*d.get(),live,armed,consent,now)) { (void)modulator_.neutral(now);return Status::conflict; }
        return result;
    }
private:
    [[nodiscard]] bool scene_ok(std::optional<render::OutputAdmission> live,bool armed,std::uint64_t now) const noexcept {
        return armed && live && *live==scene_ && token_.runtime_epoch &&
            scene_.scene.request.epoch==token_.runtime_epoch && scene_.scene.applied_revision &&
            scene_.model_generation && scene_.resource_generation && now<scene_.expires_us;
    }
    [[nodiscard]] bool eligible(bool consent) const noexcept {
        return consent && control_.accepts_audio(token_,lease_,port_) && port_.capture_healthy();
    }
    Port& port_; Interlock& control_;
    const AudioCaptureToken token_;
    const resources::ReservationHandle lease_;
    const render::OutputAdmission scene_;
    render::AudioModulator modulator_;
    const std::uint64_t age_;
    bool rendering_{};
};

} // namespace luma::app
