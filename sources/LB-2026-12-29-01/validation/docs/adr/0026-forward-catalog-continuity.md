# ADR 0026 — Forward catalog continuity after retirement

Status: candidate / partial HOST_EXECUTION EV-HOST-068. Parent d681e18c6e53e062352c2789c9f89c394c563676. Refines ADR 0025 portable validation only. No durable format, scope, resource threshold or native trust decision.

## Decision

Keep the exact immutable original install intent and retired anchor unchanged. Equal selected catalog retains the existing path. A different selection is structurally eligible only with strictly increasing selector sequence, nondecreasing catalog generation and stable-ID next_id, unchanged firmware image/lineage/schema, generation delta no greater than selector sequence delta, and identical binding if generation is unchanged. These comparisons are necessary, not evidence of history continuity. A changed catalog requires an explicit bounded noexcept backend verify_catalog_continuity(retired,current,remaining) port, under the same exclusive admitted claim, to independently verify exact anchored retired origin and exact current durable history/selector/floor and stable-ID semantics. Without the port or fresh proof, deny. No proof may be inferred from digest/counter comparisons, cached request or CRC.

Retired-ready verification retains exact prior active bytes and no attempted replacement; changed selection additionally verifies history and rechecks prior-active/anchor. The caller RetiredReady still independently checks actual current data, signature, image, health and complete live facts. Rotation checks the changed catalog proof before every existing fresh authorization stage and reobserves full facts/anchor/deadline. Retention, release predecessor, slots, current floor, committed readback, independent anchor, exact retirement and ticket clearing remain mandatory and unchanged. Native proof must remain stable across the claim and through durable mutation; port contract is not a mount lease or native authentication. No automatic erase, rollback eligibility change or floor reduction.

## Resource consequences

Reuse the locally owned expected facts after ticket-clear ACK for exact comparison, scope the preceding full observation, and retain the predecessor Result directly rather than a second optional copy. GCC -Os same integrated TU and host backend, clear_retired_ticket individual stack 2848 -> 1744 B, advance 2224 unchanged, verify_retired_claimed FullBackend 736 -> 752 B and Backend 1136 -> 1120 B. Workspace1471 B unchanged, additional cold proof and prior-active readback for changed selection; no IO reduction or full-chain/target claim. No new product task/heap/hot path.

## Evidence and open work

[EV-HOST-068](../validation/EVIDENCE_INDEX.md): actual C++ validation with synthetic exact history port and absent-port denial, GCC/Clang3/3 direct positives each, 18 exact mutant detections/compiler. Prior two real bound OTA host transitions rerun as regression only, with unchanged synthetic catalog. Actual PresetHistoryPort connection, storage owner mount, durable history provenance, real catalog edits and cross-schema migration in same OTA backend, native retention/anchor/ticket-clear proof, full source/target/CI/HIL are open. Do not enable a product history backend on the basis of synthetic proof. No gate change.
