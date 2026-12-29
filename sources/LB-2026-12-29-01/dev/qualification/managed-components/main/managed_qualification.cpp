// Isolated compile/link witness; do not flash. No vendor API is called.
#include "sdkconfig.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include <cstddef>
#include <cstdint>
#include <type_traits>

#if !defined(ESP_PLATFORM) || !defined(__XTENSA__) || !defined(CONFIG_IDF_TARGET_ESP32) || \
    defined(CONFIG_IDF_TARGET_ESP32C3) || !defined(LUMA_MANAGED_LINK_QUALIFICATION_ONLY)
#error "ESP32 managed component link qualification only"
#endif
static_assert(__cplusplus == 202002L);
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(__cpp_rtti) || defined(__GXX_RTTI)
#error "C++ exceptions and RTTI must be disabled"
#endif
#if !defined(CONFIG_COMPILER_OPTIMIZATION_SIZE) || !defined(CONFIG_LIBC_PICOLIBC) || \
    !defined(CONFIG_MQTT_PROTOCOL_311) || defined(CONFIG_MQTT_PROTOCOL_5) || \
    !defined(CONFIG_MQTT_TRANSPORT_SSL) || defined(CONFIG_MQTT_TRANSPORT_WEBSOCKET) || \
    !defined(CJSON_NESTING_LIMIT) || !defined(CJSON_CIRCULAR_LIMIT)
#error "Exact managed component candidate profile required"
#endif
static_assert(CJSON_VERSION_MAJOR == 1 && CJSON_VERSION_MINOR == 7 && CJSON_VERSION_PATCH == 19);
static_assert(CJSON_NESTING_LIMIT == 16 && CONFIG_CJSON_NESTING_LIMIT == 16);
static_assert(CJSON_CIRCULAR_LIMIT == 32 && CONFIG_CJSON_CIRCULAR_LIMIT == 32);

namespace {
using Client = esp_mqtt_client_handle_t;
using Init = Client (*)(const esp_mqtt_client_config_t*);
using Register = esp_err_t (*)(Client, esp_mqtt_event_id_t, esp_event_handler_t, void*);
using Subscribe = int (*)(Client, const char*, int);
using Enqueue = int (*)(Client, const char*, const char*, int, int, int, bool);
using Lifecycle = esp_err_t (*)(Client);
using Parse = cJSON* (*)(const char*, std::size_t, const char**, cJSON_bool);
using Print = cJSON_bool (*)(cJSON*, char*, int, cJSON_bool);
using Delete = void (*)(cJSON*);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_init), Init>);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_register_event), Register>);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_subscribe_single), Subscribe>);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_enqueue), Enqueue>);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_stop), Lifecycle>);
static_assert(std::is_same_v<decltype(&esp_mqtt_client_destroy), Lifecycle>);
static_assert(std::is_same_v<decltype(&cJSON_ParseWithLengthOpts), Parse>);
static_assert(std::is_same_v<decltype(&cJSON_PrintPreallocated), Print>);
static_assert(std::is_same_v<decltype(&cJSON_Delete), Delete>);
using Config = esp_mqtt_client_config_t;
using Event = esp_mqtt_event_t;
static_assert(std::is_same_v<decltype(Config{}.broker.verification.certificate), const char*>);
static_assert(std::is_same_v<decltype(Config{}.broker.verification.certificate_len), std::size_t>);
static_assert(std::is_same_v<decltype(Config{}.broker.verification.common_name), const char*>);
static_assert(std::is_same_v<decltype(Config{}.broker.verification.skip_cert_common_name_check), bool>);
static_assert(std::is_same_v<decltype(Config{}.session.disable_clean_session), bool>);
static_assert(std::is_same_v<decltype(Config{}.session.last_will.topic), const char*>);
static_assert(std::is_same_v<decltype(Config{}.session.last_will.msg_len), int>);
static_assert(std::is_same_v<decltype(Config{}.outbox.limit), std::uint64_t>);
static_assert(std::is_same_v<decltype(Event{}.data_len), int>);
static_assert(std::is_same_v<decltype(Event{}.total_data_len), int>);
static_assert(std::is_same_v<decltype(Event{}.current_data_offset), int>);
static_assert(std::is_same_v<decltype(Event{}.topic_len), int>);
static_assert(std::is_same_v<decltype(Event{}.msg_id), int>);
static_assert(std::is_same_v<decltype(Event{}.session_present), int>);
static_assert(std::is_same_v<decltype(Event{}.retain), bool>);
static_assert(std::is_same_v<decltype(Event{}.qos), int>);
static_assert(std::is_same_v<decltype(Event{}.dup), bool>);
}

extern "C" void app_main() {
    Init volatile init = &esp_mqtt_client_init;
    Register volatile reg = &esp_mqtt_client_register_event;
    Subscribe volatile sub = &esp_mqtt_client_subscribe_single;
    Enqueue volatile enqueue = &esp_mqtt_client_enqueue;
    Lifecycle volatile stop = &esp_mqtt_client_stop;
    Lifecycle volatile destroy = &esp_mqtt_client_destroy;
    Parse volatile parse = &cJSON_ParseWithLengthOpts;
    Print volatile print = &cJSON_PrintPreallocated;
    Delete volatile remove = &cJSON_Delete;
    (void)init; (void)reg; (void)sub; (void)enqueue; (void)stop; (void)destroy;
    (void)parse; (void)print; (void)remove;
}
