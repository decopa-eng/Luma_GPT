#pragma once

#include "luma/platform/ws2812_wire.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace luma::platform {

struct ChunkHandoff { contracts::Status status; std::size_t accepted; };
struct OutputTokens {
    contracts::TxToken upstream, native;
    std::optional<contracts::TxToken> wire;
};

// Single-owner port adapter. Port is trusted, bounded, non-reentrant and
// outlives this object. start arms one transaction (no unprefilled emission);
// push synchronously copies an entire contiguous chunk, never retains span.
// Port owns actual prefill, continuity, EOT low, clock and exclusive resources.
// Physical idle/complete/stop observations are fresh and token-specific where
// applicable; verification is non-consuming. request_stop is NOT an ACK.
// Native resources remain owned until completion/verified stop. A resource
// veto prevents further handoff, not lease reclamation. No ISR/task safety or
// independent cutoff implied. Never destroy live/quarantined owners.
template<std::size_t Pixels, std::size_t Chunk, class Port>
class OutputWireDriver final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    using Phase = contracts::TxPhase;
public:
    OutputWireDriver(Port& port,std::uint64_t epoch,std::uint32_t upstream_slot,
                     std::uint32_t wire_slot,std::uint32_t native_slot,
                     std::uint32_t hz,std::size_t reserved_bytes) noexcept
        : port_(port), wire_(epoch,wire_slot), native_{epoch,native_slot,0},
          upstream_slot_(upstream_slot), hz_(hz), reserved_(reserved_bytes),
          valid_(epoch!=0 && upstream_slot!=wire_slot && upstream_slot!=native_slot && wire_slot!=native_slot) {
        static_assert(noexcept(port.resources_ready()) && noexcept(port.idle_low_us()) && noexcept(port.resolution_hz()) &&
                      noexcept(port.start(Token{})) && noexcept(port.push(Token{},std::span<const WireSymbol>{},false)) &&
                      noexcept(port.request_stop(Token{})) && noexcept(port.verify_completion(Token{})) &&
                      noexcept(port.verify_stop(Token{})));
    }
    OutputWireDriver(const OutputWireDriver&) = delete;
    OutputWireDriver& operator=(const OutputWireDriver&) = delete;
    // Object only: upstream, external port/native storage and stack extra.
    [[nodiscard]] static constexpr std::size_t storage_bytes() noexcept { return sizeof(OutputWireDriver); }
    [[nodiscard]] auto tokens() const noexcept { return active_; }
    [[nodiscard]] auto stop_request_status() const noexcept { return stop_request_status_; }
    [[nodiscard]] Phase phase() const noexcept {
        return !active_?Phase::free:(quarantined_?Phase::quarantined:Phase::in_flight);
    }
    [[nodiscard]] Status preflight() const noexcept {
        if (active_) return Status::busy;
        if (!valid_ || !ws2812_v5_timing(hz_).ok() || port_.resolution_hz()!=hz_) return Status::invalid;
        if (reserved_<storage_bytes() || native_.sequence==UINT64_MAX || !port_.resources_ready())
            return Status::resource_limit;
        if (port_.idle_low_us()<350U) return Status::busy;
        return Status::ok;
    }
    // Upstream invokes only inside its synchronous admitted-copy callback.
    // One distinct native token per attempted transaction, no wrap/reuse.
    // A trusted caller veto (allow_start=false) still creates an attempted
    // token and requires verified stop/absence; true is not authorization.
    [[nodiscard]] Status start(Token upstream,std::span<const contracts::FinalRgb8> codes,bool allow_start=true) noexcept {
        if (active_) return Status::busy;
        if (!valid_ || upstream.epoch!=native_.epoch || upstream.slot!=upstream_slot_ || upstream.sequence<=last_upstream_sequence_)
            return Status::conflict;
        if (native_.sequence==UINT64_MAX) return Status::resource_limit;
        const auto readiness=preflight();
        ++native_.sequence;
        last_upstream_sequence_=upstream.sequence;
        active_=OutputTokens{upstream,native_,std::nullopt};
        final_handed_=false; quarantined_=false; completion_verified_=false; stop_request_status_.reset();
        // A failed second readiness check is conservative: require a trusted
        // stop/absence proof for this attempted token, even before port.start.
        if (!allow_start || readiness!=Status::ok || codes.size()!=Pixels) return fail(native_);
        auto w=wire_.begin(codes,hz_);
        if (!w.ok()) return fail(native_);
        active_->wire=*w.get();
        if (port_.start(native_)!=Status::ok) return fail(native_);
        return Status::ok;
    }
    // Caller checks actual transaction deadline before requesting each chunk.
    [[nodiscard]] Status refill(Token native,std::size_t capacity) noexcept {
        if (!matches(native) || phase()!=Phase::in_flight) return Status::conflict;
        if (capacity==0 || capacity>Chunk) return Status::invalid;
        if (final_handed_) return Status::busy;
        if (!active_->wire || !port_.resources_ready() || port_.resolution_hz()!=hz_) return fail(native);
        auto r=wire_.refill(*active_->wire,std::span(chunk_).first(capacity));
        if (!r.ok() || r.get()->written==0) return fail(native);
        const auto c=*r.get();
        const auto handed=port_.push(native,std::span<const WireSymbol>(chunk_).first(c.written),c.encoded);
        if (handed.status!=Status::ok || handed.accepted!=c.written) return fail(native);
        final_handed_=c.encoded;
        return Status::ok;
    }
    // Upstream timeout, native underrun, or any ambiguous transfer: one stop
    // request; explicit external escalation if it fails, never implicit ACK.
    [[nodiscard]] Status quarantine(Token native) noexcept {
        if (!matches(native) || phase()!=Phase::in_flight) return Status::conflict;
        quarantined_=true; completion_verified_=false;
        if (active_->wire) (void)wire_.quarantine(*active_->wire);
        stop_request_status_=port_.request_stop(native);
        return Status::ok;
    }
    // Only a matching actual event plus verified final handoff may be passed
    // upstream. Verify first, settle upstream, then release our wire lease.
    [[nodiscard]] Status verify_completion(Token native,Status event) noexcept {
        if (!matches(native) || phase()!=Phase::in_flight) return Status::conflict;
        if (event!=Status::ok || !active_->wire || !final_handed_ || port_.verify_completion(native)!=Status::ok)
            return fail(native);
        completion_verified_=true;
        return Status::ok;
    }
    [[nodiscard]] Status finish(Token native) noexcept {
        if (!matches(native) || phase()!=Phase::in_flight || !completion_verified_ || !active_->wire)
            return Status::conflict;
        if (wire_.complete({*active_->wire,Status::ok})!=Status::ok) return fail(native);
        active_.reset(); return Status::ok;
    }
    [[nodiscard]] Status reclaim_after_stop(Token native) noexcept {
        if (!matches(native) || phase()!=Phase::quarantined) return Status::conflict;
        if (port_.verify_stop(native)!=Status::ok) return Status::busy;
        if (active_->wire && wire_.reclaim_after_verified_stop(*active_->wire)!=Status::ok)
            return Status::driver_fault;
        active_.reset(); return Status::ok;
    }
private:
    [[nodiscard]] bool matches(Token native) const noexcept { return active_ && native==active_->native; }
    [[nodiscard]] Status fail(Token native) noexcept { (void)quarantine(native); return Status::driver_fault; }
    Port& port_;
    Ws2812Wire<Pixels,Chunk> wire_;
    std::array<WireSymbol,Chunk> chunk_{};
    Token native_;
    const std::uint32_t upstream_slot_, hz_;
    const std::size_t reserved_;
    const bool valid_;
    std::uint64_t last_upstream_sequence_{};
    std::optional<OutputTokens> active_;
    std::optional<Status> stop_request_status_;
    bool final_handed_{}, quarantined_{}, completion_verified_{};
};

} // namespace luma::platform
