> **2026-12-17 ADR0080 active scope:** DEV-01 ESP32-D0WD-V3 rev3.1 and DEV-02 ESP32-D0WD-V3 rev3.0 are two physical boards, both target `esp32` (not C3). Owner esptool chip/flash readout only; no per-board GPIO/power/eFuse/backup or native build verified. Previous C3-specific toolchain notes are historical portability evidence. [ADR0080](../adr/0080-corrected-two-esp32-reference-boards.md).

# Toolchain qualification and optimization protocol

2026-12-13 · [ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) · [Candidate manifest](toolchain-candidates.json). Review of supplied 13-section proposal: hardware parity, modern native drivers, measured optimization, bounded memory, safe ownership, hybrid DSP, tooling and reproducibility accepted; exact release selection conditional; mandatory C++26 rejected. No build or target result claimed.

## Evidence checked
- [ESP-IDF v6.1.1 release](https://github.com/espressif/esp-idf/releases/tag/v6.1.1), upstream commit 051e4c4eb20346e043cdd47bc388fde75ff8af63. [tools manifest](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/tools/tools.json): both compilers esp-15.2.0_20251204, CMake 4.0.3, Ninja 1.12.1 recommended. Source retrieved and parsed, not installed.
- [C3 Kconfig](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_hw_support/port/esp32c3/Kconfig.hw_support) retains CONFIG_ESP32C3_REV_MIN_101; [ROM CMake](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_rom/CMakeLists.txt) selects ECO7 for min≥101. Historical C3 revision/ROM/header/link research only; not an active device gate. No board pin assignment or flash.
- [C++](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32c3/api-guides/cplusplus.html), [C](https://docs.espressif.com/projects/esp-idf/en/v6.1.1/esp32/api-guides/c.html), [GCC 15](https://gcc.gnu.org/gcc-15/changes.html): vendor GNU C++26/C23 defaults; C++26 experimental; explicit first-party C++20. [SDK support](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/versions.html): 30 months from initial stable minor release, not from each patch.
- [Libc migration](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/migration-guides/release-6.x/6.0/system.html), [vendor sample](https://developer.espressif.com/blog/2026/04/esp-idf-6-default-libc-picolibc/): Picolibc default since 6.0. C3 stdio sample supplied numbers 280128→224656 B, stack1748→802 B, heap1652→376 B; about 19.8%,54.1%,77.2% reductions, not Luma measurements; exact sample configuration matters. [v5.5.6 size guide](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32c3/api-guides/performance/size.html): experimental Picolibc there; optional historical comparison only.
- [ESP-DSP 1.8.2 registry/changelog](https://components.espressif.com/components/espressif/esp-dsp/versions/1.8.2/changelog?language=en): release exists and 6.0 fixes; no proof C3 backend is optimized or 6.1.1 link passes.
- [6.x security](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/migration-guides/release-6.x/6.0/security.html), [protocols](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/migration-guides/release-6.x/6.0/protocols.html): Mbed TLS 4.x/PSA, managed MQTT and cJSON, WebSocket URI handler no longer invoked at handshake from 6.0.1. HTTPS/WSS and MQTT auth/state initialization explicitly test pre/post handshake. Vendor TLS size examples in proposal not adopted as verified Luma or deducted from budget; exact sample figures not independently confirmed. [Build v2](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32/api-guides/build-system-v2.html) exists; retain v1.

## Controlled comparisons
Use one portable C++20 source baseline, same features/fixtures, same board profiles, target-specific clean builds, same applicable security/OTA/web/MQTT/DSP functionality. SDK change also changes compiler, libraries and runtime; A→B is a combined SDK/toolchain contrast, not isolated SDK causality. B→C isolates libc policy within same SDK as far as possible; C→D/E dialect mode on same source and compiler, not benefit of new APIs. F optional because 5.5.6 Picolibc experimental; A→F and F→C cross-check but confounded by SDK differences. Record resolved configs, map, hashes, warnings, incompatible component or unsupported build as FAIL/NOT RUN with reason; never remove feature/security to force comparison.

| Profile | SDK | first-party C++ | libc | Purpose |
|---|---|---|---|---|
| A | 5.5.6 | 20 | newlib | baseline |
| B | 6.1.1 | 20 | newlib | baseline |
| C | 6.1.1 | 20 | picolibc | preferred |
| D | 6.1.1 | 23 | picolibc | language-experiment |
| E | 6.1.1 | 26 | picolibc | language-experiment |
| F | 5.5.6 | 20 | picolibc | optional-experimental-libc |

Stage 1: A/B/C × one active esp32 build target × -Os = 3 candidate build configurations. Stage 2: selected common profile × (-O2, -Os+LTO) = 2 additional configurations; selective hot-component tuning after measurements. Stage 3 optional D/E = 2 language experiments, F = one historical libc experiment. Each candidate finalist must be independently admitted and qualified on both physical boards. The original 16 planned dual-chip configurations remain historical; a common image may only reduce duplicate builds after the revision/profile checks establish eligibility. No reduction in board-level acceptance or required measurements. Keep production C++20 even if mode-only result favors newer mode until explicit ADR; no C++23/26 features required to compare common baseline. First compile/link, then host oracle and real target smoke, then mixed-load benchmark and 24h release soak for qualified finalists; don't run 24h for every rejected variant. Alternate order/repetitions with controlled LED/mic lots, power, thermal/network conditions, seed, payload and fixture; report p50/p95/p99/max, sample count, missed frames, uncertainty and raw hashes. Instrumented and release measurements separate; sign/pad actual artifact for size. No automatic hardware operations.

## Qualification gates (all NOT RUN)
| ID | Evidence | Parent |
|---|---|---|
| T01 | Source/SDK commit, tool packages and hashes, submodules, per-target component lock, resolved sdkconfig, licenses/SBOM/advisories; real C++20 compiler flags/C ABI | A26 |
| T02 | Picolibc vs Newlib ABI/reentrancy/errno/stdio/allocator and fallible paths; verify compatible vendor blobs; no unchecked incompatible prebuilt libraries | A25,A26 |
| T03 | ESP32 header/min/max on both rev3.0 and rev3.1, actual board JEDEC/profile/boot 0x1000/partition generator, wrong-profile rejection, no GPIO before qualification | A01,A10,A30 |
| T04 | Modern RMT/I2S, IRAM/DRAM transitive map, atomics, driver callback and TX ownership, safe maintenance barrier and actual waveform under Wi-Fi | A02,A04,A25 |
| T05 | Managed MQTT/cJSON as applicable, WebSocket lifecycle, PSA TLS/cert/hostname/time and signed OTA compatibility, HA identity/replay/privacy | A07,A10,A20,A26 |
| T06 | DSP fixed/float oracle, actual ESP-DSP path, scale/saturation, quiet/noise behavior, CPU and latency on both | A05,A25 |
| T07 | Release signed padded ≤1559756 B, post-peak internal ≥40 KiB, largest ≥24 KiB, DMA margin ≥1.25×next allocation, stack ≥max(25%,512 B), 300/60 nominal misses <0.1%, DSP p99 ≤3 ms and audio-light p95 ≤100 ms; applicable existing gates also required | A05,A10,A25,A28 |
| T08 | Reproducibility, selected optimization no regression, sanitizer/fuzz/negative tests, 24h soak on both physical boards, matched WLED A27 and release evidence | A26,A27,A28 |

No 55 FPS nominal waiver, no new hardware tiers. Source evidence is not a real build. Promotion only after the active target and both physical boards meet applicable gates and security/lifecycle evidence; choose one common supported SDK/libc profile. If preferred fails, correct implementation or compare supported fallback; no silent downgrade, no release before existing gates. Exact libC and libstdc++ versions, component hashes and signing configuration from actual selected build, no fake lockfile. Existing 92 reports, 51 F, 30 A, 38 R, 11 E, 34 HA IDs unchanged.
