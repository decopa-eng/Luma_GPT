#pragma once

#include "luma/contracts/result.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace luma::contracts {

// CRC-32/ISO-HDLC; detects accidental corruption, not authentication.
[[nodiscard]] constexpr std::uint32_t storage_crc32(std::span<const std::uint8_t> bytes) noexcept {
    std::uint32_t crc = 0xffffffffU;
    for (auto byte : bytes) {
        crc ^= byte;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1U) ^ ((crc & 1U) ? 0xedb88320U : 0U);
    }
    return crc ^ 0xffffffffU;
}

struct StorageMetadata {
    std::uint64_t generation;
    std::uint32_t schema;
    std::uint32_t length;
};

// Internal reference envelope, not a frozen production flash format.
// Explicit little endian, CRC covers header and entire zero-padded payload.
// Marker outside CRC, committed only after verified staged readback.
template<std::size_t Capacity>
requires (Capacity > 0 && Capacity <= std::numeric_limits<std::uint32_t>::max() &&
          Capacity <= std::numeric_limits<std::size_t>::max() - 21)
struct StorageRecord final {
    static constexpr std::size_t payload_offset = 16;
    static constexpr std::size_t crc_offset = payload_offset + Capacity;
    static constexpr std::size_t marker_offset = crc_offset + 4;
    static constexpr std::uint8_t committed = 0xa5;
    using Bytes = std::array<std::uint8_t, marker_offset + 1>;

    [[nodiscard]] static constexpr Status encode(Bytes& out, std::uint64_t generation,
            std::uint32_t schema, std::span<const std::uint8_t> payload) noexcept {
        if (generation == 0 || schema == 0 || payload.empty() || payload.size() > Capacity)
            return Status::invalid;
        // Payload must not alias out. Caller owns the buffers.
        out = {};
        put(out, 0, generation, 8);
        put(out, 8, schema, 4);
        put(out, 12, payload.size(), 4);
        for (std::size_t i = 0; i < payload.size(); ++i) out[payload_offset + i] = payload[i];
        put(out, crc_offset, storage_crc32(std::span<const std::uint8_t>(out).first(crc_offset)), 4);
        return Status::ok;
    }
    [[nodiscard]] static constexpr Result<StorageMetadata> inspect(const Bytes& bytes,
            bool require_committed) noexcept {
        using R = Result<StorageMetadata>;
        if (bytes[marker_offset] != (require_committed ? committed : 0)) return R::failure(Status::invalid);
        const auto generation = get(bytes, 0, 8);
        const auto schema = static_cast<std::uint32_t>(get(bytes, 8, 4));
        const auto length = static_cast<std::uint32_t>(get(bytes, 12, 4));
        if (generation == 0 || schema == 0 || length == 0 || length > Capacity)
            return R::failure(Status::invalid);
        if (get(bytes, crc_offset, 4) != storage_crc32(std::span<const std::uint8_t>(bytes).first(crc_offset)))
            return R::failure(Status::driver_fault);
        return R::success(StorageMetadata{generation, schema, length});
    }
private:
    static constexpr void put(Bytes& bytes, std::size_t offset, std::uint64_t value, unsigned count) noexcept {
        for (unsigned i = 0; i < count; ++i) bytes[offset + i] = static_cast<std::uint8_t>(value >> (8U * i));
    }
    static constexpr std::uint64_t get(const Bytes& bytes, std::size_t offset, unsigned count) noexcept {
        std::uint64_t value = 0;
        for (unsigned i = 0; i < count; ++i) value |= std::uint64_t{bytes[offset + i]} << (8U * i);
        return value;
    }
};

} // namespace luma::contracts
