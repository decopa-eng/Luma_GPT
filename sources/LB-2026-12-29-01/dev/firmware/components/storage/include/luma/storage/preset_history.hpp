#pragma once

#include "luma/contracts/preset_catalog.hpp"
#include "luma/contracts/storage_record.hpp"

namespace luma::storage {

// Portable cold-path selector candidate. Medium is an input snapshot, not a
// native flash mapping. The exclusive writer must compare the selector token,
// write/read back data before selector, then ACK only exact committed readback.
// External trusted floor is required to detect wholesale medium rollback.
template<std::size_t Slots>
class PresetHistory final {
    using Cat=contracts::PresetCatalog<Slots>;
    using Status=contracts::Status;
    template<class T> using Result=contracts::Result<T>;
public:
    using Catalog=typename Cat::Bytes;
    using Data=contracts::StorageRecord<8+Cat::byte_size>;
    using Selector=contracts::StorageRecord<32>;
    static constexpr std::uint8_t none=255;
    struct Medium {
        std::array<typename Data::Bytes,3> data{};
        std::array<typename Selector::Bytes,2> selectors{};
    };
    struct Floor { std::uint64_t lineage{},sequence{},generation{}; std::uint32_t next_id{}; };
    struct State {
        Floor floor;
        std::uint64_t retained_generation{};
        std::uint8_t active{},retained{none},selector{};
    };
    enum class Action { save,pin,release,undo };
    struct Plan {
        std::uint64_t expected_sequence{};
        std::uint8_t data_slot{none},selector_slot{};
        typename Data::Bytes data{};
        typename Selector::Bytes selector{};
    };

    [[nodiscard]] static Result<State> recover(const Medium& medium,Floor minimum,
            std::uint32_t capacity) noexcept {
        using R=Result<State>;
        if (!minimum.lineage || !minimum.sequence || !minimum.generation || !minimum.next_id || !capacity)
            return R::failure(Status::invalid);
        std::optional<State> best;
        for (std::uint8_t i=0;i<2;++i) {
            const auto& raw=medium.selectors[i];
            if (raw[Selector::marker_offset]==0) continue;
            auto decoded=decode_selector(raw,i);
            if (!decoded.ok()) return R::failure(decoded.status());
            const auto s=*decoded.get();
            if (s.floor.lineage!=minimum.lineage) return R::failure(Status::conflict);
            if (best) {
                const auto& newer=s.floor.sequence>best->floor.sequence?s:*best;
                const auto& older=s.floor.sequence>best->floor.sequence?*best:s;
                if (newer.floor.sequence-older.floor.sequence!=1 ||
                    newer.floor.generation<older.floor.generation ||
                    newer.floor.generation-older.floor.generation>1 ||
                    newer.floor.next_id<older.floor.next_id)
                    return R::failure(Status::conflict);
                if (newer.floor.generation==older.floor.generation) {
                    // A selector-only change may only pin or release the
                    // current data; it cannot publish a different catalog.
                    if (newer.active!=older.active || newer.floor.next_id!=older.floor.next_id ||
                        (newer.retained==none)==(older.retained==none) ||
                        (newer.retained!=none && newer.retained!=newer.active))
                        return R::failure(Status::conflict);
                } else if (newer.active==older.active || newer.active==older.retained ||
                    newer.retained!=older.retained || newer.retained_generation!=older.retained_generation)
                    return R::failure(Status::conflict);
            }
            if (!best || s.floor.sequence>best->floor.sequence) best=s;
        }
        if (!best) return R::failure(Status::driver_fault);
        const auto s=*best;
        if (s.floor.sequence<minimum.sequence || s.floor.generation<minimum.generation || s.floor.next_id<minimum.next_id)
            return R::failure(Status::conflict);
        auto active=inspect_data(medium.data[s.active],s.floor.lineage,s.floor.generation,capacity);
        if (!active.ok()) return R::failure(active.status());
        if (active.get()->next_id!=s.floor.next_id) return R::failure(Status::conflict);
        if (s.retained!=none) {
            auto old=inspect_data(medium.data[s.retained],s.floor.lineage,s.retained_generation,capacity);
            if (!old.ok()) return R::failure(old.status());
            if (old.get()->next_id>s.floor.next_id) return R::failure(Status::conflict);
        }
        return R::success(State{s});
    }

    // Explicit provisioning only on a wholly blank medium. Never recovery.
    [[nodiscard]] static Result<Plan> initialize(const Medium& medium,std::uint64_t lineage,
            std::uint32_t capacity) noexcept {
        using R=Result<Plan>;
        if (!lineage || !capacity) return R::failure(Status::invalid);
        for (const auto& r:medium.data) for (auto b:r) if (b) return R::failure(Status::conflict);
        for (const auto& r:medium.selectors) for (auto b:r) if (b) return R::failure(Status::conflict);
        Plan plan{};plan.data_slot=0;
        const State state{{lineage,1,1,1},0,0,none,0};
        if (auto st=encode_data(plan.data,lineage,1,Cat::empty());st!=Status::ok) return R::failure(st);
        if (auto st=encode_selector(plan.selector,state);st!=Status::ok) return R::failure(st);
        return R::success(std::move(plan));
    }

    // No mutation of medium on any path. Only trusted same-lineage undo may
    // resurrect an old ID; ordinary save may not allocate below high-water.
    [[nodiscard]] static Result<Plan> prepare(const Medium& medium,Floor minimum,
            std::uint64_t expected,Action action,const Catalog* candidate,std::uint32_t capacity) noexcept {
        using R=Result<Plan>;
        auto selected=recover(medium,minimum,capacity);if (!selected.ok()) return R::failure(selected.status());
        auto s=*selected.get();
        if (expected!=s.floor.sequence) return R::failure(Status::conflict);
        if (expected==UINT64_MAX) return R::failure(Status::resource_limit);
        if ((action==Action::save)!=(candidate!=nullptr)) return R::failure(Status::invalid);
        Plan plan{};plan.expected_sequence=expected;plan.selector_slot=static_cast<std::uint8_t>(1U-s.selector);
        ++s.floor.sequence;s.selector=plan.selector_slot;
        if (action==Action::pin) {
            if (s.retained!=none) return R::failure(Status::busy);
            s.retained=s.active;s.retained_generation=s.floor.generation;
        } else if (action==Action::release) {
            if (s.retained==none) return R::failure(Status::conflict);
            s.retained=none;s.retained_generation=0;
        } else if (action==Action::save || action==Action::undo) {
            if (s.floor.generation==UINT64_MAX) return R::failure(Status::resource_limit);
            const auto previous=s.active;
            for (std::uint8_t i=0;i<3;++i) if (i!=s.active && i!=s.retained) {plan.data_slot=i;break;}
            if (plan.data_slot==none) return R::failure(Status::resource_limit);
            s.active=plan.data_slot;++s.floor.generation;
            if (action==Action::undo) {
                if (s.retained==none) return R::failure(Status::conflict);
                if (auto st=encode_undo(plan.data,medium,s,previous,capacity);st!=Status::ok) return R::failure(st);
            } else {
                const auto current=std::span<const std::uint8_t>(medium.data[previous]).subspan(Data::payload_offset+8,Cat::byte_size);
                auto meta=Cat::validate_save(current,*candidate,capacity);if (!meta.ok()) return R::failure(meta.status());
                s.floor.next_id=meta.get()->next_id;
                if (auto st=encode_data(plan.data,s.floor.lineage,s.floor.generation,*candidate);st!=Status::ok) return R::failure(st);
            }
        } else return R::failure(Status::invalid);
        if (auto st=encode_selector(plan.selector,s);st!=Status::ok) return R::failure(st);
        return R::success(std::move(plan));
    }

    // Exact selected catalog only, never an unselected newer data record.
    [[nodiscard]] static Result<Catalog> read(const Medium& medium,Floor minimum,std::uint32_t capacity) noexcept {
        auto s=recover(medium,minimum,capacity);
        if (!s.ok()) return Result<Catalog>::failure(s.status());
        return Result<Catalog>::success(copy_catalog(medium.data[s.get()->active]));
    }
private:
    template<class B> static void put(B& b,std::size_t offset,std::uint64_t v,unsigned n) noexcept {
        for (unsigned i=0;i<n;++i) b[offset+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    template<class B> static std::uint64_t get(const B& b,std::size_t offset,unsigned n) noexcept {
        std::uint64_t v=0;for (unsigned i=0;i<n;++i) v|=std::uint64_t{b[offset+i]}<<(8U*i);return v;
    }
    static Status encode_data(typename Data::Bytes& out,std::uint64_t lineage,std::uint64_t generation,const Catalog& c) noexcept {
        std::array<std::uint8_t,8+Cat::byte_size> payload{};put(payload,0,lineage,8);
        for (std::size_t i=0;i<c.size();++i) payload[8+i]=c[i];
        return Data::encode(out,generation,1,payload);
    }
    static Result<typename Cat::Metadata> inspect_data(const typename Data::Bytes& raw,std::uint64_t lineage,
            std::uint64_t generation,std::uint32_t capacity) noexcept {
        using R=Result<typename Cat::Metadata>;
        auto m=Data::inspect(raw,true);if (!m.ok()) return R::failure(m.status());
        if (m.get()->schema!=1 || m.get()->length!=8+Cat::byte_size) return R::failure(Status::unsupported);
        if (m.get()->generation!=generation || get(raw,Data::payload_offset,8)!=lineage) return R::failure(Status::conflict);
        return Cat::inspect(std::span<const std::uint8_t>(raw).subspan(Data::payload_offset+8,Cat::byte_size),capacity);
    }
    static Status encode_undo(typename Data::Bytes& out,const Medium& m,const State& s,
            std::uint8_t previous,std::uint32_t capacity) noexcept {
        auto current=copy_catalog(m.data[previous]);const auto old=copy_catalog(m.data[s.retained]);
        if (auto st=Cat::restore(current,old,capacity);st!=Status::ok) return st;
        return encode_data(out,s.floor.lineage,s.floor.generation,current);
    }
    static Catalog copy_catalog(const typename Data::Bytes& raw) noexcept {
        Catalog c{};for (std::size_t i=0;i<c.size();++i) c[i]=raw[Data::payload_offset+8+i];return c;
    }
    static Status encode_selector(typename Selector::Bytes& out,const State& s) noexcept {
        std::array<std::uint8_t,32> b{};
        put(b,0,s.floor.lineage,8);put(b,8,s.floor.generation,8);put(b,16,s.retained_generation,8);
        put(b,24,s.floor.next_id,4);b[28]=s.active;b[29]=s.retained;
        return Selector::encode(out,s.floor.sequence,1,b);
    }
    static Result<State> decode_selector(const typename Selector::Bytes& raw,std::uint8_t slot) noexcept {
        using R=Result<State>;
        auto m=Selector::inspect(raw,true);if (!m.ok()) return R::failure(m.status());
        if (m.get()->schema!=1 || m.get()->length!=32) return R::failure(Status::unsupported);
        auto b=std::span<const std::uint8_t>(raw).subspan(Selector::payload_offset,32);
        State s{{get(b,0,8),m.get()->generation,get(b,8,8),static_cast<std::uint32_t>(get(b,24,4))},
            get(b,16,8),b[28],b[29],slot};
        if (!s.floor.lineage || !s.floor.generation || !s.floor.next_id || s.active>=3 || b[30] || b[31] ||
            (s.retained==none)!=(s.retained_generation==0) ||
            (s.retained!=none && (s.retained>=3 || s.retained_generation>s.floor.generation ||
              ((s.retained==s.active)!=(s.retained_generation==s.floor.generation))))) return R::failure(Status::invalid);
        return R::success(std::move(s));
    }
};

} // namespace luma::storage
