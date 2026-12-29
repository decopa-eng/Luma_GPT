#include "qualification_core.hpp"
#include "qualification_portable_headers.hpp"
#include "qualification_sdk_apis.inc"
#if defined(LUMA_QUALIFICATION_NEWLIB)
#include "qualification_sdk_abi_newlib.inc"
#else
#include "qualification_sdk_abi.inc"
#endif
#include "luma/contracts/reference_board_profile.hpp"
#include "sdkconfig.h"
#include "esp_log.h"
#include <cinttypes>

static_assert(__cplusplus == 202002L, "qualification must use C++20");
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(__cpp_rtti) || defined(__GXX_RTTI)
#error "qualification requires exceptions and RTTI disabled"
#endif
#if !defined(LUMA_QUALIFICATION_ONLY) || !defined(ESP_PLATFORM)
#error "native qualification entry only"
#endif
#if !defined(CONFIG_ESPTOOLPY_FLASHSIZE_4MB) || CONFIG_ESPTOOLPY_FLASHSIZE_4MB != 1
#error "qualification requires resolved 4MiB candidate configuration"
#endif
#if defined(CONFIG_COMPILER_OPTIMIZATION_DEBUG) || defined(CONFIG_COMPILER_OPTIMIZATION_NONE)
#error "unexpected qualification optimization configuration"
#endif
// Only the explicit component-target marker admits the non-product experiment.
#if defined(LUMA_QUALIFICATION_PERFORMANCE)
#if LUMA_QUALIFICATION_PERFORMANCE != 1 || !defined(CONFIG_COMPILER_OPTIMIZATION_PERF) || CONFIG_COMPILER_OPTIMIZATION_PERF != 1 || defined(CONFIG_COMPILER_OPTIMIZATION_SIZE)
#error "explicit performance qualification requires resolved -O2 configuration"
#endif
#if !defined(CONFIG_APP_REPRODUCIBLE_BUILD) || CONFIG_APP_REPRODUCIBLE_BUILD != 1 || !defined(CONFIG_COMPILER_HIDE_PATHS_MACROS) || CONFIG_COMPILER_HIDE_PATHS_MACROS != 1 || defined(CONFIG_APP_COMPILE_TIME_DATE) || defined(CONFIG_BOOTLOADER_COMPILE_TIME_DATE)
#error "explicit performance qualification requires resolved reproducible configuration"
#endif
#if defined(LUMA_QUALIFICATION_NEWLIB) || !defined(CONFIG_LIBC_PICOLIBC) || CONFIG_LIBC_PICOLIBC != 1 || defined(CONFIG_LIBC_NEWLIB)
#error "explicit performance qualification requires resolved Picolibc configuration"
#endif
#else
#if !defined(CONFIG_COMPILER_OPTIMIZATION_SIZE) || CONFIG_COMPILER_OPTIMIZATION_SIZE != 1 || defined(CONFIG_COMPILER_OPTIMIZATION_PERF)
#error "qualification requires resolved -Os candidate configuration without the performance marker"
#endif
#endif
#if defined(LUMA_QUALIFICATION_NEWLIB)
#if LUMA_QUALIFICATION_NEWLIB != 1 || !defined(CONFIG_LIBC_NEWLIB) || CONFIG_LIBC_NEWLIB != 1 || defined(CONFIG_LIBC_PICOLIBC)
#error "explicit Newlib qualification requires resolved Newlib configuration"
#endif
#else
#if !defined(CONFIG_LIBC_PICOLIBC) || CONFIG_LIBC_PICOLIBC != 1 || defined(CONFIG_LIBC_NEWLIB)
#error "canonical qualification requires resolved Picolibc configuration"
#endif
#endif
#if !defined(CONFIG_PARTITION_TABLE_CUSTOM) || CONFIG_PARTITION_TABLE_OFFSET != 0xE000
#error "qualification requires the candidate partition layout"
#endif
#if defined(CONFIG_ESP_REV_NEW_CHIP_TEST) || defined(CONFIG_SPIRAM) || defined(CONFIG_COMPILER_CXX_EXCEPTIONS) || defined(CONFIG_COMPILER_CXX_RTTI)
#error "unexpected qualification configuration"
#endif
#if !defined(CONFIG_IDF_TARGET_ESP32) || defined(CONFIG_IDF_TARGET_ESP32C3)
#error "ADR0080: active native qualification target must be esp32"
#endif
#if !defined(CONFIG_ESP32_REV_MIN_FULL) || !defined(CONFIG_ESP_REV_MIN_FULL) || !defined(CONFIG_ESP_REV_MAX_FULL)
#error "ADR0080: resolved silicon revision bounds required"
#endif
static_assert(CONFIG_ESP_REV_MIN_FULL == CONFIG_ESP32_REV_MIN_FULL &&
              CONFIG_ESP_REV_MIN_FULL >= 0 && CONFIG_ESP_REV_MAX_FULL >= CONFIG_ESP_REV_MIN_FULL &&
              CONFIG_ESP_REV_MAX_FULL <= 65535, "valid resolved revision bounds required");
static_assert(luma::contracts::common_image_revision_candidate({
                  luma::contracts::ChipFamily::esp32,
                  static_cast<std::uint16_t>(CONFIG_ESP_REV_MIN_FULL),
                  static_cast<std::uint16_t>(CONFIG_ESP_REV_MAX_FULL)}),
              "both reference revisions 3.0 and 3.1 must be eligible");
constexpr auto target=luma::contracts::ReferenceTarget::esp32;

// No GPIO, LED, mic, Wi-Fi, flash, OTA validity or provisioning operation.
// This entry intentionally cannot run the product. Do not flash this image.
extern "C" void app_main() {
    namespace q=luma::app::qualification;
    auto bytes=luma::contracts::ScenePresetCodec::encode(q::reference_scene(),q::pixels);
    if (!bytes.ok()) {ESP_LOGE("luma_qualification","encode failed: %u",static_cast<unsigned>(bytes.status()));return;}
    auto result=q::run(target,*bytes.get(),q::reference_elapsed_us);
    if (!result.ok()) {ESP_LOGE("luma_qualification","core failed: %u",static_cast<unsigned>(result.status()));return;}
    if (*result.get()!=q::reference_report) {ESP_LOGE("luma_qualification","core oracle mismatch");return;}
    const auto composition=q::run_composition_probe();
    if (!composition.ok()) {ESP_LOGE("luma_qualification","composition probe failed: %u",static_cast<unsigned>(composition.status()));return;}
    ESP_LOGI("luma_qualification","NOT PRODUCT: pre-attach root graph bytes=%" PRIu32 " resident bytes=%" PRIu32 " refusal count=%" PRIu32,
        composition.get()->graph_bytes,composition.get()->resident_bytes,composition.get()->allocation_refusals);
    ESP_LOGI("luma_qualification","NOT PRODUCT: checksum=%016" PRIx64 " estimated_uA=%" PRIu64,
        result.get()->checksum,result.get()->estimated_uA);
}
