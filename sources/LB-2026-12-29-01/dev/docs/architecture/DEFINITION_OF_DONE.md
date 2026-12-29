# Definition of Done ve yol haritası

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Separate design, implementation, release qualification. Applicable checklist (NA justified), no unearned PASS:

- [ ] Module responsibility/contract/ADR/impact documented.
- [ ] Architecture guard and private boundaries pass.
- [ ] Unit/contract tests pass.
- [ ] Active ESP-IDF esp32 build passes and both ESP32-D0WD-V3 board/revision profiles are independently qualified (ADR0080).
- [ ] Flash/RAM/stack/DMA/peak budget verified.
- [ ] RT behavior not regressed.
- [ ] Security/privacy/safety preserved.
- [ ] HA compatibility verified or preserved.
- [ ] API/preset/schema backward compatibility and rollback.
- [ ] Affected regressions/golden pass.
- [ ] Required physical tests and pins qualified.
- [ ] ADR/docs/change/risk updated.
- [ ] Commit/actual CI/release artifact evidence verified.

| Step | Deliverable |
|---|---|
| 00/G1 | constitution, groups, graph, dual target, ADR |
| 01/G1–G2a | contracts/schemas, guard, actual CI and negative tests |
| 02/G2a-b | host virtual, resources, safe HWDiag |
| 03/G2c | state, HAL, color/WS2812B/storage |
| 04/G2c | INMP441/DSP/10–15 representative effects |
| 05/G2c-d | native web, HA MQTT discovery/light/preset |
| 06/G2d | security/OTA/migration/recovery qualification |
| 07/G3 | integrated two physical boards A/E/HA gates and soak |
| 08/G4 | Signature, Composer, advanced HA, automation |
| 09/G5 | bounded Effect Studio and optional native HA |
| 10 | catalog/maintenance/regression/security |

Security day one, HA contracts early, phases may overlap; 100 candidate effects not release condition. Dependency locking, reproducible builds, SBOM, ADR, crash diagnostics, fault/fuzz, deprecation, capability discovery, data portability, backups, monotonic/wall time, localization TR/EN/accessibility, flash wear, technical debt, performance history, feature flag expiry and license audits. No time or percentage promises.

## Work package readiness and evidence
[Master plan](../planning/MASTER_WORK_PLAN.md) defines DoR and WP01–16; [progress](../planning/PROGRESS.md) separates work state and qualification. A task is READY only when its purpose, scope, applicable current decisions, minimum dependency deliverables, owner/contract, resource/safety impact, evidence and measurable acceptance are defined and required authorization exists. An implementation may be delivered with explicit physical gates NOT RUN; cannot be marked qualified DONE. [Evidence index](../validation/EVIDENCE_INDEX.md) records per-target evidence. Existing DoD unchanged.
