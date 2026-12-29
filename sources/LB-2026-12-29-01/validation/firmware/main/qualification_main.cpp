#include "qualification_core.hpp"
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
#if !defined(CONFIG_ESPTOOLPY_FLASHSIZE_4MB) || !defined(CONFIG_COMPILER_OPTIMIZATION_SIZE) || !defined(CONFIG_LIBC_PICOLIBC)
#error "qualification requires resolved 4MiB, Picolibc and -Os candidate configuration"
#endif
#if !defined(CONFIG_PARTITION_TABLE_CUSTOM) || CONFIG_PARTITION_TABLE_OFFSET != 0xE000
#error "qualification requires the candidate partition layout"
#endif
#if defined(CONFIG_ESP_REV_NEW_CHIP_TEST) || defined(CONFIG_SPIRAM) || defined(CONFIG_COMPILER_CXX_EXCEPTIONS) || defined(CONFIG_COMPILER_CXX_RTTI)
#error "unexpected qualification configuration"
#endif
#if defined(CONFIG_IDF_TARGET_ESP32) && !defined(CONFIG_IDF_TARGET_ESP32C3)
static_assert(CONFIG_ESP32_REV_MIN_FULL == 300 || CONFIG_ESP32_REV_MIN_FULL == 301);
constexpr auto target=luma::contracts::ReferenceTarget::esp32;
#elif defined(CONFIG_IDF_TARGET_ESP32C3) && !defined(CONFIG_IDF_TARGET_ESP32)
static_assert(CONFIG_ESP32C3_REV_MIN_FULL == 101);
constexpr auto target=luma::contracts::ReferenceTarget::esp32c3;
#else
#error "unsupported qualification target"
#endif

// No GPIO, LED, mic, Wi-Fi, flash, OTA validity or provisioning operation.
// This entry intentionally cannot run the product. Do not flash this image.
extern "C" void app_main() {
    namespace q=luma::app::qualification;
    auto bytes=luma::contracts::ScenePresetCodec::encode(q::reference_scene(),q::pixels);
    if (!bytes.ok()) {ESP_LOGE("luma_qualification","encode failed: %u",static_cast<unsigned>(bytes.status()));return;}
    auto result=q::run(target,*bytes.get(),q::reference_elapsed_us);
    if (!result.ok()) {ESP_LOGE("luma_qualification","core failed: %u",static_cast<unsigned>(result.status()));return;}
    if (*result.get()!=q::reference_report) {ESP_LOGE("luma_qualification","core oracle mismatch");return;}
    ESP_LOGI("luma_qualification","NOT PRODUCT: checksum=%016" PRIx64 " estimated_uA=%" PRIu64,
        result.get()->checksum,result.get()->estimated_uA);
}
