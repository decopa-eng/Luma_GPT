#pragma once

#include "mqtt_light_fragments.hpp"
#include "preset_catalog_access.hpp"

namespace luma::app {

// Shares the light fragment owner, its clock and its one assembly buffer.
// The catalog binding is immutable for this owner's lifetime. The checked
// access path revalidates storage and arrival before common typed admission.
template<class Access>
struct PresetFragmentRoute final {
    Access& access;
    const storage::CatalogStamp catalog;
    [[nodiscard]] bool clock_faulted() const noexcept {return access.clock_faulted();}
    [[nodiscard]] std::uint64_t clock_high_water() const noexcept {return access.clock_high_water();}
    void advance_clock_floor(std::uint64_t observed) const noexcept {access.advance_clock_floor(observed);}
    template<class Root,class Authorize>
    [[nodiscard]] contracts::Status select(Root& root,CommandPeer peer,std::uint64_t epoch,std::uint64_t expires,
            std::string_view token,contracts::ControlStamp arrival,Authorize authorize) const noexcept {
        return access.select_option_checked(root,{peer,epoch,expires,catalog,0},token,arrival,authorize).status;
    }
};

template<std::size_t Capacity,class Root,class Access,class Gate>
using MqttCommandFragments=MqttLightFragments<Capacity,Root,Gate,PresetFragmentRoute<Access>>;

} // namespace luma::app
