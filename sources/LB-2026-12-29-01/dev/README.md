# Luma

Local-first independent WS2812B 1D lighting — one product, one source tree, same UX and shared features for two equal reference devices.

| Target | Reference |
|---|---|
| esp32 | LUMA-DEV-01 HW-394, ESP32-D0WD-V3 rev3.1, 4MiB |
| esp32 | LUMA-DEV-02 ESP32-D0WD-V3 rev3.0, 4MiB; board/pins unqualified |

INMP441 local audio on both; no required PSRAM, FPU, dual-core CPU, S3, replacement MCU, matrix/2D/3D or hardware tiers. Both boards use the same ESP-IDF target; a common rev3.0+ image is a candidate, not qualified until independently checked on both boards per [ADR 0080](docs/adr/0080-corrected-two-esp32-reference-boards.md). WLED runs on both per owner; matched comparative tests required. No production firmware or target qualification yet.

[Active V5 blueprint](docs/research/DUAL_PLATFORM_BASELINE.md) · [Research index 01–92](docs/research/INDEX.md) · [Feature parity](docs/research/PLATFORM_PARITY.md) · [Test plan](docs/research/DUAL_PLATFORM_TEST_PLAN.md) · [Roadmap](docs/research/DEVELOPMENT_ROADMAP.md).
Historical research preserved; current owner scope overrides old proposals. No flash/eFuse/production approval.

## Efekt ürün vizyonu
[Luma Effect Engine / Composer / Signature / Effect Studio](docs/research/LUMA_EFFECT_ENGINE_VISION.md): kullanıcı onaylı ortak efekt yönü, 100 aday (sürüm koşulu değil), iki hedefte E01–E11 kapıları.

## LMA 2.0 — modüler mimari ve Home Assistant

[Architecture index](docs/architecture/README.md) · [Constitution](docs/architecture/ARCHITECTURE_CONSTITUTION.md) · [HA integration](docs/architecture/HOME_ASSISTANT_INTEGRATION.md) · [ADR](docs/adr/0001-lma2-modular-architecture-ha-p0.md). HA P0 support, opt-in; local core independent of HA/broker. Design only; source/CI/target tests not run.

## Karar ve geliştirme yönetişimi
[Current decision authority](docs/architecture/DECISION_AUTHORITY.md) · [Operational contracts](docs/architecture/OPERATIONAL_CONTRACTS.md) · [Audit report](docs/architecture/DECISION_AUDIT_2026-12-13.md) · [Repository agent instructions](AGENTS.md). Design checks are not product qualification.

## Technology stack
Owner-approved **Modern C++20 + Native ESP-IDF**, C driver interfaces/adapters, FreeRTOS, CMake, fixed-point DSP + ESP-DSP subject to backend qualification, HTML5/CSS/Vanilla JavaScript. [Technology and coding policy](docs/architecture/TECHNOLOGY_STACK.md) · [ADR 0002](docs/adr/0002-cpp20-native-esp-idf.md). Same standard on both physical boards; exact SDK/dependency lock and builds pending.

## SDK qualification direction
[ADR 0003](docs/adr/0003-sdk6-toolchain-qualification.md) · [Toolchain qualification](docs/architecture/TOOLCHAIN_QUALIFICATION.md). Prefer ESP-IDF 6.1.1 + Picolibc + ESP-DSP 1.8.2 candidate, keep C++20 and CMake v1. 5.5.6/Newlib are comparison/fallback only. Actual locks, builds, performance and promotion pending.

## Ana iş planı ve ilerleme
[Master Work Plan](docs/planning/MASTER_WORK_PLAN.md) · [16 work packages](docs/planning/WORK_PACKAGES.md) · [Progress](docs/planning/PROGRESS.md) · [Traceability](docs/planning/TRACEABILITY_MATRIX.md) · [Blockers](docs/planning/BLOCKERS.md) · [Evidence index](docs/validation/EVIDENCE_INDEX.md). Owner-authorized plan; development/build separately authorized under B01, not flash/release approval. Next WP01 readiness; actual gates remain NOT RUN.
