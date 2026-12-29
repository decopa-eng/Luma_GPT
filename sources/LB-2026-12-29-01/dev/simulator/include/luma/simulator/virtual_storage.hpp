#pragma once

#include "luma/contracts/storage_record.hpp"
#include "luma/contracts/checked_arithmetic.hpp"
#include <optional>

namespace luma::simulator {

// Host-only byte-write model for ordinary same-schema saves. No erase sector,
// flash physics, OTA selector, or migration/rollback retention policy implied.
// Medium survives reconstruction of this stateless transaction adapter.
template<std::size_t Capacity>
class VirtualStorage final {
public:
    using Record = contracts::StorageRecord<Capacity>;
    using Bytes = typename Record::Bytes;
    using Medium = std::array<Bytes, 2>;
    struct Selected { std::size_t slot; contracts::StorageMetadata metadata; };
    using Status = contracts::Status;

    [[nodiscard]] static contracts::Result<Selected> recover(const Medium& medium, std::uint32_t schema) noexcept {
        using R = contracts::Result<Selected>;
        if (schema == 0) return R::failure(Status::invalid);
        std::optional<Selected> best;
        for (std::size_t i = 0; i < medium.size(); ++i) {
            if (medium[i][Record::marker_offset] == 0) continue; // staged/inactive
            auto record = Record::inspect(medium[i], true);
            // Fail closed rather than silently roll back an acknowledged save.
            if (!record.ok()) return R::failure(Status::driver_fault);
            if (record.get()->schema != schema) return R::failure(Status::unsupported);
            if (best && best->metadata.generation == record.get()->generation) return R::failure(Status::conflict);
            if (!best || best->metadata.generation < record.get()->generation)
                best = Selected{i, *record.get()};
        }
        if (!best) return R::failure(Status::driver_fault); // never auto-format
        return R::success(Selected{*best});
    }

    // Simulate interruption after exactly budget successful byte writes. A
    // timeout never claims durability. No previous active slot is modified.
    // Caller must ensure ordinary saves are permitted to recycle inactive slot;
    // OTA rollback-protected generations are outside this adapter's scope.
    [[nodiscard]] static Status save(Medium& medium, std::uint32_t schema,
            std::span<const std::uint8_t> payload, std::size_t budget,
            bool corrupt_staged = false) noexcept {
        auto previous = recover(medium, schema);
        if (!previous.ok()) return previous.status();
        std::uint64_t generation{};
        if (!contracts::checked_add(previous.get()->metadata.generation, std::uint64_t{1}, generation))
            return Status::resource_limit;
        Bytes candidate{};
        const auto encoded = Record::encode(candidate, generation, schema, payload);
        if (encoded != Status::ok) return encoded;
        auto& target = medium[1 - previous.get()->slot];
        auto write = [&](std::size_t index, std::uint8_t value) noexcept {
            if (budget == 0) return false;
            --budget;
            target[index] = value;
            return true;
        };
        if (!write(Record::marker_offset, 0)) return Status::timeout;
        for (std::size_t i = 0; i < Record::marker_offset; ++i)
            if (!write(i, candidate[i])) return Status::timeout;
        if (corrupt_staged) target[Record::payload_offset] ^= 1U;
        if (target != candidate || !Record::inspect(target, false).ok()) return Status::driver_fault;
        if (!write(Record::marker_offset, Record::committed)) return Status::timeout;
        candidate[Record::marker_offset] = Record::committed;
        if (target != candidate || !Record::inspect(target, true).ok()) return Status::driver_fault;
        return Status::ok;
    }
    static constexpr std::size_t write_count = Record::marker_offset + 2;
};

} // namespace luma::simulator
