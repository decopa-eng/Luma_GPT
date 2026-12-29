# EV-HW-0080B — ADR0080 scope and qualification-tool reconciliation

Date: 2026-12-17. Baseline development HEAD `69c653bc29a09ffb00f92987f69f9b57e7e3828a`, tree `f94a0cec9fc2bb83a8b2d9f4cc4669dace307314`; base main `788281d82736f1366e82716bc2c2ded674fb725a`. No new hardware scope or permission decision. [ADR0080](../adr/0080-corrected-two-esp32-reference-boards.md) remains the authority.

## Corrected defects and evidence

- The old esp32 audit accepted minimum silicon revision 301 (excluded DEV-02 v3.0). The app parser could accept 299 or 301 on a directly supplied header; it checked only the highest reference revision. Active candidate requires min=300 and range coverage of **both** 300/301 in resolved sdkconfig and app header. The structural receipt lists the two reference revision bounds and explicitly states physical qualification NOT RUN.
- The partition CSV comment changed in ADR0080, but the checker still pinned old Git blob `cdce3013cbb2da3cfc0c893bfd1cf51c96458898`. Current exact CSV blob `2a15ed10c117b8bb3121b773546e9279099cd5e2` rechecked locally; seven entries, two 1,835,008-byte slots, size ceiling and all existing MD5/bounds checks retained. No partition layout change.
- Native CMake already rejects C3; runner already restricts to esp32. Audit CLI is now also esp32-only. Internal C3 parser/ECO7 fixtures retain historical portability coverage, not an active product target. Boundary test expectations now distinguish unsupported targets from missing SDK. README, agent rules, active decisions/feature/effect/roadmap/DoD/guard/toolchain wording reconcile to a single build target and two independently qualified physical boards; 92-topic research rows remain intact.
- Remaining **actual host integration** issue: existing VirtualBoard still treats DEV-02 as C3. Correct that independently with shared board-profile contract and affected regressions; generic architecture-specific fixtures are not automatically active-board claims.

## Real local execution, Windows partial source

Python 3.14.7, Node v26.12.0, Windows native shell. A staged subset of exact pinned blobs was retrieved via the authenticated connector. Independently calculated Git blob SHA-1 for all 19 unchanged inputs including original audit baseline: **19/19 PASS**; this is not a full checkout. Final local changed-file Git blobs:

| Path | Git blob |
|---|---|
| tools/audit_qualification.py | 4c765adf1110f49a3cfbb3bcea4051cafe866e89 |
| tests/qualification/test_output_audit.py | dffac5a17b6fae7530bb71cb7e75d329dcc8d74d |
| tests/qualification/test_audit_mutants.py | 0df2d634696556d078c72f65e70990486b9897a9 |
| tests/qualification/test_build_boundary.py | 7a03148ecb104c749408d1cf6d03d7e7dc4bac8e |
| tests/reference/decision_consistency.js | 11f26eaad2c63e297bb582917df05cf2b04f4ddb |
| docs/research/DUAL_RESEARCH_AUDIT.md | 6f4607f858eb586d4a6bb3dc7cb2d66766d7aef0 |
| docs/research/FEATURE_DECISIONS.md | f33cad1fb0ad6e9088770d91a1c4f52ec6cb0454 |

- **12/12 selected real Python unittest methods PASS** (3.671s): test_esp32_configuration_revisions, test_esp32_image_revisions, test_active_cli_scope, test_partition_faults, test_config_faults, test_image_faults, test_elf_faults, test_two_profiles_and_receipt, test_compile_faults, test_compile_and_metadata_extra_negatives, test_receipt_no_overwrite_or_failed_pass, test_map_and_placement_faults. Invocation: `python tests/qualification/test_output_audit.py OutputAuditTests.<method> ...` with the 12 names above. Inert fixtures only; no SDK image executed.
- **4/4 baseline negative controls observed** (old exact audit blob `6302f824592254f9d3b17c262336003ceef8b442`, new test source): config accepts 301/399; image accepts 299/399 and 301/399; old C3 CLI returns 1 instead of argparse exit 2; exact current CSV wrongly rejected for three distinct old partition checks. All baseline processes exited 1 as expected, not positive passes.
- `python tests/qualification/test_audit_mutants.py` detected all first eight exact checker omissions (including all three new scope mutations); ninth checkout-commit mutation could not execute the expected oracle because Git-for-Windows `git submodule status --recursive` failed with MSYS NtCreateDirectoryObject access denied, exit 66. Full command exited 1. The last receipt-overwrite case was separately rerun using only that exact unchanged case from the runner, **1/1 killed**; aggregate **9/10 killed, 1 environment ERROR**, not full-suite PASS. Separate actual checkout unittest also ERROR from the same Git submodule command; no policy bypass or weakening.
- Real native runner boundary subprocesses with IDF_PATH removed: esp32 exit 2 "IDF_PATH required", esp32c3 exit 2 "invalid choice"; neither output path created. **2/2** safe preflight negatives PASS. Full CMake boundary suite NOT RUN.
- Actual Node CLIs: `node tests/reference/decision_consistency.js` PASS, now 10/10 negative fixtures including restored C3 target and DEV-02 revision drift; final rerun after historical crosswalk annotation PASS. `node tests/reference/work_plan_consistency.js` PASS (16 packages, 225 tasks, 10/10 negatives); `node tests/reference/operational_contract_models.js` PASS (42 total). Preserved 92 research IDs, 51 F, 30 A, 38 R, 11 E, 34 HA, 15 nodes/32 edges, unchanged size/resource gates. Python AST parse of all four changed Python scripts PASS.

## NOT RUN / blockers

Full current C++ build/CTest registry (including newly authored prior reference_board_profile_test.cpp), guard, real CMake/Ninja/GNU map fixture, symlink/escape CLI test and CMake boundary negatives NOT RUN in this environment. CMake/Ninja/GCC/Clang not on PATH or inspected common install paths; WSL access denied. Direct Git remote DNS fails, Git submodule fixture denied by sandbox. Actual ESP-IDF 6.1.1 configuration/link/image/bootloader, per-board JEDEC/PCB/pin/power/flash security and recovery, full physical HIL, CI, HA/TLS, matched WLED A27, size/resource/latency/24h and all applicable release gates remain NOT RUN. No state, software or hardware safety rule relaxed; no flash/erase/provision/GPIO/release/merge/task DONE. EV-HOST-122 historical aggregate evidence unchanged. This increment is PARTIAL HOST_EXECUTION only; no raw archive asserted. The console results and exact commands above are the recorded evidence; the original staged source closure is not a full repository copy.

Next: reconcile VirtualBoard and its exact mutants with the two-board reference contract; restore a genuine compiler/build environment and repeat affected root/guard/native qualification. B02/B03/B05/B07/B09 and all applicable gates remain open.
