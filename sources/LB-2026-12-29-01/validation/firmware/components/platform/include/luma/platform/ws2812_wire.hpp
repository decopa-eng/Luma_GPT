#pragma once

#include "luma/contracts/tx_lease.hpp"
#include "luma/contracts/final_rgb8.hpp"
#include <array>
#include <cstdint>
#include <span>

namespace luma::platform {

using WireRgb8 = contracts::FinalRgb8;
// Portable explicit word format, not a native driver struct or ABI cast.
using WireSymbol = std::uint32_t;
struct WireTiming { WireSymbol zero, one, reset; };
struct WireChunk { std::size_t written; bool encoded; };

// Worldsemi WS2812B-V5/W V6.1 pp.3-4 candidate only, not lot qualification.
// Nominal 300/950 and 650/600 ns; reset >=350 us. Round data to nearest
// tick (ties up), reset upward; validate exact rational actual pulse widths.
[[nodiscard]] constexpr contracts::Result<WireTiming> ws2812_v5_timing(std::uint32_t hz) noexcept {
    using R = contracts::Result<WireTiming>;
    using contracts::Status;
    constexpr std::uint64_t ns_per_s = 1000000000ULL;
    if (hz == 0 || hz > 80000000U) return R::failure(Status::invalid);
    const auto ticks = [hz](std::uint32_t ns) noexcept {
        return (std::uint64_t{ns} * hz + 500000000ULL) / 1000000000ULL;
    };
    const auto valid = [hz](std::uint64_t t, std::uint32_t lo, std::uint32_t hi) noexcept {
        return t > 0 && t <= 32767 && t * ns_per_s >= std::uint64_t{lo} * hz &&
               t * ns_per_s <= std::uint64_t{hi} * hz;
    };
    const auto a=ticks(300), b=ticks(950), c=ticks(650), d=ticks(600);
    if (!valid(a,220,380) || !valid(b,580,1000) || !valid(c,580,1000) || !valid(d,580,1000))
        return R::failure(Status::unsupported);
    const auto reset = (350000ULL * hz + ns_per_s - 1) / ns_per_s;
    const auto first = reset / 2, second = reset - first;
    if (first == 0 || second > 32767 || reset * ns_per_s <= 280000ULL * hz)
        return R::failure(Status::unsupported);
    const auto data = [](std::uint64_t high, std::uint64_t low) noexcept {
        return static_cast<WireSymbol>(high | 0x8000ULL | (low << 16));
    };
    return R::success(WireTiming{data(a,b),data(c,d),static_cast<WireSymbol>(first | (second << 16))});
}

// Single owner, owned fixed RGB copy. No source borrow survives begin().
// Caller reserves storage and authenticates/admit final codes before begin.
// Adapter consumes each chunk once, in order; a partial/failed handoff must
// quarantine, never retry an advanced cursor. Encoded != transmitted.
// Actual completion/stop ACK must be verified externally; no ISR/task safety,
// electrical cutoff, hardware state, or safe in-flight destruction implied.
template<std::size_t MaxPixels, std::size_t MaxChunk = 64>
requires (MaxPixels > 0 && MaxPixels <= SIZE_MAX / 24 && MaxChunk > 0 && MaxChunk <= 64)
class Ws2812Wire final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    using Phase = contracts::TxPhase;
public:
    Ws2812Wire(std::uint64_t epoch, std::uint32_t slot) noexcept : lease_(epoch,slot) {}
    Ws2812Wire(const Ws2812Wire&) = delete;
    Ws2812Wire& operator=(const Ws2812Wire&) = delete;
    [[nodiscard]] Phase phase() const noexcept { return lease_.phase(); }
    [[nodiscard]] contracts::Result<Token> begin(std::span<const WireRgb8> source, std::uint32_t hz) noexcept {
        using R = contracts::Result<Token>;
        if (phase()!=Phase::free) return R::failure(Status::busy);
        if (source.empty() || source.size()>MaxPixels) return R::failure(Status::invalid);
        auto timing=ws2812_v5_timing(hz);
        if (!timing.ok()) return R::failure(timing.status());
        auto token=lease_.begin_fill();
        if (!token.ok()) return R::failure(token.status());
        active_=*token.get();
        for (std::size_t i=0;i<source.size();++i) pixels_[i]=source[i];
        bits_=source.size()*24; cursor_=0; encoded_=false; timing_=*timing.get();
        if (lease_.ready(active_)!=Status::ok || lease_.submit(active_)!=Status::ok)
            return R::failure(Status::driver_fault);
        return R::success(Token{active_});
    }
    [[nodiscard]] contracts::Result<WireChunk> refill(Token token, std::span<WireSymbol> out) noexcept {
        using R = contracts::Result<WireChunk>;
        if (phase()!=Phase::in_flight || token!=active_) return R::failure(Status::conflict);
        if (out.size()>MaxChunk) return R::failure(Status::invalid);
        std::size_t n=0;
        while (n<out.size() && !encoded_) {
            if (cursor_==bits_) { out[n++]=timing_.reset; encoded_=true; break; }
            const auto& p=pixels_[cursor_/24];
            const auto channel=(cursor_%24)/8;
            const auto byte=channel==0?p.g:(channel==1?p.r:p.b);
            const auto bit=7U-static_cast<unsigned>(cursor_%8);
            out[n++]=(static_cast<unsigned>(byte)&(1U<<bit))?timing_.one:timing_.zero;
            ++cursor_;
        }
        return R::success(WireChunk{n,encoded_});
    }
    // Early success is ambiguous, therefore quarantine. Even after the last
    // symbol is produced, only actual driver completion proves TX ended.
    [[nodiscard]] Status complete(contracts::DriverCompletion event) noexcept {
        if (phase()!=Phase::in_flight || event.token!=active_) return Status::conflict;
        if (!encoded_) event.status=Status::driver_fault;
        return lease_.complete(event);
    }
    [[nodiscard]] Status quarantine(Token token) noexcept { return lease_.timeout(token); }
    [[nodiscard]] Status reclaim_after_verified_stop(Token token) noexcept {
        return lease_.reclaim_after_quiescence(token);
    }
private:
    contracts::TxLease<> lease_;
    Token active_{};
    std::array<WireRgb8,MaxPixels> pixels_{};
    WireTiming timing_{};
    std::size_t bits_{}, cursor_{};
    bool encoded_{};
};

} // namespace luma::platform
