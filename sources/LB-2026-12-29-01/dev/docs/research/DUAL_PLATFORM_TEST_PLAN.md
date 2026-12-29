# LUMA — Current two-physical-ESP32 HWDiag/acceptance plan

**2026-12-17 owner-approved ADR 0080 correction:** DEV-01 is ESP32-D0WD-V3 rev3.1 (COM7, JEDEC 85 20 16); DEV-02 is ESP32-D0WD-V3 rev3.0 (COM9, JEDEC D8 40 16). Both 4 MiB, 40MHz, IDF target `esp32`; COM ports are not stable identities. Earlier C3 summary was wrong. Owner esptool 5.7.0 read-only output is U evidence only; actual PCB/GPIO/power/eFuse/security/backup/SDK builds are **NOT VERIFIED**. [ADR](../adr/0080-corrected-two-esp32-reference-boards.md).

Historical ESP32+C3 / ECO7 min101 plan is retained [verbatim in archive](archive/DUAL_PLATFORM_TEST_PLAN_ESP32_C3_V5_2026-12-16.md); it does **not** qualify DEV-02.

1. For each actual board, re-enumerate COM ports and safely read chip/rev/JEDEC/flash; check PCB/module/straps and eFuse security state. Owner esptool transcripts identify chip but are not an independent lab result. Preserve device IDs privately; no MAC/secrets in repo.
2. Qualify GPIO and boot strap routing, actual WS2812B/INMP441 wiring, 3.3V mic, supply, independent overcurrent/thermal protection, level shifting and LED lot before any output energization. Both pin profiles remain unqualified; DEV-01 past candidates are not a grant.
3. Before *separately authorized* write, maintain two independent 4,194,304-byte local backups per board with matching SHA256/identity manifest and recovery procedure. Backup/restore has NOT RUN. Reject wrong device, profile, unknown pin or unexpected flash/revision.
4. Actual target `esp32` compile/link (candidate min revision3.0) and generated header/min-max/ELF/partition/signature verification separately against both v3.0 and v3.1, with JEDEC/profile mismatch negatives. No C3 boot 0x0/ECO7 requirement.
5. HW-01 identity/revision, HW-02 pin/strap, HW-03 local backup/recovery, HW-04 RMT64/128/256 and pulse/ISR jitter, HW-05 I2S STD RX 24k/N512/H256/DSP, HW-06 heap/stack/DMA, HW-07 TLS/HA/offline, HW-08 signed OTA cut/rollback and data generations, HW-09 optical/power/protective OFF/mute, HW-10 shared catalog/UI/effect and P0 parity — each on both physical devices. **All NOT RUN**.
6. A20 HA P0, A25 resource floor, A27 matched WLED (same hardware/strip/power/network/settings), A28 both boards, A29 recovery and A30 silicon/manifest are compulsory. 300/60 nominal misses<0.1%, p99 DSP≤3ms, audio-light p95≤100ms, 24h soak. No comparison superiority or release without measured evidence.

[Acceptance](ACCEPTANCE_CRITERIA.md) · [Hardware inventory](REFERENCE_HARDWARE.json) · [Budget](DUAL_RESOURCE_BUDGET.md).
