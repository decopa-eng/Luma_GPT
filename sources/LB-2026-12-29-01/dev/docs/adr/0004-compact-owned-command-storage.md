# ADR 0004 — Compact owned command storage (portable implementation candidate)

Date: 2026-12-14. Status: implemented and partially host-verified under existing development authorization; not a product capacity, wire/preset format, target resource or release decision. Parent EV-HOST-046 `25a2faedb226226ff8dc3b08033b3a2c1b980787`. Governed by the existing LMA constitution, resource policy and owner-approved scope.

## Context

The shared internal effect selection grew from 12 to 76 B when layout and palette became owned values. The queue, replay records, pending transaction and scene metadata multiply this cost. The owner remains the only writer; authentication/replay must use exact typed content, with no weakening of OFF/mute/expiry/epoch or resource fences. No new buffer or per-frame heap.

## Decision

Retain independent owned values at every asynchronous owner-side retention boundary. Compact field storage (optional presence mask, mapping flags, grouped arrays) is an internal lossless representation. Preserve all typed values, including engaged zero, all 32-bit geometry fields, enum bytes, and even invalid typed input; validation remains in the existing command boundary. Expand into a fresh owned command before reauthorization or full content equality. Do not compare object bytes, pointers or hashes. Queue stores the original off-fence separately, reconstructs epoch/revision from the captured command, retains the existing sequence exhaustion rule. No shared handle, pool, pointer, refcount, or generation reuse is introduced. Typed intent/scene snapshots remain by value, unchanged; prepared-state/credit lifetime and root destruction remain unchanged.

## Alternatives and evidence

- Original by-value representation: simplest, but repeated padding/optional and duplicate expectation fields. x86-64 fixture: LightPatch 88 B, OwnerCommand 152 B, Graph 7800 B, RuntimeControl 2320 B.
- Implemented compact value: CompactLightPatch 68 B, StoredOwnerCommand 120 B, Graph 7448 B, RuntimeControl 1968 B, scoped fixture 1024 -> 800 B. Queue/record capacities unchanged.
- Illustrative generation/refcount pool: measured host struct (EffectSelection + uint64 generation + uint16 references) 96 B per slot, (uint64 generation + uint16 slot) 16 B per reference. At Queue=2, Normal=4, Safety=2 and one pending command, up to nine distinct effect payloads must be accommodated without new rejection behavior; illustrative effect-only storage 9*(96+16)=1008 B versus 9*76=684 B for original independent effects. This is not a general lower bound for all pool designs. Sharing can help duplicate-heavy workloads; smaller pools would need an explicit pressure/admission policy and independent safety lane. No new pool lifetime, ABA or refcount failure mode is accepted merely for hypothetical savings.
- Illustrative independently selectable two-range scene: two 44 B style records plus layout = 124 B on host, versus current shared EffectSelection 76 B (not identical feature sets). Defer production expansion until a bounded representation and atomic preparation/rollback can be tested; do not trade correctness for catalogue growth.

## Consequences and rollback

65,536 deterministic round-trip cases and scoped saturation/expiry-reuse cases, actual GCC/Clang sanitizer and exact negative probes recorded in EV-HOST-047. Extra encode/decode work at command boundaries may increase stack/cycles; both targets require measurement. No per-frame codec. A future schema evolution must update the codec and exact round-trip/fault tests; no wire or persisted bytes depend on this layout. If target peak/cycles regress, revert the compact internal storage without changing public typed command semantics, or qualify a measured bounded alternative. Independent segment effects, persisted migration, actual native proof and all applicable gates remain open. No scope or threshold change.
