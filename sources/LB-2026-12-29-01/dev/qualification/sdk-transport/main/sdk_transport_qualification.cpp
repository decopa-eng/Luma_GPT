// Compile/link-only public SDK API witness. No API call, connection, key, certificate,
// endpoint, task, credential, callback registration or protocol action is performed.
#include <type_traits>
#include "sdkconfig.h"
#include "esp_tls.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "psa/crypto.h"

#if !defined(LUMA_SDK_TRANSPORT_LINK_QUALIFICATION_ONLY) || !CONFIG_IDF_TARGET_ESP32
#error "Isolated ESP32 link-only qualification required"
#endif
#if __cplusplus != 202002L || defined(__EXCEPTIONS) || defined(__GXX_RTTI)
#error "Require C++20 with exceptions and RTTI disabled"
#endif
#if !CONFIG_ESP_TLS_USING_MBEDTLS || !CONFIG_HTTPD_WS_SUPPORT || !CONFIG_HTTPD_WS_STRICTER_RFC6455 || \
    !CONFIG_HTTPD_WS_PRE_HANDSHAKE_CB_SUPPORT || !CONFIG_HTTPD_WS_POST_HANDSHAKE_CB_SUPPORT || \
    !CONFIG_MBEDTLS_HAVE_TIME_DATE || !CONFIG_MBEDTLS_SSL_PROTO_TLS1_2
#error "Required TLS/WS candidate configuration absent"
#endif
#if defined(CONFIG_ESP_TLS_INSECURE) || defined(CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY) || \
    defined(CONFIG_ESP_TLS_SERVER_MIN_AUTH_MODE_OPTIONAL)
#error "Insecure default or optional client certificate verification prohibited"
#endif

// Verify that certificate and hostname policy fields exist; nothing is configured or run.
// The HTTPS secure-mode enum is present and distinct from the insecure alternative.
static_assert(HTTPD_SSL_TRANSPORT_SECURE != HTTPD_SSL_TRANSPORT_INSECURE);
static_assert(std::is_same_v<decltype(httpd_ssl_config_t::transport_mode), httpd_ssl_transport_mode_t>);
static_assert(std::is_same_v<decltype(esp_tls_cfg_t::skip_common_name), bool>);
static_assert(std::is_same_v<decltype(esp_tls_cfg_t::common_name), const char*>);
static_assert(std::is_same_v<decltype(esp_tls_cfg_t::cacert_buf), const unsigned char*>);
static_assert(std::is_same_v<decltype(httpd_uri_t::is_websocket), bool>);
using HandshakeHook = esp_err_t (*)(httpd_req_t*);
static_assert(std::is_same_v<decltype(httpd_uri_t::ws_pre_handshake_cb), HandshakeHook>);
static_assert(std::is_same_v<decltype(httpd_uri_t::ws_post_handshake_cb), HandshakeHook>);

extern "C" void app_main() {
    decltype(&esp_tls_init) volatile witness_0 = &esp_tls_init;
    (void)witness_0;
    decltype(&esp_tls_conn_new_async) volatile witness_1 = &esp_tls_conn_new_async;
    (void)witness_1;
    decltype(&esp_tls_conn_destroy) volatile witness_2 = &esp_tls_conn_destroy;
    (void)witness_2;
    decltype(&httpd_ssl_start) volatile witness_3 = &httpd_ssl_start;
    (void)witness_3;
    decltype(&httpd_ssl_stop) volatile witness_4 = &httpd_ssl_stop;
    (void)witness_4;
    decltype(&httpd_register_uri_handler) volatile witness_5 = &httpd_register_uri_handler;
    (void)witness_5;
    decltype(&httpd_ws_recv_frame_part) volatile witness_6 = &httpd_ws_recv_frame_part;
    (void)witness_6;
    decltype(&httpd_ws_send_frame) volatile witness_7 = &httpd_ws_send_frame;
    (void)witness_7;
    decltype(&httpd_ws_get_fd_info) volatile witness_8 = &httpd_ws_get_fd_info;
    (void)witness_8;
    decltype(&psa_crypto_init) volatile witness_9 = &psa_crypto_init;
    (void)witness_9;
    decltype(&psa_hash_compute) volatile witness_10 = &psa_hash_compute;
    (void)witness_10;
    decltype(&psa_destroy_key) volatile witness_11 = &psa_destroy_key;
    (void)witness_11;
}
