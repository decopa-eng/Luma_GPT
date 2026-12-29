# Luma — karar çapraz denetimi (2026-12-13)

Input commit [687f90f](https://github.com/decopa-eng/Luma/commit/687f90f2eed1f57b5ed1b242c92a98830efebf58). Desk design/decision audit, not independent human review or product certification. Inventory 59 blobs; active V5/LMA/ADR, F/A/R, 92-topic adaptation, historic research section/decision excerpts and reference files retrieved; large historical reports scanned by headings and relevant decision lines, not line-by-line independent re-research of every external source. Two oversized connector batches hit tool-call limit; smaller batches used. Historical research preserved.

| Finding | Correction |
|---|---|
| D01 A20 P0 absent from critical list and G2 acceptance | A20 explicit gate and G2/G3 alignment |
| D02 A27 comparison vs marketing wording | Required final owner quality; positive superiority separate |
| D03 F26 advanced noise vs P0 basic noise | Distinguish basic F03 and advanced F26 |
| D04 A22 graph vs mandatory geometry rejection | A03 P0 rejects dimensions, P2 graph only when shipped |
| D05 Multiple live decision sources | Canonical authority map and AGENTS instructions |
| D06 HA actual protocol ambiguities | Operational contract for state, preset, replay, protection, discovery |
| D07 OTA image/data atomicity assumption | Slot/schema-aware staged recovery and cut tests |
| D08 HA TLS/peak budget unallocated | Explicit steady/transient/reconnect/discovery budgeting, no fit claim |
| D09 Risk delta omitted impact severity | Uniform risk severity and R34–38 |
| D10 55 FPS wording could weaken 60 nominal | 55 degraded only, 60 nominal gate preserved |
| D11 HA negative coverage | HA26–34 additional regression cases |
| D12 Licensing and release readiness | Explicit rights/SDK/trust/CI/physical gates |

Official HA [Light](https://www.home-assistant.io/integrations/light.mqtt/), [Select](https://www.home-assistant.io/integrations/select.mqtt/), [MQTT](https://www.home-assistant.io/integrations/mqtt/) and [IDF v5.5.6 C3 OTA](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32c3/api-reference/system/ota.html) rechecked. HA JSON transition defaults true, explicitly advertise false until qualified. Actual pinned HA schemas, real broker and devices not tested. Existing 01–92 sources not re-fetched from upstream wholesale.

Open: actual ESP32/C3 target builds, physical board pins and device-bound backups, LED/mic lots and electrical qualification, flash/RAM/DSP/RMT performance, TLS bootstrap, MQTT HA compatibility, OTA/power-cut, licensing/SDK/advisories, CI enforcement and WLED matched evidence. No product PASS; no automatic flash, eFuse or release. No absolute perfection or zero-defect guarantee.

Second pass: corrected actual MQTT discovery example (transition=false) and added complete preset select discovery, explicit Manual semantics and readiness fence; synchronized runtime, OTA, effect, test plan and 92-topic overlay. New [reference model](../../tests/reference/operational_contract_models.js) executed in V8: {"commandAndPresetCases":24,"abstractOtaCases":6,"total":30}. This model checks abstract predicates only; color array is internal normalized form, not HA wire parser. The OTA model does not execute actual flash or bootloader. No actual HA/firmware PASS.

## Third pass and final static validation
At `92ef3731817ca54bf8089afbedf10a5c29758139` actual active files were checked with stored [decision checker](../../tests/reference/decision_consistency.js). [Results](DECISION_CHECK_RESULTS.md): all 92 research IDs, 51 feature scores/phases, 30 acceptance IDs, 38 risks, 11 effect gates, 34 HA cases, 123 explicit gate references, 15 nodes/32 edges, 7 partition records and two HA JSON examples passed selected structural/arithmetic rules. 8/8 negative document fixtures and 3/3 graph cycle fixtures rejected. The earlier checker caught the mixed risk column layout; R29–R38 now have separate severity/mitigation/gate. 30 abstract command/preset/OTA predicates passed in second pass. These are V8 runs of reference functions, not target, actual HA or CI tests.

At `162ba4145b5e4d1423045e1d0b051643d0bb8c9e`, scanned 38 active Markdown files for 249 relative link occurrences; all target paths existed. This simple pattern check excludes URL reachability, anchors and historical archive links; not full Markdown parser. Compared trees: original 59 blobs, current 66; 7 additions, 17 original files modified, no removal, numbered historical archive blobs unchanged. User's earlier V5 and LMA changes retained. Final reporting-only commit updates this report, architecture index and agent instructions, no further technical decisions.

## Commits
- [a980259](https://github.com/decopa-eng/Luma/commit/a98025920b5d62e6971618d7665b72a34d8ba73d) authority, scope/gates, risks.
- [23e7b54](https://github.com/decopa-eng/Luma/commit/23e7b549d4372cef6d65fc0688d920e42579f4e8) HA, operational and recovery contracts, model.
- [92ef373](https://github.com/decopa-eng/Luma/commit/92ef3731817ca54bf8089afbedf10a5c29758139) risk table normalization.
- [162ba41](https://github.com/decopa-eng/Luma/commit/162ba4145b5e4d1423045e1d0b051643d0bb8c9e) reproducible static checker and results.

Decision-document review completed within retrieved evidence and specified checks. Design issues found corrected; empirical and legal prerequisites still open. No claim of exhaustive independent line-by-line revalidation of every historical source, production correctness or zero residual defects. Next distinct phase is G1/G2a contract/SDK/trust/architecture implementation only with separate authorization.
