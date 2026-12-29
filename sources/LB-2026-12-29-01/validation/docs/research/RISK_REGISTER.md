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


EV-HOST-010 increment: R33 remains Critical/open; shared TxLease exercised by a host adapter with owned copied buffers, delayed/dropped/failing/stale completion and simulated explicit stop. Physical DMA/RMT stop acknowledgement, concurrency and actual buffer capability not proven. R09/R10/R32 and A02/A25/A28 remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-011 increment: R09/R10/R32/R33 remain open. Live intent binding and exact stamp/content matching exercised; OFF fence and terminal fault veto tested against deliberately weakened variants. Actual permission/resource revalidation, physical cutoff/quiescence, scheduling and cross-task publication not proven. A08/A25/A28 not closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-012 increment: storage corruption/interruption modeled in host with verified staged/committed record and old active slot preservation. Actual flash/OTA/migration/retention, marker corruption, power cut and physical recovery remain open; no risk or acceptance gate closed. R09/R10/R32/R33 remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-013 increment: R05/R06 remain open (R06 Critical); synthetic 24k hop timing, integer levels, mute/epoch/freshness and gap fail-closed tested. Actual local authorization, cross-task consumer veto/deletion, physical I2S stop, DSP calibration and target timing not proven. R09/R10/R32/R33 and A04/A05/A06 remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-014 increment: R07/R09/R10/R29/R32 remain open. Synthetic readiness, bounded FIFO, expiry, reconnect epoch, visible retained rejection and duplicate/OFF-fence interplay tested; actual broker, TLS trust/ACL, outbox, peak contention and physical execution not proven. No HA/A20/A25 gate closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-015 increment: R09/R10/R32/R33 remain open; host fixed aligned copied-value storage and explicit replacement rollback tested with stale handles, budget and sequence exhaustion and fail-nth checkpoints. Actual peak target budgets, DMA capabilities/quiescence, concurrency and issuer uniqueness not proven. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-016 increment: R09/R10/R32/R33 remain open. Applied revision and OFF fence comparison, immutable copied pixels, exact TX token and timeout/quarantine history tested. Actual live-key provenance, power/resource revalidation, cross-task synchronization, driver stop ACK, blackout and target timing remain unproven. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-017 increment: R01/R10/R32 remain open; exact synthetic profile/target/revision/flash mismatch and stale/invalid observation veto tested, GPIO never authorized on either unqualified profile. Actual board identity/order code, pin/lot/wiring, resource peaks and real target/physical evidence remain unproven. A01/A02/A25/A29/A30 not closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-018: bounded reference integer effect registry, compile-time uniqueness and 1D geometry rejection exercised. Actual parser, full schema/migration, algorithm binding, resource admission, target/UI/HA parity and optical/timing evidence remain unproven. Existing risk statuses and A03/A28/E01/E09 obligations unchanged. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-019 increment: integer color/mapping reference oracle and boundary checks passed; R02/R24 electrical power/estimation risks remain open. Actual optical calibration, final-code power limit, target budget and driver validation not proven. A03/A14/A25/A28 and relevant E gates remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-020: owned palette validation and typed candidate basic effect preparation, deterministic golden frame and failure-atomic output size tested. R14 import/palette compatibility, R02/R24 electrical safety/estimation and actual target resource/timing remain open. No physical or product acceptance gate closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-021 increment: R02/R03/R24 remain open. Final-code estimate bounds per port/total, idle infeasibility, widened arithmetic and actual-byte recheck verified in host; independent logical black-code helper not proof of physical darkness or cutoff. Real board coefficient provenance/margin, calibrated electrical behavior incl PWM peak/transient and thermals, physical fuse/cutoff, OFF/driver ownership and HIL remain mandatory. A14/A25/A28 not closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-022 increment: R03/R04/R09/R10/R32/R33 remain open. Absolute tick oracle and host-only correlated completion, superseded READY, OFF/blackout/timeout and power failure tested. Real model generation and owner provenance, reserved safety path, actual driver stop/quiescence, electrical cutoff, ISR/cache-off and mixed workload remain unproven. A02/A14/A25/A28 not closed. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-023 increment: R02/R03/R04/R09/R10/R24/R32/R33 remain open. Host model/scene/resource invalidation, copied duty and TX correlation, priority blackout, explicit rearm and timeout/quarantine tested. Trusted caller provenance and real reservation/authorization, native driver stop/ACK and cutoff, electrical model and target mixed-load performance unproven. A02/A14/A25/A28 not closed. See [evidence index](../validation/EVIDENCE_INDEX.md).


EV-HOST-024 increment: R04/R33 remain open (R33 Critical); portable GRB/MSB-first waveform, bounded refill/copy, exact token, early-completion veto and quarantine verified in host tests only. No actual LED lot, real clock, target non-DMA ISR timing/starvation, native TX/stop ACK, memory placement or cutoff. R02/R03/R09/R10/R24/R32 remain open; model/authorization/resource issuer and real cross-task ownership not solved. A02/A14/A25/A28/T04 remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).


EV-HOST-025 increment: R04/R33 remain open (R33 Critical). Host adapter tests exact upstream/wire/native token correlation, full handoff count, early/unverified TX, partial/error handoff, simulated starvation, resource/clock loss, stop-request failure and fresh simulated stop, OFF then separate blackout. No actual native driver, ISR/prefill/continuity, actual physical stop/cutoff or target mixed-load qualification. R02/R03/R09/R10/R24/R32 remain open; actual issuer, authorization and cross-task ownership not proven. A02/A14/A25/A28/T04 open. See evidence index.


EV-HOST-026: R04/R09/R10/R32/R33 remain open (R33 Critical). Host SPSC event order/wrap, stale token rejection, malformed event/overflow sticky loss and actual portable adapter quarantine/verified-stop separation tested. Host ASan/UBSan and GCC ThreadSanitizer run, not target ISR/task proof. Single serialized producer, callback lifetime, measured queue capacity/refill deadline, independent loss observation, resource/authorization issuer and physical cutoff/ACK remain mandatory. A02/A14/A25/A28/T04 open. See evidence index.


EV-HOST-027: R04/R09/R10/R32/R33 remain open (R33 Critical). Reusable host owner bounded service, sticky loss even idle, deadline, correlated dual quarantine, generation veto before native start with attempted-token absence path, and one-way callback detach gate exercised with synthetic observations. Real atomic native resource acquisition, callback lifetime/producer serialization, hardware stop/absence, independent cutoff, ISR/cache-off, target latency and model/authorization issuer remain unproven. A02/A14/A25/A28/T04 open.


EV-HOST-028: R04/R09/R10/R32/R33 remain open (R33 Critical). Host actual logical exclusive lease, monotonic binding epoch, same-owner check/use, retained revoke, callback overlap/drain and exact transaction stop/absence with physical-release proof boundary tested, including real host threads and GCC TSan. No native callback unregister proof, physical allocator, independent cutoff execution, target atomic codegen, native check/use interlock or measured bounded service latency. Generic trusted proof/credit inputs still require actual issuer/profile and backend qualification. A02/A14/A25/A28/T04 remain open.


EV-HOST-029: R04/R09/R10/R32/R33 remain open (R33 Critical). Bounded runtime service and one-way maintenance entry verified with real portable owner/port/issuer and synthetic Safety/backend observations. Deadline equality, loss/revoke, clock regression, protection notification, under-budget rejection, missing cutoff/audio/global quiescence, release/retire ordering tested. Real held global admission barrier, actual I2S/DMA/native stop/detach, independent physical cutoff, authorization, epoch identity across reset, worker IO lifetime, target scheduling/codegen/measurement remain mandatory. A02/A04/A10/A14/A25/A28/T04 open; no gate closure.


EV-HOST-030: R04/R09/R10/R32/R33 remain open (R33 Critical). Actual same-issuer seal, retained audio/unbound claims and exact composition identity, scoped worker before/after proofs, deadline/protection and retirement veto tested using synthetic Native/Backend observations. One owner only; external resources/producer lifetime, actual I2S DMA stop/delete, physical cutoff, native held barrier, trusted consent/authorization, worker WCET and real target timing/codegen still required. A02/A04/A10/A14/A25/A28/T04 open; no gate promotion.


EV-HOST-031: R05/R06 remain open (R06 Critical), R09/R10/R32/R33 open. Actual portable copied ring, candidate signed24/Q15 decode, strict sample sequence/timestamp, stale/overflow/mute veto and exact native stop/release boundary integrated with real interlock and issuer; host ASan/UBSan and GCC TSan. Physical I2S slot/clock/gap, native all-producer stop/delete, physical mic privacy, target atomics/cache-off, scheduler timing, cross-task feature publication/consumption, consent issuer, secure discard of every copy and calibrated DSP still mandatory. A04/A05/A06/A25/A28/T04/T06 remain open.


EV-HOST-032: R05/R06 remain open (R06 Critical), R09/R10/R32/R33 open. Portable contiguous overlap/mean DC/Hann half-scale and clipping count verified against host Float64 oracle; value-only mailbox with bounded contention, mute/freshness veto, reader clear and existing interlock path tested. No qualified ESP-DSP FFT/band/gain/calibration, target atomic codegen/timing, physical privacy or native stop/delete, actual trusted consumer revalidation/all-reader lifetime fence or same-composition restart. A04/A05/A06/A25/A28/T04/T06 open.


EV-HOST-033: R05/R06 (R06 Critical), R09/R10/R32/R33 remain open. Actual portable reference FFT scaling/sign/order, saturation, fractional bands and normalized energy tested against independent Float64 DFT and integrated opt-in capture/lease/mute/release. Actual ESP-DSP library path, symmetric versus periodic Hann and mean versus 15 Hz DC filter, target timing/stack/codegen, native I2S/physical privacy, trusted consumer/reader lifetime and authorized restart remain unqualified. No calibrated gain/bands/beat claim or gate closure; A04/A05/A06/A25/A28/T04/T06 open.


EV-HOST-034: R05/R06 (R06 Critical), R09/R10/R32/R33 remain open. Reconciled actual consumer/dispatch tests including exact lease/scene, consent/stale/mute/protection, reader detach, fresh separate composition. Reproduced cadence-dependent truncation and corrected fractional carry; rejects changed selected amplitude under same accepted stamp. 65,792 attenuation cases, no amplification, final power verification retained. Native check-to-use interlock, physical capture stop/delete and reader/producer fencing, trusted consent/authorization, actual target DSP/RTOS and same-runtime restart remain unqualified. A04/A05/A06/A25/A28/T04/T06 open.


EV-HOST-035: R05/R06 (R06 Critical), R09/R10/R32/R33 open. Same-runtime opt-in capture lifecycle with exact fresh grant and held old proof, stable address reuse after logical purge and native proof, actual two-thread borrowed context test and stale owner consumer veto, resident/dynamic credit split, ambiguous attach failure and protection/expiry during start. Native all-callback/reader lifetime, physical privacy and independent cutoff, trusted consent issuer, RTOS deadlines, actual ESP-DSP/target qualification remain unproven. A04/A05/A06/A25/A28/T04/T06 open.

EV-HOST-036: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Exact grant/lease/event/generation, remote enable denial, renderer-independent owner mute, bounded FIFO, permission recheck, OFF fence and credit retention tested using real portable owner/interlock/issuer with synthetic identity, native proof and light commit. Actual auth/transport, cross-task revocation and all-reader fence, native I2S stop/delete, actual scheduler integration, target memory and peak resource admission remain unproven. No risk or acceptance gate closed. See evidence index.

EV-HOST-037: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Actual bounded scoped native admission and logical intent ledger transaction tested with stale/changed request ID, cross-session/principal scope, auth recheck, expiry, saturation and OFF fence; shared old/new credits and failed-publish rollback verified. Synthetic auth/mute, no actual runtime capture/consumer authority binding, network adapters, actual scene/resource allocator or physical proof. Safety-cache saturation has bounded availability tradeoff and no dedup promise for unrecorded safety operations. No risk or gate closed. See evidence index.

EV-HOST-038: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Stable capture mandatory exact capability and live permission before/after native attach, sticky observed revoke, renderer-independent service and exact consumer tested in actual portable scheduler/port/ingress/owner with synthetic native identity/stop/delete/reader proof. Old one-shot boolean path not migrated. Native adapters, real frame-boundary transaction, target resource/timing and physical proof remain unqualified. No risk/acceptance closed.

EV-HOST-039: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Portable legacy one-shot boolean-start and authority-free interlock removed, native port start private; real host lifecycle and consumer regressions broadened. Synthetic identity and stop/delete/reader proof, no actual network/native adapters or frame-boundary resource transaction, no target qualification. Initial parallel ingress mutant runs timed out; isolated reruns passed; other historical mutants not all rerun. No risk or gate closed.

EV-HOST-040: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Actual portable integrated RuntimeControl, bounded scoped gateway, exact capability, logical ledger/scene/TX-free commit, rollback and independent OFF/mute tested. Physical stop/reader proof and local/remote authentication synthetic; real production root, native adapters, allocator and measured unified peak/cadence/ISR qualification pending. 119 distinct exact-exit mutations per compiler, interrupted consumer attempts recorded and completed by exact exit slices; no timeout/compile failure counted. No risk/gate closed.

EV-HOST-041: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Aggregate ledger admission, tagged exclusive credits, exact shared ledger identity, duplicate issuer rejection, common maintenance seal and proof-gated cleanup tested. Held capture budget can reject scene replacement without discarding the old eligible scene. Actual native authentication/physical proof, production root/destruction, allocator, measured target peak and cadence remain unqualified. No risk or acceptance gate closed.

EV-HOST-042: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Portable root now owns runtime graph, restricts endpoint capabilities, holds parent envelope through real destruction/deallocation, rejects stale callbacks and duplicate domain roots, quarantines incomplete/ambiguous retirement. Synthetic native identity/proofs and actual host allocator tests do not close product risk. Native root instantiation, held native proof, effect/audio integration, measured target peak/cadence and both-target qualification remain pending.

EV-HOST-043: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Actual root-owned consumer, committed-scene Solid and direct generated slot with final power/deadline/TX checks tested; independent 300-pixel Gradient golden and synthetic day timeline are host correctness, not optical/CPU/24h soak evidence. Native identity, physical cutoff/reader proof, real task timing, target resource peak and actual ESP-DSP remain pending. No risk/gate closed.

EV-HOST-044: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Full typed effect payload replay and revision, same-stamp mismatch, old/new scene peak transaction, post-prepare auth and staged/old prepared lifetime tested. Three-pixel actual portable wire fixture confirms Solid/Gradient and rejection preservation, not native optical or resource proof. Wire/preset migration, animated/noise candidates, actual target resource/latency and native identity/driver proofs remain pending.

EV-HOST-045: R06/R07/R08/R09/R10/R29/R32/R33 remain open. Deterministic bounded time/seed/parameter, scene origin, delayed/skipped-frame golden and exact negative tests added. Actual comfort/flashing risk and physical output, target CPU/stack/heap/latency, persisted migration and native identity/driver proofs unqualified; host candidate period limits are not comfort certification. No risk or gate closed.

EV-HOST-046: R06/R07/R08/R09/R10/R14/R29/R32/R33 remain open. Actual typed segment/palette capacity and overlap checks, canonical payload equality, owned prepared palette, explicit gap black, old-scene rollback and replay veto exercised; fixed by-value payload increased host Graph by776 B. Native parser/preset migration, independent segment effects, compact lifetime-safe payload ownership, measured target peak/timing, native identity and driver proof still required. No risk/gate closed.

EV-HOST-047: R06/R07/R08/R09/R10/R14/R29/R32/R33 remain open. Actual compact owned storage reduces resident host Graph352 B without shared handle/ABA/refcount or reduced capacities. Exact round-trip and cache/queue/expiry/OFF replay fault evidence, partial sanitizer/TSan/guard verified. Target stack/cycles/heap/flash, actual parser/identity/native proof and independent segment transaction/migration pending; no risk/gate closed.

EV-HOST-048: R06/R07/R08/R09/R10/R14/R25/R29/R32/R33 remain open. Real independent second style, complete replay and atomic prepared scene, resource/authorization rollback and phase/black gap checks exercised. Host Graph+616 B, GCC individual commit frame+464 B and render frame+48 B, mixed effect target peak and real timing risk remain; no target cycles or physical proof. Persisted/wire migration, native parser/identity and driver proof still required. No risk/gate closed.

EV-HOST-049: R14/R09 mitigation extended by strict bounded data-only scene codec, full typed replay and authorized preset apply, and host staged import rollback on all byte-write cuts. R23 remains critical/open: ordinary VirtualStorage same-envelope-schema recovery is not rollback-protected native flash/OTA selection evidence. No risk or gate closed; actual native parser/identity, physical durability, recovery/import UI and target resource qualification remain required. See [ADR 0007](../adr/0007-scene-preset-codec-candidate.md) and EV-HOST-049.

EV-HOST-056: R11/R23 mitigation extended by lineage-bound same-schema selector candidate with independent data/selector, retained generation veto and forward undo; host cut tests only. Independent durable floor/lineage, authenticated exclusive writer, actual image/schema retention and native rollback/flash proof remain open; neither risk nor A09/A10 closed. [ADR 0014](../adr/0014-preset-history-selector.md).

EV-HOST-057: R11/R23 mitigation extended by real portable PresetStore history port and independently journaled floor protocol with host cut/ACK/reset/rollback tests; both media rollback, native isolation/provenance, maintenance, actual image/schema retention and physical qualification remain open. No risk or A09/A10 closure. [ADR 0015](../adr/0015-preset-history-port-floor-journal.md).

EV-HOST-059: R11/R12/R23/R36 mitigation extended by portable image/schema-bound handoff, separate app-valid/selector/floor exact readback, old-reader retention and host reset/cut/ACK tests. Real signature/target eligibility, native boot/flash/maintenance, true cross-schema migration and post-handoff owner/retention lifecycle remain open; neither risks nor A09/A10 closed. [ADR 0017](../adr/0017-portable-image-schema-ota-handoff.md).

EV-HOST-063: R12 mitigation extended with portable signed-manifest prewrite admission, protected-slot veto, exact chunk/final image checks and boot selection readback. Synthetic host faults only; native cryptography, boot metadata/flash durability, rollback eligibility/retention, full-size and actual dual-target tests remain open. R12/A10 not closed. [ADR 0021](../adr/0021-bounded-inactive-slot-installer.md).

EV-HOST-065: R12/R36 mitigation extended with portable durable original intent before image erase and exact original-ticket/manifest binding across boot reconciliation and signed handoff. Single record and synthetic trusted first-use flag only; native rollback/provenance, retirement and multi-release/physical proof remain open. No risk or A10 closure. [ADR 0023](../adr/0023-durable-original-install-intent.md).
