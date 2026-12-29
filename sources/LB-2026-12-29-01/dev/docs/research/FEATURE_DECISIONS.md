# Luma — özellik karar kaydı

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

> **Active V5 scope:** [Dual-platform baseline](DUAL_PLATFORM_BASELINE.md), [92-topic audit](DUAL_RESEARCH_AUDIT.md), [parity](PLATFORM_PARITY.md). DEV-01 ESP32-D0WD-V3 rev3.1 and DEV-02 rev3.0 equally required (both IDF esp32; ADR0080); same product, 4MiB, no PSRAM requirement, 1D WS2812B, INMP441. Every actual product/target test NOT RUN. No hardware tier.

Tarih: 2026-12-12. Araştırma girdisi: Luma main `e3919c19410512bd36c46628a38f047f77ffa17a`. Durum: kaynak temelli tasarım/karar önerisi; üretim onayı veya uygulanmış firmware değildir.
F01–F51 shared decisions; F01–F50 original IDs and scores preserved as expert hypotheses (not newly empirical); F51 explicit owner playlist scope. Priority distribution (dual-target V5): P0=21, P1=12, P2=7, X=10, P3=1. Phases are common sequencing, not hardware SKU. V/F/C/R = value, feasibility, cost, risk (1–5; expert hypothesis); score=3V+2F−C−2R. Mandatory requirements and hard safety/privacy/security veto override score; scores are not empirical user rankings. ACCEPT design scope only, ACCEPT WITH CONDITIONS implementation gate, DEFER not MVP, REJECT excluded. Every A-ID is in [acceptance](ACCEPTANCE_CRITERIA.md).
| ID | Feature | Phase | Decision | V/F/C/R | Score | Reason/condition | Gate |
|---|---|---|---|---|---:|---|---|
| F01 | Güvenli board profile ve admission | P0 | ACCEPT | 5/5/3/2 | 18 | Yanlış pin/kapasite önlenir; donanım veto | A01 |
| F02 | Tek WS2812B çıkış ve RMT | P0 | ACCEPT WITH CONDITIONS | 5/5/3/3 | 16 | Both native RMT non-DMA, 64/48 words, tek hat, lot ve tahsis | A02 |
| F03 | Temel renk/parlaklık, sahne | P0 | ACCEPT | 5/5/1/1 | 22 | En sık iş; offline | A03 |
| F04 | INMP441 local capture | P0 | ACCEPT WITH CONDITIONS | 5/5/3/3 | 16 | Açık kullanıcı gereksinimi; I2S ve lot | A04 |
| F05 | RMS/VU/spectrum/bass | P0 | ACCEPT WITH CONDITIONS | 5/4/3/2 | 16 | Ortak DSP and normalized feature snapshot; shared Q15 candidate, local music sync both | A05 |
| F06 | Gizlilik ve gerçek mikrofon durumu | P0 | ACCEPT | 5/5/2/2 | 19 | PCM paylaşımı yok; mute veto | A06 |
| F07 | Per-session admin, güvenli yerel kanal | P0 | ACCEPT WITH CONDITIONS | 5/5/4/4 | 13 | LAN güvenilmez; trust bootstrap çözülmeli | A07 |
| F08 | Sürüm kontrollü tek state owner | P0 | ACCEPT | 5/5/2/2 | 19 | Çok istemci consistency | A08 |
| F09 | Transactional config ve kurtarma | P0 | ACCEPT | 5/5/3/3 | 16 | Kısmi yazma/bootloop | A09 |
| F10 | İmzalı A/B OTA | P0 | ACCEPT WITH CONDITIONS | 5/5/4/4 | 13 | Dış dağıtım öncesi, eligible rollback | A10 |
| F11 | Local web ve IP fallback | P0 | ACCEPT | 5/5/2/2 | 19 | Hesap ve WAN yok | A11 |
| F12 | Basit segment/palette/preset | P0 | ACCEPT | 5/4/2/2 | 17 | Temel WLED kullanımını koru; sınırlı | A03 |
| F13 | Temel erişilebilir UI/TR-EN | P0 | ACCEPT | 4/5/2/1 | 18 | Native kontroller, reduced motion | A12 |
| F14 | Sınırlandırılmış diagnostics/export | P0 | ACCEPT | 4/5/2/2 | 16 | Support, secret redaction | A13 |
| F15 | Güç tahmini ve parlaklık clamp | P0 | ACCEPT WITH CONDITIONS | 5/5/2/3 | 17 | Tahmin; sigorta değil | A14 |
| F16 | 1D dijital preview | P0 | ACCEPT WITH CONDITIONS | 4/4/2/2 | 14 | 32×5Hz 1D, bir ortak abone; optik değil | A15 |
| F17 | Temel timer | P0 | ACCEPT WITH CONDITIONS | 4/4/2/2 | 14 | Valid clock; no catch-up surprise | A16 |
| F18 | DDP giriş | P1 | ACCEPT WITH CONDITIONS | 3/4/3/3 | 8 | 38–47 P0 önerisi daraltıldı; local core sonrası opt-in | A17 |
| F19 | WLED preset import (statik altküme) | P1 | ACCEPT WITH CONDITIONS | 4/4/2/3 | 12 | Dry run, explicit mapping, no auto execution | A18 |
| F20 | WLED JSON compatibility | P1 | ACCEPT WITH CONDITIONS | 4/3/3/4 | 7 | Scoped adapter; no plaintext admin | A19 |
| F21 | HA MQTT discovery, light + preset | P0 | ACCEPT WITH CONDITIONS | 4/4/2/3 | 12 | User mandate overrides score; broker opt-in, scoped TLS/ACL, both physical boards | A20, applicable HA01–34 (HA24 P2) |
| F22 | Crossfade, curated palettes | P1 | ACCEPT WITH CONDITIONS | 4/4/3/2 | 13 | State pool ve budget | A21 |
| F23 | Auto sensitivity calibration | P0 | ACCEPT WITH CONDITIONS | 4/4/2/2 | 14 | Quiet calibration consent; manual fallback | A05 |
| F24 | INA226 measured current/NTC | P1 | ACCEPT WITH CONDITIONS | 4/3/3/4 | 7 | Advanced hardware; no sole protection | A14 |
| F25 | Ek 1D çıkışlar (yalnız talep ve ölçüm) | P1 | ACCEPT WITH CONDITIONS | 4/3/4/4 | 6 | Both non-DMA block admission, 8 shared vs 2TX; measured physical limits only | A02 |
| F26 | Gelişmiş parçacık ve noise (temel bounded noise P0 F03) | P1 | ACCEPT WITH CONDITIONS | 4/4/3/2 | 13 | Bounded deterministic effects | A21 |
| F27 | 1D typed parametric graph | P2 | DEFER | 4/3/4/4 | 6 | 1D curated mappings first; bounded resource DAG, no XY | A22 |
| F28 | 2D/3D/matrix/HUB75 | X | REJECT | 3/3/4/3 | 5 | Explicit owner 1D-only veto overrides score | A22 |
| F29 | Tempo/BPM/beat | P2 | DEFER | 4/2/4/4 | 4 | Mono ambiguity and negative tests | A23 |
| F30 | Audio feature sync | P2 | DEFER | 3/2/4/4 | 1 | Authenticated epoch/clock, no PCM | A24 |
| F31 | Multi-device groups | P2 | DEFER | 3/3/4/3 | 5 | No required coordinator | A24 |
| F32 | Temporal dithering | P2 | DEFER | 3/3/3/4 | 4 | Flicker and instantaneous power validation | A21 |
| F33 | Timeline/keyframes | P2 | DEFER | 3/3/4/3 | 5 | Simple scene playlist first | A22 |
| F34 | Adaptif kalite/enerji profili | P1 | ACCEPT WITH CONDITIONS | 3/4/2/2 | 11 | Bounded FPS/quality; no hidden changes | A25 |
| F35 | Deterministic generative scenes | P1 | ACCEPT WITH CONDITIONS | 4/4/2/2 | 14 | Seed+bounded primitives; no cloud | A21 |
| F36 | WLED legacy full clone | X | REJECT | 2/1/5/5 | -7 | Security and maintenance tax | A19 |
| F37 | Unrestricted native plugin or JS | X | REJECT | 2/1/5/5 | -7 | No sandbox; arbitrary resource use | A26 |
| F38 | Cloud required / raw PCM upload | X | REJECT | 1/1/4/5 | -9 | Violates privacy/local-first | A06 |
| F39 | Per-pixel OKLab every frame | X | REJECT | 2/2/4/3 | 0 | Bake palette instead | A21 |
| F40 | 2D/3D grid/fluid simulation | X | REJECT | 2/2/5/3 | -1 | Grid geometry out of scope; bounded 1D waves separate | A22 |
| F41 | Art-Net/E1.31 | P2 | DEFER | 3/3/3/3 | 6 | Client need + standard/profile test | A17 |
| F42 | Matter-over-Wi-Fi / external gateway feasibility | P3 | DEFER | 2/2/5/4 | -3 | No native Thread/Zigbee/new radio or hardware tier; demand, certification and resource gate | A26 |
| F43 | Arbitrary remote macro/import execution | X | REJECT | 1/1/3/5 | -8 | Import data only | A18 |
| F44 | Automatic context via explicit local rule | P1 | ACCEPT WITH CONDITIONS | 3/4/2/2 | 11 | Opt-in time/quiet profile, hysteresis | A16 |
| F45 | Voice/speaker recognition | X | REJECT | 1/1/5/5 | -10 | No demand; privacy, dataset & compute | A06 |
| F46 | Versioned effect SDK metadata | P1 | ACCEPT | 3/4/2/2 | 11 | Compile-time curated registry | A26 |
| F47 | Native arbitrary GPU shader | X | REJECT | 1/1/5/4 | -8 | External renderer via gated stream | A22 |
| F48 | Recovery bundle + migration undo | P0 | ACCEPT | 4/5/2/2 | 16 | User state safety; no firmware rollback promise | A09 |
| F49 | Signed firmware supply chain/SBOM | P0 | ACCEPT WITH CONDITIONS | 5/5/3/3 | 16 | Pin dependencies; release gate | A26 |
| F50 | Automatic physical LED lot detection | X | REJECT | 2/1/3/4 | -3 | No reliable one-wire feedback | A02 |
| F51 | Bounded 1D preset playlist | P1 | ACCEPT WITH CONDITIONS | 5/4/2/2 | 17 | Explicit owner requirement on both; monotonic timing, bounded references/cycles, durable scenes, OFF/clock veto | A16 |

Every accepted shared feature is required on BOTH physical boards at its phase; failed gate on either blocks completion, not a permanent Lite edition. [25 owner capability rows](PLATFORM_PARITY.md). P0 local audio is mandatory by user, while capture remains explicit opt-in. P0 conditional features not automatically safe/enabled; if trust, board, physical or memory gates fail, remain disabled and no product release. Matrix/2D/3D explicitly excluded; no S3/PSRAM dependency. P1 migration/compatibility and DDP intentionally after minimal native core. Rejected ideas require material new evidence and explicit owner approval to reopen. Prior reports contain additional subfeatures (UI 200 candidates, audio effect list); this portfolio clusters rather than overwrites them. Feature admission test and quantitative budgets in blueprint; user value validation unavailable.

## Efekt vizyonu (korunan eşzamanlı karar)
[Luma Effect Engine vizyonu](LUMA_EFFECT_ENGINE_VISION.md) F03/F05/F12/F16/F22/F26/F27/F29/F32/F34/F35/F39/F46 ile eşleşir. Composer P1 koşullu, Studio F27 P2; 100 aday sayısı sürüm koşulu değildir. A02/A21/A22/A25/A28 ve E01–E11 her iki hedefte doğrulanır. F51 bounded playlist ayrıca ortaktır.

LMA: F21 P0 light/preset; P1 advanced entities; P2 optional native HA. F20 optional limited adapter. Historical score unchanged.

F21 covers MQTT baseline. Advanced HA entities (P1), native brokerless HA (P2) are sub-scope of F21, not extra mandatory P0. Composer P1 maps F22/F26/F35, Studio P2 F27/F33. P0 bounded basic noise under F03/A21; F26 advanced particle/noise only P1. F51 playlist P1. Feature decision phase counts refer to primary F-IDs, not every subfeature.

[Work package traceability](../planning/TRACEABILITY_MATRIX.md): all 51 F IDs retain priority and owner; 21 P0 mapped, X rejection only.


EV-HOST-024: F02 partial portable WS2812B wire encoding and golden waveform tests under WP06.01/.04/.17. Native adapters, pin/lot qualification, physical waveform/blackout/stop and capacity/deadline on both targets pending. F02 remains P0; no release gate or scope change. See [evidence index](../validation/EVIDENCE_INDEX.md).


EV-HOST-025: F02 partial implementation advanced by portable OutputWireDriver and host integration with existing coordinator, common FinalRgb8 and bounded native-port handoff. No real RMT adapter, pin/lot or measured waveform/stop/throughput proof. F02 remains P0; independent physical cutoff and A02/A14/A25/A28/T04 unchanged.


EV-HOST-026: F02 remains P0 and partial; portable native-event inbox and host adapter notice/loss fixtures added under WP06.01/.04/.17, no new product feature, no target adapter or physical acceptance closure.


EV-HOST-027: F02 remains P0 partial; actual reusable app output owner binds coordinator/driver/inbox and attempted-token veto with host regression. No native firmware/physical qualification or new feature scope.


EV-HOST-028: F02 P0 remains partial; resource lease and callback lifecycle composition tested with synthetic backend; no feature or phase changes, native/physical qualification open.


EV-HOST-029: portable runtime/maintenance lifecycle and host proof-sequencing tests added under existing WP03/WP06/WP08/WP12; no new product feature or phase changes. Native/physical, storage/OTA operation and product acceptance still open.


EV-HOST-030: existing runtime/audio maintenance and recovery scope only; portable held logical admission seal, exact audio capture lease/stop and scoped worker proof sequencing added. One capture lifetime per composition is an implementation increment, not feature removal or new product tier. Native audio and maintenance operations/product acceptance still open; no F-ID or phase changes.


EV-HOST-031: F04/F06 existing local capture/privacy scope only; reusable bounded ingress, signed24/Q15 candidate and partial RMS/peak feature snapshot, consent/lease/stop-release integration. No new feature, wire schema, phase or product tier; native hardware/privacy and full AudioFeatures/FFT/target qualification remain open.


EV-HOST-032: existing F04/F06 and audio-reactive preparation only, portable streaming window and partial feature value publication. No FFT/band/beat implementation, new feature phase, schema, tier or target acceptance. Native and actual audio modulation remain open.


EV-HOST-033: F04/F06 existing audio scope only. Opt-in portable spectral reference, candidate broad bass/mid/treble/total energy and value validity added; default capture path still no spectral result. No qualified production ESP-DSP backend, calibrated perceptual mapping, beat detection, product phase/tier or feature schema change.


EV-HOST-034: F04/F06 existing audio scope only; preserved portable consumer/renderer modulation and comparison candidates, corrected deterministic bounded slew and repeated selected-amplitude stamp. No new phase/schema/tier, automatic sensitivity or product backend promotion; no auto ON. Native capture/actual ESP-DSP and same-runtime authorized restart remain open.


EV-HOST-035: F04/F06 existing audio scope only; portable opt-in same-runtime authorized capture restart after old proof, no auto ON or mic restart, stale token/consent veto. Legacy one-shot path preserved. Actual native capture, physical privacy and trusted authorization remain unqualified. No phase/schema/tier or gate change.
