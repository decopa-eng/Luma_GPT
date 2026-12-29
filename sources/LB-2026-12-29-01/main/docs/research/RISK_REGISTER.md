# Luma — risk ve doğrulama kaydı

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

> **Active V5 scope:** [Dual-platform baseline](DUAL_PLATFORM_BASELINE.md), [92-topic audit](DUAL_RESEARCH_AUDIT.md), [parity](PLATFORM_PARITY.md). DEV-01 esp32 and DEV-02 esp32c3 equally required; same product, 4MiB, no PSRAM requirement, 1D WS2812B, INMP441. Every actual product/target test NOT RUN. No hardware tier.

Tarih: 2026-12-12. Araştırma girdisi: Luma main `e3919c19410512bd36c46628a38f047f77ffa17a`. Durum: kaynak temelli tasarım/karar önerisi; üretim onayı veya uygulanmış firmware değildir.
Severity qualitative impact, not CVSS or measured probability. All OPEN until corresponding test/decision evidence. Owner = responsible future engineering discipline, not currently appointed person. User's restriction against bench tests/external experts applies to research scope; unresolved release risk is not waived.

| ID | Risk | Impact | Proposed mitigation | Gate |
|---|---|---|---|---|
| R01 | Both board/pin/lot or module provenance mismatch | Critical | Unqualified output disabled; manifest, board trace, waveform | A01,A02 |
| R02 | Overcurrent/thermal/ground bounce | Critical | Independent DC fusing/cutoff, validated PSU/wire, no software-only protection | A14 |
| R03 | LED holds frame after reset | High | Distinguish OE/data/power cutoff; independent fault veto | A14 |
| R04 | Both non-DMA RMT refill/ISR starvation | High | Classic 64-word / C3 48-word blocks; IRQ/IRAM and I2S/Wi-Fi stress, finite admission | A02,A25 |
| R05 | I2S gap/clock alignment/noise | High | Validate 64 clocks, contiguous sample, gap invalidation; safe ambient | A04,A05 |
| R06 | PCM leakage/backfeed or false mute | Critical | No PCM logs/network, generation veto, acknowledged stop and physical option | A06 |
| R07 | TLS trust/provisioning unresolved | Critical | Verify proof of possession and trusted channel; block admin if not | A07 |
| R08 | Unauthorized state/reset, CSRF | High | Per-session role and deny, origin, POST, expiry/rate | A07 |
| R09 | State race/stale revision | High | Single writer, immutable lease, epoch and resync | A08 |
| R10 | Queue starvation, heap fragmentation | High | Bounded queues/pools, capability-aware reserve, deadline and drop policy | A25 |
| R11 | Config torn write or schema rollback | High | Generation, commit marker, readback and compatible old state | A09 |
| R12 | OTA invalid image/eFuse recovery lock | Critical | Signatures, eligible slot, health, separate irreversible approval | A10 |
| R13 | DDP/legacy unauth stream | High | Off by default, scoped lease/isolated network, always clamp | A17,A19 |
| R14 | Import dynamic commands/palette mismatch | High | Data-only dry run, explicit mapping/review and undo | A18 |
| R15 | False beat/BPM, aggressive flash | High | P2 experimental; governor, no strobe default | A21,A23 |
| R16 | INMP441 lifecycle NRND/obsolete/authentic lot | High | User part stays; manufacturer/lifecycle verification; no silent substitute | A04 |
| R17 | Supply-chain/CVE/license uncertainty | High | Pin SDK & dependencies, SBOM, advisory/license audit, no unverified adoption | A26 |
| R18 | Unvalidated UX/competitor superiority | Medium | No claims, documented A/B test plan | A12,A27 |
| R19 | Network loss/time invalid | Medium | Offline core, reconnect backoff, timer skip, stale state | A11,A16 |
| R20 | Feature creep/maintenance | Medium | Decision table, P0 bounded, defer unmeasured graph/protocols | A22,A26 |
| R21 | Audio sync replay/clock drift | High | P2; standard secure transport, authenticated epoch, no PCM | A24 |
| R22 | Preview/client flood | High | One shared subscriber initially, 32 RGB samples×5Hz, latest-only, drop preview first; second connection stress only | A15,A25 |
| R23 | Incompatible rollback data/no eligible slot | Critical | Keep compatible generation and recovery-required, no downgrade bypass | A09,A10 |
| R24 | Power estimation mistaken for measurement | High | Label estimate vs sensor, actual independent protection | A14 |
| R25 | C3 single-core/soft-float contention | High | No core1, fixed-point candidate, bounded work and idle/IRQ budget, matched p99 tests | A05,A25,A28 |
| R26 | C3 v1.1 ROM/revision mismatch or wrong target artifact | Critical | Explicit min101 candidate, ROM ECO7 linker evidence, separate artifacts and negative guards | A10,A26,A30 |
| R27 | Cross-target feature divergence | High | Shared catalogue/schema/UI hash, release gate both, no Lite/product tiers | A28 |
| R28 | Backup identity mixup or unverified DEV-02 backup | Critical | Device-bound local manifests, two 4MiB reads, hash/identity checks and separate flash approval | A29,A30 |

Owner: R01–04/R16/R24 hardware+firmware, R05–06/R15/R21 audio/security/render, R07–09/R12/R13/R17/R23 security/state/release, R10/R11/R19/R22 firmware/network, R14/R18/R20 product/UI. DEV-01 identity known from transcript, DEV-02 identity from owner summary; C3 exact order code/PCB/pins/backup, wiring/lot/PSU, target builds, trust setup, dependency lock and physical measurement missing; document evidence alone cannot close. Record evidence URL/hash, selected profile, test environment, result, reviewer, residual risk and decision for each closure. No critical safety/security/privacy risk accepted by default. If external validation never available, supported product claims remain unverified and energization/release gates remain closed.

Dual-platform delta: R12/R23 also cover 4MiB signed image size and absence of factory slot, wired eligible recovery. R04/R10 also cover cache-off flash maintenance barrier, no PSRAM dependence. R01/R15/R20 include explicit rejection of matrix/2D/3D and no extra hardware assumption. No risk closed by this design update.

R25–R28 responsible disciplines: firmware/DSP/CI/release, product parity, and hardware/diagnostics. All 28 risks OPEN; mitigation design is not closure. No target-specific SKU. Source uncertainty on C3 AZ order code remains R01/R26; actual unknown pins block energization, not desk design.

## LMA risk delta — all OPEN
| ID | Risk | Impact | Proposed mitigation | Gate |
|---|---|---|---|---|
| R29 | HA/TLS peak exhaustion C3 | High | Bounded outbox, actual peak budget | A20,A25,HA21 |
| R30 | Retained/duplicate commands energize output | Critical | Clean sessions, idempotence, safety veto | A20,HA13–16 |
| R31 | Ghost/duplicate entities and identity | High | Stable UUID, cleanup/migration | A20,HA02,HA18,HA19,HA22,HA24 |
| R32 | Architecture drift | High | Guard/source+CI negative fixtures | A26 |
| R33 | False fault isolation or early DMA free | Critical | Quiescence/ownership/fault injection | A02,A25 |
No risk closed. Owner disciplines network/security, architecture/firmware.

## Cross-audit risk additions (all OPEN)
| ID | Risk | Impact | Proposed mitigation | Gate |
|---|---|---|---|---|
| R34 | Independent implementation license/provenance unresolved | High | Document rights/SPDX and source attribution, resolved SBOM; no distribution before qualification | A26 |
| R35 | HA availability or replay ambiguity after reconnect/broker restart | High | Session fence, no stale ON, scoped ACL, conservative recovery | A20,HA28,HA31,HA34 |
| R36 | Firmware validity committed but data selector not yet committed | Critical | Slot/schema-aware dual-generation recovery, idempotent migration and fault cuts | A09,A10 |
| R37 | Divergent duplicate sources of truth / agent changes stale branch | High | Active authority map, machine checks, pinned input and non-force update | A26 |
| R38 | Physical test environment unavailable | Critical | Keep qualification NOT RUN, no energization/release claim | A01,A02,A04,A14,A25,A27,A29 |
No risk is closed by this design audit. Severity qualitative, not a measured probability. R34–R38 owners: release/security, network/security, storage/OTA, architecture, hardware/quality.

## ADR 0003 risk refinement (existing IDs; all remain OPEN)
SDK6 migration and experimental dialect risk mapped to R37/A26/A30; keep C++20, one SDK and pinned source/toolchain, no promotion without both targets. Picolibc ABI/allocator and new TLS/PSA plus managed MQTT peaks map to R25/R29/R34/A05/A20/A25/A26 as applicable; validate compatibility, dependencies and memory, no assumed savings. Cache-off/driver and C3 ROM changes map to A02/A30 and existing hardware/ownership risks. No new top-level risk IDs, no risk closed. See [qualification](../architecture/TOOLCHAIN_QUALIFICATION.md).

[Planning blocker register](../planning/BLOCKERS.md) complements this risk register, not a substitute. [Traceability](../planning/TRACEABILITY_MATRIX.md) assigns each R01–38 a lead WP discipline; all risks remain OPEN until corresponding evidence. No risk closed by planning.
