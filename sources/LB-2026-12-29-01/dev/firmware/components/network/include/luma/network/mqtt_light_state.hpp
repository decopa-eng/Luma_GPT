#pragma once

#include "luma/contracts/applied_light_report.hpp"
#include <span>
#include <string_view>

namespace luma::network {

// Bounded deterministic JSON for a trusted logical applied-light report.
// Resolve must supply the canonical wire token from the same qualified
// catalog as discovery/commands. No new public effect IDs are established.
// OFF intentionally omits uncommitted preference fields. A successful size
// is the sole authority to stage; partial scratch on failure is not a payload.
class MqttLightState final {
    using Status=contracts::Status;
    [[nodiscard]] static bool valid_token(std::string_view token) noexcept {
        if (token.empty() || token.size()>32) return false;
        for (char c:token)
            if (!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c==' ')) return false;
        return true;
    }
    template<class Sink>
    [[nodiscard]] static bool number(std::uint8_t n,Sink& sink) noexcept {
        char digits[3]{};std::size_t at=3;
        unsigned value=n;
        do {digits[--at]=static_cast<char>('0'+value%10U);value/=10U;} while(value);
        return sink(std::string_view(digits+at,3-at));
    }
    template<class Resolve,class Sink>
    [[nodiscard]] static Status emit(const contracts::AppliedLightReport& report,Resolve& resolve,Sink sink) noexcept {
        static_assert(noexcept(resolve(contracts::EffectId{})));
        if (!report.stamp.epoch) return Status::invalid;
        if (!report.lit) return sink(R"({"state":"OFF"})")?Status::ok:Status::resource_limit;
        const auto& lit=*report.lit;
        if (!lit.applied_revision || !lit.effective_brightness) return Status::invalid;
        const std::string_view effect=resolve(lit.effect);
        if (!valid_token(effect)) return Status::unsupported;
        return sink(R"({"state":"ON","brightness":)") && number(lit.effective_brightness,sink) &&
            sink(R"(,"color_mode":"rgb","color":{"r":)") && number(lit.color.r,sink) &&
            sink(R"(,"g":)") && number(lit.color.g,sink) && sink(R"(,"b":)") && number(lit.color.b,sink) &&
            sink(R"(},"effect":")") && sink(effect) && sink(R"("})")?Status::ok:Status::resource_limit;
    }
public:
    template<class Resolve>
    [[nodiscard]] static contracts::Result<std::size_t> encode(const contracts::AppliedLightReport& report,Resolve& resolve,
            std::span<char> scratch) noexcept {
        using R=contracts::Result<std::size_t>;
        std::size_t used=0;
        const auto status=emit(report,resolve,[&](std::string_view part) noexcept {
            if (part.size()>scratch.size()-used) return false;
            for (char c:part) scratch[used++]=c;
            return true;
        });
        return status==Status::ok?R::success(std::move(used)):R::failure(status);
    }
    template<class Resolve>
    [[nodiscard]] static bool matches(const contracts::AppliedLightReport& report,Resolve& resolve,std::string_view payload) noexcept {
        std::size_t used=0;
        const auto status=emit(report,resolve,[&](std::string_view part) noexcept {
            if (part.size()>payload.size()-used || payload.substr(used,part.size())!=part) return false;
            used+=part.size();return true;
        });
        return status==Status::ok && used==payload.size();
    }
};

} // namespace luma::network
