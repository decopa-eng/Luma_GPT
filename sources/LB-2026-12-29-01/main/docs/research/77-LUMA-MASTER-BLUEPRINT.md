# 77 — LUMA MASTER BLUEPRINT V5 / dual-platform

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

**Current canonical design: [DUAL_PLATFORM_BASELINE.md](DUAL_PLATFORM_BASELINE.md).** Equal LUMA-DEV-01 ESP32-D0WD-V3 rev3.1 and LUMA-DEV-02 ESP32-C3 rev1.1 (reported AZ; exact board/order code pending), one product/source/UI, separate binaries, 4MiB each, no PSRAM/FPU/SMP requirement, WS2812B 1D only, INMP441 both. No Full/Lite, matrix/2D/3D, replacement MCU or S3. Both required for qualification. [92-topic audit](DUAL_RESEARCH_AUDIT.md) · [hardware inventory](REFERENCE_HARDWARE.json) · [parity](PLATFORM_PARITY.md) · [resources](DUAL_RESOURCE_BUDGET.md) · [test plan](DUAL_PLATFORM_TEST_PLAN.md) · [ADR](ARCHITECTURE_DECISIONS.md). V4 pinned [previous record](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/77-LUMA-MASTER-BLUEPRINT.md). Design only; actual target builds/HIL/release NOT RUN. No flash/eFuse authorization.

## Ortak efekt vizyonu
[Luma Effect Engine / Composer / Signature / Effect Studio](LUMA_EFFECT_ENGINE_VISION.md) eşzamanlı kullanıcı onaylı alt sistem ürün yönüdür. 10–15 temsilci prototip, 100 aday katalog hedefi (zorunlu sayı değil), Composer P1, Studio P2, E01–E11 çift hedef kapıları korunur. Bu belge V5 kaynak ve fiziksel kabul sınırlarını gevşetmez.
