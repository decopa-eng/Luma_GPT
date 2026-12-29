# ADR 0007 — Bounded data-only scene preset codec (portable candidate)

Date: 2026-12-14. Status: implemented, partially host-verified; no public API, flash or release format lock. Parent `b085c1e8a19ac3759bfd10fa2b04e977c8c51a14`. Existing owner decisions, ADR0004/0005/0006 and safety/qualification gates remain authoritative.

## Decision
Use a separate byte codec, not raw C++ layout, optional/variant representation, JSON parser, pointer/handle or object bytes. Fixed little-endian widths prevent silent wide-to-narrow conversion. Both targets use one schema. The LP candidate input V1 represents the existing shared style; V2 adds optional second style. V1 is a defined compatibility fixture, not evidence of an already deployed legacy product. Encode V2 only. Unknown versions or noncanonical fields reject, not downgrade. All valid input is owned after decode; no caller span retained.

Byte offsets (zero based; exact total length 68 for V1, 104 for V2):
- 0..1 ASCII LP; 2 format version; 3 exact total length; 4 preference brightness (1..255); 5..7 primary RGB8.
- 8..39 first style: ID u8, effect schema u8, endpoint RGB8, period u16, seed u32, palette count u8, four points (position u16 + RGB8 each).
- 40 geometry u8 (strip=0); 41 range count; 42..67 two ranges (start/count/group u32 each, flags u8 bit0 reverse/bit1 mirror; unused bits zero).
- V2 only: 68 presence 0/1, 69..71 second primary RGB8, 72..103 second style as above. If absent, all remaining bytes zero. Unused ranges/stops canonical zero per shared validator. No power, mic, credentials, code, epoch, revision or request ID in stored scene. Effect IDs 1..4 remain internal candidates.
- Integrity and durability use the outer record/port, not the codec; CRC is not authentication.

The decoder checks header/length before field access, exact flag encodings and shared effect/geometry/period/seed/palette contract. Canonicalize stages a complete V2 owned buffer after successful decode; a failed decode returns no candidate. Existing VirtualStorage host composition tests ordinary same-envelope-schema saves and recovery, with a V1 payload migrated to V2. Real persistence, catalog IDs, rollback-protected OTA generations/selector, import preview/undo and native flash behavior remain separate. Never treat VirtualStorage recycling as OTA retention proof.

Owner-only TransportEndpoint::submit_preset uses bounded format validation independent of actual device capacity, then a normal typed light command carrying trusted endpoint peer/epoch and caller expiry/revision/ID. Actual capacity is verified by the common authorized owner. The decoded preference has no power intent and brightness cannot be zero (which would be interpreted as OFF). Exact V1/V2 typed equality governs replay. No auto ON/capture; normal auth/TTL/revision, resource reserve, TX-free commit, rollback, power and privacy fences apply unchanged. Malformed bytes can be rejected before authorization; no state changes at decode.

## Alternatives and rollback
Raw struct or compact command layout rejected for ABI/padding/schema coupling; variable/unbounded formats or general JSON inside core rejected for parser and resource surface. Fixed candidate 104 B avoids unbounded allocation and makes exact length checks simple. No extra resident graph, frame buffer or per-frame codec. Cold command stack cost recorded in EV-HOST-049; optimize before target qualification if required. Native storage port/maintenance, UI/HA mapping and real mixed-load/flash evidence remain unqualified. Before format lock, revert endpoint and codec together or migrate a documented candidate version, retain prior typed semantics and all safety gates. No scope or threshold change.
