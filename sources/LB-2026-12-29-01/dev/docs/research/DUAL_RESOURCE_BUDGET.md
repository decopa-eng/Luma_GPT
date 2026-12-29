# LUMA — Current dual physical ESP32 resource budget

**2026-12-17 owner-approved ADR 0080 correction:** DEV-01 is ESP32-D0WD-V3 rev3.1 (COM7, JEDEC 85 20 16); DEV-02 is ESP32-D0WD-V3 rev3.0 (COM9, JEDEC D8 40 16). Both 4 MiB, 40MHz, IDF target `esp32`; COM ports are not stable identities. Earlier C3 summary was wrong. Owner esptool 5.7.0 read-only output is U evidence only; actual PCB/GPIO/power/eFuse/security/backup/SDK builds are **NOT VERIFIED**. [ADR](../adr/0080-corrected-two-esp32-reference-boards.md).

Previous 520-vs-400KiB SRAM, C3 160MHz/softfloat/single core, 48-word RMT, C3 boot 0x0 and ECO7 assumptions are preserved in [archived analytical budget](archive/DUAL_RESOURCE_BUDGET_ESP32_C3_V5_2026-12-16.md) but are **not** DEV-02 capacity evidence. Nominal SRAM per board = 532480B, not available internal free heap. No 2× aggregate CPU claim; both observed Xtensa LX6 up to 2×240MHz with FPU, but fixed-point DSP/portable bounded design remains until verified optimization.

4MiB [candidate partition CSV](DUAL_PARTITIONS_CANDIDATE.csv): ESP32 boot 0x1000, table 0xE000, NVS 24KiB, OTA metadata 8KiB, PHY 4KiB, NVS keys candidate 4KiB, two app slots 0x20000/0x1E0000 each 1792KiB, LittleFS 320KiB at 0x3A0000, 64KiB tail. **Signed/padded ceiling floor(1835008×.85) = 1,559,756 B**. Bootloader/signature/partition generator actual config, efuse, rollback and wired recovery **NOT RUN** on either device.

| Per-board condition | Threshold, not measurement |
|---|---|
| Postpeak free internal heap | ≥40,960 B |
| Largest general block | ≥24,576 B |
| Largest DMA-capable block | ≥1.25× next aligned allocation |
| Unused stack reserve | ≥max(25%,512B) per task |
| Nominal output | 300 WS2812B / 60Hz, missed frames <0.1% |
| Declared degraded floor only | ≥55 FPS; never substitute for normal gate |
| Local audio | INMP441 24k/N512/H256 candidate; DSP p99≤3ms, sound-light p95≤100ms |
| Long-run safety | 24h soak, WDT/brownout not disabled |

ESP32 RMT non-DMA 64-word hardware blocks, candidate bounded 64/128/256-word refill; real ISR/cache-off/driver timing and LED lot must be measured. SPI-DMA remains experimental and does not bypass DMA quiescence/physical wiring. With assumed 1.30µs per bit and 350µs reset: 300×24×1.30µs +350µs = **9.71ms** wire time, 16.667ms at60Hz, ~6.957ms theoretical slack **not measured frame performance**. Test actual peak after concurrent Wi-Fi/TLS/MQTT/HA, audio capture/DSP, rendering, UI, old+new scenes and maintenance/OTA admission; no memory-double-counting or unsafe hot-path heap query. Keep both boards same feature/safety gates, reduce allocations or reject admission if budget fails. Native ESP-IDF ELF/map/config, actual CPU, RAM, RMT, latency, optical/electrical **NOT RUN**.
