# ADR 0006 — Focused development execution

Date: 2026-12-14. Status: owner-approved execution method. Input HEAD: `0365e9b37afde0be26e4751c1a058d95b111bcec`. No product scope, resource threshold, feature phase, gate or permission change.

## Context and decision
Owner explicitly retained continuous core-engine improvement, early memory optimization and host-test emphasis, while approving integrated work packages, risk-based regression, lean documentation and parallel independent modules. Existing WP IDs, dependencies, DoD and evidence authority remain binding.

### Retained
- Continuously improve the portable core, ownership, bounded runtime, DSP and effect engine. Do not prioritize a superficial demo over correctness, robustness or resource headroom.
- Optimize memory early: layout, copies, buffer ownership and peak coexistence. Use static budgets, host sizes and actual target measurements when available; distinguish evidence levels. Preserve safety, semantics and approved capacities. Existing optimization flag policy remains.
- Prioritize executable host tests against shared production C++ code, Virtual Luma, golden/oracle, sanitizers, fault injection, concurrency and negatives as applicable. Host evidence does not qualify actual hardware; both target builds, CI, physical and release gates remain mandatory where applicable. Pursue toolchain access independently without blocking ready host work.

### Changed
1. **Coherent increments:** group related ready WP tasks with explicit integration outcome, scope, owner, dependencies, budget, failure paths and acceptance tests. Complete meaningful subsystem or vertical increments; small local checkpoints are allowed. Keep changes reviewable, split unrelated work and do not wait for an entire WP when independent delivery is possible.
2. **Risk-based regression:** identify direct/transitive callers, shared types, lifetime, resources/RT, safety/privacy/security, wire/persistence and target impact before changes. Always run applicable direct and affected transitive tests, guard/contract checks and regressions; repeat after fixes. Unrelated low-risk suites may be deferred with names, reasons and next checkpoint in evidence. Shared ownership/control, OFF/mute/epoch, allocation/lease, ABI/schema, DSP scaling, scheduling, TLS/OTA or uncertain impact require broad affected suites and relevant negative/fault/sanitizer/concurrency tests; full available host regression if impact cannot be bounded. At integration/release checkpoints execute all applicable regressions including deferred ones. No required test waived; missing evidence is NOT RUN and blocks applicable qualification.
3. **Lean records:** update authoritative progress/evidence per coherent delivery, blockers/risks/decisions/contracts only if affected. Link rather than duplicate; retain mandatory traceability, provenance, exact commands, input, measurements, artifacts and NOT RUN reasons. Batch related documentation with implementation. Never delete history.
4. **Independent parallel work:** existing DAG/interlocks apply. Assign disjoint ownership, explicit interfaces, branch/worktree scopes; coordinate shared contracts at known HEAD. Independent host modules may proceed alongside SDK/hardware readiness. Verify HEAD, preserve concurrent changes, reconcile and rerun integration checks; no force-push. This is a scheduling policy, not a claim of background agents or additional workers.

## Canonical record map (owner clarification 2026-12-14)

| Information | Authoritative record | Update trigger |
|---|---|---|
| Work scope, task IDs and dependencies | [work-packages.json](../planning/work-packages.json) | Approved plan structure changes |
| Delivery/task status and next ready action | [PROGRESS.md](../planning/PROGRESS.md) | Coherent delivery or actual status change; link evidence ID |
| Tests, measured host/target sizes, timing, evidence and deferred checks | [EVIDENCE_INDEX.md](../validation/EVIDENCE_INDEX.md) and its linked raw artifacts | New execution, changed result or explicit deferral |
| Open execution impediments | [BLOCKERS.md](../planning/BLOCKERS.md) | New, changed or resolved blocker; link evidence, do not copy logs |
| Product risks | [RISK_REGISTER.md](../research/RISK_REGISTER.md) | Actual change to risk, mitigation or status |
| Product scope and required gates | [FEATURE_DECISIONS.md](../research/FEATURE_DECISIONS.md), [ACCEPTANCE_CRITERIA.md](../research/ACCEPTANCE_CRITERIA.md) and applicable specialist contracts | Approved change only |
| Resource requirements and admission | [DUAL_RESOURCE_BUDGET.md](../research/DUAL_RESOURCE_BUDGET.md), [RESOURCE_MANAGEMENT.md](../architecture/RESOURCE_MANAGEMENT.md) | Changed budget, model or contract; ordinary measured deltas belong in evidence |
| Architecture and durable design decisions | [DECISION_AUTHORITY.md](../architecture/DECISION_AUTHORITY.md), relevant contract and ADR | Changed decision, interface, invariant or applicable risk |
| Roadmap / execution order | [MASTER_WORK_PLAN.md](../planning/MASTER_WORK_PLAN.md) | Approved change to sequencing or execution policy |
| Numbered research 01–92 | [research index](../research/INDEX.md) | Historical archive preserved, not rewritten for implementation increments |

For example, a host-only RAM reduction requires a delivery status/evidence link and measured evidence; it does not by itself change a target budget, architecture, risk register or research report. Mandatory historical records and applicability/traceability remain intact. Existing duplicate historical entries are not deleted. A canonical measurement may be referenced by a brief status summary without copying the complete test log. This map clarifies the existing lean-record decision; it introduces no new scope or gate.

## Alternatives, effects and rollback
Rejected: demo-first development, deferring memory optimization, reducing host-test emphasis, waiving gates, and blanket full regression for every trivial edit. Expected benefit: less duplicated setup, documentation and unrelated test work. Risk: missed transitive impact; mitigate by conservative escalation, explicit deferral records and integration checkpoints. Track delivered increments, repeated setup effort, outstanding evidence and missed regressions; no promised speed multiplier. If selection proves unreliable, return to broader regressions and smaller coordinated increments without weakening retained principles.

No dependency, feature, budget, contract, safety, physical permission, release-gate or task-status change.
