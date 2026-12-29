# Karar otoritesi ve izlenebilirlik — V5 + LMA 2.0

2026-12-13 · Design governance · Development/build authorization granted separately; see B01. [Audit](DECISION_AUDIT_2026-12-13.md).

> **2026-12-17 ADR0080 active scope:** DEV-01 ESP32-D0WD-V3 rev3.1 and DEV-02 ESP32-D0WD-V3 rev3.0 are two physical boards, both target `esp32` (not C3). Owner esptool chip/flash readout only; no per-board GPIO/power/eFuse/backup or native build verified. Previous C3-specific toolchain notes are historical portability evidence. [ADR0080](../adr/0080-corrected-two-esp32-reference-boards.md).

## Source precedence
1. Owner explicit current product scope, recorded constitution and approved ADR; changes affecting scope require owner approval.
2. [Constitution](ARCHITECTURE_CONSTITUTION.md), [V5 dual baseline](../research/DUAL_PLATFORM_BASELINE.md), [LMA](MODULAR_ARCHITECTURE.md), [operational contracts](OPERATIONAL_CONTRACTS.md), [technology stack](TECHNOLOGY_STACK.md) and [ADR 0002](../adr/0002-cpp20-native-esp-idf.md). LMA clarifies V5 HA priority; cross-audit clarifies semantics without relaxing safety. Any unresolved conflict is open, not silently resolved by newest timestamp.
3. Numerical candidates: [dual budget](../research/DUAL_RESOURCE_BUDGET.md), [hardware JSON](../research/REFERENCE_HARDWARE.json), [partition CSV](../research/DUAL_PARTITIONS_CANDIDATE.csv). Values are not measured; per-target build/HIL required. Reference 300/60 nominal, <0.1% missed; ≥55 only degraded. Classic V4 is historical.
4. Feature phases: [F01–51](../research/FEATURE_DECISIONS.md), [parity](../research/PLATFORM_PARITY.md), [roadmap](../research/DEVELOPMENT_ROADMAP.md); gates [A01–30](../research/ACCEPTANCE_CRITERIA.md), [E01–11](../research/LUMA_EFFECT_ENGINE_VISION.md), [HA](TEST_STRATEGY.md). All applicable P0 gates both; P1/P2 deferred until shipped. A20 P0, A27 mandatory final owner qualification. Geometry rejection P0 A03, graph P2 A22. Basic noise P0 F03; advanced noise/particles P1 F26. 100 effects candidate, not quota.
5. [92-topic adaptation](../research/DUAL_RESEARCH_AUDIT.md) and [historical research](../research/INDEX.md) preserve evidence, not contradictory live instructions.

## Change control and gaps
Decision ID/owner/date/evidence/status, replaced alternatives and impacted requirements/tests/risks, rollback path, compatibility and measured resource consequences. One canonical definition per item; links rather than repeated normative copies. Machine-readable dependency policy is design only. Keep exact parent/ref on audits, avoid force updates. Documentation validation, implementation validation and product qualification separately recorded.

Open design work before G1/G2: exact SDK/toolchain/component/license lock, independent project license selection by rights holder, contribution/provenance policy, signing/key custody and update channel, authenticated local trust/bootstrap (no plaintext production fallback), HA/broker support versions and actual resource admission, per-board pin/backup/lot, test environments. No invented license choice, actual test or physical result. Define support lifetime, deprecation window and vulnerability response before public release; no invented dates.

ADR 0002 (owner decision 2026-12-13) makes C++20 + Native ESP-IDF the active implementation-language choice, replacing earlier open C/C++/Rust/Arduino alternatives. Exact SDK, ESP-DSP version, toolchain and real resource/compatibility qualification remain open. This does not change F/A/E/HA counts, target scope or release gates.

[ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) establishes the preferred SDK/libc/DSP qualification candidates and [promotion protocol](TOOLCHAIN_QUALIFICATION.md); C++20 ADR 0002 remains binding. v5.5.6 pinned evidence remains historical/reference; no release lock or target PASS yet.

## Work planning authority
[Master Work Plan](../planning/MASTER_WORK_PLAN.md) and [work-packages.json](../planning/work-packages.json) are the owner-authorized execution breakdown of G0–G5, subordinate to this authority and approved ADRs. [Progress](../planning/PROGRESS.md) is task status, [traceability](../planning/TRACEABILITY_MATRIX.md) assigns main owners, [blockers](../planning/BLOCKERS.md) and [evidence](../validation/EVIDENCE_INDEX.md) record readiness and verification. No new product scope or changed gates. Plan approval alone was not production/build/flash/release authorization; separate owner development/build authorization is now recorded in B01. G1 early SDK candidate readiness vs G3 actual promotion distinct.

[ADR 0006](../adr/0006-focused-development-execution.md) (owner decision 2026-12-14) governs execution method only; existing constitution, DoD, scope, budgets, gates and permission boundaries take precedence and are unchanged.
