#pragma once

#include "luma/resources/reservation_ledger.hpp"
#include <span>

namespace luma::resources {

// Single-owner synchronous value storage, never a DMA/ISR buffer. No borrowed
// address escapes. Fixed storage is paid at construction; ledger bytes count
// occupied aligned blocks, not dynamically allocated heap or metadata cost.
template<std::size_t Slots, std::size_t Bytes, std::size_t Alignment,
         contracts::UnsignedInteger Sequence = std::uint64_t>
requires (Slots > 0 && Bytes > 0 && Alignment > 0 &&
          (Alignment & (Alignment - 1)) == 0 && Alignment <= alignof(std::max_align_t) &&
          Bytes <= std::numeric_limits<std::uint32_t>::max() - Alignment)
class FixedBytePool final {
    struct alignas(Alignment) Block { std::array<std::uint8_t, Bytes> data{}; };
    struct Slot { Block block{}; std::uint64_t sequence{}; std::size_t length{}; bool committed{}; };
    using Status = contracts::Status;
public:
    static constexpr std::size_t block_bytes = sizeof(Block);
    static constexpr std::size_t block_alignment = alignof(Block);
    FixedBytePool(std::uint64_t incarnation, ResourceCredits limit) noexcept
        : ledger_(incarnation, limit), incarnation_(incarnation) {}
    FixedBytePool(const FixedBytePool&) = delete;
    FixedBytePool& operator=(const FixedBytePool&) = delete;
    [[nodiscard]] ResourceCredits used() const noexcept { return ledger_.used(); }
    [[nodiscard]] contracts::Result<ReservationHandle> prepare(std::span<const std::uint8_t> input,
            std::uint32_t cycles, std::uint64_t now, std::uint64_t expires) noexcept {
        using R = contracts::Result<ReservationHandle>;
        if (input.empty() || input.size() > Bytes) return R::failure(Status::invalid);
        auto reserved = ledger_.reserve({static_cast<std::uint32_t>(block_bytes), cycles}, now, expires);
        if (!reserved.ok()) return R::failure(reserved.status());
        const auto handle = *reserved.get();
        auto& slot = slots_[handle.slot];
        slot = {};
        slot.sequence = handle.sequence;
        slot.length = input.size();
        for (std::size_t i = 0; i < input.size(); ++i) slot.block.data[i] = input[i];
        return R::success(ReservationHandle{handle});
    }
    [[nodiscard]] Status commit(ReservationHandle handle, std::uint64_t now) noexcept {
        auto* slot = find(handle);
        if (!slot || slot->committed) return Status::conflict;
        const auto status = ledger_.commit(handle, now);
        if (status == Status::ok) slot->committed = true;
        return status;
    }
    [[nodiscard]] Status copy_out(ReservationHandle handle, std::span<std::uint8_t> out) const noexcept {
        const auto* slot = find(handle);
        if (!slot || !slot->committed) return Status::conflict;
        if (out.size() != slot->length) return Status::invalid;
        for (std::size_t i = 0; i < out.size(); ++i) out[i] = slot->block.data[i];
        return Status::ok;
    }
    [[nodiscard]] Status cancel(ReservationHandle handle) noexcept {
        auto* slot = find(handle);
        if (!slot || slot->committed) return Status::conflict;
        const auto status = ledger_.cancel(handle);
        if (status == Status::ok) *slot = {};
        return status;
    }
    [[nodiscard]] Status release(ReservationHandle handle) noexcept {
        auto* slot = find(handle);
        if (!slot || !slot->committed) return Status::conflict;
        const auto status = ledger_.release(handle);
        if (status == Status::ok) *slot = {};
        return status;
    }
private:
    [[nodiscard]] const Slot* find(ReservationHandle h) const noexcept {
        if (h.incarnation != incarnation_ || h.slot >= Slots || h.sequence == 0) return nullptr;
        const auto& slot = slots_[h.slot];
        return slot.sequence == h.sequence ? &slot : nullptr;
    }
    [[nodiscard]] Slot* find(ReservationHandle h) noexcept {
        return const_cast<Slot*>(static_cast<const FixedBytePool&>(*this).find(h));
    }
    ReservationLedger<Slots, Sequence> ledger_;
    const std::uint64_t incarnation_;
    std::array<Slot, Slots> slots_{};
};

} // namespace luma::resources
