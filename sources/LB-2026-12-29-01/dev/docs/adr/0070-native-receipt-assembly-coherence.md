# ADR 0070 — Native MQTT command receipt / assembly lifetime coherence

Date: 2026-12-16. Status: **candidate / EV-HOST-113 PARTIAL HOST_EXECUTION**.
Input HEAD `04f8e1068ddca94fcf36bec299b8b47f987e0632`, tree `0b895a65e57a9dfeb431097f352f96794b8c59ef`.
Follows ADR0006, ADR0064–0069 and LMA2.0. No scope, release gate, resource threshold, security permission or SDK lock changed.

## Problem

The production `MqttNativeReceive` uses the existing single `MqttLightFragments` receive ordinal and an immutable first-fragment `ControlStamp` to bind a packet/QoS continuation. EV111–112 added exact receive-floor/checked discard constraints, but the direct synchronous `push` callback could still return a receipt inconsistent with the owner’s **assembly lifetime**: `Status::ok/complete=true` while still pending, `Status::ok/complete=false` with no pending, or an error with a surviving partial assembly. The malformed-metadata rejection callback could even report success or a purported complete message. Merely matching the receive floor does not prove the callback returned a coherent command lifecycle.

The actual remote `firmware/main/mqtt_light_fragments.hpp` (Git blob `b30432c3eeb7f2777c0d0a58f1cbda9a55c20395`, read as reference, **not** locally compiled) defines `LightFragmentReceipt{Status status; bool complete;}`; `complete` means a complete message was passed to ingress, **not** that a command was applied, acknowledged by HA, or optically verified. Its partial successful `push_live` returns `{ok,false}` with `pending()==true`, and on a completed message calls `clear()` then returns `{status,true}` even when ingress rejected the full message. Error on early rejection clears pending.

## Decision

At the existing serialized native receive boundary, after verified session, local lease/retirement and **exact owned receive-floor** postconditions, require for a *normal* `push`:

- Success (`Status::ok`): `receipt.complete == !fragments.pending()`. Thus partial success retains exactly the pending fragment, and complete success has no pending assembly.
- Error (`Status!=ok`): `!fragments.pending()`, independent of whether the whole message reached ingress (`complete` may be true for an attempted full command rejected by admission).
- On failure, clear the local native packet/QoS binding, call the existing local `close` callback and return `Receipt{Status::conflict}` instead of advertising accepted ingress or preserving a stale first-fragment stamp.

The metadata-invalid `push` path must always reject with a non-OK status, `complete==false` and no pending assembly after its callback. It also retains all prior EV110–112 local retirement/floor fences. These checks are **postconditions**, not a recovery of mutations already applied by a broken downstream callback. They add one local bool and bounded checks, no persistent data member, heap/queue, second fragment assembler/clock/task, retry, implicit ON or API version change.

The code still assumes an *already serialized same-domain caller*. A portable `bool callback_active_` and receipt checks are not atomic cross-task protection, Native ESP-MQTT binding, authenticated monotonic transport session issuance, unsubscribe/STOP/in-flight drain, physical quiescence or MQTT exactly-once. `confirm_closed` remains separately gated. An accepted **command receipt** is not LED optical or HA applied-state proof. Security access controls, revision/epoch/OFF/preset/veto and both target budgets remain unchanged.

## Alternatives, impact and rollback

Rejected: trust `Status` alone, treat `complete` as applied/ACK, silently clear or reset the fragment owner after mismatched receipt, reconstruct stale packet/ControlStamp, add a second packet queue/ordinal clock, or classify a local close as native transport drain. Changes are confined to `firmware/main/mqtt_native_receive.hpp` and the existing production-header direct test fixture. Exact consumers are `MqttStartupCommands::receive_native_data` and `MqttLightFragments`; the latter is independently remote-read but full Root/SDK regression remains **NOT RUN**. Rolling back the postcondition would reopen stale fragment acceptance, so use only through an ADR/verified impact review.

## Evidence and qualification boundary

New exact production Git blob **`53808339128e0819b1a49f4fdefbc5d07074a832`** and test blob **`5122177b20f67d2a3cd31a7a2954c946eea3c5be`** were created from byte-matching local host-compiled sources.

- GCC14.2 and Clang17, strict C++20, `-Os -fno-exceptions -fno-rtti -Wall -Wextra -Wconversion -Wsign-conversion -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -no-pie`: **110/110 direct production-helper scenarios per compiler PASS**, including **90 prior scenarios rerun** and **20 new** receipt/assembly coherence scenarios.
- Same new test compiled against the exact EV112 production source blob `2d5978d0f99ef0b54658d6077057e1296af9b4ee`: **expected assertion481 failure on both compilers**. Eight distinct source-level mutants of the new production header each compiled under GCC and Clang strict ASan/UBSan and failed expected assertions **16/16**; initial run revealed one surviving mutant due a missing failed-complete-pending fixture, then the fixture was corrected and all variants rebuilt and killed. Do not claim first-pass green.
- Isolated (**not full repository**) CMake/Ninja/CTest **1/1 per compiler PASS**. Host `sizeof(MqttNativeReceive)=24 B`, `NativeMqttData=72 B`; unsanitized -Os fixture main GCC768 B dynamic bounded, Clang3272 B static. These are **not** target task stack or actual Root graph values.
- Raw evidence ZIP `Luma_EV-HOST-113_receipt_coherence_host_evidence.zip`, SHA256 **`73c99d1e3d22ba790dc4e7989b2fb1b6088ce7d63b11b4236fd41f25a67426fb`**, **137624 B /101 entries /100 SHA256-manifest files**, readback verified.
- Separate **PARTIAL, NOT COMPLETE REPO** source ZIP `Luma_EV-HOST-113_source_PARTIAL.zip`, SHA256 **`73e5f6e297e41b3cf14fb5cc6a04f87b34e6deb9b04d8ff8190d45cee6e0a203`**, **14087 B/7 entries/6 hashes**, readback verified. Historical EV001–112 evidence preserved.

The full authenticated 448-file checkout is still unavailable due container GitHub DNS/codeload. Actual RuntimeRoot assertions659–743; full CMake/CTest, Guard/fixtures, three Node reference scripts, ESP-IDF6 real esp32/esp32c3 configure/compile/link, native session issuer and transport quiescence, TLS/HA broker, target resource/HIL/soak/WLED acceptance **NOT RUN**. No task DONE or release gate promoted; R30/R35 and B02/B03/B05/B07/B09 remain open, `supports_preset_reference=false`. Next ready: full verified source checkout and real Root/transitive regression; qualify the ESP-MQTT transport callback issuer, stop/drain/HA retained repair on both targets, without physical operations absent permission.
