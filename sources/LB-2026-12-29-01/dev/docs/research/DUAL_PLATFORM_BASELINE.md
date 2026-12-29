# LUMA — Active dual ESP32 physical-board baseline

**2026-12-17 owner-approved ADR 0080 correction:** DEV-01 is ESP32-D0WD-V3 rev3.1 (COM7, JEDEC 85 20 16); DEV-02 is ESP32-D0WD-V3 rev3.0 (COM9, JEDEC D8 40 16). Both 4 MiB, 40MHz, IDF target `esp32`; COM ports are not stable identities. Earlier C3 summary was wrong. Owner esptool 5.7.0 read-only output is U evidence only; actual PCB/GPIO/power/eFuse/security/backup/SDK builds are **NOT VERIFIED**. [ADR](../adr/0080-corrected-two-esp32-reference-boards.md).

## Product identity and architecture
One product, C++20 + native ESP-IDF, one shared feature/effect/API/schema/UI, two equal-priority **physical** board profiles (DEV-01 and DEV-02) but only **one SoC build target** `esp32`. No Full/Lite and no extra ESP32-C3 board. The previous V5 two-*chip* assumption is preserved verbatim in the [archived baseline](archive/DUAL_PLATFORM_BASELINE_ESP32_C3_V5_2026-12-16.md) and numbered research 01–92. It is not current target authority. Legacy C3 code/host fixtures may stay as historical portability checks but do not count as release qualification.

| Field | DEV-01 | DEV-02 |
|---|---|---|
| User-reported chip/revision | ESP32-D0WD-V3 v3.1 | ESP32-D0WD-V3 v3.0 |
| Observed host port (temporary) | COM7 | COM9 |
| CPU | Dual Xtensa LX6, 240MHz ceiling | Dual Xtensa LX6, 240MHz ceiling |
| Nominal SRAM — **not free heap** | 520KiB | 520KiB |
| Flash / JEDEC | 4MiB / 85:20:16 | 4MiB / D8:40:16 |
| Crystal / flash voltage | 40MHz / 3.3V | 40MHz / 3.3V |
| SDK and silicon min candidate | esp32, revision 3.0 | esp32, revision 3.0 |
| PCB/module/bridge | HW-394/WROOM-32D/CH340 **old report only** | Unknown; former C3 label invalid |
| Pin map | 18/26/25/33 prior candidates **unqualified** | unknown **unqualified** |
| eFuse, power, PSRAM observation, backups | not independently verified | not independently verified |

Two observed ESP32 chips offer dual-core/FPU, but neither FPU nor second core is a mandatory shared algorithm dependency. Both require independently qualified GPIO/straps/LED+INMP441 lot/PSU, 3.3V mic, level shifting/ground and external protection before energization; no software-only power cutoff assumption. Each needs two full local identity-bound 4MiB flash backups with matching hashes, confirmed recovery and **separate operation permission** before flash. JEDEC code does not prove vendor name. No MAC, raw PCM, flash dump, signing secret or key in Git.

LMA2.0 unchanged: single state owner, immutable epochs, bounded pools/queues, safe RMT/I2S completion/quiescence, no hot-path allocation/network/flash, protective OFF veto, scoped TLS/ACL and pairing, signed A/B OTA with rollback/recovery, offline local operation, INMP441 opt-in and mute, 1D WS2812B, HA MQTT Discovery light/preset P0 opt-in. C3 min101/ECO7, 48-word RMT, RISC-V softfloat are **historical** not current device constraints. Shared C++20 and candidate SDK6.1.1/Picolibc/ESP-DSP1.8.2 still require native build qualification.

Target gates unchanged: 4MiB, 2×1792KiB OTA candidate, signed/padded ≤1,559,756 B, internal postpeak ≥40KiB, general largest ≥24KiB, DMA largest ≥1.25× next aligned allocation, stack≥max(25%,512B), 300/60Hz nominal <0.1% missed (55FPS only explicit degraded floor), DSP p99≤3ms, audio-light p95≤100ms, 24h soak. **Not actual measurements.** Common binary requires actual `esp32` image header/min/max, per-board chip/JEDEC/manifest, efuse, pin and HIL checks first; same IDF target does not waive board guards. All applicable F/A/E/HA/C/T, A20/A27/A28/A29/A30 must independently pass on both real boards. Product/target/HIL/WLED results: **NOT RUN**. [Budget](DUAL_RESOURCE_BUDGET.md) · [Test](DUAL_PLATFORM_TEST_PLAN.md) · [Acceptance](ACCEPTANCE_CRITERIA.md).
