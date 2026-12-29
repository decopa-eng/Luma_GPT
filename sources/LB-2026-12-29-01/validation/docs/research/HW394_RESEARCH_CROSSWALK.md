> **Historical V4 — superseded:** preserved for evidence only. Active requirements: [dual-platform baseline](DUAL_PLATFORM_BASELINE.md), [92-topic audit](DUAL_RESEARCH_AUDIT.md), [hardware](REFERENCE_HARDWARE.json). [Original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/HW394_RESEARCH_CROSSWALK.md).

# HW-394 — 01–92 araştırma uyarlama matrisi

Girdi dcbc4bd8678b31ea426807830ce74bdb69048d15; [aktif bağlayıcı tasarım](HW394_BASELINE.md). Bu 92 satır, numaralı arşiv alanlarına güncel uygulama izidir; özellikle 08–17 raporunun bölüm numaraları 08–17 ile bire bir olmadığından aşağıdaki iş paketleri yeni uyarlama etiketleridir, orijinal başlık uydurma veya eski metni değiştirme değildir. 68–75 raporunun erken 69/70 başlıkları ile T10 nihai eşlemesi farklı, burada ikisi de kapsam olarak korunur. Her satırda ürün kararı/uygulama etkisi, gerçek kabul testi NOT RUN. Eski 17 araştırma dosyasının içerik kanıtları base commit'te korunur; 77 güncel yönlendirme ile yenilenir. 01–92 tekrar bağımsız her dış kaynak/satır audit iddiası yok; mevcut raporlar, yeni gereksinimler, kritik sözleşmeler ve sayısal modeller yeniden değerlendirilmiştir.

| No | HW-394 için uyarlama / kabul öncesi karar |
|---:|---|
| 01 | WLED sürüm/ekosistem; tarihsel karşılaştırma, hedef değişmez |
| 02 | Kaynak mimarisi; tek owner/immutable snapshot |
| 03 | Güvenlik; per-session auth, OTA korunur |
| 04 | Efekt/usermod; 1D metadata, matrix/third party code yok |
| 05 | Donanım; HW-394 ve 4MiB, eski adaylar tarihsel |
| 06 | Luma vizyonu; mevcut kart, INMP441 P0 |
| 07 | İlişkili projeler; 1D/yerel uyumluluk, lisans |
| 08 | MCU hedefi ve SDK: esp32, pinned IDF |
| 09 | Firmware architecture: StateOwner, AudioOwner, Render/Output |
| 10 | RMT non-DMA, 64-word blocks, tek hat |
| 11 | Alternatif SPI-DMA yalnız benchmark, LED I2S parallel yok |
| 12 | FreeRTOS core/priority ölçüm, IRQ margin |
| 13 | Heap ve capability admission, PSRAM bağımlılığı yok |
| 14 | 4MiB flash çift slot, signed image cap |
| 15 | Sürücü/SDK/license pin ve CI |
| 16 | FPS wire model, actual workload stress |
| 17 | Benchmark/gates: actual HW-394, S3 claims no |
| 18 | Linear RGB16, RGB8 TX, LUT |
| 19 | 1D prosedürel efekt, O(P) |
| 20 | Bounded 1D particles; grid/fluid dışarı |
| 21 | Monotonic animation, P1 transition extra |
| 22 | 1D layer/opacity bounded P1 |
| 23 | Typed 1D parameter mapping; graph P2 restricted |
| 24 | INMP441 shared DSP P0 |
| 25 | 1D only; 2D/3D/matrix reject |
| 26 | Dither deferred instantaneous bound |
| 27 | 1D deterministic generative, safe output |
| 28 | WLED UX, 1D task |
| 29 | Rakip UI, benchmark yok |
| 30 | Dört tab, mobile/1D |
| 31 | Vanilla JS HTML CSS, no mandatory npm |
| 32 | 48/96/12KiB gzip plan, actual image gate |
| 33 | 32×5Hz 1D preview one shared client |
| 34 | 1D effect/scene editor; timeline future |
| 35 | HW-394 setup, verified trust |
| 36 | Local offline, TR/EN, accessibility |
| 37 | P0 smaller UI, scope gating |
| 38 | Native API, bounded JSON and sessions |
| 39 | Monotonic vs UTC, clock confidence |
| 40 | DDP P1 single strip, scoped stream |
| 41 | MQTT/HA P1 optional |
| 42 | No new radio or BLE default; Wi-Fi only P0 |
| 43 | Protected local setup, no plain admin |
| 44 | Timers P0, rule P1, manual OFF veto |
| 45 | Multi-device P2 only explicit demand; no 2D |
| 46 | WLED statics subset, no legacy admin |
| 47 | Same HW-394 integration benchmark |
| 48 | WS2812B lot/timing/power unknown |
| 49 | External 5V, wire/fuse based on actual load |
| 50 | Qualified logic buffer, ground, no backfeed |
| 51 | Sensorless estimate; optional measured sensors |
| 52 | Thermal/brownout/fault independent veto |
| 53 | Competitor comparisons not performance proof |
| 54 | HW-394 pin 18/26/25/33, no S3 profile |
| 55 | Extra controls/sensors not assumed; no collisions |
| 56 | EMI/ESD noise stress, 3.3V mic |
| 57 | Optical calibration and lot-specific tests |
| 58 | Fail-safe, physical cutoff separate |
| 59 | 4MiB signed A/B, no factory slot, eligible recovery |
| 60 | Transactional NVS/LittleFS no autoformat |
| 61 | Watchdog, brownout, safe maintenance |
| 62 | TLS trusted bootstrap unresolved, scoped roles |
| 63 | Hardware protection, 40KiB reserve |
| 64 | Target tests and host models separated |
| 65 | Redacted diagnostics no PCM/core dump |
| 66 | Stress/gates, actual artifacts required |
| 67 | SDK/SBOM/license exact pin; no eFuse |
| 68 | Safe WLED import P1 1D, no geometry/secret/macro |
| 69 | Product ideas: filtered to 1D and measured constraints |
| 70 | Users/learning/competition hypotheses, no invented tests |
| 71 | Cost/RAM/flash resource re-budget |
| 72 | 1D local timers/rules, no semantic audio |
| 73 | Energy final-code current, no unmeasured savings |
| 74 | 1D deterministic generative, no ML requirement |
| 75 | Curated SDK, no arbitrary plugin |
| 76 | Cross audit: historical proposals superseded, no human independent proof |
| 77 | Master blueprint active HW394 baseline, exact user scope |
| 78 | INMP441 physical data, genuine lot |
| 79 | Classic I2S RX DMA and RMT separation |
| 80 | 3.3V and actual candidate pins 26/25/33 |
| 81 | WLED audio comparator, no copy |
| 82 | DC/RMS/bass bounded features |
| 83 | FFT low/standard, detail experimental |
| 84 | 16 bands, physical resolution, no semantic claim |
| 85 | 1D audio effects only |
| 86 | One AudioOwner, no PSRAM, heap/CPU budget |
| 87 | Calibration, stale, fault, mute ACK |
| 88 | 1D audio UI, one subscriber, no PCM |
| 89 | Audio sync P2 authenticated if needed |
| 90 | Local privacy, no raw audio, bounded recovery |
| 91 | V01–18 actual HW394 tests not run |
| 92 | D01–20 reconciled, P0 mic mandatory opt-in |

## Ortak düzeltmeler
- X01 S3 16MiB → gerçek ESP32-D0WD-V3 rev3.1 4MiB, no PSRAM requirement.
- X02 S3 RMT DMA → classic non-DMA; no 4096B RMT DMA staging budget; RMT hardware blocks separate; no automatic SPI fallback.
- X03 S3/WROOM-32E generic GPIO → previous HW-394 18/26/25/33 candidate, no assumed encoder/NTC/extra hardware; pin admission.
- X04 2D/3D/matrix P2 → rejected, no XY/geometry assets/runtime fields.
- X05 4MiB signed A/B with no factory, no flash/eFuse; real build gate.
- X06 UI budgets 48/96/12KiB, preview 32×5Hz one shared subscriber; conditional actual capacity.
- X07 40KiB internal reserve, independent largest DMA/general, actual telemetry and map; no silent dropping safety.
- X08 24k standard and 16k low candidate; low smaller RAM not automatic CPU win; detail/tempo not P0; CPU mean separate from p99.
- X09 Flash/cache-off RMT and I2S: maintenance barrier, safe output and audio consent; no unsafe simultaneous benchmark requirement.
- X10 F23 P0 calibration remains P0, matrix/grid rejects; original F/acceptance/risk ID namespaces remain stable. HIL, build, TLS, physical power gates not waived.

Reproduced this turn: 92 unique sequential IDs, partition offsets/data alignment/non-overlap/flash limit, two equal app slots, candidate signal pin uniqueness, 8 wire/memory scenarios at two bit rates, feature score and cross-reference checks (see commit audit). No physical tests.
