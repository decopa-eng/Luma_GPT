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
