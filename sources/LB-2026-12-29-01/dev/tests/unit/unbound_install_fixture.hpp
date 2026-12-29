#pragma once
#include "luma/lifecycle/ota_install.hpp"
struct FixtureInstallIntent {
    template<class B> luma::lifecycle::Status prepare(B&,const luma::lifecycle::InstallFacts&,const luma::lifecycle::ManifestCodec::Bytes&,std::uint64_t) const noexcept {return luma::lifecycle::Status::ok;}
    template<class B> luma::lifecycle::Status check(B&,const luma::lifecycle::InstallFacts&,const luma::lifecycle::ManifestCodec::Bytes&) const noexcept {return luma::lifecycle::Status::ok;}
    constexpr std::size_t workspace_bytes() const noexcept {return 0;}
};
