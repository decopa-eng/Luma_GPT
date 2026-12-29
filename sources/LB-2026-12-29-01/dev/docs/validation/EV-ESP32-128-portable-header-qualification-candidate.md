# EV-ESP32-128 — Explicit native portable header qualification candidate

Date 2026-12-17. Parent `89ee32cf16603b94c9ebf02311562188445f5b09` records EV-ESP32-127 actual Xtensa build/structural audit PASS at its prior tested source. This increment is **static manifest and source checks PASS; native compile/link/audit NOT RUN**. No SDK/toolchain change, product composition, physical operation, flash/release authority or gate closure.

## Why / candidate change

Native qualification previously compiled only the two first-party qualification TUs against four registered header-only component modules. IDF explicitly reported the other seven component directories lacked CMakeLists. The existing portable core is substantially larger than those two TUs. Extend the already authorized non-product compile probe so the actual Xtensa toolchain parses all implemented portable headers before incrementally wiring product composition. This is **parse-only header coverage**, not an assertion that every template body has been instantiated or all algorithms linked and executed.

- Register all seven previously unregistered header-only modules (`audio_dsp`, `control`, `lifecycle`, `network`, `platform`, `resources`, `storage`) using existing exact allowed LMA dependency policy. No new SDK/vendor dependency or module ownership change. The four existing registrations are unchanged.
- Qualification main privately requires all 11 implemented public modules and existing SDK log. Its native target manifest now explicitly names only esp32, consistent with ADR0080 and the unchanged top-level CMake boundary/runner. Historical C3 parser fixtures are unchanged.
- New `qualification_portable_headers.hpp` contains only pragma, comments and explicit includes of all 60 public component headers and 29 app-private headers. Existing native qualification entry includes it, with no added executed code. Two first-party source TUs remain the expected qualification audit inventory; actual runtime, native adapters, instantiations/link coverage beyond prior core remain incomplete.
- New static manifest checker verifies exact header inventory/order, component CMake registrations against dependency-policy.json, exact main registration and inclusion of the probe. Registered as a separate CTest group in unit and qualification projects. This is distinct from compiler-backed Architecture Guard and native source/link checks.

## Real local verification (managed Windows Python, exact isolated source subset)

Materialized the relevant source subset from EV-HOST-123 source ZIP. **94/94 unchanged source Git blob IDs** (all 89 existing headers, four previous component CMake registrations and policy) independently match the current input tree. Wrote the 13 candidate files in an isolated workspace. AST parse PASS for new checker. Executed `python tests/qualification/test_native_header_manifest.py`: **11 modules, 60 public + 29 private headers PASS**, 8/8 exact negative fixtures rejected (missing header, duplicate, foreign header, added code in probe, wrong component registration, omitted required module, historical C3 target, missing entry inclusion). Static scan of direct public `luma/` includes: 11 distinct cross-module edges, all allowed by current policy. This scan is not a compiler-based or exhaustive transitive guard.

Exact local candidate blobs (file / byte count / Git SHA1):
```text
firmware/components/audio_dsp/CMakeLists.txt 73 9c4b3e51595aaec66e4b8c15d8bbf2892a4ff756
firmware/components/control/CMakeLists.txt 73 9c4b3e51595aaec66e4b8c15d8bbf2892a4ff756
firmware/components/lifecycle/CMakeLists.txt 66 d13c061c250b74e48d60bc90058f49dff43d3f0c
firmware/components/network/CMakeLists.txt 66 d13c061c250b74e48d60bc90058f49dff43d3f0c
firmware/components/platform/CMakeLists.txt 66 d13c061c250b74e48d60bc90058f49dff43d3f0c
firmware/components/resources/CMakeLists.txt 66 d13c061c250b74e48d60bc90058f49dff43d3f0c
firmware/components/storage/CMakeLists.txt 66 d13c061c250b74e48d60bc90058f49dff43d3f0c
firmware/main/qualification_portable_headers.hpp 4051 d679cb243deabde37b2a77774eb7c82bf8fc6392
firmware/main/CMakeLists.txt 503 5856a898d52b2a7339c1041c2e4b7308064bfe4c
firmware/main/qualification_main.cpp 3014 09b65e36d15558f3a94b779d1d2ee188e5597bea
tests/qualification/test_native_header_manifest.py 4641 85fab4bd71961c98e7a736c155e723b25b4530c7
tests/qualification/CMakeLists.txt 1961 f5d6ca0212954b41a20f2b1710745513a7a53bf1
tests/unit/CMakeLists.txt 43769 9585af04794a3e6f1a4e3d59a5bab9d0835ce749
```

No local native CMake/compiler run, no current full host CTest/Clang/mutation rerun or package lock. EV-ESP32-127 result remains valid for its exact tested commit, not the new candidate. Next actual owner WSL checkout, static check, full qualification output-checker test/mutants and fresh native build/audit; capture first compile error if rejection. Actual native header parse, device admission, template instantiation and product link/runtime, full SDK/component/toolchain package lock, hardware/power/backup, HA/TLS/WLED/HIL/CI/release evidence and all applicable gates remain open. No task DONE.
