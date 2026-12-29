# Decision consistency reference results

Input `92ef3731817ca54bf8089afbedf10a5c29758139` · 2026-12-13. Executed exact static check functions in isolated V8 against actual pinned repository text. The same checker is stored at [tests/reference/decision_consistency.js](../../tests/reference/decision_consistency.js). Node invocation not separately run; no target code or real HA schema validated. Fixed counts intentionally describe this snapshot; legitimate future changes require explicit update to expected IDs/counts and review.

```json
{
  "result": {
    "researchIds": 92,
    "featureIds": 51,
    "phaseCounts": {
      "P0": 21,
      "P1": 12,
      "P2": 7,
      "X": 10,
      "P3": 1
    },
    "scoreChecks": 51,
    "acceptanceIds": 30,
    "riskIds": 38,
    "effectIds": 11,
    "haIds": 34,
    "explicitGateRefsChecked": 123,
    "dependencyNodes": 15,
    "dependencyEdges": 32,
    "cycleFixturesRejected": 3,
    "partitionEntries": 7,
    "slotBytes": 1835008,
    "signedImageTargetBytes": 1559756,
    "discoveryExamples": 2
  },
  "negative": [
    {
      "name": "missing research",
      "rejected": true,
      "reason": " count/duplicate"
    },
    {
      "name": "downgrade F21",
      "rejected": true,
      "reason": "phase P0"
    },
    {
      "name": "score wrong",
      "rejected": true,
      "reason": "score F01"
    },
    {
      "name": "C3 pin guessed",
      "rejected": true,
      "reason": "unknown C3 pins"
    },
    {
      "name": "overlap",
      "rejected": true,
      "reason": "partition ota_1"
    },
    {
      "name": "transition advertised",
      "rejected": true,
      "reason": "light example"
    },
    {
      "name": "cycle",
      "rejected": true,
      "reason": "dependency DAG"
    },
    {
      "name": "risk missing gate",
      "rejected": true,
      "reason": "risk gate A99"
    }
  ]
}
```

An earlier cross-check rejected the risk table's mixed four/five columns; commit `92ef3731817ca54bf8089afbedf10a5c29758139` corrected R29–R38. All 38 now have independent severity, mitigation and gate. This does not close any risk. Graph tests cover declared dependencies, not actual compiled source. Partition checks are arithmetic, not IDF partition generator. HA discovery tests parse example JSON and verify selected policy fields, not actual HA compatibility. Explicit ID references only, not every abbreviated range or external link. Product qualification remains NOT RUN.


### EV-REF-006 — Post EV-HOST-024 remote snapshot check
Input `38d78bdd581bef933e096c51c503bff439aa8780`; original decision_consistency.js blob 9c39fb5f2448efd8e2c52b0403e060467c14191d and work_plan_consistency.js blob 4622bc3c60cbed266e9614ab0d431be6eff13213 executed unchanged in V8 using read-only in-memory node:fs/path adapter fed by the 12 exact remote input paths at that commit. Decision result PASS: 92 research, 51 features/scores, 30 acceptance, 38 risks, 11 effect and 34 HA gates, 123 explicit gate refs, 15/32 dependency graph, 3 cycle fixtures, 7 partitions, 2 discovery samples; 8/8 expected negative rejections. Work plan PASS: 16 packages, 225 tasks, 31 core/35 total edges, all owners and DAG; 10/10 expected negative rejections. Actual Node CLI and full checkout still NOT RUN for these two scripts. Operational model Node CLI exact blob 42/42 PASS separately under EV-HOST-024. No source guard, CI, target or product acceptance from static checks.


### EV-REF-007 — Post EV-HOST-025 static reference check
Input commit `3351c680237d2851487453a66ac01d06ddeaf7ca`; unchanged exact decision script blob 9c39fb5f2448efd8e2c52b0403e060467c14191d and work-plan script blob 4622bc3c60cbed266e9614ab0d431be6eff13213, 12 pinned input docs, V8 read-only in-memory node:fs/path adapter. Decision PASS: 92 research, 51 features/scores, 30 acceptance, 38 risk, 11 E, 34 HA, 123 explicit gate refs, 15 nodes/32 edges, 3 cycle fixtures, 7 partition entries, 2 discovery examples; 8/8 exact negatives. Work plan PASS: 16 packages, 225 tasks, 31 core/35 total edges, all owners and DAG; 10/10 exact negatives. Actual Node CLI for these two remains NOT RUN; operational model 42/42 actual Node CLI in EV-HOST-025. Partial real include guard separately 5 TUs/12 edges and 14 fixtures each compiler, not full guard.


### EV-REF-008 — Post-EV-HOST-026 remote document regression
Input remote commit 168a5f793276c27ba37f251f1fbdcc7e1480be01. Unchanged exact decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 using read-only in-memory fs/path adapter against 12 pinned remote input paths. Positive decision and planning results PASS; 8/8 and 10/10 negative fixtures respectively rejected at exact expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit gate refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total edges unchanged. Actual Node CLI for these two still NOT RUN; this is HOST_MODEL only. Operational Node CLI 42/42 PASS separately under EV-HOST-026. No target qualification.


### EV-REF-009 — Post-EV-HOST-027 remote document regression
Input commit e8940effddf7901d9ea1f14f9331691daf4ebc0d. Unchanged exact decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negatives rejected for exact expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI 42/42 separately EV-HOST-027. No product qualification.


### EV-REF-010 — Post-EV-HOST-028 remote document regression
Input commit 0e547487c40a9815976c14b47eb12524eca270d1. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negatives rejected for expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI 42/42 separately under EV-HOST-028. No product qualification.


### EV-REF-011 — Post-EV-HOST-029 remote document regression
Input commit cc93bb14296707db06c2e220c4c7c6933c1e481b. Unchanged exact decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter against 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negative fixtures rejected for expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI 42/42 separately under EV-HOST-029. No product qualification.


### EV-REF-012 — Post-EV-HOST-030 remote document regression
Input commit ea9c9fc60e79e191fe9942f6cc2d85eb2c29d68c. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 with read-only in-memory fs/path adapter and 12 pinned remote input paths. Positive decision/plan PASS, 8/8 and 10/10 negatives rejected at expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI 42/42 separately under EV-HOST-030. No product qualification.


### EV-REF-013 — Post-EV-HOST-031 remote document regression
Input commit c3b163a8fd236b02f6fd00e9d3181c64f76cc7dc. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI 42/42 separately under EV-HOST-031. No product qualification.


### EV-REF-014 — Post-EV-HOST-032 remote document regression
Input commit 7e4e7536014ac683d03c00de589fcafd84d1062e. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI42/42 separately EV-HOST-032. No product qualification.


### EV-REF-015 — Post-EV-HOST-033 remote document regression
Input commit 088acecc62491612b221e0e263c2a90da0658175. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote input paths. Positive decision/plan PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 features, 30 acceptance, 38 risks, 11 effect, 34 HA, 123 explicit refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. Actual two static Node CLI commands NOT RUN; HOST_MODEL only. Operational Node CLI42/42 separately EV-HOST-033. No product qualification.


### EV-REF-016 — Post-EV-HOST-034 reconciled document regression
Input commit 90928209e7141f47bf737f4abb612faad5187fb6. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote documents. Both positives PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 F, 30 A, 38 R, 11 E, 34 HA, 123 refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. HOST_MODEL only; actual two static Node CLI/full checkout NOT RUN. Operational Node CLI42/42 under EV-HOST-034. No gate promotion.


### EV-REF-017 — Post-EV-HOST-035 static document regression
Input commit 02379c372c7c4b00efc10d9cc88d3fe1cba62ef9. Exact unchanged decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote documents. Both positives PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 F, 30 A, 38 R, 11 E, 34 HA, 123 refs, 15 nodes/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. HOST_MODEL only; actual two static Node CLI/full checkout NOT RUN. Operational Node CLI42/42 under EV-HOST-035. No gate promotion.

EV-REF-018: post-EV-HOST-037 static document regression at input commit 0c3def86560d4963f2b17058fa722695968c1645. Exact decision_consistency.js (9c39fb5f2448efd8e2c52b0403e060467c14191d) and work_plan_consistency.js (4622bc3c60cbed266e9614ab0d431be6eff13213) executed in V8 read-only in-memory fs/path adapter with 12 pinned remote documents. Both positives PASS; 8/8 and 10/10 negative fixtures rejected at expected reasons. 92 research, 51 F, 30 A, 38 R, 11 E, 34 HA, 123 refs, 15 groups/32 edges, 16 packages/225 tasks, 31 core/35 total package edges unchanged. HOST_MODEL only; actual two static Node CLI and full checkout NOT RUN. Operational Node CLI42/42 under EV-HOST-037. No gate promotion.

EV-HOST-076: exact pinned operational_contract_models.js (b9b56ad30b50131b605d7c3b4e6f32d6ee073538) executed with Node CLI,24 command/preset +18 abstract OTA=42/42 PASS (design model only). Full pinned inputs for decision_consistency/work_plan_consistency not recovered; both static Node CLI NOT RUN. No count/scope/gate change. [Evidence](../validation/EVIDENCE_INDEX.md).
