# EV-ESP32-129A — Actual owner WSL batch, native + GCC + partial provenance PASS

Date 2026-12-20. Evidence classes: **OWNER_EXECUTION / HOST_EXECUTION / NATIVE_COMPILE_LINK / STRUCTURAL_OUTPUT_AUDIT / FLAT_DEPENDENCY_AUDIT / PARTIAL_TOOLCHAIN_PROVENANCE**. All apply to exact tested source `2ae2ea942e51dd88ae692e117aec87cbddac2129` / tree `1dc8bc63e0f1a85cab67b20f1edae1b379b52d4b`, SDK `051e4c4eb20346e043cdd47bc388fde75ff8af63` / `798452144f9675ca32cd3700eac2f0b961da279a`. Both remote commit/tree pairs verified, 28 SDK recursive submodule statuses and source+SDK checkouts reported unchanged; 496 tracked Luma input files. No change of scope, authority or any product gate.

## Raw original evidence and independent reconciliation

Owner local original `Luma-EV129-Result-20261220-200422.zip` 81,786 bytes, SHA256 `52f68499e8d212ae2aae47bd797be8865ce6e6006d00800b5fd8411cee484e73`, 12 unique members, ZIP CRC PASS, exact 11/11 manifest digest+byte count checks. Nested `host-evidence.zip` SHA256 `82aa0b0cdae7b5c57b08e3d3b5b3d757f6f1c3b84b1b62db2f9cd8015ba7df3a`, 24 unique members, CRC and 23/23 exact SHA256SUMS coverage PASS. Agent independently read owner local original, not a separately materialized attachment byte comparison. No raw log paths or output binary committed. Source Git blob identities independently compared with exact remote tree for **94/94** observed first-party inputs, and SHA256 independently matched actual receipts (90 headers incl probe, private native SDK .inc, 2 source cpp, partition CSV). Native receipt digest and compile DB/CXX response hashes exactly match guard receipt. Native raw ELF/BIN/map/DB/response bytes are not bundled; no independent rehash of those raw artifacts.

Batch `status=PASS`, all four required steps exit 0:

| Step | Actual wall seconds | Result |
|---|---:|---|
| Partial toolchain cache/path audit | 17.936 | PASS |
| ESP32 compile/link and structural output audit | 55.629 | PASS |
| Native flat dependency audit | 1.320 | PASS |
| GCC full unit and separate qualification | 2207.616 | PASS |

## Host actual full GCC (not Clang or HIL)

G++ Ubuntu 15.2.0, x86_64-linux-gnu. Unit registry 184 unique, normal 96/96, guard 2/2, mutation registrations 86/86. Standalone qualification 11 registrations (9 normal + 2 mutation), all 11 also in unit registry. Actual **195/195 executions; 184/184 distinct registry names**, exact JUnit name coverage, no failures/skips/disabled. All 90 actual first-party compile command rows (88 unit + 2 separate qualification) have C++20, -Os, disabled exceptions and RTTI, -Werror, ASan/UBSan, no sanitizer recovery, frame pointers retained. GCC actual compiler-backed host guard 88 TUs / 606 observed cross-module/public edges (EV124 88/592). EV124 96/179 unique tested -> EV129 184/184, five added registrations.

Actual x86_64 pre-attach root fixture: graph 8168 bytes, resident proof 8205 bytes, two denied allocations, zero actuation; reference checksum `3eddbd750b7b18b1`. 7/7 exact core mutation detections in both suites, static manifest 10/10 and real CMake boundary 10/10 twice. New native dependency fixtures 24/24 and evidence batch fixtures 3/3 twice, toolchain/host runner/old structural audit registrations PASS. Pinned source suite definitions contain 18 audit tests, 14 exact audit mutants, 14 toolchain tests, 9 host runner tests; CTest truncates some testcase stdout at 1024 bytes (13/86 mutation testcase output entries), so passing registration is not independent raw per-case output count for every test or entire mutation set. Earlier Windows environment errors remain historical; exact new GCC full registrations now pass. Clang path absent and explicitly NOT RUN. Host guard does not cover actual SDK-conditioned direct native edges or link policy.

## Native actual ESP32 compile/link and structural audit

Xtensa GNU 15.2.0, actual **528/528** unique sequential native build steps; **143/143** actual bootloader steps. First-party qualification main and core compiled (steps 517 and 518), CXX executable link 526, BIN generate 527, size check 528. Actual C++20/Os/no exceptions/RTTI conditions accepted by canonical audit (raw compile commands/response bytes not present independently). Target esp32 only, SDK candidate exact. Qualification entry includes RMT TX/I2S std private SDK .inc with 46 compile-time type/declaration assertions; its actual native compile and flat presence prove declaration compatibility for those exact assertions, not actual device calls or driver semantics. Concrete pre-attach composition code linked via qualification build; no native execution or ESP32 runtime memory measurement.

- App 123,760 B (+2,560 B vs EV128 121,200); bootloader 25,904 B unchanged, structural bootloader slack 27,344 B (51%).
- 7 rows, partition end 4,128,768 B, app slot 1,835,008 B / raw free 1,711,248 B (93%); audit unsigned candidate envelope remaining 1,435,996 B. Not signed-padded or product image gate.
- Image/resolved revision bounds 300–399 and declared DEV-01 301 / DEV-02 300 covered by header; not separate physical board qualification.
- 11 output SHA256 recorded by canonical receipt. Native guard binds receipt SHA256 `0766c00dec6a6b4ff6a1a15d76db0ee82d5a25679591efbd69346d0cc2231776`, compile DB `0ce82eaa5b0186c662b99cce559d6b65f6d8f225cc20f7ac93dabf4889d771e3`, CXX response `5b32b1126eedfec14464951d4eab100fb46f17fa7646b8963c45547c550bfec7`, Ninja dep DB `23d5686c6eb20df422961c828383439692d3a1d6b20c12c970dab1d3424921d9`.
- Entry 325 total dependencies, all 90 first-party header inputs (60 public + 30 private incl portable probe) and separate native SDK .inc; core 245 dependencies / 53 first-party headers, no SDK .inc. Header hashes independently matched. Flat closure only: native direct include edges, actual symbol/reference ownership, link reachability, full ABI, native runtime/ISR/driver behavior, ELF-to-BIN equivalence and full bootloader/signature verification remain NOT RUN/NOT ATTESTED.

## Actual partial toolchain package provenance

SDK tools manifest Git blob `cb3c9af548a60af831b01b6032d7e3e87b5e97bc` independently matched pinned source (47,179 B, SHA256 `aa4269374b34b2e53838f3cc0c8fe05cd34d4251dba3fa2e978ce285bc167b86`). Six required linux-amd64 ESP32 package archive identities exactly match manifest and installed version directories exist: xtensa GDB 42,655,871 B; Xtensa compiler 180,530,004 B; ULP 11,138,071 B; OpenOCD 2,677,335 B; ROM ELFs 4,902,355 B; esp-clangd 17,077,740 B; total 258,981,376 B. Selected GCC and G++ driver files each 422,608 B, archive member/installed/PATH SHA256 `f556eb8b42ff8c0bb748243afa391a216b3482b7d3724e5c2aa6870952b76b74` matches native canonical compiler receipt. CMake 4.0.3 and Ninja 1.12.1 optional pinned archives missing; active system CMake/Ninja outside IDF tools root have respective observed hashes `6e1dccda39845415d68eabb934c598998949c99ec4668625d571aee1827b05c7` and `91e9548850cda2799facfdaa7abe33f9e978832f85e98212255708a7bbe437f2`, NOT BOUND to SDK archives. Three other on-request tools not observed. No claim of entire installed tree, compiler support files, actual OS/Python packages, component SBOM, full ABI or full package lock.

## Disposition

B02 remains OPEN for full installed/package/component lock, ABI comparison, ESP-DSP/managed components, native product composition/link and final release qualification. B09 remains OPEN for actual native direct source edges, link boundaries and CI/merge enforcement; GCC host registry gap from EV124 resolved for exact candidate. Next independently authorized work: target compiler trace-based direct edge guard, native symbol/ABI evidence, and bounded compiler support-file provenance. Owner action not required for source/fixture implementation. No physical/board/HIL/production execution, flash, device provisioning, release, merge or DONE credit. Main unchanged.
