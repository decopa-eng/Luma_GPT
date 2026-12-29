# LUMA — Test ve doğrulama kanıt indeksi

2026-12-13 · Kullanıcı onaylı iş planı · Başlangıç main: `d6d2bfa3a5e806b286452d76dfb66a5087995b71`. Yalnız planlama yetkisi; üretim kodu/build ve donanım/release yetkileri ayrı.

Kanıt seviyesi: DOCUMENT / HOST_MODEL / HOST_EXECUTION / TARGET_COMPILE_LINK / DEVICE_HIL / RELEASE_QUALIFICATION. PASS yalnız ilgili seviyeye aittir. Gerçek test kaydı: evidence ID, gate/subtest/task, target/board/profile/lot, input commit + SDK/component/toolchain/config/build+asset hash, exact command, fixture/seed/environment, timestamp, threshold before test, actual value and units, raw artifact SHA256 (restricted local location if secret/sensitive), result PASS/FAIL/NOT RUN/NA reason, reviewer/residual risk. Host reference ile gerçek ürün kapısı kapanmaz. Raw PCM/secrets/flash dump/keys Git'e girmez.

| Evidence ID | Seviye | Kapsam | Durum | Kaynak |
|---|---|---|---|---|
| EV-PLAN-001 | DOCUMENT | Work package/ID/DAG/owner checks, 10 negative fixtures | PASS (plan only) | [checker](../../tests/reference/work_plan_consistency.js), aşağıdaki sonuç |
| EV-REF-001 | HOST_MODEL | Eski static decision checks / 8 negative cases | Önceki kayıt, bu tur tam Node CLI NOT RUN | [ledger](../architecture/DECISION_CHECK_RESULTS.md) |
| EV-REF-002 | HOST_MODEL | Eski dual platform models, operational predicates | Önceki kayıt, bu tur NOT RUN | [dual](../research/DUAL_PLATFORM_MODEL_RESULTS.md), [audit](../architecture/DECISION_AUDIT_2026-12-13.md) |
| EV-BUILD-PENDING | TARGET_COMPILE_LINK | ESP32 ve C3 C01/T01/T03 | NOT RUN | WP02 |
| EV-HA-PENDING | DEVICE_HIL | Actual HA/broker HA01–34 applicable | NOT RUN | WP10 |
| EV-HIL-PENDING | DEVICE_HIL | HW-01–10, physical A/E/C/T and expert gates | NOT RUN | WP05/WP13 |
| EV-RELEASE-PENDING | RELEASE_QUALIFICATION | Both P0, A20/A27/A28, soak, WLED, sign/provenance | NOT RUN | WP13 |

## EV-PLAN-001
Input main `d6d2bfa3a5e806b286452d76dfb66a5087995b71`; actual F/A/R table text fetched at that revision, plan JSON generated in same transaction. Executed exact stored checker functions in isolated V8 against those strings and generated model; no Node CLI invocation or target test. F21 test reference synchronization changes no F-ID or phase. Counterexamples rejected individually. Structural mapping doesn't prove all future implementation tests or every specialist gate applicability. Re-run command: `node tests/reference/work_plan_consistency.js` from repo root when Node available.

```json
{
  "result": {
    "packages": 16,
    "corePackages": 13,
    "coreEdges": 31,
    "allEdges": 35,
    "tasks": 225,
    "featureIds": 51,
    "featurePhaseCounts": {
      "P0": 21,
      "P1": 12,
      "P2": 7,
      "X": 10,
      "P3": 1
    },
    "acceptanceIds": 30,
    "riskIds": 38,
    "dag": true
  },
  "negative": [
    {
      "name": "cycle",
      "rejected": true,
      "reason": "cycle WP01"
    },
    {
      "name": "missing dependency",
      "rejected": true,
      "reason": "unknown dependency WP99"
    },
    {
      "name": "missing feature",
      "rejected": true,
      "reason": "unassigned feature F21"
    },
    {
      "name": "duplicate feature",
      "rejected": true,
      "reason": "duplicate owner F21"
    },
    {
      "name": "P0 deferred",
      "rejected": true,
      "reason": "P0 deferred F21"
    },
    {
      "name": "rejected feature enabled",
      "rejected": true,
      "reason": "scope rejection F28"
    },
    {
      "name": "missing acceptance",
      "rejected": true,
      "reason": "unassigned gate A28"
    },
    {
      "name": "missing risk",
      "rejected": true,
      "reason": "unassigned risk R37"
    },
    {
      "name": "duplicate task",
      "rejected": true,
      "reason": "invalid/duplicate task WP01.01"
    },
    {
      "name": "physical gate bypass",
      "rejected": true,
      "reason": "physical qualification bypass"
    }
  ]
}
```

[Plan](../planning/MASTER_WORK_PLAN.md) / [progress](../planning/PROGRESS.md) / [blockers](../planning/BLOCKERS.md). No release or physical test authorized by this ledger.
