#pragma once

#include "luma/contracts/control_stamp.hpp"
#include "luma/contracts/light_patch.hpp"
#include "luma/contracts/tx_lease.hpp"
#include <array>
#include <span>

namespace luma::render {

struct FrameSceneKey {
    contracts::ControlStamp request;
    std::uint64_t applied_revision;
    constexpr bool operator==(const FrameSceneKey& other) const noexcept {
        return request.epoch == other.request.epoch && request.revision == other.request.revision &&
            request.off_fence == other.request.off_fence && applied_revision == other.applied_revision;
    }
};
struct FrameIdentity {
    FrameSceneKey scene;
    contracts::TxToken token;
    std::size_t pixels;
};
struct FrameOutcome { FrameIdentity frame; contracts::Status status; };

// Single-owner, copy-only RGB8 reference slot. Not a DMA allocator or physical
// output driver. The trusted scheduler supplies a freshly eligible scene key
// at copy/submit/query, null on safety veto. No raw pointer escapes the slot.
// One unique epoch/slot per lifetime; output authorization/power clamp external.
template<std::size_t Capacity>
requires (Capacity > 0)
class FrameSlot final {
    using Status = contracts::Status;
    using Token = contracts::TxToken;
    using Phase = contracts::TxPhase;
public:
    FrameSlot(std::uint64_t epoch, std::uint32_t slot) noexcept : lease_(epoch, slot), epoch_(epoch) {}
    FrameSlot(const FrameSlot&) = delete;
    FrameSlot& operator=(const FrameSlot&) = delete;
    [[nodiscard]] Phase phase() const noexcept { return lease_.phase(); }
    [[nodiscard]] contracts::Result<Token> prepare(FrameSceneKey scene, std::span<const contracts::Rgb8> pixels) noexcept {
        using R = contracts::Result<Token>;
        if (scene.request.epoch != epoch_ || epoch_ == 0 || scene.applied_revision == 0 ||
            pixels.empty() || pixels.size() > Capacity) return R::failure(Status::invalid);
        auto token = lease_.begin_fill();
        if (!token.ok()) return R::failure(token.status());
        for (std::size_t i = 0; i < pixels.size(); ++i) data_[i] = pixels[i];
        active_ = FrameIdentity{scene, *token.get(), pixels.size()};
        if (lease_.ready(*token.get()) != Status::ok) return R::failure(Status::driver_fault);
        return R::success(Token{*token.get()});
    }
    [[nodiscard]] Status copy_ready(Token token, std::optional<FrameSceneKey> live,
                                    std::span<contracts::Rgb8> out) const noexcept {
        if (!matches_ready(token, live)) return Status::conflict;
        if (out.size() != active_->pixels) return Status::invalid;
        for (std::size_t i = 0; i < out.size(); ++i) out[i] = data_[i];
        return Status::ok;
    }
    [[nodiscard]] Status submit(Token token, std::optional<FrameSceneKey> live) noexcept {
        if (!matches_ready(token, live)) return Status::conflict;
        return lease_.submit(token);
    }
    [[nodiscard]] Status discard_ready(Token token) noexcept {
        const auto status = lease_.discard_ready(token);
        if (status == Status::ok) active_.reset();
        return status;
    }
    [[nodiscard]] Status complete(contracts::DriverCompletion event) noexcept {
        if (!active_ || event.token != active_->token || phase() != Phase::in_flight) return Status::conflict;
        const auto status = lease_.complete(event);
        last_ = FrameOutcome{*active_, status};
        if (status == Status::ok) active_.reset();
        return status;
    }
    [[nodiscard]] Status timeout(Token token) noexcept {
        const auto status = lease_.timeout(token);
        if (status == Status::ok) last_ = FrameOutcome{*active_, Status::timeout};
        return status;
    }
    // Only after verified external quiescence, never on a late completion.
    [[nodiscard]] Status reclaim_after_quiescence(Token token) noexcept {
        const auto status = lease_.reclaim_after_quiescence(token);
        if (status == Status::ok) active_.reset();
        return status;
    }
    [[nodiscard]] std::optional<FrameOutcome> last_outcome() const noexcept { return last_; }
    // Historical TX evidence matching latest eligible configuration; never
    // physical/optical state, even when the result is present.
    [[nodiscard]] std::optional<FrameIdentity> completed_for(std::optional<FrameSceneKey> live) const noexcept {
        if (!live || !last_ || last_->status != Status::ok || phase() == Phase::in_flight ||
            phase() == Phase::quarantined || last_->frame.scene != *live) return std::nullopt;
        return last_->frame;
    }
private:
    [[nodiscard]] bool matches_ready(Token token, std::optional<FrameSceneKey> live) const noexcept {
        return phase() == Phase::ready && active_ && active_->token == token && live && active_->scene == *live;
    }
    contracts::TxLease<> lease_;
    const std::uint64_t epoch_;
    std::array<contracts::Rgb8, Capacity> data_{};
    std::optional<FrameIdentity> active_;
    std::optional<FrameOutcome> last_;
};

} // namespace luma::render
