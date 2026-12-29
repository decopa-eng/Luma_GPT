# WP02.12 pinned SDK transport surface (compile/link candidate)

Scope: the isolated `qualification/sdk-transport` candidate targets only the
ESP32 revision-3, 4 MB flash, picolibc, `-Os`, C++20/no-exceptions/no-RTTI
qualification profile. This is not a product transport, network or security
implementation. No managed component or external download is required. The
existing activated ESP-IDF source is pinned at
[`051e4c4eb20346e043cdd47bc388fde75ff8af63`](https://github.com/espressif/esp-idf/tree/051e4c4eb20346e043cdd47bc388fde75ff8af63)
(tree `798452144f9675ca32cd3700eac2f0b961da279a`), including Mbed TLS checkout
[`ce3f3485a121c100f58f36d700cb35b060f6e866`](https://github.com/espressif/mbedtls/tree/ce3f3485a121c100f58f36d700cb35b060f6e866)
(tree `31324f0c9127a0b5c54ba4be2f955a23a3f5d7c0`) which contains the TF-PSA-Crypto
implementation. The audit pins the selected public headers, Kconfig and build
sources as Git blobs, verifies first-party and actual SDK compile rows, entry
pointer relocations, linked function ranges and precise active GNU map owners.

| Public surface | Pinned implementation lineage | Bound witness |
|---|---|---|
| [ESP-TLS](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp-tls/esp_tls.h) | `esp_tls.c`, `libesp-tls.a` | init, asynchronous connection, destroy addresses only; hostname and CA configuration field types |
| [HTTPS server](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_https_server/include/esp_https_server.h) | `https_server.c`, `libesp_https_server.a` | secure transport enum/type, start/stop addresses only |
| [HTTP WebSocket server](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_http_server/include/esp_http_server.h) | `httpd_ws.c`, `httpd_uri.c`, `libesp_http_server.a` | registration, partial frame receive, frame send, client info addresses; both pre/post-handshake callback signatures |
| [PSA Crypto](https://github.com/espressif/mbedtls/blob/ce3f3485a121c100f58f36d700cb35b060f6e866/tf-psa-crypto/include/psa/crypto.h) | `tf-psa-crypto/core/psa_crypto.c`, `libtfpsacrypto.a` | init, one-shot hash, key destruction addresses only |

Mbed TLS and TLS 1.2 support, certificate time/date checking, WS support,
strict RFC 6455 checking and pre/post-handshake callback support are required
at generated-config and compile time. Insecure options, default certificate
verification skip and optional client-certificate verification are prohibited.
Their absence does not prove runtime authentication or mutual TLS: server
credentials, trust, hostname matching, time establishment, identity,
authorization, bounded framing, admission/cleanup and policy enforcement
remain product integration and runtime evidence work. The candidate config
does not create any credentials, callback, endpoint, connection or server.
Its entry point retains addresses but does not invoke any selected API.

Owner-side native command (activated existing SDK, fresh output outside both
checkouts):
```bash
python3 tools/qualify_sdk_transport.py --source-commit FULL_LUMA_COMMIT_SHA --output /existing-parent/esp32
```
A successful local audit would write `sdk_transport_qualification.json`;
no compile/link outcome is asserted by this research note. No runtime,
network/credential processing, physical result, flash or security release
approval is authorized by that receipt.
