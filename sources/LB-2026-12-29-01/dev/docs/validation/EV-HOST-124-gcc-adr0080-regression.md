# EV-HOST-124 — Actual GCC 15.2 host regression after ADR0080

Date 2026-12-17. Evidence class: **PARTIAL HOST_EXECUTION (owner-executed, agent-verified raw local archive)**. Tested source commit `a5c073c04aeb052270d31ca1f0f7871facea615e`, tree `4e3db81a998499fff07711b60a04cbf576c5c353`; evidence-only successor `44b4be68790d40bcaacd2cb6e9fcadb744f3fa2e`. Main unchanged. No source changes in this evidence increment.

## Provenance and artifact integrity

Owner ran the prepared `Luma-EV-HOST-124.py` runner (prepared script SHA256 `9cc708bcbfa2e6fe58aec80722aa41a57d6450aa25626234c62433374f4b160e`) in Ubuntu WSL with jobs=3 against the EV-HOST-123 pinned source ZIP. Result reports exact source SHA256 `ade96aa451ee5b03699d752625df993d39bc02ddad9711055b1dc51873c16c22`, 470/470 files, 69/69 tree identities, unchanged source after execution. Source ZIP is a Git tree reconstruction, **not an authenticated checkout**. Result archive `Luma-EV-HOST-124-Result.zip`, 31,643 bytes, SHA256 `787d0705c95ef796d3dda57c12657b25a977a1ba9bb2b9d5c0229aa685220f37`, 28 unique entries, ZIP CRC PASS, manifest covers exactly all other 27 entries, SHA256 27/27 PASS. Agent independently read the original local Downloads output (Library materialization encountered a workspace reservation failure; no comparison of its attachment bytes is claimed). All summaries below were cross-checked against command logs, exit/status records, compile databases and CTest registry. No logs containing local personal path names committed.

Actual toolchain: GCC/G++ 15.2.0 Ubuntu, CMake 4.2.3, Ninja 1.13.2, Python 3.14.4, Node 22.22.1, Git 2.53.0, OpenSSL 3.5.5 host. Both compile databases: 88/88 unit and 2/2 separate qualification translation units explicitly C++20 and sanitizer flags; sample command -Os, -fno-exceptions, -fno-rtti, -Werror, ASan/UBSan and non-recovery. Host unittest configured with LUMA_HOST_SANITIZERS=ON. No Clang installed. SDK environment indicator existed before runner deliberately removed IDF_PATH from host commands; idf.py not found in runner path; exact SDK checkout, tools, dependencies and actual native build remain unverified.

## Actual executed groups (exit 0, PASS)

| Selection / execution | Observed result |
|---|---|
| CMake unit configure; build device_capabilities_test, reference_board_profile_test, virtual_board_test | PASS; 2.123s focused build |
| CTest -R `^(device_capabilities_test\|reference_board_profile_test\|virtual_board_test\|virtual_board_mutants)$` | **4/4** (includes the ref-board and VirtualBoard integration and the exact mutant suite registration); 14.05s |
| Separate qualification host configure / build / full CTest | **6/6**; 14.41s test, includes build boundary, reference oracle, core, core mutants, output audit, audit mutants |
| qualification_output_audit | **15/15 Python tests** including actual Git checkout and native artifact *structural fixture* checks |
| qualification_core_mutants | **4/4 exact runtime detections** |
| qualification_audit_mutants | **10/10 exact checker omission detections**; supersedes EV-HW-0080B partial 9/10 for this newer tested source/environment, retaining earlier Git submodule ERROR as history |
| Full unit build `cmake --build <unit> --parallel 3` | PASS, 279.477s |
| Unit CTest -E `(_mutants($\|_)\|^host_include_guard$)` | **92/92**, 28.35s |
| Unit CTest -R `^host_include_guard$` | **1/1**, 124.54s; actual compiler-backed 88 TUs, 592 cross-module/public test edges |
| Node decision_consistency, dual_platform_models, operational_contract_models, work_plan_consistency | **4/4**, including 10 decision negative fixtures, 18 model cases / 3474 bin checks / 1792 signed inputs, 42 abstract cases, 10 plan negative fixtures |

Registry comprises 179 named unit CTest registrations. **94 distinct unit registrations actually executed in unit build** (92 normal + guard + VirtualBoard mutant). Separate qualification suite contains six names registered in unit registry; four overlap the already executed normal unit tests, two additional mutation names executed in the separate qualification build. Thus **96/179 distinct registration names have observed PASS across these builds**, **83 remaining names NOT RUN**. Not a 179/179 single-run or full mutation result. Direct VirtualBoard mutant registration exit 0; detailed per-mutant output was not retained because CTest LastTest.log was replaced by subsequent guard execution; no independent per-mutant count claimed from that overwritten log. Qualification LastTest.log retained exact 4/4 and 10/10 mutation details. Runner step tally 20 PASS (includes version and configure commands), 0 FAIL, 2 NOT_RUN (Clang and full-unit-mutation selection). No unsupported inference of physical quality from host success.

## Retained output archive manifest

```text
f66cc22cae5919433d02fa07de2c7ad6b43c9be82d5d216781376dd4979fe95e  direct-build.log
a022b6cffb24fb84b77d5cb7ef3e407fc2ef67cdd5e80e37bd82b35cff624e6c  direct-ctest.log
cc551a3cb6c1fb63bceb8576feb581dd78d99a4e551ecc031d602cb1e65e8357  full-host-include-guard.log
2b9bfacd976e83cb1dccc5a7454678ae5e0c1fef9ae446b99a42f5280bac376d  full-unit-build.log
6400e7d997d3062175e08e2ff158cec1bc659f97bdc381f2964b37c4befef168  full-unit-nonmutation.log
221604807fba22bbd9e50eaa33a69d63f49e8b7ba83ba4a80f62e1537e5e666d  node-decision_consistency.log
875fa8a6fd31b1a0e449fdbd6456708c0fad1fcdb4d1385257449998e2064b22  node-dual_platform_models.log
cf2f56733734fa4f969b964d36ab21736644158aa21c006278c3657679fc9af0  node-operational_contract_models.log
82304995ef6c7165ac258792a413d5a37936db9075e82760e5b4f52376c4e71a  node-work_plan_consistency.log
c1ba033178d2db16089515cd8d802244d7e3f95ec7f844354971049a79d91bb9  qualification-CMakeCache.txt
825714dd22b9efe1fbac280a12dd0334f13e8438405050cedc9071502ae0d998  qualification-LastTest.log
23dd0ad0bf248c3542644eace5845222ce92ed073b68ad6be97af35719f68618  qualification-build.log
7987f087b29cf0841d454c3c700ab6739de833e37400b943470d674731793563  qualification-compile_commands.json
18ad4367daab4cc72bab46c9c9c451fda3a0b9b018ae6cbfe41843fa7a5f38b8  qualification-configure.log
c1cf2404b098bb73ed1d178bf664205fc2f0a86e30c706d4b42cbce36dd2aa1d  qualification-ctest.log
dd9bce880c955eb74aca1763b17a80b21885d58ea33672fbefd5398012d8311b  result.json
e04c65f36a18e11039c9519047655f1eaed052acfa6a7d559b23c7d18aa580a0  unit-CMakeCache.txt
10dc4a2ce5c63b781f3af9e1ced72ca839832b1f44b52dc63930c43ce4a18a05  unit-LastTest.log
f1b60a20aa704b3f26eabd159048b1482257109e8479be55f31952fe57b34b58  unit-compile_commands.json
cba0c420b6e841cc93b8a184fc2745433facc308ab6b8db8f46d7ea091ba276a  unit-configure.log
5dec84e3dc9a4590efeed0f7a6bc956b5e20ea6c1cf6bb6bed934f7eaf1c9ec8  unit-registry.log
33988c4e7c2e857aa1fc70ff3456e4a0bd6be8a2fdb64498f23c2a5b2d0d772c  version-cmake.log
52eea355bd00902e398128cf509f650a2bf6e35125532feb5a59f5e073edd716  version-gcc.log
f08b20ae94eb89a5c022e7e3326d4ad5daf4950543c2a6c0ba7bc443a46ac92d  version-git.log
98fe9a5d1884381d6d0e9cea0bcc664336fe4be9fa735c184e7ff9db21e00e83  version-gpp.log
2a22cf60d08306198fb9b549c8bf6ff97e4d52e1b41a3ef1bcc63cbe11414d6f  version-ninja.log
7b200bf6c46a794ee90077e9e8c8ed47d176e2f072c49f23df365a59c891dc24  version-node.log
```

## Remaining work

EV-HOST-122 full dual-compiler coverage remains historical, not current. Current host Clang and remaining 83 mutation registrations NOT RUN; no target build or CI, no hardware/flash/release or physical electrical actions. Native next step is **read-only identity preflight** for actual checkout of Luma and SDK candidate `051e4c4eb20346e043cdd47bc388fde75ff8af63`, before verified compile/link/audit with canonical build_qualification.py; exact archive alone is not equivalent to the required clean checkout. Remaining source guard, actual SDK resolved config/toolchain/link/image/partition proof, product RuntimeRoot/native owners, per-board pins/eFuse/power/backups, JEDEC/profile admission, resource measurements, WLED/HA/TLS/HIL and all physical/release gates remain open or NOT RUN as applicable. Do not mark task DONE or close B02/B03/B05/B07/B09, R30/R35 from this receipt.
