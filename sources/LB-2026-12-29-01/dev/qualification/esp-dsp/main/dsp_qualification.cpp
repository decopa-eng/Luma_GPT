// Non-product link witness. No vendor API is called, even if this is booted.
// Do not flash. The production FFT implementation is not modified.
#include "sdkconfig.h"
#include "dsps_fft2r.h"
#include <cstddef>
#include <cstdint>
#include <type_traits>

#if !defined(ESP_PLATFORM) || !defined(__XTENSA__) || !defined(CONFIG_IDF_TARGET_ESP32) || \
    defined(CONFIG_IDF_TARGET_ESP32C3) || !defined(LUMA_DSP_LINK_QUALIFICATION_ONLY)
#error "ESP32 DSP link qualification only"
#endif
static_assert(__cplusplus == 202002L);
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(__cpp_rtti) || defined(__GXX_RTTI)
#error "C++ exceptions and RTTI must be disabled"
#endif
#if !defined(CONFIG_COMPILER_OPTIMIZATION_SIZE) || !defined(CONFIG_LIBC_PICOLIBC) || \
    !defined(CONFIG_DSP_OPTIMIZED) || !defined(CONFIG_DSP_MAX_FFT_SIZE) || \
    CONFIG_DSP_MAX_FFT_SIZE != 512 || dsps_fft2r_sc16_ae32_enabled != 1
#error "Exact 512-point optimized ESP32 DSP qualification profile required"
#endif

namespace {
using Table = esp_err_t (*)(std::int16_t*, int);
using Transform = esp_err_t (*)(std::int16_t*, int, std::int16_t*);
using Deinit = void (*)();
static_assert(std::is_same_v<decltype(&dsps_fft2r_init_sc16), Table>);
static_assert(std::is_same_v<decltype(&dsps_gen_w_r2_sc16), Table>);
static_assert(std::is_same_v<decltype(&dsps_fft2r_deinit_sc16), Deinit>);
static_assert(std::is_same_v<decltype(&dsps_fft2r_sc16_ansi_), Transform>);
static_assert(std::is_same_v<decltype(&dsps_fft2r_sc16_ae32_), Transform>);
static_assert(std::is_same_v<decltype(&dsps_bit_rev_sc16_ansi), Table>);

// Shape/alignment only: no object instantiated or pointer passed to the vendor.
// This is a candidate caller-owned memory contract, not a measured budget.
struct alignas(16) Workspace512 {
    alignas(16) std::int16_t interleaved_complex[2 * 512];
    alignas(16) std::int16_t table[512];
};
static_assert(sizeof(std::int16_t) == 2 && alignof(Workspace512) == 16);
static_assert(sizeof(Workspace512) == 3072 && offsetof(Workspace512, table) == 2048);
}

extern "C" void app_main() {
    // Volatile pointer stores/reads retain actual link references without any
    // indirect call or DSP initialization. Vendor APIs may have mutable globals
    // and allocator paths; linking them is not a runtime permission.
    Table volatile init = &dsps_fft2r_init_sc16;
    Table volatile generate = &dsps_gen_w_r2_sc16;
    Deinit volatile deinit = &dsps_fft2r_deinit_sc16;
    Transform volatile ansi = &dsps_fft2r_sc16_ansi_;
    Transform volatile ae32 = &dsps_fft2r_sc16_ae32_;
    Table volatile reverse = &dsps_bit_rev_sc16_ansi;
    (void)init; (void)generate; (void)deinit;
    (void)ansi; (void)ae32; (void)reverse;
}
