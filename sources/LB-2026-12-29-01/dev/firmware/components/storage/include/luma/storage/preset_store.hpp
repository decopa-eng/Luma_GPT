#pragma once

#include "luma/contracts/preset_catalog.hpp"
#include "luma/contracts/storage_record.hpp"

namespace luma::storage {

// Trusted, serialized cold-path port contract: claim/release bind an exclusive
// owner for its lifetime. read copies a complete committed generation; commit
// compares expected generation, preserves protected generations, and reports
// success only after durable ACK. matches verifies exact committed readback.
// Calls are synchronous, bounded, noexcept, and retain no caller references.
// The composition must supply unique epochs and a trusted recovery floor.
// No external authorization, flash maintenance, or OTA selector is implied.
struct CatalogStamp {
    std::uint64_t epoch{}, generation{};
    constexpr bool operator==(const CatalogStamp&) const noexcept = default;
};
struct CatalogReceipt { CatalogStamp stamp; std::uint32_t id; };

template<std::size_t Slots, class Port>
class PresetStore final {
    using Cat=contracts::PresetCatalog<Slots>;
    using Bytes=typename Cat::Bytes;
    using Status=contracts::Status;
    template<class T> using Result=contracts::Result<T>;
    using Receipt=Result<CatalogReceipt>;
    using Codec=contracts::ScenePresetCodec;
    struct Busy {
        bool& flag;
        explicit Busy(bool& b) noexcept : flag(b) {flag=true;}
        ~Busy() {flag=false;}
        Busy(const Busy&)=delete;
        Busy& operator=(const Busy&)=delete;
    };
public:
    using IdList=typename Cat::IdList;
    PresetStore(Port& port,std::uint64_t epoch,std::uint32_t capacity,
                std::uint64_t minimum_generation) noexcept
        : port_(port),epoch_(epoch),floor_(minimum_generation),capacity_(capacity) {
        if (epoch_ && capacity_) claimed_=port_.claim(this);
    }
    ~PresetStore() {if (claimed_) port_.release(this);}
    PresetStore(const PresetStore&)=delete;
    PresetStore& operator=(const PresetStore&)=delete;
    PresetStore(PresetStore&&)=delete;
    PresetStore& operator=(PresetStore&&)=delete;

    [[nodiscard]] Status recover() noexcept {
        auto read=[&](Bytes& data,std::uint64_t& g) noexcept {return port_.read(this,data,g);};
        auto permit=[](CatalogStamp,std::span<const std::uint8_t>) noexcept {return Status::ok;};
        auto verify=[](const Bytes&) noexcept {return Status::ok;};
        return recover_impl(read,permit,verify);
    }
    // Explicit post-handoff mount path. Read an already committed floor only;
    // no implicit floor repair. The synchronous fresh policy must verify
    // the exact candidate bytes/epoch/generation and full owner authority
    // under this same exclusive claim. No cached ready observation is a grant.
    // Caller must keep authority stable across publication; no reentry.
    template<class Permit>
    [[nodiscard]] Status recover_committed_checked(Permit&& permit) noexcept {
        typename Port::CommittedState state{};
        auto read=[&](Bytes& data,std::uint64_t& g) noexcept {
            if (auto s=port_.observe_committed(this,state,data);s!=Status::ok) return s;
            g=state.floor.generation;return Status::ok;
        };
        auto verify=[&](const Bytes& data) noexcept {return port_.matches_committed(this,state,data);};
        return recover_impl(read,permit,verify);
    }
    [[nodiscard]] Result<CatalogStamp> stamp() const noexcept {
        if (!claimed_) return Result<CatalogStamp>::failure(Status::unauthorized);
        if (busy_ || !ready_) return Result<CatalogStamp>::failure(Status::busy);
        return Result<CatalogStamp>::success({epoch_,generation_});
    }
    // Low-level trusted calls retain their original semantics. Application
    // management uses checked variants to reauthorize after staging, before
    // a no-op receipt or durable commit. Predicate is synchronous, bounded,
    // noexcept, non-reentrant, and cannot mutate the staged data.
    [[nodiscard]] Receipt create(CatalogStamp expected,std::span<const std::uint8_t> scene) noexcept {
        return create_checked(expected,scene,allow_trusted);
    }
    [[nodiscard]] Receipt replace(CatalogStamp expected,std::uint32_t id,std::span<const std::uint8_t> scene) noexcept {
        return replace_checked(expected,id,scene,allow_trusted);
    }
    [[nodiscard]] Receipt erase(CatalogStamp expected,std::uint32_t id) noexcept {
        return erase_checked(expected,id,allow_trusted);
    }
    template<class Permit>
    [[nodiscard]] Receipt create_checked(CatalogStamp expected,std::span<const std::uint8_t> scene,Permit&& permit) noexcept {
        return edit(expected,[&](Bytes& b,bool&) noexcept {return Cat::create(b,scene,capacity_);},permit);
    }
    template<class Permit>
    [[nodiscard]] Receipt replace_checked(CatalogStamp expected,std::uint32_t id,std::span<const std::uint8_t> scene,Permit&& permit) noexcept {
        return edit(expected,[&](Bytes& b,bool& changed) noexcept {return edited(Cat::replace(b,id,scene,capacity_,&changed),id);},permit);
    }
    template<class Permit>
    [[nodiscard]] Receipt erase_checked(CatalogStamp expected,std::uint32_t id,Permit&& permit) noexcept {
        return edit(expected,[&](Bytes& b,bool&) noexcept {return edited(Cat::erase(b,id,capacity_),id);},permit);
    }
    // Explicit selection of owned canonical data only. The caller must still
    // use the normal authorized light-command endpoint; never directly apply.
    [[nodiscard]] Result<Codec::Bytes> resolve(CatalogStamp expected,std::uint32_t id) noexcept {
        using R=Result<Codec::Bytes>;
        if (auto s=check(expected);s!=Status::ok) return R::failure(s);
        Busy guard(busy_);Bytes data{};
        if (auto s=load(data);s!=Status::ok) return R::failure(s);
        return Cat::lookup_encoded(data,id,capacity_);
    }
    // Cold read of one exact ready generation. Failure never returns a
    // partial option list. Same existing serialized storage ownership.
    [[nodiscard]] Result<IdList> list_ids(CatalogStamp expected) noexcept {
        using R=Result<IdList>;
        if (auto s=check(expected);s!=Status::ok) return R::failure(s);
        Busy guard(busy_);Bytes data{};
        if (auto s=load(data);s!=Status::ok) return R::failure(s);
        return Cat::list_ids(data,capacity_);
    }
private:
    template<class Read,class Permit,class Verify>
    [[nodiscard]] Status recover_impl(Read& read,Permit& permit,Verify& verify) noexcept {
        static_assert(noexcept(permit(CatalogStamp{},std::span<const std::uint8_t>{})));
        if (!claimed_) return Status::unauthorized;
        if (busy_) return Status::busy;
        if (ready_) return Status::conflict;
        Busy guard(busy_);
        Bytes data{};std::uint64_t g{};
        if (auto s=read(data,g);s!=Status::ok) return s;
        auto meta=Cat::inspect(data,capacity_);
        if (!meta.ok()) return meta.status();
        if (!g || g<floor_ || meta.get()->next_id<next_id_) return Status::conflict;
        // Once mounted, only this owner's unacknowledged next generation may
        // be discovered; an unrelated writer is not a recovery mechanism.
        const auto crc=contracts::storage_crc32(data);
        if (generation_) {
            if (g==generation_) {
                if (crc!=current_crc_ || meta.get()->next_id!=next_id_) return Status::conflict;
            } else if (!pending_ || generation_==UINT64_MAX || g!=generation_+1U ||
                       crc!=pending_crc_ || meta.get()->next_id!=pending_id_) return Status::conflict;
        }
        if (auto s=permit(CatalogStamp{epoch_,g},std::span<const std::uint8_t>(data));s!=Status::ok) return s;
        if (auto s=verify(data);s!=Status::ok) return s;
        current_crc_=crc;
        generation_=g;floor_=g;next_id_=meta.get()->next_id;
        pending_=false;ready_=true;return Status::ok;
    }
    [[nodiscard]] Status check(CatalogStamp expected) const noexcept {
        if (!claimed_) return Status::unauthorized;
        if (busy_ || !ready_) return Status::busy;
        if (expected!=CatalogStamp{epoch_,generation_}) return Status::conflict;
        return Status::ok;
    }
    [[nodiscard]] Status load(Bytes& data) noexcept {
        std::uint64_t g{};
        if (auto s=port_.read(this,data,g);s!=Status::ok) {ready_=false;return s;}
        auto m=Cat::inspect(data,capacity_);
        if (!m.ok()) {ready_=false;return m.status();}
        if (g!=generation_ || m.get()->next_id!=next_id_ || contracts::storage_crc32(data)!=current_crc_) {ready_=false;return Status::conflict;}
        return Status::ok;
    }
    static Result<std::uint32_t> edited(Status s,std::uint32_t id) noexcept {
        return s==Status::ok?Result<std::uint32_t>::success(std::move(id)):Result<std::uint32_t>::failure(s);
    }
    static constexpr Status allow_trusted() noexcept {return Status::ok;}
    template<class Edit,class Permit>
    [[nodiscard]] Receipt edit(CatalogStamp expected,Edit&& change,Permit& permit) noexcept {
        static_assert(noexcept(permit()));
        if (auto s=check(expected);s!=Status::ok) return Receipt::failure(s);
        Busy guard(busy_);
        if (generation_==UINT64_MAX) return Receipt::failure(Status::resource_limit);
        Bytes data{};
        if (auto s=load(data);s!=Status::ok) return Receipt::failure(s);
        bool changed=true;
        auto id=change(data,changed);if (!id.ok()) return Receipt::failure(id.status());
        // An exact, canonical no-op uses the already verified generation.
        // It never calls commit, advances the stamp, or consumes retention space.
        if (!changed) {
            if (auto s=permit();s!=Status::ok) return Receipt::failure(s);
            return Receipt::success({{epoch_,generation_},*id.get()});
        }
        auto meta=Cat::inspect(data,capacity_);
        if (!meta.ok()) return Receipt::failure(meta.status());
        const auto next=generation_+1U;
        // No successful receipt or further read/write while ACK is ambiguous.
        const auto crc=contracts::storage_crc32(data);
        if (auto s=permit();s!=Status::ok) return Receipt::failure(s);
        pending_crc_=crc;pending_id_=meta.get()->next_id;
        pending_=true;ready_=false;
        if (auto s=port_.commit(this,generation_,data);s!=Status::ok) return Receipt::failure(s);
        if (auto s=port_.matches(this,next,data);s!=Status::ok) return Receipt::failure(s);
        generation_=next;floor_=next;next_id_=pending_id_;current_crc_=pending_crc_;
        pending_=false;ready_=true;
        return Receipt::success({{epoch_,generation_},*id.get()});
    }
    Port& port_;
    const std::uint64_t epoch_;
    std::uint64_t floor_,generation_{};
    const std::uint32_t capacity_;
    // CRC is a diagnostic for accidental generation substitution, not authentication.
    std::uint32_t next_id_{},current_crc_{},pending_crc_{},pending_id_{};
    bool claimed_{},ready_{},pending_{},busy_{};
};

} // namespace luma::storage
