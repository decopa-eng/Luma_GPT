# Luma — development roadmap

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

> **Active V5 scope:** [Dual-platform baseline](DUAL_PLATFORM_BASELINE.md), [92-topic audit](DUAL_RESEARCH_AUDIT.md), [parity](PLATFORM_PARITY.md). DEV-01 ESP32-D0WD-V3 rev3.1 and DEV-02 rev3.0 equally required (both IDF esp32; ADR0080); same product, 4MiB, no PSRAM requirement, 1D WS2812B, INMP441. Every actual product/target test NOT RUN. No hardware tier.

Tarih: 2026-12-12. Araştırma girdisi: Luma main `e3919c19410512bd36c46628a38f047f77ffa17a`. Durum: kaynak temelli tasarım/karar önerisi; üretim onayı veya uygulanmış firmware değildir.
No duration promises; gates depend on evidence. User authorized research, not flash or production coding.
| Gate | Deliverable | Exit conditions | State |
|---|---|---|---|
| G0 | 01–92 consolidated research, index, product/audit/blueprint/decisions/risks/acceptance | all 92 topic numbers represented; scope limits and SHA preserved | documentation delivered subject to commit readback |
| G1 | design decision/implementation planning | owner dual-device scope and C++20/Native ESP-IDF choice (recorded), pinned esp32 SDK/min-rev3.0 candidate and independent rev3.0/rev3.1 image qualification; B01 build authorization recorded, risk review, architecture acceptance, test constraints recorded | not started |
| G2a | host core models / contracts | state/parse/storage/color/admission reference tests, Q15 oracle and separate actual backend tests, dependency locks and provenance | reference model only executed, implementation not started |
| G2b | diagnostic firmware / board validation | owner esptool chip/flash transcripts for both ESP32 boards; independently verify revision/flash/board/header, both actual flash mode/heap, device-bound dual backup and separate consent, unknown GPIO no output | not started |
| G2c | one-lane non-DMA RMT + local INMP441 + 1D UI | A01–A06, A08, A11, A12, A15, A20, A25 on BOTH reference devices, A28/A29/A30 | not started |
| G2d | secure lifecycle | A07, A09, A10, A13, A14, A20, A26, A30 both, separate production provisioning | not started |
| G3 | P0 integrated qualification | required A gates on both, 24h soak, matched WLED quality and power-loss tests, A28 parity; no public release without critical evidence | not started |
| G4 | P1 opt-in integrations and advanced features | F18–20,F22,F24–26,F34–35,F44,F46,F51 gates both, no regression | deferred |
| G5 | P2/P3 1D-only experiments | measured demand, resource/security/privacy/UX evidence; no compulsory additions | deferred |

F23 calibration P0 on both; F51 bounded playlist P1 common. No primary/secondary or hardware tier. matrix/2D/3D and new MCU excluded. 4MiB signed A/B build target and maintenance barrier are explicit gates; no S3/PSRAM mandatory. Sequence can overlap host implementation and explicit diagnostic planning after authorization; unknown physical hardware never enabled by default. Previous HWDiag v0.1.0 source reported in prior transcript, not present in this repo; dual-target plan prepared; source update/build remains open. P0 INMP441 is core design, not optional product feature, but user consent required to activate mic. If user has no hardware lab or browser test tooling, no repeated requests as research condition; use desk/host reference only, actual qualification remains NOT RUN. No fake completion. Historical research retained, no production firmware written. Next distinct phase requires separate owner authorization; this document does not authorize actual flash, eFuse, releases or production.

## Efekt alt yol haritası (korunan eşzamanlı karar)
[Luma Effect Engine vizyonu](LUMA_EFFECT_ENGINE_VISION.md#10-uygulama-sırası-ve-açık-kararlar): G1/G2a ortak ABI, esp32 build ve iki fiziksel kart profili; G2b/G2c güvenli HAL, temel renk ve DSP; G3 10–15 temsilî efekt prototipi; G4 Signature/Composer/metadata; G5 bounded Effect Studio. 100 aday hedefi koşullu; E01–E11 her iki hedefte; G3 ve güvenlik kapıları değişmez. Gerçek implementasyon/build/test NOT RUN.

LMA [roadmap](../architecture/DEFINITION_OF_DONE.md): G1/G2a contracts/guard/virtual; G2c-d MQTT discovery + light/preset; G3 A20/HA P0 both, G4 advanced entities, G5 native optional. All actual tests NOT RUN.

G3 exit: applicable P0 A/E/HA gates including A20, A27 and A28, predeclared thresholds. G1 selects exact SDK/revision, trust provisioning design, release license/provenance and budget; G2a executable host contracts and guard. Documentation audit alone does not authorize production build, flash, eFuse, release or physical energization.

G1 records [ADR 0002](../adr/0002-cpp20-native-esp-idf.md) and [technology policy](../architecture/TECHNOLOGY_STACK.md); remaining exact SDK/toolchain/ESP-DSP lock, actual build authorization and tests stay open. G2a enforces C++20 on first-party target/host code, exceptions/RTTI disabled, C ABI and bounded RAII, validates real C++/C builds and fixed-point backend equivalence. No G1/G2 completion inferred.

G1 preferred qualification profile v6.1.1 + C++20 + Picolibc, ESP-DSP 1.8.2, CMake v1. [ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) and [staged comparisons](../architecture/TOOLCHAIN_QUALIFICATION.md) add T01–T08 under existing gates; final locks and actual builds still pending (B01 development/build authorized). If preferred candidate fails, document reason, review supported security-patched alternatives, maintain one release SDK for both targets.

## Execution plan — WP01–WP16
[Master Work Plan](../planning/MASTER_WORK_PLAN.md), [Work packages](../planning/WORK_PACKAGES.md), [Progress](../planning/PROGRESS.md), [Traceability](../planning/TRACEABILITY_MATRIX.md). G1 selects a pinned development candidate and required authorization; final common SDK/libc release lock follows actual T01–T08/whole-system evidence at G3, not early smoke. Host/contract work and HWDiag planning may overlap when authorized; physical interlocks and all P0 gates remain. G4/P1 and G5/P2/P3 stay deferred until applicable qualification. Plan document changes do not authorize production or release.
