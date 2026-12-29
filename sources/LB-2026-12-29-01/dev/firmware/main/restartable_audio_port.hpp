#pragma once

#include "audio_ingress.hpp"
#include <optional>

namespace luma::app {

// Stable owner-only port. Exactly one in-place ingress lifetime at a time.
// Native start receives the capture-scoped context; every producer, reader
// and mute invocation using it must be detached before release proof holds.
// A stale owner consumer references this stable port, never the ingress.
template<class Ingress,class Native>
class RestartableAudioPort final {
    using Status=contracts::Status;
    using Credits=resources::ResourceCredits;
public:
    static constexpr bool restartable_audio=true;
    RestartableAudioPort(Native& native,std::uint64_t epoch,Credits external) noexcept
        : native_(native),active_{epoch,0},external_(external) {}
    RestartableAudioPort(const RestartableAudioPort&)=delete;
    RestartableAudioPort& operator=(const RestartableAudioPort&)=delete;
    // The resident storage is charged for the entire LED runtime, not
    // returned when a microphone lease is released.
    [[nodiscard]] static constexpr std::size_t resident_audio_bytes() noexcept { return sizeof(RestartableAudioPort); }
    [[nodiscard]] auto minimum_audio_credits() const noexcept {
        using R=contracts::Result<Credits>;
        return external_.bytes && external_.cycles?R::success(Credits{external_}):R::failure(Status::resource_limit);
    }
private:
    template<class,class,class> friend class MaintenanceInterlock;
    [[nodiscard]] Status start_audio(AudioCaptureToken t) noexcept {
        if (!t.runtime_epoch || t.runtime_epoch!=active_.runtime_epoch || t.capture_epoch<=active_.capture_epoch ||
            t.capture_epoch<=t.runtime_epoch || ingress_ || (stopping_ && !released_)) return Status::conflict;
        active_=t; stopping_=released_=false;
        ingress_.emplace(t);
        if (auto s=ingress_->open(t,true);s!=Status::ok) { ingress_->mute();return s; }
        const auto s=native_.start_audio(t,*ingress_);
        if (s!=Status::ok) ingress_->mute(); // ambiguous attach: keep context
        return s;
    }
public:
    // Owner-only. Capture-task veto uses the native capture-scoped ingress.
    void privacy_veto() noexcept { if (ingress_) ingress_->mute(); }
    [[nodiscard]] bool capture_healthy() const noexcept { return ingress_ && !stopping_ && ingress_->healthy(); }
    [[nodiscard]] Status request_audio_stop(AudioCaptureToken t) noexcept {
        if (t!=active_) return Status::conflict;
        if (stopping_) return stop_status_;
        stopping_=true;privacy_veto();
        stop_status_=native_.request_audio_stop(t);return stop_status_;
    }
    [[nodiscard]] Status verify_audio_stopped(AudioCaptureToken t) noexcept {
        return stopping_ && t==active_?native_.verify_audio_stopped(t):Status::conflict;
    }
    [[nodiscard]] Status verify_audio_released(AudioCaptureToken t) noexcept {
        if (!stopping_ || t!=active_) return Status::conflict;
        auto proof=[&]() noexcept {
            if (auto s=native_.verify_audio_stopped(t);s!=Status::ok) return s;
            if (auto s=native_.verify_audio_released(t);s!=Status::ok) return s;
            return native_.verify_audio_readers_detached(t);
        };
        const auto s=ingress_?ingress_->purge(t,proof):proof();
        if (s==Status::ok) { ingress_.reset(); released_=true; }
        return s;
    }
    template<class Interlock>
    [[nodiscard]] Status service(Interlock& control,AudioCaptureToken t) noexcept {
        if (t!=active_ || !ingress_ || stopping_) return Status::conflict;
        if (!control.accepts_audio(t)) { privacy_veto(); (void)control.request_audio_stop(t.runtime_epoch);return Status::conflict; }
        const auto s=ingress_->service(t);
        if (s!=Status::ok && s!=Status::busy) (void)control.request_audio_stop(t.runtime_epoch);
        return s;
    }
    template<class Interlock>
    [[nodiscard]] auto stream_snapshot(const Interlock& control,AudioCaptureToken t,std::uint64_t now,std::uint64_t age) noexcept {
        using R=contracts::Result<contracts::AudioWindowFeatures>;
        if (t!=active_ || !capture_healthy() || !control.accepts_audio(t)) return R::failure(Status::conflict);
        return ingress_->stream_snapshot(t,now,age);
    }
    [[nodiscard]] Status verify_audio_unbound(resources::ReservationHandle h,AudioCaptureToken t) noexcept {
        return native_.verify_audio_unbound(h,t);
    }
    [[nodiscard]] Status request_cutoff(std::uint64_t e) noexcept { return native_.request_cutoff(e); }
    [[nodiscard]] Status verify_cutoff(std::uint64_t e) noexcept { return native_.verify_cutoff(e); }
    [[nodiscard]] Status verify_quiescent(std::uint64_t e) noexcept { return native_.verify_quiescent(e); }
    [[nodiscard]] Status verify_worker_idle(std::uint64_t e) noexcept { return native_.verify_worker_idle(e); }
private:
    Native& native_;
    AudioCaptureToken active_;
    const Credits external_;
    std::optional<Ingress> ingress_;
    Status stop_status_{Status::invalid};
    bool stopping_{},released_{};
};

} // namespace luma::app
