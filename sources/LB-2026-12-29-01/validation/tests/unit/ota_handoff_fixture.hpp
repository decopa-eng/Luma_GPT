#pragma once
#include "luma/lifecycle/ota_handoff.hpp"
#include "luma/storage/history_floor.hpp"
#include <cstdio>
using namespace luma::lifecycle;
using F=luma::storage::HistoryFloor<3>;
using C=OtaCodec;
using Cat=luma::contracts::PresetCatalog<3>;
using luma::contracts::ScenePreset;
using luma::contracts::ScenePresetCodec;
constexpr auto ok=Status::ok;
#define CHECK(c,n) do {if(!(c)){std::fprintf(stderr,"assertion %d\n",n);return n;}}while(false)
constexpr OtaTicket sample() noexcept {
    OtaTicket t{};t.before.sequence=2;t.after.sequence=3;
    t.before.binding.image[31]=1;t.before.binding.data[31]=3;
    t.after.binding.image[31]=2;t.after.binding.data[31]=4;
    t.before.binding.lineage=t.after.binding.lineage=77;
    t.before.binding.generation=2;t.after.binding.generation=3;
    t.before.binding.schema=1;t.after.binding.schema=2;
    t.before.binding.next_id=3;t.after.binding.next_id=3;return t;
}
constexpr auto t=sample();
// Trusted host bootloader/storage fixture. Synthetic fingerprints and a byte
// medium, not actual firmware signature, migration or flash verification.
struct Backend {
    using Data=luma::contracts::StorageRecord<Cat::byte_size>;
    C::Ticket::Bytes ticket{};
    std::array<C::Selector::Bytes,2> selectors{};
    F::Medium floors{};
    std::array<Data::Bytes,2> data{};
    Digest running=t.after.binding.image;ImageState state=ImageState::pending;
    bool claimed{},admitted=true,healthy=true,migration_allowed=true,lose{},bad_ack{};
    unsigned writes{},validations{},new_reads{},observations{},releases{};
    std::size_t budget=SIZE_MAX;
    template<class R> Status write(typename R::Bytes& dest,const typename R::Bytes& src) noexcept {
        auto byte=[&](std::size_t i,std::uint8_t v){if(!budget)return false;--budget;dest[i]=v;return true;};
        if(!byte(R::marker_offset,0)) return Status::timeout;
        for(std::size_t i=0;i<R::marker_offset;++i) if(!byte(i,src[i])) return Status::timeout;
        if(dest!=src || !R::inspect(dest,false).ok()) return Status::driver_fault;
        if(!byte(R::marker_offset,R::committed)) return Status::timeout;
        auto exact=src;exact[R::marker_offset]=R::committed;
        return dest==exact?(lose?Status::timeout:ok):Status::driver_fault;
    }
    static F::Floor convert(OtaFloor f) noexcept {return {f.lineage,f.sequence,f.generation,f.next_id};}
    static Cat::Bytes payload(const OtaBinding&) noexcept {
        auto out=Cat::empty();ScenePreset scene{120,{1,2,3},{}};
        auto bytes=ScenePresetCodec::encode(scene,300);
        if(!bytes.ok() || !Cat::create(out,*bytes.get(),300).ok() ||
            !Cat::create(out,*bytes.get(),300).ok() || Cat::erase(out,1,300)!=ok) return {};
        return out;
    }
    bool seed() noexcept {
        C::Selector::Bytes sel{};auto fl=F::initialize(floors,77);
        if(C::encode(sel,t.before)!=ok || !fl.ok() || write<C::Selector>(selectors[0],sel)!=ok || write<F::Record>(floors[0],fl.get()->bytes)!=ok)return false;
        auto floor=F::prepare(floors,{77,1,1,1},convert(floor_of(t.before)));
        if(!floor.ok() || write<F::Record>(floors[floor.get()->slot],floor.get()->bytes)!=ok)return false;
        // The already-staged data is distinct and old compatible bytes remain.
        for(unsigned i=0;i<2;++i){const auto& b=i?t.after.binding:t.before.binding;Data::Bytes raw{};
            if(Data::encode(raw,b.generation,b.schema,payload(b))!=ok || write<Data>(data[i],raw)!=ok)return false;}
        return true;
    }
    Status claim() noexcept {if(claimed || !admitted)return Status::busy;claimed=true;return ok;}
    void release() noexcept {claimed=false;++releases;}
    Status observe(OtaFacts& f) noexcept {
        if(!claimed)return Status::unauthorized;
        ++observations;auto sel=C::recover(selectors);auto fl=F::recover(floors,77);
        if(!sel.ok())return sel.status();
        if(!fl.ok())return fl.status();
        const auto x=fl.get()->floor;f={running,state,*sel.get(),{x.lineage,x.sequence,x.generation,x.next_id},ticket};return ok;
    }
    Status verify(const OtaBinding& b) noexcept {
        if(!claimed)return Status::unauthorized;
        unsigned i=0;if(b==t.after.binding){i=1;++new_reads;}else if(b!=t.before.binding)return Status::conflict;
        Data::Bytes raw{};if(Data::encode(raw,b.generation,b.schema,payload(b))!=ok)return Status::invalid;
        raw[Data::marker_offset]=Data::committed;
        if(raw!=data[i])return Status::driver_fault;
        auto meta=Cat::inspect(std::span<const std::uint8_t>(data[i]).subspan(Data::payload_offset,Cat::byte_size),300);
        return meta.ok() && meta.get()->next_id==b.next_id?ok:Status::conflict;
    }
    Status verify_migration(const OtaTicket& requested) noexcept {
        // Same canonical LC contents in distinct synthetic schema envelopes.
        // Real cross-schema migration must supply its own semantic proof.
        if(!migration_allowed || requested!=t)return Status::conflict;
        for(std::size_t i=0;i<Cat::byte_size;++i)
            if(data[0][Data::payload_offset+i]!=data[1][Data::payload_offset+i])return Status::conflict;
        return ok;
    }
    Status health(const OtaBinding&) noexcept {++validations;return healthy?ok:Status::driver_fault;}
    bool same(const OtaFacts& f) noexcept {
        OtaFacts live{};return observe(live)==ok && live.running==f.running && live.state==f.state &&
            live.selected==f.selected && live.floor==f.floor && live.ticket==f.ticket;
    }
    Status write_ticket(const OtaFacts& f,const C::Ticket::Bytes& next) noexcept {
        if(!same(f))return Status::conflict;
        ++writes;if(bad_ack)return ok;return write<C::Ticket>(ticket,next);
    }
    Status mark_valid(const OtaFacts& f) noexcept {
        if(!same(f))return Status::conflict;
        ++writes;if(!budget)return Status::timeout;--budget;
        if(!bad_ack)state=ImageState::valid;
        return lose?Status::timeout:ok;
    }
    Status select(const OtaFacts& f,const OtaSelection& next) noexcept {
        if(!same(f))return Status::conflict;
        ++writes;if(bad_ack)return ok;C::Selector::Bytes raw{};if(C::encode(raw,next)!=ok)return Status::invalid;
        return write<C::Selector>(selectors[1],raw);
    }
    Status advance_floor(const OtaFacts& f,OtaFloor next) noexcept {
        if(!same(f))return Status::conflict;
        auto p=F::prepare(floors,convert(f.floor),convert(next));if(!p.ok())return p.status();
        ++writes;if(bad_ack)return ok;return write<F::Record>(floors[p.get()->slot],p.get()->bytes);
    }
};
// Explicitly permissive policy for the lower-level transition fixture only.
struct UnboundHandoffPolicy {
    template<class B> Result<bool> finish(B&,const OtaFacts&,const OtaTicket&) noexcept {return Result<bool>::success(true);}
    template<class B> Status authorize(B&,const OtaFacts&,const OtaTicket&) const noexcept {return Status::ok;}
};
