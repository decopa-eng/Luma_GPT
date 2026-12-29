# EV-HW-0080C — Reference-board source integration (STATIC REVIEW, C++ NOT RUN)

Date: 2026-12-17. Prior verified development HEAD `3bc667d68dea1e9eb649569baff04278351329d5`, exact tree `dff2d98ae95db220b7493a955110f11e8d72a3fe`; ADR0080 scope, permissions and gates unchanged.

## Direct impact and source changes

Authenticated connector inventory read **287/287** tracked C/C++/JS/Python files under firmware, tests and simulator with returned blob SHA matching the pinned recursive tree. Matching call-site inventory: DeviceCapabilities used by qualification core and its generic tests, VirtualBoard/BoardProbe by the simulator unit test and exact mutant harness. No other VirtualBoard or BoardProbe consumers found in that enumerated closure. Legacy generic SoC inventories and historical C3 core fixtures remain explicitly non-product evidence. Generic portable OTA codecs/admission/install/recovery fixtures still include historical C3 labels; no native product composition is authorized as complete. Do not globally mutate their signed format/recovery semantics without broad actual regression and the native verified board/profile trust binding at the active composition boundary.

- DeviceCapabilities now provides a distinct active board ID factory for both physical boards; only known IDs return esp32 inventory and no qualified pin or heap observation.
- VirtualBoard delegates observed profile/family/revision/flash/JEDEC/crystal consistency to the shared reference_board_profile contract instead of duplicating obsolete C3 DEV-02 logic. Alias ReferenceProfile to ReferenceBoardId. All prior epoch invalidation, heap freshness and GPIO veto preserved. The simulator remains non-actuating, synthetic, not device authentication.
- Native qualification entry no longer includes a C3 branch and requires resolved revision bounds accepted by the same shared common_image_revision_candidate predicate. Bounds checked before narrowing. No hardware writes. Existing output audit from EV-HW-0080B remains an independent check.
- Tests authored/updated: two fixed independent board identity facts, swapped profiles/probes, wrong chip/rev/size/JEDEC/crystal, invalid-epoch/reprobe/freshness and 512 GPIO veto cases; capability board-ID exhaustive 256 values; three additional common-image range cases (total 282 planned cases); eleven exact VirtualBoard mutant anchors including family, major/minor revision, flash, profile, JEDEC, crystal and existing epoch/GPIO/observation negatives. Isolated mutant folders avoid contaminated headers. These new C++ tests and mutation executions are **NOT RUN**.

## Actual validation

Python 3.14.7, Node v26.12.0. Local one-off source inventory script initially failed because its own revision text conversion produced 31/30 instead of 301/300; corrected formula major×100+minor and reran. Final static checks: **2/2** independent C++ profile literals vs pinned machine JSON incl JEDEC/flash/crystal, **11/11** unique exact mutant anchors and expected exit assertions located, active native/simulator scope strings and delegation inspected. Mutant runner Python AST parse PASS. No C++ compilation, mutation killing or runtime test credited. The existing Node `tests/reference/dual_platform_models.js` was actually executed: 18 synthetic DSP cases, 3474 FFT bin checks, 1792 signed24 vectors, 16 wire scenarios and 8 affinity scenarios PASS, max absolute bin error 0.000038215976223812975; historical portability/reference oracle only, not actual DSP/ESP32 timing or DEV-02 C3 qualification.

Final locally hashed edited source/doc bytes:

| Path | Git blob |
|---|---|
| firmware/components/contracts/include/luma/contracts/device_capabilities.hpp | 7c412aec13173f49de12e57c7f9e77e151109042 |
| simulator/include/luma/simulator/virtual_board.hpp | de7d9b1bb3e9aeaf99353fb9801ff87e69cb1fcc |
| tests/unit/virtual_board_test.cpp | 815955215cc663380897af455e1eee492e4e1ef8 |
| tests/unit/device_capabilities_test.cpp | 1d27a161925c52fc16b36bc1ccbe01325d28df69 |
| firmware/main/qualification_main.cpp | bb220db3a11b85c81e2fe9f7eaa705ecac2af5d5 |
| firmware/main/tests/qualification_core_test.cpp | 793abe352e1faac46c63f16d818bb861f65c07c1 |
| tests/unit/test_virtual_board_mutants.py | 5b8d5a406982357c88bee5f50485f43d5cb96b59 |
| docs/architecture/VIRTUAL_DEVICE.md | 0d74e20b2d2dc16aecbf4c8f9cad42e96e2150f3 |
| docs/architecture/MODULE_CONTRACTS.md | 057a33b93547cc0e8558ff0a44b36cfe750d0887 |
| tests/unit/reference_board_profile_test.cpp | 9d188b5b7d187ce3bae096ef17c3b0c5df4fc9ae |

**NOT RUN**: compiler-backed C++ tests (reference_board_profile_test, device_capabilities_test, virtual_board_test, virtual_board_mutants, qualification_core_test and core mutants), full host/Architecture Guard, actual ESP-IDF CMake/config/compile/link/image, per-board physical qualification, CI, MQTT broker/TLS/HA, target resource/stack/timing/24h soak, A20/A27/A28/A29/A30 and release. CMake/Ninja/GCC/Clang not present in this shell; WSL access denied. Direct Git remote unavailable; previous exact EV-HOST122 evidence retained, not current test proof. No hardware operations, flash/release/merge, license/scope/budget change or task DONE.

Next: genuine compiler+SDK environment to run affected host/guard and non-actuating esp32 qualification; active native OTA install/reconciliation must use qualified per-board profile and reject wrong target before mutation, while preserving generic legacy signed-format research. Do not treat source-only candidate as active product qualification.
