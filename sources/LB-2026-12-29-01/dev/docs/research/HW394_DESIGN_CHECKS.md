> **Historical V4 — superseded:** preserved for evidence only. Active requirements: [dual-platform baseline](DUAL_PLATFORM_BASELINE.md), [92-topic audit](DUAL_RESEARCH_AUDIT.md), [hardware](REFERENCE_HARDWARE.json). [Original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/HW394_DESIGN_CHECKS.md).

# HW-394 Rev4 — design verification ledger

Evidence base `dcbc4bd8678b31ea426807830ce74bdb69048d15`; proposed doc revision reviewed via `7df3b0938e7cee2fa5d8c820d62f816bb2562a66` before attaching final commit. This is a document/static arithmetic audit, not a device or production test.

| Check | Result |
|---|---|
| 92 crosswalk IDs | 92/92 consecutive, unique; original headings vs new adaptation labels distinguished |
| Feature decision arithmetic/acceptance references | 50/50; P0=20 P1=12 P2=7 P3=1 X=10 |
| Acceptance/risk IDs | 27/27 and 24/24 unique, no actual risk closed |
| Candidate pin uniqueness | GPIO18/26/25/33, no overlap; electrical verification NOT RUN |
| Flash CSV | 7 entries, 4KiB alignment, app 64KiB alignment, no overlap/out-of-range; two 1835008B slots; end 0x3F0000, 64KiB tail |
| Signed artifact target | floor(1835008×0.85)=1559756B; actual signed image NOT BUILT |
| SDK partition subtype source | pinned gen_esp32part.py lines 80–89 recognizes phy, nvs_keys, littlefs; lines107–108 app/data alignment; generator not executed |
| RMT source | 64 words/block, 8 shared blocks, no classic native RMT DMA; no S3 DMA staging in budget |
| Wire model | 8 counts×2 bit rates; 1.25/1.30µs, 350µs example reset; no measured FPS |
| Second pass | R22 corrected one shared preview subscriber; A03 P0 geometry rejection; F23 P0 preserved, removed from G4 |
| Release qualification | NOT RUN; no actual build, flash, eFuse change, electrical test, or independent human audit |

Remaining: actual SDK partition generation/target build, exact flash mode/frequency, qualified pin/LED/mic/PSU, internal/DMA heap, actual signed artifact, trusted browser bootstrap, output timing under Wi-Fi/I2S, storage/OTA interruption, backup restore. Security and physical safety remain gates. No requirement to buy a replacement MCU or support a matrix.
