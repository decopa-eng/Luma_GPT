#pragma once

#include "luma/contracts/light_patch.hpp"
#include <span>

namespace luma::contracts {

// Candidate data-only scene record. No power, capture, credentials or commands.
struct ScenePreset {
    std::uint8_t brightness{255};
    Rgb8 color{};
    EffectSelection effect{};
    constexpr bool operator==(const ScenePreset&) const noexcept = default;
    [[nodiscard]] constexpr LightPatch patch() const noexcept {
        return {{},brightness,color,effect};
    }
};

// LP, version, total length. Fixed little-endian fields, not a C++ ABI.
// V1: shared style only. V2: presence + independent second style.
// V1 is an explicitly supported candidate input, not a deployed legacy format.
// Integrity/durability/authentication belong to the outer storage/owner boundary.
class ScenePresetCodec final {
    static_assert(SegmentLayout{}.ranges.size()==2 && PaletteSelection{}.stops.size()==4);
    static_assert(static_cast<std::uint8_t>(Geometry::strip)==0);
    static_assert(static_cast<std::uint8_t>(EffectId::solid)==1 && static_cast<std::uint8_t>(EffectId::gradient)==2 &&
                  static_cast<std::uint8_t>(EffectId::pulse)==3 && static_cast<std::uint8_t>(EffectId::noise)==4);
public:
    static constexpr std::size_t v1_size=68, v2_size=104;
    using Bytes=std::array<std::uint8_t,v2_size>;
    [[nodiscard]] static constexpr Result<Bytes> encode(const ScenePreset& p,std::uint32_t capacity) noexcept {
        using R=Result<Bytes>;
        if (auto s=validate(p,capacity);s!=Status::ok) return R::failure(s);
        Bytes b{};
        b[0]='L';b[1]='P';b[2]=2;b[3]=static_cast<std::uint8_t>(v2_size);b[4]=p.brightness;
        put_rgb(b,5,p.color);put_style(b,8,p.effect);
        b[40]=static_cast<std::uint8_t>(p.effect.layout.geometry);b[41]=p.effect.layout.size;
        for(std::size_t i=0;i<2;++i) {
            const auto& r=p.effect.layout.ranges[i];const auto o=42+13*i;
            put(b,o,r.start,4);put(b,o+4,r.count,4);put(b,o+8,r.group,4);
            b[o+12]=static_cast<std::uint8_t>((r.reverse?1U:0U)|(r.mirror?2U:0U));
        }
        if (p.effect.second_style) {
            b[68]=1;put_rgb(b,69,p.effect.second_style->primary);put_style(b,72,*p.effect.second_style);
        }
        return R::success(std::move(b));
    }
    [[nodiscard]] static constexpr Result<ScenePreset> decode(std::span<const std::uint8_t> b,std::uint32_t capacity) noexcept {
        using R=Result<ScenePreset>;
        if (b.size()<4 || b[0]!='L' || b[1]!='P') return R::failure(Status::invalid);
        const auto version=b[2];
        if (version!=1 && version!=2) return R::failure(Status::unsupported);
        const auto size=version==1?v1_size:v2_size;
        if (b.size()!=size || b[3]!=size) return R::failure(Status::invalid);
        ScenePreset p{};p.brightness=b[4];p.color=get_rgb(b,5);get_style(b,8,p.effect);
        p.effect.layout.geometry=static_cast<Geometry>(b[40]);p.effect.layout.size=b[41];
        for(std::size_t i=0;i<2;++i) {
            const auto o=42+13*i;const auto flags=b[o+12];
            if (flags>3) return R::failure(Status::invalid);
            p.effect.layout.ranges[i]={get(b,o,4),get(b,o+4,4),get(b,o+8,4),(flags&1U)!=0,(flags&2U)!=0};
        }
        if (version==2) {
            if (b[68]>1) return R::failure(Status::invalid);
            if (b[68]) {
                SegmentStyle s{};s.primary=get_rgb(b,69);get_style(b,72,s);p.effect.second_style=s;
            } else {
                for(std::size_t i=69;i<v2_size;++i) if (b[i]!=0) return R::failure(Status::invalid);
            }
        }
        if (auto s=validate(p,capacity);s!=Status::ok) return R::failure(s);
        return R::success(std::move(p));
    }
    // Stage a complete canonical V2 payload before calling a storage writer.
    // A failed decode yields no bytes; the caller must not mutate old data.
    [[nodiscard]] static constexpr Result<Bytes> canonicalize(std::span<const std::uint8_t> b,std::uint32_t capacity) noexcept {
        auto p=decode(b,capacity);
        if (!p.ok()) return Result<Bytes>::failure(p.status());
        return encode(*p.get(),capacity);
    }
private:
    static constexpr Status validate(const ScenePreset& p,std::uint32_t capacity) noexcept {
        // Zero brightness is a power command in LightPatch, not a preference.
        if (!p.brightness) return Status::invalid;
        return validate_effect(p.effect,capacity);
    }
    static constexpr void put(Bytes& b,std::size_t o,std::uint32_t v,unsigned n) noexcept {
        for(unsigned i=0;i<n;++i) b[o+i]=static_cast<std::uint8_t>(v>>(8U*i));
    }
    static constexpr std::uint32_t get(std::span<const std::uint8_t> b,std::size_t o,unsigned n) noexcept {
        std::uint32_t v=0;for(unsigned i=0;i<n;++i) v|=std::uint32_t{b[o+i]}<<(8U*i);return v;
    }
    static constexpr void put_rgb(Bytes& b,std::size_t o,Rgb8 c) noexcept {b[o]=c.r;b[o+1]=c.g;b[o+2]=c.b;}
    static constexpr Rgb8 get_rgb(std::span<const std::uint8_t> b,std::size_t o) noexcept {return {b[o],b[o+1],b[o+2]};}
    template<class Style>
    static constexpr void put_style(Bytes& b,std::size_t o,const Style& s) noexcept {
        b[o]=static_cast<std::uint8_t>(s.id);b[o+1]=s.schema;put_rgb(b,o+2,s.end_color);
        put(b,o+5,s.period_ms,2);put(b,o+7,s.seed,4);b[o+11]=s.palette.size;
        for(std::size_t i=0;i<4;++i) {
            const auto& p=s.palette.stops[i];const auto k=o+12+5*i;
            put(b,k,p.position,2);put_rgb(b,k+2,p.color);
        }
    }
    template<class Style>
    static constexpr void get_style(std::span<const std::uint8_t> b,std::size_t o,Style& s) noexcept {
        s.id=static_cast<EffectId>(b[o]);s.schema=b[o+1];s.end_color=get_rgb(b,o+2);
        // Field widths are exactly the target types; no wide-to-narrow input.
        s.period_ms=static_cast<std::uint16_t>(get(b,o+5,2));s.seed=get(b,o+7,4);s.palette.size=b[o+11];
        for(std::size_t i=0;i<4;++i) {
            const auto k=o+12+5*i;s.palette.stops[i]={static_cast<std::uint16_t>(get(b,k,2)),get_rgb(b,k+2)};
        }
    }
};

} // namespace luma::contracts
