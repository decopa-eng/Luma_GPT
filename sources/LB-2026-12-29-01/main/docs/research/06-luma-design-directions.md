> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/06-luma-design-directions.md).

# 06 — Luma için araştırma çıkarımları

Durum: öneri / tasarım girdisi, henüz uygulama kararı değil. Kullanıcının hedefi ESP32 ile WS2812B kontrol eden WLED benzeri proje. WLED'nin tüm özelliklerini kopyalamak hedef olarak kabul edilmemelidir.

## Tasarım ilkeleri
- Yerel, hızlı, internet veya zorunlu bulut olmadan çalışan kontrol; responsive web UI ve keşif. Cihaz durumu için tek otorite, açık komut/olay akışı, render ile HTTP ayrımı.
- WLED'den iyi fikirler: segment, metadata-driven effect UI, donanım bus abstraction, mapping, palet/preset, allocation fallback, pin ownership, nonblocking scheduler, realtime ownership/timeout.
- WLED risklerinden kaçın: global admin unlock, wildcard CORS, unchecked uploads/config, stale buffer metadata, blocking usermods, belirsiz numeric IDs, her frame heap churn.
- WLED fork veya bağımsız implementasyon ADR ile seçilmeli; bağımsız kodda lisanslı kaynak kopyalamadan public protocol/behavior referansı kullan. Upstream lisans yükümlülükleri ayrıca değerlendir.

## Önerilen modüller
Core/StateStore: typed validation, transaction revision, state snapshot, command queue, control/admin permissions.
Render/EffectEngine: monotonic clock, bounded scheduler, logical segment, color palette, composition, transition policy, stable effect key, fallback, buffer pools.
Output/PixelBus: WS2812B 800kHz başlangıç sürücüsü, hardware DMA/RMT abstraction, per-output count/pin/color order, frame ownership and backpressure, power estimator. PinRegistry: board profile + ownership.
Persistence: versioned schemas, checked temporary writes, validated commit, fallback last known good, write coalescing, migration, secret separation.
Transport: HTTP/JSON, WebSocket events with state revision, mDNS, local automation adapter; DDP optional and separated. MQTT/Home Assistant optional. Security: client-bound auth, rate-limit, explicit allowlist, credential protection, signed OTA/rollback evaluation.
UI: first-run setup, power/brightness/color, segments and presets, discoverable effect parameters, state sync, clear error feedback, firmware/hardware info, diagnostics/backup.
Diagnostics: reset reason, free/low-water heap, allocation errors, frame timing, dropped frames, network latency, driver errors, build version and capabilities. No secrets in logs.

## MVP versus later
| Öncelik | Özellik | Kabul ölçütü (öneri) |
|---|---|---|
| P0 | One output WS2812B + color order + pixel count | Fiziksel doğru renk, güvenli boot, config validation |
| P0 | Power/brightness/color, 1D effects | Akıcı, UI durumuyla uyumlu |
| P0 | Local web API and state sync | Revision, input validation, multi-client consistency |
| P0 | Checked persistence + recovery | Failed save reported, valid state recovered |
| P0 | Authentication and network policy | Config/admin separated, no shared unlock |
| P0 | Hardware safety | Correct voltage, level shift, independent fusing |
| P1 | Presets, segment, palette, transitions | Stable IDs, bounded RAM and frame time |
| P1 | Diagnostics, backup, update | Recovery test; signed OTA design considered |
| P1 | HA/MQTT integration | Explicit enable and broker ACL |
| P2 | Multi-output and DDP | Measured capacity and explicit stream ownership |
| P2 | Audio and matrix | Dedicated performance and peripheral resource tests |
| P3 | Plugin SDK, advanced particles, GIF, HUB75 | Only when benefit justifies complexity; not MVP |
Başlangıç ESP32-S3 N16R8 ve klasik ESP32 build önerisi. Kullanıcının gerçek donanımı bilinmediğinden pin veya kanal sabitlenmemeli. ESP-IDF v5 native vs Arduino/PlatformIO kararı benchmark/prototype ve bakım gereksinimine bağlı. Hedef FPS ve max pixels ölçümden sonra belirlenmeli (örnek benchmark 100/300/600/1000/2000 RGB pixel).

## Validation plan
Host unit tests (color, mapping, parser, bounds, state, schema migration, power estimate), ASan/UBSan ve fuzz on isolated host; allocation/write fault injection, power-loss simulation, auth/session isolation, concurrency stress, hardware-in-loop with logic analyzer, voltage/current and timing validation, Wi-Fi reconnect, rapid commands, repeated transitions, OTA interruption/rollback, multi-hour/day soak. Measure p50/p95/p99 frame time and API latency, heap watermark, error/dropped frame counts. Establish explicit baseline before optimizations.
## Açık kararlar
Exact board and strip revision, power architecture, independent vs fork, SDK/framework, maximum outputs/pixels, target FPS, auth/provisioning, compatibility surface, OTA and license, UI constraints. No implementation, flashing or hardware tests were authorized/performed in this archive.
