#pragma once

#include "luma/contracts/scene_preset.hpp"

namespace luma::contracts {

// Cold-path candidate catalog. Caller owns one staging buffer and must
// authorize/serialize edits, persist atomically and publish only after ACK.
// No raw catalog import: only individual LP scenes may be imported here.
// IDs are monotonic within one durable lineage; reset/OTA retention is external.
template<std::size_t Slots>
requires (Slots > 0 && Slots <= 32)
class PresetCatalog final {
public:
    static constexpr std::size_t header_size=8, entry_size=4+ScenePresetCodec::v2_size;
    static constexpr std::size_t byte_size=header_size+Slots*entry_size;
    using Bytes=std::array<std::uint8_t,byte_size>;
    struct Metadata { std::uint8_t count; std::uint32_t next_id; };
    struct IdList {std::array<std::uint32_t,Slots> ids{};std::uint8_t count{};};

    // Explicit authorized initialization only; never a recovery fallback.
    [[nodiscard]] static constexpr Bytes empty() noexcept {
        Bytes b{};b[0]='L';b[1]='C';b[2]=1;put_id(b,4,1);return b;
    }
    [[nodiscard]] static constexpr Result<Metadata> inspect(std::span<const std::uint8_t> b,
            std::uint32_t capacity) noexcept {
        using R=Result<Metadata>;
        if (b.size()!=byte_size || b[0]!='L' || b[1]!='C' || !capacity) return R::failure(Status::invalid);
        if (b[2]!=1) return R::failure(Status::unsupported);
        const auto count=b[3];const auto next=get_id(b,4);
        if (count>Slots || !next) return R::failure(Status::invalid);
        std::uint32_t previous=0;
        for (std::size_t i=0;i<Slots;++i) {
            const auto o=offset(i);
            if (i>=count) {
                for (auto byte:b.subspan(o,entry_size)) if (byte) return R::failure(Status::invalid);
                continue;
            }
            const auto id=get_id(b,o);
            if (id<=previous || id>=next) return R::failure(Status::invalid);
            const auto data=payload(b,i);
            // Stored entries must be canonical V2; only import accepts V1.
            auto scene=ScenePresetCodec::decode(data,capacity);
            if (!scene.ok()) return R::failure(scene.status());
            previous=id;
        }
        return R::success(Metadata{count,next});
    }
    // One canonical validation, then one bounded pass; no repeated scene
    // decode per option and no retained catalog borrow.
    [[nodiscard]] static constexpr Result<IdList> list_ids(const Bytes& b,std::uint32_t capacity) noexcept {
        using R=Result<IdList>;
        auto m=inspect(b,capacity);if (!m.ok()) return R::failure(m.status());
        IdList out{};out.count=m.get()->count;
        for (std::size_t i=0;i<out.count;++i) out.ids[i]=get_id(b,offset(i));
        return R::success(std::move(out));
    }
    [[nodiscard]] static constexpr Result<std::uint32_t> id_at(const Bytes& b,std::size_t index,
            std::uint32_t capacity) noexcept {
        using R=Result<std::uint32_t>;
        auto m=inspect(b,capacity);if (!m.ok()) return R::failure(m.status());
        if (index>=m.get()->count) return R::failure(Status::invalid);
        return R::success(get_id(b,offset(index)));
    }
    [[nodiscard]] static constexpr Result<ScenePreset> lookup(const Bytes& b,std::uint32_t id,
            std::uint32_t capacity) noexcept {
        using R=Result<ScenePreset>;
        auto m=inspect(b,capacity);if (!m.ok()) return R::failure(m.status());
        const auto i=find(b,m.get()->count,id);
        if (i==Slots) return R::failure(Status::invalid);
        return ScenePresetCodec::decode(payload(b,i),capacity);
    }
    // Full validation precedes copying the exact canonical LP V2 bytes.
    // Return an owned value, never a view into the caller's catalog.
    [[nodiscard]] static constexpr Result<ScenePresetCodec::Bytes> lookup_encoded(const Bytes& b,
            std::uint32_t id,std::uint32_t capacity) noexcept {
        using R=Result<ScenePresetCodec::Bytes>;
        auto m=inspect(b,capacity);if (!m.ok()) return R::failure(m.status());
        const auto i=find(b,m.get()->count,id);
        if (i==Slots) return R::failure(Status::invalid);
        ScenePresetCodec::Bytes out{};const auto data=payload(b,i);
        for (std::size_t k=0;k<out.size();++k) out[k]=data[k];
        return R::success(std::move(out));
    }
    // Ordinary same-lineage save: validate each catalog once, then merge
    // sorted IDs. Old IDs must still be present; only explicit undo restores.
    [[nodiscard]] static constexpr Result<Metadata> validate_save(std::span<const std::uint8_t> current,
            std::span<const std::uint8_t> next,std::uint32_t capacity) noexcept {
        using R=Result<Metadata>;
        auto live=inspect(current,capacity);if (!live.ok()) return R::failure(live.status());
        auto candidate=inspect(next,capacity);if (!candidate.ok()) return R::failure(candidate.status());
        const auto high=live.get()->next_id;
        if (candidate.get()->next_id<high) return R::failure(Status::conflict);
        std::size_t j=0;
        for (std::size_t i=0;i<candidate.get()->count;++i) {
            const auto id=get_id(next,offset(i));
            if (id>=high) break;
            while (j<live.get()->count && get_id(current,offset(j))<id) ++j;
            if (j==live.get()->count || get_id(current,offset(j))!=id) return R::failure(Status::conflict);
        }
        return R::success(Metadata{*candidate.get()});
    }
    // Trusted same-lineage retained data only. Explicit undo restores original
    // identities but never lowers the issuance watermark. No raw import path.
    [[nodiscard]] static constexpr Status restore(Bytes& current,const Bytes& retained,
            std::uint32_t capacity) noexcept {
        auto live=inspect(current,capacity);if (!live.ok()) return live.status();
        auto old=inspect(retained,capacity);if (!old.ok()) return old.status();
        if (old.get()->next_id>live.get()->next_id) return Status::conflict;
        const auto high=live.get()->next_id;
        current=retained;put_id(current,4,high);return Status::ok;
    }
    // All failure checks precede mutation; a returned ID is provisional until
    // the external storage owner acknowledges the entire catalog generation.
    [[nodiscard]] static constexpr Result<std::uint32_t> create(Bytes& b,std::span<const std::uint8_t> scene,
            std::uint32_t capacity) noexcept {
        using R=Result<std::uint32_t>;
        auto m=inspect(b,capacity);if (!m.ok()) return R::failure(m.status());
        auto id=m.get()->next_id;const auto count=m.get()->count;
        if (count==Slots || id==std::numeric_limits<std::uint32_t>::max()) return R::failure(Status::resource_limit);
        auto staged=ScenePresetCodec::canonicalize(scene,capacity);if (!staged.ok()) return R::failure(staged.status());
        put_id(b,offset(count),id);write_payload(b,count,*staged.get());
        put_id(b,4,id+1U);b[3]=static_cast<std::uint8_t>(count+1U);
        return R::success(std::move(id));
    }
    // Optional change report is written only on success and must not alias b or scene.
    [[nodiscard]] static constexpr Status replace(Bytes& b,std::uint32_t id,std::span<const std::uint8_t> scene,
            std::uint32_t capacity,bool* changed=nullptr) noexcept {
        auto m=inspect(b,capacity);if (!m.ok()) return m.status();
        const auto i=find(b,m.get()->count,id);if (i==Slots) return Status::invalid;
        auto staged=ScenePresetCodec::canonicalize(scene,capacity);if (!staged.ok()) return staged.status();
        const auto previous=payload(b,i);bool differs=false;
        for (std::size_t k=0;k<previous.size();++k)
            if (previous[k]!=(*staged.get())[k]) {differs=true;break;}
        if (changed) *changed=differs;
        if (!differs) return Status::ok;
        write_payload(b,i,*staged.get());return Status::ok;
    }
    [[nodiscard]] static constexpr Status erase(Bytes& b,std::uint32_t id,std::uint32_t capacity) noexcept {
        auto m=inspect(b,capacity);if (!m.ok()) return m.status();
        const auto count=m.get()->count;const auto i=find(b,count,id);if (i==Slots) return Status::invalid;
        for (std::size_t j=i;j+1U<count;++j)
            for (std::size_t k=0;k<entry_size;++k) b[offset(j)+k]=b[offset(j+1U)+k];
        for (std::size_t k=0;k<entry_size;++k) b[offset(count-1U)+k]=0;
        b[3]=static_cast<std::uint8_t>(count-1U);return Status::ok;
    }
private:
    static constexpr std::size_t offset(std::size_t i) noexcept {return header_size+i*entry_size;}
    static constexpr std::uint32_t get_id(std::span<const std::uint8_t> b,std::size_t o) noexcept {
        std::uint32_t v=0;for (unsigned i=0;i<4;++i) v|=std::uint32_t{b[o+i]}<<(8U*i);return v;
    }
    static constexpr void put_id(Bytes& b,std::size_t o,std::uint32_t id) noexcept {
        for (unsigned i=0;i<4;++i) b[o+i]=static_cast<std::uint8_t>(id>>(8U*i));
    }
    static constexpr std::span<const std::uint8_t> payload(std::span<const std::uint8_t> b,std::size_t i) noexcept {
        return b.subspan(offset(i)+4,ScenePresetCodec::v2_size);
    }
    static constexpr void write_payload(Bytes& b,std::size_t i,const ScenePresetCodec::Bytes& data) noexcept {
        for (std::size_t k=0;k<data.size();++k) b[offset(i)+4+k]=data[k];
    }
    static constexpr std::size_t find(const Bytes& b,std::size_t count,std::uint32_t id) noexcept {
        for (std::size_t i=0;i<count;++i) if (get_id(b,offset(i))==id) return i;
        return Slots;
    }
};

} // namespace luma::contracts
