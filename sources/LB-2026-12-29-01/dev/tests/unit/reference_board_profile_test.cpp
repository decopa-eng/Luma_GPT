#include "luma/contracts/reference_board_profile.hpp"
#include <array>
#include <cstdio>

using namespace luma::contracts;

static_assert(reported_probe_matches(ReferenceBoardId::dev01,
    {ChipFamily::esp32, 301, 4194304U, 0x852016U, 40000U}));
static_assert(reported_probe_matches(ReferenceBoardId::dev02,
    {ChipFamily::esp32, 300, 4194304U, 0xd84016U, 40000U}));
static_assert(!reported_probe_matches(ReferenceBoardId::dev01,
    {ChipFamily::esp32, 300, 4194304U, 0xd84016U, 40000U}));
static_assert(common_image_revision_candidate({ChipFamily::esp32, 300, 301}));
static_assert(!common_image_revision_candidate({ChipFamily::esp32c3, 300, 301}));
static_assert(!common_image_revision_candidate({ChipFamily::esp32, 301, 301}));

int main() {
    unsigned cases = 0;
    for (const auto id : {ReferenceBoardId::dev01, ReferenceBoardId::dev02}) {
        const auto candidate = reference_board_candidate(id);
        if (!candidate || candidate->id != id) return 1;
        const auto good = candidate->reported;
        if (!reported_probe_matches(id, good)) return 2;
        ++cases;
        const auto other = id == ReferenceBoardId::dev01 ? ReferenceBoardId::dev02 : ReferenceBoardId::dev01;
        if (reported_probe_matches(other, good)) return 3;
        ++cases;
        auto fault = good;
        fault.family = ChipFamily::esp32c3;
        if (reported_probe_matches(id, fault)) return 4;
        ++cases;
        fault = good; fault.revision_full = 101;
        if (reported_probe_matches(id, fault)) return 5;
        ++cases;
        fault = good; fault.flash_bytes = 8388608U;
        if (reported_probe_matches(id, fault)) return 6;
        ++cases;
        fault = good; fault.jedec ^= 0x100U;
        if (reported_probe_matches(id, fault)) return 7;
        ++cases;
        fault = good; fault.crystal_khz = 26000U;
        if (reported_probe_matches(id, fault)) return 8;
        ++cases;
        const auto rev = candidate->reported.revision_full;
        if (!image_revision_candidate_for(id, {ChipFamily::esp32, rev, rev})) return 9;
        ++cases;
        if (image_revision_candidate_for(id, {ChipFamily::esp32, 0, 999}) ||
            image_revision_candidate_for(id, {ChipFamily::esp32c3, 300, 301}) ||
            image_revision_candidate_for(id, {ChipFamily::esp32, 302, 300})) return 10;
        ++cases;
    }
    for (unsigned n = 2; n < 256; ++n) {
        const auto bad = static_cast<ReferenceBoardId>(n);
        if (reference_board_candidate(bad) ||
            reported_probe_matches(bad, {ChipFamily::esp32, 300, 4194304U, 0xd84016U, 40000U}) ||
            image_revision_candidate_for(bad, {ChipFamily::esp32, 300, 301})) return 11;
        ++cases;
    }
    for (const ImageRevisionBounds image : std::array<ImageRevisionBounds, 10>{
         ImageRevisionBounds{ChipFamily::esp32, 300, 301},
         ImageRevisionBounds{ChipFamily::esp32, 300, 399},
         ImageRevisionBounds{ChipFamily::esp32, 300, 65535},
         ImageRevisionBounds{ChipFamily::esp32, 300, 0},
         ImageRevisionBounds{ChipFamily::esp32, 300, 300},
         ImageRevisionBounds{ChipFamily::esp32, 301, 301},
         ImageRevisionBounds{ChipFamily::esp32, 299, 301},
         ImageRevisionBounds{ChipFamily::esp32, 301, 300},
         ImageRevisionBounds{ChipFamily::esp32c3, 300, 301},
         ImageRevisionBounds{ChipFamily::unknown, 300, 301}}) {
        const bool expect = image.target == ChipFamily::esp32 &&
            image.minimum_full == 300 && image.maximum_full >= 301;
        if (common_image_revision_candidate(image) != expect) return 12;
        ++cases;
    }
    std::printf("reference board profile: %u cases PASS (structural only)\n", cases);
    return 0;
}
