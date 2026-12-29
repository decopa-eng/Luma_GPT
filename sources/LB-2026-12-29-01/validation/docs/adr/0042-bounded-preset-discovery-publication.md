# ADR 0042 — Bounded cold preset discovery publication

Status: candidate / PARTIAL HOST_EXECUTION EV-HOST-084. Parent d1093106158a50cfe59c2a0c8577e0988cef823b. Refines ADR0038–0041. No change to scope, budget, feature activation, safety gates or physical permissions.

Encode deterministic P0 select discovery from the existing owned authorized catalog snapshot and immutable MqttTopics. Fixed schema and stable identifiers/roles, Manual first, at most 32 ascending canonical decimal preset IDs, selected membership, nonoptimistic and nonretained commands. No raw JSON/labels or truncated success. One caller-admitted scratch on stage, existing owned outbox; regenerate fragments and compare exact bytes at send and matched ACK before final live authority, deadline and root/catalog/selection fences. Discovery scope includes exact config topic/session; same immutable topic owner must be bound to the port and bridge by trusted composition. Default state wire policy preserves the previous state path and scope contract. No separate catalog or command owner.

Alternatives rejected: building another resident copy, comparing only a checksum/version, inferred selection and optimistic discovery. Streaming comparison avoids a second JSON buffer; still measure cold reads, stack and coexistence with native TLS and MQTT. Local rejection does not retract broker retained data. Actual Root/Access test closure, native broker session/ACL/ACK/availability/cleanup/repair, durable identity, light entity and command ingress remain open. No product capability activation.

Evidence: EV-HOST-084 in docs/validation/EVIDENCE_INDEX.md.
