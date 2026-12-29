# LMA 2.0 — mimari ana indeks

User-approved architectural direction and HA P0; implementation and target/product tests NOT RUN. Supplements [V5 dual baseline](../research/DUAL_PLATFORM_BASELINE.md) and [effect vision](../research/LUMA_EFFECT_ENGINE_VISION.md); no single-board or Lite regression. [ADR 0001](../adr/0001-lma2-modular-architecture-ha-p0.md).

| Document | Scope |
|---|---|
| [ARCHITECTURE_CONSTITUTION.md](ARCHITECTURE_CONSTITUTION.md) | Luma Mimari Anayasası — LMA 2.0 |
| [MODULAR_ARCHITECTURE.md](MODULAR_ARCHITECTURE.md) | Modüler sistem mimarisi |
| [MODULE_CATALOG.md](MODULE_CATALOG.md) | Modül kataloğu |
| [DEPENDENCY_MATRIX.md](DEPENDENCY_MATRIX.md) | Bağımlılık matrisi |
| [MODULE_CONTRACTS.md](MODULE_CONTRACTS.md) | Modül sözleşmeleri ve veri sahipliği |
| [RUNTIME_MODEL.md](RUNTIME_MODEL.md) | Runtime, concurrency and state |
| [RESOURCE_MANAGEMENT.md](RESOURCE_MANAGEMENT.md) | Kaynak yönetimi ve RT bütçesi |
| [FAULT_ISOLATION.md](FAULT_ISOLATION.md) | Fault isolation, lifecycle and recovery |
| [HOME_ASSISTANT_INTEGRATION.md](HOME_ASSISTANT_INTEGRATION.md) | Home Assistant entegrasyon mimarisi |
| [MQTT_PROTOCOL.md](MQTT_PROTOCOL.md) | MQTT v1 protokolü |
| [SECURITY_MODEL.md](SECURITY_MODEL.md) | Güvenlik ve gizlilik |
| [VERSIONING_MIGRATION.md](VERSIONING_MIGRATION.md) | Sürümleme, migration ve OTA |
| [VIRTUAL_DEVICE.md](VIRTUAL_DEVICE.md) | Virtual Luma |
| [ARCHITECTURE_GUARD.md](ARCHITECTURE_GUARD.md) | Architecture Guard ve CI |
| [TEST_STRATEGY.md](TEST_STRATEGY.md) | Test ve değişiklik etkisi |
| [DEFINITION_OF_DONE.md](DEFINITION_OF_DONE.md) | Definition of Done ve yol haritası |
| [dependency-policy.json](dependency-policy.json) | Machine-readable graph |

DFS design check 15 nodes/32 edges DAG PASS, 3/3 cycle fixtures rejected. HA official Light/Discovery docs rechecked; other links existing research. No source guard, workflow, actual build/HA connection/device test performed. Existing 01–92 research and V5 model results preserved. [Feature decisions](../research/FEATURE_DECISIONS.md), [acceptance](../research/ACCEPTANCE_CRITERIA.md), [roadmap](../research/DEVELOPMENT_ROADMAP.md), [risk](../research/RISK_REGISTER.md).

## Cross-audit hardening
[Decision authority](DECISION_AUTHORITY.md) · [Operational contracts](OPERATIONAL_CONTRACTS.md) · [Audit report](DECISION_AUDIT_2026-12-13.md). These refine V5 and LMA without changing owner scope; A20 and A27 mandatory for final qualification.

[Static decision check results](DECISION_CHECK_RESULTS.md) · [Reproducible checker](../../tests/reference/decision_consistency.js) · [Operational reference model](../../tests/reference/operational_contract_models.js). Both are design-only tests, not production source guard.

## Owner-approved implementation language
[Technology stack and C++20 rules](TECHNOLOGY_STACK.md) · [ADR 0002](../adr/0002-cpp20-native-esp-idf.md). Fixed-point + ESP-DSP selected; actual backend and SDK versions remain qualification work. No firmware implementation in this update.

## SDK and optimization review
[ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) · [Toolchain qualification protocol](TOOLCHAIN_QUALIFICATION.md) · [Candidate manifest](toolchain-candidates.json). C++20 retained, v6.1.1/Picolibc/ESP-DSP 1.8.2 preferred, not release-qualified.

## Execution planning
[Master plan](../planning/MASTER_WORK_PLAN.md) · [Work packages](../planning/WORK_PACKAGES.md) · [Progress](../planning/PROGRESS.md) · [Evidence](../validation/EVIDENCE_INDEX.md). Planning-only checker `node tests/reference/work_plan_consistency.js`. [ADR 0006](../adr/0006-focused-development-execution.md) defines the current execution method and canonical-record map. Current implementation and qualification status is in the linked progress/evidence records; this index is not a test ledger.
