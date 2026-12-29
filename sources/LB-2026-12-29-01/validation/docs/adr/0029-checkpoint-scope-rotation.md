# ADR 0029 — Explicit checkpoint scope rotation

Status: candidate / partial HOST_EXECUTION EV-HOST-071. Parent ca2ce849448b0911b6bafa5d644e55194edbe022. Refines ADR 0028; no product scope, production flash format, native trust, budget or gate change.

## Decision

HistoryCheckpoint::rotate accepts the exact previous committed checkpoint as expected CAS predecessor, not as a trust grant. Explicit same-schema adjacent retirement only: distinct nonzero scope; same lineage, one-step selector sequence and generation advance, unchanged catalog SHA-256 and stable-ID next_id. The current committed state is observed via existing PresetHistoryPort; selector and retained bytes are included in state identity. The new scope starts with identical origin and tip at the exact current endpoint. Preserve previous checkpoint and retained firmware/data; no automatic erase or blank reseed.

The backend authorize_scope_rotation port must independently bind the exact previous scope/anchor and retained predecessor bytes to the exact new retired intent, actual release/image/slot/schema/floor, absence of pending action and fresh rotation authority. Composition must retain common exclusive OTA/storage claim and resource admission through the CAS and readback. Recheck full current state, deadline, authority and exact record before CAS and after it. A previously committed exact successor reconciles without a second write only if retained predecessor proof is independently verified. Do not reuse ready observation as authorization. PresetHistory/HistoryFloor remain the only selector/floor authority.

## Alternatives and effects

Reject erasing/reseeding on boot, inferring rotation from counters alone, or treating a valid CRC or caller-supplied predecessor as authority. No additional record format or permanent workspace; same 237-byte checkpoint record and 1376/7640 B workspace (Slots3/32). GCC individual Slots3 rotate stack720 B dynamic bounded, not full-chain/target. Additional cold observation/hash and authority/readback; no IO reduction claim. Test-only backend uses OpenSSL real SHA-256 and synthetic independent anchor/CAS/retention/clock. No native crypto, atomicity or product backend qualification. Durable pending-action authorization, complete reset recovery, cross-schema migration, native retention/trust and subsequent rotations need further qualification.

## Evidence

EV-HOST-071 recovered previous uncommitted local revision, ran all five direct sanitizer tests and all 33 selected exact runtime mutants per compiler. Three successive full bound OTA transitions 1->2->3->4 in the same persistent synthetic backend, nine actual catalog transitions, explicit scope rotation after second retirement, final ID3 scene30, ID1 absent, next_id4. 239 scope rotation cut/retry cases plus previous checkpoint/journal/ready regressions; wrong scope/tip/predecessor, retained predecessor corruption, fresh authority veto/revocation, false/lost ACK, fresh workspace reboot and no duplicate write. Same schema1. No full CTest/guard/Node/target/HIL qualification. See evidence index.
