#pragma once

#include "maintenance_interlock.hpp"
#include "audio_feature_mailbox.hpp"
#include "luma/audio_dsp/stream_window.hpp"
#include "luma/platform/callback_fence.hpp"
#include "luma/audio_dsp/audio_levels.hpp"
#include "luma/contracts/checked_arithmetic.hpp"
#include <atomic>
#include <limits>
#include <span>

namespace luma::app {

// Native adapter selects the qualified mono slot and normalizes word order.
// Candidate: signed 24 bits in bits 31:8 of a numeric uint32 word.
[[nodiscard]] constexpr std::int32_t decode_s24(std::uint32_t word) noexcept {
    const auto u=word>>8;
    return static_cast<std::int32_t>(u)-(u&0x800000U?16777216:0);
}
[[nodiscard]] constexpr std::int16_t decode_q15(std::uint32_t word) noexcept {
    const auto u=word>>16;
    return static_cast<std::int16_t>(static_cast<std::int32_t>(u)-(u&0x8000U?65536:0));
}

// One capture lifetime. One serialized capture-task producer, one owner
// consumer; ISR only notifies native adapter. No PCM pointer escapes.
// The backing object survives ALL producer invocations until native detach.
template<std::uint32_t Capacity,class Analysis=audio_dsp::StreamWindow>
requires (Capacity>=1 && Capacity<=8)
class AudioIngress final {
    using Status=contracts::Status;
    using Features=contracts::AudioLevelFeatures;
    using R=contracts::Result<Features>;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
public:
    explicit AudioIngress(AudioCaptureToken token) noexcept : token_(token) {}
    AudioIngress(const AudioIngress&)=delete;
    AudioIngress& operator=(const AudioIngress&)=delete;
    [[nodiscard]] Status open(AudioCaptureToken t,bool consent) noexcept {
        if (!consent) return Status::unauthorized;
        if (t!=token_ || !t.runtime_epoch || t.capture_epoch<=t.runtime_epoch) return Status::conflict;
        return fence_.open();
    }
    [[nodiscard]] AudioCaptureToken token() const noexcept { return token_; }
    [[nodiscard]] bool healthy() const noexcept { return fence_.healthy(); }
    // Cross-task veto; previously returned features cannot be recalled.
    void mute() noexcept { fence_.close(); }
    [[nodiscard]] Status publish(AudioCaptureToken t,std::uint64_t first,std::uint64_t end,
                                 std::span<const std::uint32_t> words) noexcept {
        if (t!=token_) return Status::conflict;
        return fence_.deliver([&]() noexcept {
            if (words.size()!=contracts::audio_hop || first!=next_ || end<=last_end_ ||
                first>std::numeric_limits<std::uint64_t>::max()-contracts::audio_hop) return Status::invalid;
            const auto h=head_.load(std::memory_order_relaxed);
            const auto next=advance(h);
            if (next==tail_.load(std::memory_order_acquire)) return Status::resource_limit;
            auto& b=slots_[h];
            b.stamp={t.capture_epoch,first,end};
            for (std::size_t i=0;i<words.size();++i) b.pcm[i]=decode_q15(words[i]);
            next_=first+contracts::audio_hop; last_end_=end;
            head_.store(next,std::memory_order_release);
            return Status::ok;
        });
    }
    // Owner only. At most one hop. Copies only small feature metadata.
    [[nodiscard]] Status service(AudioCaptureToken t) noexcept {
        if (t!=token_) return Status::conflict;
        if (!healthy()) { invalidate_owner(); return Status::conflict; }
        const auto tail=tail_.load(std::memory_order_relaxed);
        if (tail==head_.load(std::memory_order_acquire)) return Status::busy;
        auto& block=slots_[tail];
        auto result=audio_dsp::levels(block);
        auto window=window_.push(block);
        block={}; // logical wipe before publishing slot reuse
        tail_.store(advance(tail),std::memory_order_release);
        if (!result.ok() || !healthy()) { invalidate_owner(); return Status::driver_fault; }
        if (!window.ok() && window.status()!=Status::busy) { mute(); invalidate_owner(); return Status::driver_fault; }
        if (window.ok()) (void)mailbox_.publish(*window.get());
        latest_=*result.get(); return Status::ok;
    }
    // Owner-only value snapshot; check consent/lease at actual effect use.
    [[nodiscard]] R snapshot(AudioCaptureToken t,std::uint64_t now,std::uint64_t max_age) const noexcept {
        if (t!=token_ || !healthy() || latest_.stamp.epoch!=t.capture_epoch) return R::failure(Status::conflict);
        if (!max_age || now<latest_.stamp.end_us || now-latest_.stamp.end_us>=max_age) return R::failure(Status::timeout);
        return R::success(Features{latest_});
    }
    // Cross-task value only. Consumer must independently hold current consent
    // and lease; recheck at use. No owner-only metadata accessed here.
    [[nodiscard]] auto stream_snapshot(AudioCaptureToken t,std::uint64_t now,std::uint64_t max_age) noexcept {
        using W=contracts::Result<contracts::AudioWindowFeatures>;
        if (t!=token_ || !healthy()) return W::failure(Status::conflict);
        auto r=mailbox_.read();
        if (!healthy()) return W::failure(Status::conflict);
        if (!r.ok()) return r;
        const auto& stamp=r.get()->stamp;
        if (stamp.epoch!=t.capture_epoch) return W::failure(Status::conflict);
        if (!max_age || now<stamp.end_us || max_age<=now-stamp.end_us) return W::failure(Status::timeout);
        return r;
    }
    // Trusted native adapter alone supplies actual stop/delete/detach proof.
    // Local drain does not cover rejected or future native invocations.
    template<class Verify>
    [[nodiscard]] Status purge(AudioCaptureToken t,Verify&& verify) noexcept {
        static_assert(noexcept(verify()));
        if (t!=token_ || !fence_.drained()) return Status::busy;
        if (auto s=verify();s!=Status::ok) return s;
        mailbox_.close();
        if (mailbox_.clear()!=Status::ok) return Status::busy;
        window_.close();
        for (auto& b:slots_) b={};
        latest_={}; return Status::ok;
    }
private:
    void invalidate_owner() noexcept { window_.close(); mailbox_.close(); latest_={}; }
    static constexpr std::uint32_t advance(std::uint32_t i) noexcept { return i==Capacity?0:i+1; }
    const AudioCaptureToken token_;
    platform::CallbackFence fence_;
    std::array<contracts::AudioBlock,Capacity+1> slots_{};
    std::atomic<std::uint32_t> head_{0},tail_{0};
    std::uint64_t next_{},last_end_{}; // producer only
    Features latest_{}; // consumer only
    Analysis window_;
    AudioFeatureMailbox mailbox_;
};

// Audio-specific adapter for MaintenanceInterlock's Native contract. Native
// owns actual I2S and all producer lifetimes. It must hold stop/delete proof.
// Other safety methods are forwarded, never replaced with local flags.
template<class Ingress,class Native>
class AudioCapturePort final {
    using Status=contracts::Status;
public:
    AudioCapturePort(Ingress& ingress,Native& native,resources::ResourceCredits external) noexcept
        : ingress_(ingress),native_(native),active_{ingress.token().runtime_epoch,0},external_(external) {}
    AudioCapturePort(const AudioCapturePort&)=delete;
    AudioCapturePort& operator=(const AudioCapturePort&)=delete;
    // External cost includes native/DMA buffers, stack and all other costs.
    [[nodiscard]] auto minimum_audio_credits() const noexcept {
        using R=contracts::Result<resources::ResourceCredits>;
        auto c=external_;
        if (!c.bytes || !c.cycles || sizeof(Ingress)>std::numeric_limits<std::uint32_t>::max() ||
            sizeof(AudioCapturePort)>std::numeric_limits<std::uint32_t>::max() ||
            !contracts::checked_add(c.bytes,static_cast<std::uint32_t>(sizeof(Ingress)),c.bytes) ||
            !contracts::checked_add(c.bytes,static_cast<std::uint32_t>(sizeof(AudioCapturePort)),c.bytes))
            return R::failure(Status::resource_limit);
        return R::success(resources::ResourceCredits{c});
    }
    // Cross-task privacy notification only; physical stop and lease cleanup
    // remain the serialized interlock owner's responsibility.
    void privacy_veto() noexcept { ingress_.mute(); }
    [[nodiscard]] bool capture_healthy() const noexcept { return ingress_.healthy(); }
private:
    template<class,class,class> friend class MaintenanceInterlock;
    // Only called by MaintenanceInterlock after consent and lease binding.
    [[nodiscard]] Status start_audio(AudioCaptureToken t) noexcept {
        if (stopping_ || active_.capture_epoch || t!=ingress_.token()) return Status::conflict;
        active_=t; // retain attempted capture even when opening or start fails
        if (auto s=ingress_.open(t,true);s!=Status::ok) return s;
        const auto s=native_.start_audio(t);
        if (s!=Status::ok) ingress_.mute();
        return s;
    }
public:
    [[nodiscard]] Status request_audio_stop(AudioCaptureToken t) noexcept {
        if (t!=active_) return Status::conflict;
        if (stopping_) return stop_status_;
        stopping_=true; ingress_.mute();
        stop_status_=native_.request_audio_stop(t); return stop_status_;
    }
    [[nodiscard]] Status verify_audio_stopped(AudioCaptureToken t) noexcept {
        return stopping_ && t==active_?native_.verify_audio_stopped(t):Status::conflict;
    }
    [[nodiscard]] Status verify_audio_released(AudioCaptureToken t) noexcept {
        if (!stopping_ || t!=active_) return Status::conflict;
        auto verify=[&]() noexcept {
            if (auto s=native_.verify_audio_stopped(t);s!=Status::ok) return s;
            if (auto s=native_.verify_audio_released(t);s!=Status::ok) return s;
            return native_.verify_audio_readers_detached(t);
        };
        // No capture started: native absence proof still mandatory.
        return t.capture_epoch?ingress_.purge(t,verify):verify();
    }
    // Owner pumps at most one hop; failure closes capture through interlock.
    template<class Interlock>
    [[nodiscard]] Status service(Interlock& control,AudioCaptureToken t) noexcept {
        if (t!=active_ || !t.capture_epoch || stopping_) return Status::conflict;
        if (!control.accepts_audio(t)) {
            ingress_.mute(); (void)control.request_audio_stop(t.runtime_epoch); return Status::conflict;
        }
        const auto s=ingress_.service(t);
        if (s!=Status::ok && s!=Status::busy) (void)control.request_audio_stop(t.runtime_epoch);
        return s;
    }
    template<class Interlock>
    [[nodiscard]] auto snapshot(const Interlock& control,AudioCaptureToken t,std::uint64_t now,std::uint64_t age) const noexcept {
        using R=contracts::Result<contracts::AudioLevelFeatures>;
        if (t!=active_ || !control.accepts_audio(t)) return R::failure(Status::conflict);
        return ingress_.snapshot(t,now,age);
    }
    // Owner-only interlock check. Cross-task consumers use ingress values
    // with independent live authorization, never read the issuer concurrently.
    template<class Interlock>
    [[nodiscard]] auto stream_snapshot(const Interlock& control,AudioCaptureToken t,std::uint64_t now,std::uint64_t age) noexcept {
        using R=contracts::Result<contracts::AudioWindowFeatures>;
        if (t!=active_ || !control.accepts_audio(t)) return R::failure(Status::conflict);
        return ingress_.stream_snapshot(t,now,age);
    }
    [[nodiscard]] Status request_cutoff(std::uint64_t e) noexcept { return native_.request_cutoff(e); }
    [[nodiscard]] Status verify_cutoff(std::uint64_t e) noexcept { return native_.verify_cutoff(e); }
    [[nodiscard]] Status verify_quiescent(std::uint64_t e) noexcept { return native_.verify_quiescent(e); }
    [[nodiscard]] Status verify_worker_idle(std::uint64_t e) noexcept { return native_.verify_worker_idle(e); }
private:
    Ingress& ingress_; Native& native_;
    AudioCaptureToken active_;
    const resources::ResourceCredits external_;
    Status stop_status_{Status::invalid};
    bool stopping_{};
};

} // namespace luma::app
