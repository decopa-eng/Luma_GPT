#pragma once

#include "luma/effects/registry.hpp"
#include "luma/domain/palette.hpp"
#include "luma/domain/strip_mapping.hpp"
#include <variant>

namespace luma::effects {

// Candidate internal IDs, not public/persisted IDs. Typed color/palette input
// is separate from the integer schema; full metadata/schema integration pending.
enum class BasicKind : std::uint8_t { solid, gradient, pulse, noise };
struct BasicDefinition { Descriptor descriptor; BasicKind kind; contracts::EffectId selection; };
inline constexpr Parameter period_parameter{"period-ms","ms",contracts::min_effect_period_ms,contracts::max_effect_period_ms,1000,1};
inline constexpr std::array pulse_parameters{period_parameter};
inline constexpr std::array noise_parameters{period_parameter,Parameter{"seed","integer",0,static_cast<std::int32_t>(contracts::max_effect_seed),0,1}};
inline constexpr std::array basic_definitions{
    BasicDefinition{{"candidate-solid","label-solid",1,1,1,0,0,{}},BasicKind::solid,contracts::EffectId::solid},
    BasicDefinition{{"candidate-gradient","label-gradient",1,1,1,0,0,{}},BasicKind::gradient,contracts::EffectId::gradient},
    BasicDefinition{{"candidate-pulse","label-pulse",1,1,1,0,0,pulse_parameters},BasicKind::pulse,contracts::EffectId::pulse},
    BasicDefinition{{"candidate-noise","label-noise",1,1,1,0,0,noise_parameters},BasicKind::noise,contracts::EffectId::noise}};
inline constexpr auto basic_catalog = [] {
    std::array<Descriptor,basic_definitions.size()> result{};
    for (std::size_t i=0;i<result.size();++i) result[i]=basic_definitions[i].descriptor;
    return result;
}();
using BasicRegistry = Registry<basic_catalog>;
static_assert([] {
    for (std::size_t i=0;i<basic_definitions.size();++i)
        for (std::size_t j=0;j<i;++j)
            if (basic_definitions[i].selection==basic_definitions[j].selection) return false;
    return true;
}());
// Only the animation parameters are resident here: layout and palette are
// validated at preparation, and are not duplicated in the animation variant.
struct AnimatedInput {
    struct Parameters {
        contracts::EffectId id;
        std::uint8_t schema;
        contracts::Rgb8 end_color;
        std::uint16_t period_ms;
        std::uint32_t seed;
    };
    constexpr AnimatedInput(const contracts::EffectSelection& s,domain::LinearRgb16 color) noexcept
        : selection{s.id,s.schema,s.end_color,s.period_ms,s.seed},primary(color),validation_(s.second_style?contracts::Status::invalid:contracts::validate_effect(s)) {}
    Parameters selection;
    domain::LinearRgb16 primary;
    [[nodiscard]] constexpr contracts::Status validate() const noexcept {
        if (validation_!=contracts::Status::ok) return validation_;
        return contracts::validate_effect({selection.id,selection.schema,selection.end_color,selection.period_ms,selection.seed});
    }
private:
    contracts::Status validation_;
};
using BasicInput = std::variant<domain::LinearRgb16,domain::Palette,AnimatedInput>;

// Unsigned modular avalanche, not cryptography. Include both halves of the
// absolute keyframe index; no mutable PRNG or frame-count state.
[[nodiscard]] constexpr std::uint16_t noise_weight(std::uint32_t seed,std::uint32_t pixel,std::uint64_t tick) noexcept {
    auto x=seed ^ (pixel*0x9e3779b9U) ^ (static_cast<std::uint32_t>(tick)*0x85ebca6bU) ^ (static_cast<std::uint32_t>(tick>>32)*0xc2b2ae35U);
    x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;x^=x>>16;
    return static_cast<std::uint16_t>(x>>16);
}

// Owned prepared inputs, single caller task. Output is a segment-local linear
// buffer of exactly physical_count pixels, admitted by the caller beforehand.
// No final brightness, calibration, power clamp or TX permission implied.
class PreparedBasicEffect final {
public:
    [[nodiscard]] static constexpr auto prepare(std::string_view id,std::uint32_t schema,
        domain::StripMapping mapping,const BasicInput& input) noexcept;
    [[nodiscard]] static constexpr auto prepare_selection(const contracts::EffectSelection& selection,
        domain::StripMapping mapping,contracts::Rgb8 primary) noexcept;
    [[nodiscard]] static constexpr auto prepare_scene(const contracts::EffectSelection& selection,std::uint32_t capacity,contracts::Rgb8 primary) noexcept;
    [[nodiscard]] constexpr contracts::Status render(std::span<domain::LinearRgb16> out) const noexcept {
        return render_each(out.size(),[&](std::size_t i,domain::LinearRgb16 pixel) noexcept {out[i]=pixel;});
    }
    // Synchronous sink, one linear pixel at a time; no second pixel buffer.
    template<class Sink>
    [[nodiscard]] constexpr contracts::Status render_each(std::size_t size,Sink&& sink,std::uint64_t elapsed_us=0) const noexcept {
        using contracts::Status;
        static_assert(noexcept(sink(std::size_t{},domain::LinearRgb16{})));
        if (size!=mapping_.physical_count()) return Status::invalid;
        return render_mapping(mapping_,size,sink,elapsed_us,input_);
    }
    // Only a prepared whole-scene value may emit a full physical frame.
    // The second range may have its own owned input; gaps are black.
    template<class Sink>
    [[nodiscard]] constexpr contracts::Status render_scene(std::size_t size,Sink&& sink,std::uint64_t elapsed_us=0) const noexcept {
        using contracts::Status;
        static_assert(noexcept(sink(std::size_t{},domain::LinearRgb16{})));
        if (!capacity_ || size!=capacity_) return Status::invalid;
        std::size_t cursor=0;
        const auto emit=[&](const domain::StripMapping& map,const BasicInput& input) noexcept {
            const auto start=map.physical_start();
            for (;cursor<start;++cursor) sink(cursor,domain::LinearRgb16{});
            const auto s=render_mapping(map,map.physical_count(),[&](std::size_t i,domain::LinearRgb16 c) noexcept {sink(start+i,c);},elapsed_us,input);
            cursor=std::size_t{start}+map.physical_count();return s;
        };
        if (auto s=emit(mapping_,input_);s!=Status::ok) return s;
        if (second_) {if (auto s=emit(*second_,second_input_?*second_input_:input_);s!=Status::ok) return s;}
        for (;cursor<size;++cursor) sink(cursor,domain::LinearRgb16{});
        return Status::ok;
    }
private:
    template<class Sink>
    [[nodiscard]] constexpr contracts::Status render_mapping(const domain::StripMapping& mapping,std::size_t size,Sink&& sink,std::uint64_t elapsed_us,const BasicInput& input) const noexcept {
        using contracts::Status;
        if (const auto* color=std::get_if<domain::LinearRgb16>(&input)) {
            for (std::size_t i=0;i<size;++i) sink(i,*color);
            return Status::ok;
        }
        if (const auto* a=std::get_if<AnimatedInput>(&input)) {
            const auto period=std::uint32_t{a->selection.period_ms}*1000U;
            const auto tick=elapsed_us/period;
            const auto rem=static_cast<std::uint32_t>(elapsed_us%period);
            const auto secondary=domain::decode_srgb(a->selection.end_color);
            if (a->selection.id==contracts::EffectId::pulse) {
                const auto half=rem<period-rem?rem:period-rem;
                const auto weight=static_cast<std::uint16_t>((std::uint64_t{half}*131070U)/period);
                const auto color=domain::mix(a->primary,secondary,weight);
                for (std::size_t i=0;i<size;++i) sink(i,color);
                return Status::ok;
            }
            // Noise interpolates adjacent keyframe weights for each logical
            // pixel. tick+1 cannot overflow: validated period >=100000 us.
            const auto blend=static_cast<std::uint16_t>((std::uint64_t{rem}*65535U)/period);
            mapping.for_each_run([&](std::uint32_t offset,std::uint32_t length,std::uint32_t index) noexcept {
                const auto w=domain::mix_channel(noise_weight(a->selection.seed,index,tick),
                    noise_weight(a->selection.seed,index,tick+1U),blend);
                const auto color=domain::mix(a->primary,secondary,w);
                for (std::uint32_t k=0;k<length;++k) sink(offset+k,color);
            });
            return Status::ok;
        }
        const auto* palette=std::get_if<domain::Palette>(&input);
        if (!palette) return Status::invalid;
        const auto count=mapping.logical_count();
        mapping.for_each_run([&](std::uint32_t offset,std::uint32_t length,std::uint32_t index) noexcept {
            const auto position=count==1 ? std::uint16_t{0} : static_cast<std::uint16_t>(
                (std::uint64_t{index}*65535U+(count-1U)/2U)/(count-1U));
            const auto color=palette->sample(position);
            for (std::uint32_t k=0;k<length;++k) sink(offset+k,color);
        });
        return Status::ok;
    }
private:
    constexpr PreparedBasicEffect(domain::StripMapping mapping,const BasicInput& input) noexcept
        : mapping_(mapping),input_(input) {}
    domain::StripMapping mapping_;
    BasicInput input_;
    std::optional<domain::StripMapping> second_;
    std::optional<BasicInput> second_input_;
    std::uint32_t capacity_{};
};
constexpr auto PreparedBasicEffect::prepare(std::string_view id,std::uint32_t schema,
        domain::StripMapping mapping,const BasicInput& input) noexcept {
    using contracts::Status;
    using R=contracts::Result<PreparedBasicEffect>;
    const auto* descriptor=BasicRegistry::find(id);
    if (!descriptor || schema!=descriptor->schema) return R::failure(Status::unsupported);
    const auto kind=basic_definitions[static_cast<std::size_t>(descriptor-basic_catalog.data())].kind;
    const auto* animated=std::get_if<AnimatedInput>(&input);
    if (mapping.physical_count()<descriptor->min_pixels ||
        (kind==BasicKind::solid && !std::holds_alternative<domain::LinearRgb16>(input)) ||
        (kind==BasicKind::gradient && !std::holds_alternative<domain::Palette>(input)) ||
        ((kind==BasicKind::pulse || kind==BasicKind::noise) &&
            (!animated || animated->selection.id!=basic_definitions[static_cast<std::size_t>(descriptor-basic_catalog.data())].selection ||
                animated->validate()!=Status::ok)))
        return R::failure(Status::invalid);
    return R::success(PreparedBasicEffect(mapping,input));
}

// Translate the versioned internal command using the same static definitions
// as the string registry. The prepared value owns both gradient endpoints.
constexpr auto PreparedBasicEffect::prepare_selection(const contracts::EffectSelection& selection,
        domain::StripMapping mapping,contracts::Rgb8 primary) noexcept {
    using R=contracts::Result<PreparedBasicEffect>;
    if (auto s=contracts::validate_effect(selection);s!=contracts::Status::ok) return R::failure(s);
    if (selection.second_style) return R::failure(contracts::Status::invalid);
    for (const auto& entry:basic_definitions) {
        if (entry.selection!=selection.id) continue;
        const auto color=domain::decode_srgb(primary);
        if (entry.kind==BasicKind::solid) return prepare(entry.descriptor.id,selection.schema,mapping,color);
        if (entry.kind==BasicKind::pulse || entry.kind==BasicKind::noise)
            return prepare(entry.descriptor.id,selection.schema,mapping,AnimatedInput{selection,color});
        if (selection.palette.size) {
            std::array<domain::PaletteStop,4> stops{};
            for (std::size_t i=0;i<selection.palette.size;++i) {
                const auto& p=selection.palette.stops[i];
                stops[i]={p.position,domain::decode_srgb(p.color)};
            }
            auto palette=domain::Palette::create(std::span<const domain::PaletteStop>(stops).first(selection.palette.size));
            if (!palette.ok()) return R::failure(palette.status());
            return prepare(entry.descriptor.id,selection.schema,mapping,*palette.get());
        }
        const std::array stops{domain::PaletteStop{0,color},domain::PaletteStop{65535,domain::decode_srgb(selection.end_color)}};
        auto palette=domain::Palette::create(stops);
        if (!palette.ok()) return R::failure(palette.status());
        return prepare(entry.descriptor.id,selection.schema,mapping,*palette.get());
    }
    return R::failure(contracts::Status::unsupported);
}

constexpr auto PreparedBasicEffect::prepare_scene(const contracts::EffectSelection& selection,std::uint32_t capacity,contracts::Rgb8 primary) noexcept {
    using R=contracts::Result<PreparedBasicEffect>;
    if (auto s=contracts::validate_effect(selection,capacity);s!=contracts::Status::ok) return R::failure(s);
    const auto make=[&](contracts::SegmentRange r) constexpr noexcept {
        return domain::StripMapping::create(selection.layout.geometry,capacity,r.start,r.count,r.group,r.reverse,r.mirror);
    };
    auto first=make(selection.layout.size?selection.layout.ranges[0]:contracts::SegmentRange{0,capacity,1,false,false});
    if (!first.ok()) return R::failure(first.status());
    auto shared=selection;shared.second_style.reset();
    auto prepared=prepare_selection(shared,*first.get(),primary);
    if (!prepared.ok()) return R::failure(prepared.status());
    if (selection.layout.size==2) {
        auto second=make(selection.layout.ranges[1]);
        if (!second.ok()) return R::failure(second.status());
        if (selection.second_style) {
            const auto& style=*selection.second_style;
            contracts::EffectSelection local{style.id,style.schema,style.end_color,style.period_ms,style.seed,{},style.palette};
            auto p=prepare_selection(local,*second.get(),style.primary);
            if (!p.ok()) return R::failure(p.status());
            prepared.get()->second_input_.emplace(p.get()->input_);
        }
        prepared.get()->second_.emplace(*second.get());
    }
    prepared.get()->capacity_=capacity;
    return prepared;
}

} // namespace luma::effects
