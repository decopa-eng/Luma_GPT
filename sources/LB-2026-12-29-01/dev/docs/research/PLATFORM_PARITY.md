> **ADR0080 current hardware override (2026-12-17):** DEV-01 ESP32-D0WD-V3 rev3.1, DEV-02 ESP32-D0WD-V3 rev3.0, both ESP-IDF `esp32`, distinct physical profile/JEDEC and two-board HIL acceptance; earlier C3 references in legacy evidence are historical, **not** active device requirements. [Decision](../adr/0080-corrected-two-esp32-reference-boards.md).

# Product parity — equal reference devices

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

All rows are owner-required shared product capabilities, not currently implemented. P0/P1/P2 indicate common delivery sequencing, never hardware SKU. Both DEV-01 and DEV-02 required for completion. Shared ID/schema/catalog/bundle and tests; physical capacity may vary only when measured. 25 rows reconcile the owner list. A missing core feature on either target blocks that feature and release; no board-specific Lite.

| Yetkinlik | Faz | DEV-01 | DEV-02 | Ortak sözleşme / farkın sınırı | İz |
|---|---|---|---|---|---|
|Görsel efekt motoru|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|ortak linear RGB16/LUT, fixed-point hot path|F03,F05,A03,A21|
|1D efekt kütüphanesi|P0/P1|REQUIRED / NOT RUN|REQUIRED / NOT RUN|aynı stable effect IDs; 1D curated primitives|F12,F26,A21|
|Renk bilimi/yönetim|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same transfer functions, quantization, calibration schema|A03,A21|
|Palet sistemi|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same pre-baked palettes, no runtime OKLab per pixel|F12,A03|
|Parlaklık/güç|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|final-code clamp; estimate vs measured|F15,A14|
|Efekt geçişleri|P1|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same bounded crossfade; memory admission, explicit fallback|F22,A21|
|Segment|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same half-open 1D ranges and stable IDs|F12,A03|
|Preset/playlist|P0/P1|REQUIRED / NOT RUN|REQUIRED / NOT RUN|preset P0, bounded playlist P1, same schema/graph checks|F12,F51,A09,A16|
|INMP441|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|I2S stereo32 wire mono left; GPIO board-specific|F04,A04|
|FFT/DSP|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|shared normalized band contract; Q15/float compare|F05,A05|
|Müzik senkronizasyonu|P0/P2|REQUIRED / NOT RUN|REQUIRED / NOT RUN|local continuous audio reactive P0; advanced beat/BPM and remote sync gated both|F05,F29,F30,A05,A23,A24|
|Audio-reactive efekt|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same VU/spectrum/bass/wave/ambient catalogue|F05,A05|
|Premium web|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|identical bundle hashes/layout, browser rendering|F11,A11|
|Mobil UX|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same responsive TR/EN, accessibility|F13,A12|
|Gerçek zamanlı kontrol|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same versioned commands, owner and deadline semantics|F08,A08|
|Ağ iletişimi|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|Wi-Fi REST/WS trusted local; bounded admission|F07,F11,A07|
|Otomasyon/entegrasyon|P0/P1|REQUIRED / NOT RUN|REQUIRED / NOT RUN|timer and HA MQTT P0 opt-in; DDP P1 same gates|F17,F18,F21,F44,A16,A17,A20|
|Yapılandırma|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|transactional generations; same schema and cross-target safe import|F09,A09|
|OTA|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same signed A/B policy; different binary target/rev|F10,A10|
|Hata yönetimi|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same typed error states, safe OFF/invalid|F14,A13|
|Otomatik toparlanma|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|bounded recovery and eligible rollback, no auto rearm|F48,A09,A10|
|Güvenlik|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same roles/trust/secret redaction; target crypto backend measured|F07,F49,A07,A26|
|Tanılama|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same report fields incl target-specific measurements|F14,A13|
|Performans izleme|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|same counters/method, both two-core; compare actual per-core occupancy|A13,A25|
|Uzun süreli kararlılık|P0|REQUIRED / NOT RUN|REQUIRED / NOT RUN|both 24h smoke,72h/168h later, zero unexpected reset under test|A25,A27|

Not parity obligations: identical core count, FPU, pin numbers, Classic Bluetooth, RMT channels, actual max pixels, binary bytes. Report capabilities with physical evidence. Same initial qualified workload target and UX; optimize backend or block acceptance rather than device tier. Additional channels, sensors, remote sync, etc. only if qualified; no matrix/2D. Common test fixtures and visible resource limits. User explicitly requires both to work as well as WLED; matched tests, not assumed superiority.
 
HA light/preset P0 both REQUIRED / NOT RUN; advanced entities P1, native HA P2. Shared registry/identity semantics.
