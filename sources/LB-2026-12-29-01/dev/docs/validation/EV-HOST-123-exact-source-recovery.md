# EV-HOST-123 — Exact full source snapshot and available local regression

Date 2026-12-17. Tested development commit `a5c073c04aeb052270d31ca1f0f7871facea615e` (ADR0080 source integration), exact Git tree `4e3db81a998499fff07711b60a04cbf576c5c353`; main `788281d82736f1366e82716bc2c2ded674fb725a`.

## Full pinned source acquisition

Authenticated GitHub connector enumerated all 470 tracked blobs; each returned blob identity, UTF-8 byte length (5,067,760 total) and path compared to the recursive Git tree, no missing files. Local reconstruction used exact file content and Git object formula SHA-1("blob "+byte_length+NUL+data). Independently recalculated 470/470 blob IDs and **69/69 tree IDs** (including root, exact 100644 modes and Git directory order) from written local bytes. The calculated root is exactly `4e3db81a998499fff07711b60a04cbf576c5c353`. This solves missing full-source snapshot access for this pinned commit, not Git history/authenticated clone.

Local scratch archive `Luma-a5c073c04aeb052270d31ca1f0f7871facea615e.zip` = **1,852,636 bytes**, SHA256 **ade96aa451ee5b03699d752625df993d39bc02ddad9711055b1dc51873c16c22**, 470 entries. ZIP CRC PASS, all archived blob identities rechecked. Source only, no tools, SDK archives, firmware binaries, device dumps or release claim. Local receipt records all file SHA256 hashes; scratch durability not guaranteed. No remote duplicate archive or private data published.

## Real local regression from exact complete source

Windows, Python 3.14.7, Node 26.12.0. Every command below actually ran against the materialized source. Outputs captured separately outside the snapshot. Whole source tree paths and SHA256 rechecked unchanged **470/470 PASS** after all tests, and Python AST parse **93/93 scripts PASS**.

| Exact command / selection | Result |
|---|---|
| node tests/reference/decision_consistency.js | PASS; 92 research, 51 F, 30 A, 38 R, 11 E, 34 HA IDs, 15 nodes/32 edges; all 10 negative fixtures rejected |
| node tests/reference/work_plan_consistency.js | PASS; 16 packages, 225 tasks, 10 negative fixtures |
| node tests/reference/operational_contract_models.js | PASS; 42 abstract cases |
| node tests/reference/dual_platform_models.js | PASS; 18 signal cases, 3474 bin checks, 1792 signed input and historical portability models |
| python tests/qualification/test_output_audit.py OutputAuditTests.&lt;selected method&gt; … | **12/12 PASS (3.398s)**; same selected methods documented in EV-HW-0080B, including revision/config/image/CLI scope and exact partition pin |
| python tests/qualification/reference_oracle.py | PASS; checksum 3eddbd750b7b18b1, current 879236 (artificial fixture, not physical current), factor 11336 |
| python tests/qualification/test_recover_host_checkout.py IntakeTests.&lt;selected method&gt; … | **11/11 PASS (15.427s)**; actual local Git inert fixtures |

Intake selected tests: test_exact_archive, test_wrong_commit, test_wrong_tree, test_modified, test_missing, test_extra, test_ignored, test_masked, test_archive_changed_after_verification, test_source_only_cli, test_report_missing_duplicate_and_skip. The one real CMake inert orchestration test was not invoked. Direct git ls-remote DNS remains unavailable; distinct earlier test_actual_git_checkout using Git submodule command remains environment ERROR per EV-HW-0080B; no rerun claimed for that test. 9/10 earlier audit mutants retained as separate partial evidence. No complete full audit-mutants or full CTest PASS.

## Remaining blockers and next action

Full exact source availability is now demonstrated. No CMake/Ninja or C++ compiler accessible in current shell, WSL access denied; SDK v6.1.1 candidate not available for actual native configuration/link. All affected C++/mutant/Architecture Guard, actual native target, verified per-board hardware/OTA profile admission, TLS/HA/WLED benchmark/HIL, actual memory/stack/timing/24h soak, CI and release tests **NOT RUN**, all relevant gates remain open. Earlier historical EV-HOST-122 evidence preserved. No license/dependency adoption, physical operation, flashing, release, merge or task DONE. This is **PARTIAL HOST_EXECUTION** with exact source snapshot, not current C++/SDK acceptance. Next actual GCC/Clang compilation and selected direct/transitive regression first, then native SDK preflight/build on esp32 with independent two-board profile qualification, all safety and budget gates unchanged.
