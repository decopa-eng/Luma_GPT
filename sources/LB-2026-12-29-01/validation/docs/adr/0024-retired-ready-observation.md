# ADR 0024 — Retired-ticket ready observation

Status: candidate / partial host execution (EV-HOST-066). Parent: d3c97171b9bce63c2368135c5bb471b15588387e.

## Decision

Provide a read-only RetiredReady path for a valid current image after an independently proven completed ticket retirement. A zero commit marker alone is insufficient; require all-zero canonical empty ticket, exact current release/selection/data floor/lineage/schema and matching native running and boot partition, manifest target/profile/revision/size, release/security floor equality and hardware security floor veto. Under one trusted claim verify signature, independent exact durable retirement/no active replacement, actual running image, selected data and current health. Compare complete live facts and monotonic budget after each stage, including final read. No mutation or cached grant. Mount/control owner must revalidate under its own held claim.

## Alternatives and consequences

Reject treating an empty marker as retirement, reusing previous handoff authorization, or requiring previous image/data availability for current readiness. Retention release remains a separate authorized operation; no automatic slot/data release or floor lowering. Backend must independently establish durable retirement provenance, no replacement intent, native trust and stable authority/resources across the claim. Synthetic host fixture does not prove any of those native properties. The existing handoff and installer paths are unchanged; no production composition is enabled.

Six complete fact observations and five proof operations on success; no new resident graph/task/heap/hot-path buffers. Host fact/observation sizes 600/280 B; individual GCC -Os observation stack 1280 B (1296 B before avoiding a redundant manifest decode), freshness lambda 656 B. No full call-chain or target bound. See [EV-HOST-066](../validation/EVIDENCE_INDEX.md).

## Open

Actual durable retirement/intent rotation, retained firmware/data release policy and two successive OTA updates in one persistent medium; actual owner mount/revalidation, shared selector/floor, migration, native trust/flash/boot and both targets remain open. No gate or scope change.
