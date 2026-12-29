# ADR 0027 — Committed catalog owner and adjacent history continuity

Status: candidate / partial HOST_EXECUTION EV-HOST-069. Parent e4ade85c2d2ef862a2ca75896e189b9a1a4c2285. Refines ADR 0026; no format, native trust, product scope or gate change.

## Decision

PresetHistoryPort adds read-only committed observation and exact committed revalidation under the existing exclusive owner. Unlike ordinary read/recovery, these operations never advance a pending trusted floor. Recover actual selector/data, require exact independent current floor, clear reused scratch before snapshot, and compare full committed catalog and state, including retained identity and selector. Snapshot must still be a complete trusted backend read.

For ONE adjacent retained edge, verify_committed_successor requires independent trusted exact origin and current endpoint identities, exact lineage/sequence/generation/next_id, and actual committed current bytes. Mask only the latest selector marker in scratch, recover exact predecessor catalog, replay actual PresetHistory::prepare for the specified save/pin/release/undo action, and compare complete committed selector and any written data plan. No media mutation, implicit repair or cached grant. Retention/undo policy must be independently proven. Do not infer older overwritten edges or multi-edge history from counters, CRC or digest labels. A durable authenticated multi-edge history witness is still required.

PresetStore::recover_committed_checked uses existing exclusive claim and recovery checks but reads only already committed state, calls fresh synchronous mount policy with exact bytes and stamp, then revalidates full selector/floor/retained state and bytes before ready publication. Legacy recover retains ordinary floor recovery. Caller must preserve live authority during claim and publication, prohibit reentry, and use qualified native backend. No new product opt-in. Shared history projection and mount in integration test use synthetic byte media and independently modeled identity/trust, not native crypto or hardware proof.

## Evidence and tradeoffs

Actual existing store/history/floor/port and bound OTA algorithms execute on one persistent host fixture. Real create ID1 before first update, checked mount after first retirement, real create ID2 between updates, actual committed adjacent history proof, both exact scene bytes and ID watermark retained through second OTA. Same catalog schema; no cross-schema migration claimed. Eight standalone actual successor proofs, false/lost floor ACK recovery, wrong action/origin/current, multi-edge/missing predecessor, corrupted selector, false snapshot, mount authority and exact state recheck. Four strict sanitizer positives and 26 exact mutant detections per compiler (8 new), see EV-HOST-069.

Existing Scratch reused; extra cold reads and planner replay. Slots3/32 host scratch1200/10600 B, plan424/3560 B, store56 B, port96 B; GCC individual Slots3 verify_committed_successor704 B, recover_impl432 B; no full-chain or target bound. No new product task/heap/hot path. Actual durable multi-edge proof, cross-schema migration, native retention/anchor/ticket clear, full RuntimeRoot and target qualification remain open.
