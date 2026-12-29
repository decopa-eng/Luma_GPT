#pragma once

#include "luma/storage/preset_history.hpp"

namespace luma::storage {

// Independent trusted persistence domain candidate. This journal detects torn
// writes, not rollback of its own entire medium. Native protection is external.
template<std::size_t Slots>
class HistoryFloor final {
    using Status=contracts::Status;
    template<class T> using Result=contracts::Result<T>;
public:
    using Floor=typename PresetHistory<Slots>::Floor;
    using Record=contracts::StorageRecord<20>;
    using Medium=std::array<typename Record::Bytes,2>;
    struct Selected {Floor floor;std::uint8_t slot;};
    struct Plan {typename Record::Bytes bytes;std::uint8_t slot;};
    static constexpr bool equal(Floor a,Floor b) noexcept {
        return a.lineage==b.lineage && a.sequence==b.sequence && a.generation==b.generation && a.next_id==b.next_id;
    }
    static constexpr bool advances(Floor a,Floor b) noexcept {
        return a.lineage && a.lineage==b.lineage && a.sequence && a.sequence!=UINT64_MAX &&
            b.sequence==a.sequence+1U && a.generation && b.generation>=a.generation &&
            b.generation-a.generation<=1 && a.next_id && b.next_id>=a.next_id &&
            (b.generation!=a.generation || b.next_id==a.next_id);
    }
    [[nodiscard]] static Result<Selected> recover(const Medium& m,std::uint64_t lineage) noexcept {
        using R=Result<Selected>;
        if (!lineage) return R::failure(Status::invalid);
        std::optional<Selected> best;
        for (std::uint8_t i=0;i<2;++i) {
            if (m[i][Record::marker_offset]==0) continue;
            auto v=decode(m[i]);if (!v.ok()) return R::failure(v.status());
            const auto f=*v.get();if (f.lineage!=lineage) return R::failure(Status::conflict);
            if (best && !(f.sequence>best->floor.sequence?advances(best->floor,f):advances(f,best->floor)))
                return R::failure(Status::conflict);
            if (!best || f.sequence>best->floor.sequence) best=Selected{f,i};
        }
        if (!best) return R::failure(Status::driver_fault);
        return R::success(Selected{*best});
    }
    [[nodiscard]] static Result<Plan> initialize(const Medium& m,std::uint64_t lineage) noexcept {
        for (const auto& r:m) for (auto b:r) if (b) return Result<Plan>::failure(Status::conflict);
        return encode({lineage,1,1,1},0);
    }
    [[nodiscard]] static Result<Plan> prepare(const Medium& m,Floor expected,Floor next) noexcept {
        auto live=recover(m,expected.lineage);
        if (!live.ok()) return Result<Plan>::failure(live.status());
        if (!equal(live.get()->floor,expected) || !advances(expected,next)) return Result<Plan>::failure(Status::conflict);
        return encode(next,static_cast<std::uint8_t>(1U-live.get()->slot));
    }
private:
    template<class B> static void put(B& b,std::size_t o,std::uint64_t v,unsigned n) noexcept {
        for (unsigned i=0;i<n;++i) b[o+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    template<class B> static std::uint64_t get(const B& b,std::size_t o,unsigned n) noexcept {
        std::uint64_t v=0;for (unsigned i=0;i<n;++i) v|=std::uint64_t{b[o+i]}<<(8U*i);return v;
    }
    static Result<Plan> encode(Floor f,std::uint8_t slot) noexcept {
        if (!f.lineage || !f.sequence || !f.generation || !f.next_id) return Result<Plan>::failure(Status::invalid);
        std::array<std::uint8_t,20> b{};put(b,0,f.lineage,8);put(b,8,f.generation,8);put(b,16,f.next_id,4);
        Plan p{};p.slot=slot;
        auto s=Record::encode(p.bytes,f.sequence,1,b);
        return s==Status::ok?Result<Plan>::success(std::move(p)):Result<Plan>::failure(s);
    }
    static Result<Floor> decode(const typename Record::Bytes& raw) noexcept {
        auto m=Record::inspect(raw,true);if (!m.ok()) return Result<Floor>::failure(m.status());
        if (m.get()->schema!=1 || m.get()->length!=20) return Result<Floor>::failure(Status::unsupported);
        const auto o=Record::payload_offset;
        Floor f{get(raw,o,8),m.get()->generation,get(raw,o+8,8),static_cast<std::uint32_t>(get(raw,o+16,4))};
        if (!f.lineage || !f.generation || !f.next_id) return Result<Floor>::failure(Status::invalid);
        return Result<Floor>::success(std::move(f));
    }
};

} // namespace luma::storage
