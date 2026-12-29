#include "luma/contracts/device_capabilities.hpp"
#include <cstdio>
#include <initializer_list>

using namespace luma::contracts;
static_assert([] {
    auto r = DeviceCapabilities::reference(ReferenceTarget::esp32c3);
    return r.ok() && !r.get()->qualified_pins() && !r.get()->heap_observation();
}());
int main() {
    unsigned cases = 0;
    for (unsigned n = 0; n < 256; ++n) {
        auto r = DeviceCapabilities::reference(static_cast<ReferenceTarget>(n));
        if (n > 1) {
            if (r.ok() || r.get() || r.status() != Status::invalid) return 1;
        } else {
            if (!r.ok() || !r.get()) return 2;
            const auto& caps = *r.get();
            const auto nominal = caps.nominal();
            if (caps.target() != static_cast<ReferenceTarget>(n) || nominal.flash_bytes != 4194304 ||
                nominal.sram_bytes != (n == 0 ? 532480U : 409600U) ||
                nominal.max_mhz != (n == 0 ? 240 : 160) || nominal.cores != (n == 0 ? 2 : 1) ||
                caps.qualified_pins() || caps.heap_observation()) return 3;
            for (const auto sample : {HeapObservation{0, 0, 0, 0}, {1, nominal.sram_bytes + 1, 0, 0},
                                      {1, 10, 11, 0}, {1, 10, 0, 11}}) {
                auto bad = caps.with_heap_observation(sample);
                if (bad.ok() || bad.get() || bad.status() != Status::invalid) return 4;
                ++cases;
            }
            for (const auto sample : {HeapObservation{1, 0, 0, 0}, {2, 50000, 24000, 26000},
                                      {3, nominal.sram_bytes, nominal.sram_bytes, nominal.sram_bytes}}) {
                auto measured = caps.with_heap_observation(sample);
                if (!measured.ok() || !measured.get() || measured.get()->qualified_pins()) return 5;
                const auto actual = measured.get()->heap_observation();
                if (!actual || actual->epoch != sample.epoch || actual->internal_free_bytes != sample.internal_free_bytes ||
                    actual->general_largest_bytes != sample.general_largest_bytes || actual->dma_largest_bytes != sample.dma_largest_bytes ||
                    caps.heap_observation() || measured.get()->nominal().sram_bytes != nominal.sram_bytes) return 6;
                ++cases;
            }
        }
        ++cases;
    }
    // Active board IDs have equal nominal ESP32 inventory; generic C3 remains
    // a historic portability fixture and cannot be admitted as DEV-02.
    for (unsigned n = 0; n < 256; ++n) {
        auto r = DeviceCapabilities::for_reference_board(static_cast<ReferenceBoardId>(n));
        if (n > 1) {
            if (r.ok() || r.get() || r.status() != Status::invalid) return 7;
        } else {
            if (!r.ok() || !r.get() || r.get()->target() != ReferenceTarget::esp32 ||
                r.get()->nominal().flash_bytes != 4194304U || r.get()->nominal().sram_bytes != 532480U ||
                r.get()->nominal().max_mhz != 240U || r.get()->nominal().cores != 2U ||
                r.get()->qualified_pins() || r.get()->heap_observation()) return 8;
        }
        ++cases;
    }
    std::printf("device capabilities: %u cases PASS\n", cases);
    return 0;
}
