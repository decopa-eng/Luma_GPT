# EV-ESP32-126 — Actual Xtensa ESP32 compile/link PASS; response-file audit rejection and scoped candidate repair

Date 2026-12-17. Tested source `a5c073c04aeb052270d31ca1f0f7871facea615e`, tree `4e3db81a998499fff07711b60a04cbf576c5c353`; evidence/source fix parent `d849633532d48c831a330147f4dd48d8d61c5cbc`. Actual ESP-IDF candidate commit `051e4c4eb20346e043cdd47bc388fde75ff8af63`. Main unchanged. Evidence class: **owner-executed native compile/link PASS, audit FAIL; agent local structural parser regression**. No device/release operation, product admission, gate or task DONE.

## Native result, preserved without relabeling

Owner uploaded `Luma-EV-ESP32-126-NntRjK.log`; Library rendering reports 223,632 bytes, 32,518 lines; agent independently read original local same-name Downloads file, 223,632 bytes, 32,518 split lines, SHA256 `9b0ff0ebb07b112d5872ae9a85f1bfb1a484b610a81c8a2050e4ff33ecfd9365`. Checked relevant raw lines (no repository copy of personal paths, download progress or SDK-generated flash instructions). Library first/last windows corroborate; no raw Library byte comparison claimed. This is owner-run evidence, not agent execution or complete toolchain package hash verification.

| Stage | Actual outcome |
|---|---|
| SDK candidate commit check and official tool manager | PASS in log; installation of Xtensa GDB 17.1_20260402, Xtensa compiler esp-15.2.0_20251204, esp32ulp-elf 2.38_20240113, openocd-esp32 v0.12.0-esp32-20260831, esp-rom-elfs 20260528 and esp-clangd esp-21.1.3_20260408 reported. Existing separate RISC-V installations not independently inventoried. |
| Environment activation | PASS; Python dependencies OK, compiler identification GNU 15.2.0 C/C++, ASM GNU |
| Canonical runner preflight | PASS per runner control flow and pinned printed Luma/SDK commit IDs |
| Native CMake configure and generate | PASS; 17.3s / 0.6s project; bootloader configure 15.2s / generate 0.2s |
| Actual two first-party C++ TUs | PASS; [501/512] qualification_main.cpp, [502/512] qualification_core.cpp |
| Native C++ ELF link | PASS [507/512], `luma_qualification_not_product.elf` |
| Real ESP32 application image | Generated; 0x1d970 = **121,200 bytes**, SDK smallest partition 0x1c0000 = 1,835,008 bytes, 0x1a2690 = 1,713,808 bytes / 93% free (qualification binary only, unsigned size, not production RAM/flash or signed/padded acceptance) |
| Real bootloader ELF and binary | Linked and generated; 0x6530 = 25,904 bytes, SDK 0x6ad0 bytes / 51% free; separate nested 143/143 steps |
| Actual project build | SDK completed 512/512 steps; project build complete |
| Canonical output audit/receipt | **FAIL** `qualification build succeeded; output audit rejected: unsupported compile command`; runner_exit=1. No PASS receipt; no later ELF/image/partition/map/placement structural acceptance claimed. Resolved sdkconfig predicate completed before compile-command rejection per auditor control flow. |

EV-ESP32-125 missing compiler FAILURE preserved; its environment obstacle is resolved for this owner run. EV-ESP32-126 native compile/link evidence supersedes NOT RUN only for the pinned qualification sources, not full product RuntimeRoot/other native adapters. No flashing, device testing or release authorization.

## Pinned SDK analysis (candidate correction, actual response bytes not yet available)

The rejecting old predicate disallows any `@` token or shell operator in the first-party compile database. The official exact SDK [toolchain.cmake](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/tools/cmake/toolchain.cmake), blob `d31f276affef1aecafc786452603df4f22c0cc21`, constructs build-local `toolchain/cxxflags` and `toolchain/ldflags` response-file references. [toolchain_flags.cmake](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/tools/cmake/toolchain_flags.cmake), blob `cd273040fdb01baebc2ce5dcc93f58498d73dc62`, writes flags as text and prevents recursive self-reference; files may initially be empty. This provides a concrete SDK-specific explanation consistent with the rejection. The owner log does not include the exact compile row, response contents or final Ninja link command: the actual offending token is **not independently observed yet**.

Scoped host-only checker changes:
- Expand at the original argv position only exact build-root SDK `toolchain/cxxflags` for compile, and `cxxflags` / `ldflags` for link. Exact absolute and same-build canonical relative role names only, each at most once; output directory already resolved, same cwd, existing bounded local reader rejects symlink/path escape. Reject unknown paths, nested or comma-forwarded response references, shell operators, backslash-escape ambiguity, non-ASCII/control bytes, malformed quotes, duplicate roles and inconsistent raw hashes. Permit empty SDK flag file without relaxing existing nonempty artifact checks. Use conservative ASCII quoting/whitespace subset; unsupported actual syntax remains FAIL until studied, never arbitrary file execution.
- Hash actual response-file bytes in the output receipt's existing SHA256 map; same file must be consistent across first-party TUs and link during audit. Preserve effective last C++20/-Os, no-exceptions/RTTI, explicit source/marker, compiler SHA256, link output, existing partition/image checks; check wrong-target C3 ROM strings in expanded ESP32 link arguments too. No SDK/firmware/target flags changed, no receipt fabricated. Trusted-build structural audit only, not executable/image authenticity proof.

## Real local regression, candidate source

Prepared a six-file isolated subset of the exact EV-HOST-123 source, changed only three Python files. Python 3.14 Windows managed execution:
- AST **3/3 PASS**.
- First actual selected run **15/16 PASS, one environment ERROR** (`test_missing_and_escape_cli`: symlink creation WinError 1314 privileges; no silent skip or weakened escape check).
- Subsequent explicit selection excluding that test and two not-invoked actual Git/Ninja tests: **15/15 PASS** (4.351s), including three new response-file test methods. `test_actual_git_checkout`, `test_real_host_ninja_link_shape` NOT RUN in candidate local invocation.
- Four new mutant cases isolated and executed: duplicate response admission, nested reference admission, inconsistent response hash ignored, response argument order changed. **4/4 exact assertion detections**. Previous 10 mutants historical EV-HOST-124 PASS, full updated 14-case mutation script not run locally; do not claim full suite PASS.
- Local modified file SHA256: auditor `5b61e01a4310ef8268c1ff1809033f90e84e423f75fc78212e9ea4b395435bcd`; test_output_audit `303a699ff9d7bc2c728c8d6fc9f5c44aa996aa9918c138c95c370800c8d4abaf`; test_audit_mutants `f4fef1fe547a1ef704ae5a298e3deb3cf97df5954dc74af6fca879c9fda699f2`.

Next: owner WSL full 18 structural tests + 14 mutation cases, fresh canonical native build with these checker sources, capture exact first-party compile rows, two toolchain flag files and final Ninja link rule (read-only) if any output audit rejection remains. No raw firmware execution, no flash. Current remainder of GCC suite/Clang, actual output audit, target-specific source dependency graph, SDK/toolchain hash lock, firmware product composition, device inventory/pin/eFuse/power, resource measurements, two independent HIL/HA/TLS/WLED comparison, CI and signed/padded/release gates remain OPEN/NOT RUN as applicable. No change to acceptance criteria.
