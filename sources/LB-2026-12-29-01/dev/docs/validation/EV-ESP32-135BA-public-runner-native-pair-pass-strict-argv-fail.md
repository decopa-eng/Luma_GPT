# EV-ESP32-135BA — Actual native pair PASS, strict first-party argv comparison FAIL

2026-12-29 · exact public Linux CI run [52486313033](https://github.com/decopa-eng/Luma/actions/runs/52486313033), source `1d7967f39e814277b9bf76f0d22df4c372964377`, tree `6a733ec545f691765d484d7c8c683603f9b59ce5`. Standard Ubuntu24 runner; separate host job still in progress when these two job outcomes were harvested. No paid runner, artifact upload, physical, native execution or release.

## Independent DSP repeat PASS

Job162373108954: 3/3 selected steps PASS, 15 batch +11 spectral fixtures and real ANSI research. Archive `Luma-EV135B-CI-DSP-Result-52486313033.zip`, 15,503 B SHA256 `8932cf3a6302016bdf2c1a03cb896614fdaacd2cf82d594b9b6280358409430e`, 9 entries/8 manifest hashes + CRC independently verified. Receipt SHA256 `fc2af5ca780d891edf989361d1bdab24d7813374138a0b0a3ad7836ec327e3a9`. Exact pinned vendor and source identities, all selected first-party inputs independently hash matched. 4096 complex bins, 8 admitted and 4 pre-vendor rejects, max1.6796875 LSB against5; max normalized energy tolerance fraction0.074095865252; ASan/UBSan/leak enabled. Repeat preserves EV135A bounded evidence; no AE32 or full-Q15 qualification.

## Successful native structural builds, strict comparative control FAIL

Job162373109102: 4/5 selected steps PASS, total optimization FAIL, 15+15+15 fixture tests and 21/21 actual CMake/CLI negatives PASS (no GNU preprocessor skip). Original evidence ZIP `Luma-EV135B-CI-Optimization-Result-52486313033.zip`, 69,025 B, SHA256 `1398090ea8e26cabcf188097f482ce6f8905ab1d2ee3183957b927f360a8fb9a`, 19 entries/18 manifest hashes and CRC independently verified. Comparison report SHA256 `12d7b7feb954345f345c2ce6a1ab16a17f708baf0be9c256516a335ece897c2d`. Source/SDK unchanged, pinned SDK commit 051e4c4eb20346e043cdd47bc388fde75ff8af63/tree798452144f9675ca32cd3700eac2f0b961da279a.

| Observation | Size profile | Performance profile |
|---|---:|---:|
| Actual native steps | 528/528 +143/143 | 528/528 +143/143 |
| Structural audit | PASS | PASS |
| Actual wall time (build only) | 24.762 s | 23.700 s |
| Unsigned app image bytes | 123696 | 132752 |
| Bootloader bytes | 25856 | 25856 |
| Direct archive inventory | 44 | 44 |
| App chip/revisions | esp32/300–399 | esp32/300–399 |
| First-party projected argv tokens (each of 2 TUs) | 196 | 194 |
| Marker occurrences (each TU) | 0 | 1 |

App image observed +9,056 B (+7.321%), boot unchanged including recorded hash. No signed/padded-size budget, runtime speed, CPU, memory, latency or product measurement. Both independent audit receipts present and bound: size5866 B SHA256 `53f6580680ed3254309afb8eae79e10d672cf896e62f13e42cbe53e3518322b1`, performance5907 B `765d5c9e91d5ae6f8247efe5cc6aff3166f0d3f98e4d44d71f22cbef3112788e`. Actual guard repair resolved earlier compile error.

Six controls true: same non-optimization resolved config/header projection (only two exact choices and two SDK aliases differ), specs, link response path view, structural inputs, SOURCE_DATE_EPOCH, archive inventory. **Strict first-party argv control false** (raw 196 vs195 including one explicit guard marker; projected 196 vs194). Actual raw cxxflags Base64 independently inspected: only own-build-root specs argument differs; its path view equal. Complete actual expanded argv not bundled, so exact extra tokens not yet observed. Isolated one-flag comparison remains FAIL, overall comparison remains FAIL.

Pinned SDK exact root CMakeLists.txt checked independently (Git blob c87bc17b38c49b5a2b619856c76098ae641e8ae8, 14747 B SHA256 `9e73134690cfad9bc81f145c00e955cd17392eac00d56d9c76af640811149992`, lines48–73): GNU size profile appends -Os then -freorder-blocks then -mno-target-align for Xtensa; PERF appends -O2 only. Prior EV135A raw -O2 failed compilation command confirms -O2 and absence of the two SIZE-only tokens; both unconditional -fno-jump-tables and -fno-tree-switch-conversion present. This is source-backed hypothesis for observed token-count difference, **not** independent actual raw -Os command verification. Next exact bounded per-row raw argv observation and separate explicit SDK-policy-bundle comparison while retaining strict one-switch FAIL. No broad filtering or relaxed numerical gates. B02/B07/B09 remain OPEN; no promotion/DONE.
