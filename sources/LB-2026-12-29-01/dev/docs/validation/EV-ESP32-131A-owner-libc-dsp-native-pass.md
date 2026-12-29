# EV-ESP32-131A — Actual owner libc, DSP and native artifact-depth qualification

Date: 2026-12-21. Classification: **actual focused owner WSL compile/link and static artifact analysis PASS** for the exact candidate below. No device execution, product runtime or release acceptance.

## Chain and bounded batch

- Original owner archive `Luma-EV131-Result-20261221-141315.zip`, 94,831 bytes, SHA256 `8d36fc600756e17ea40cc9680638492824d88659ceaf8dc5ba6bf145281259b4`: 44 unique ZIP entries, CRC and 43/43 declared length/digest comparisons independently PASS. No raw ELF/BIN/map/object artifacts included; results and logs are owner evidence, not independent rebuilds.
- Luma source `e2b8b908a11c6bfecf84e59986634513d2a5987c`, tree `cfcac044c3b1803694420363ef85a83926d1c5c0`; SDK ESP-IDF v6.1.1 commit `051e4c4eb20346e043cdd47bc388fde75ff8af63`, tree `798452144f9675ca32cd3700eac2f0b961da279a`; 28 clean-prefix recursive submodule status entries; source checkouts unchanged. Independently matched 95 first-party source/header/probe/policy input digests and the six libc-comparison source/probe/partition inputs against exact candidate material; all compared overlapping hashes and native stdout/stderr hashes agree.
- **18/18 selected steps PASS**: 17 required plus supplied DSP. Ten fixture groups (audit mutants, build boundary, DSP, libc, header manifest, image, research batch, runtime archive, output audit, ABI); libc comparison, canonical receipt, external DSP link, native flat/direct/symbol/runtime/image audits. Full host GCC/Clang NOT RUN for this source; preserve EV129A full GCC and EV130A focused evidence without extrapolation.

## Same-SDK libc comparison

| Observation | Explicit B/Newlib 4.5.0 | Canonical C/Picolibc 1.8.10 |
|---|---:|---:|
| Native progress | 523/523 | 528/528 |
| Bootloader build | 143/143 | 143/143 |
| App image bytes | 139,552 | 123,760 |
| Bootloader bytes | 25,904 | 25,904 |
| Unsigned policy headroom bytes | 1,420,204 | 1,435,996 |
| Object ABI record | 160 bytes, 40 LE words | 160 bytes, 40 LE words |

Same compiler driver SHA256 `f556eb8b42ff8c0bb748243afa391a216b3482b7d3724e5c2aa6870952b76b74`; Newlib preflight archive 8,415,358 B SHA256 `0049c2b74b955b0973e6891708b31d171bbe7fc76e80e3d3051079c57ce0c428`. Both native logs complete; source/reference build inputs match. All 31 comparable layout fields equal, no observed layout difference; records independently reconstructed from reported words and hashes, not raw object extraction. Exactly five reported configuration differences (`CONFIG_LIBC_NEWLIB`, `CONFIG_LIBC_NEWLIB_NANO_FORMAT`, `CONFIG_LIBC_PICOLIBC`, `CONFIG_LIBC_PICOLIBC_NEWLIB_COMPATIBILITY`, `CONFIG_NEWLIB_NANO_FORMAT`). App size difference B−C = +15,792 B (+12.76% vs C); equal bootloader length does not imply equal bytes (hashes differ). Unsigned app limit is 1,559,756 B, necessary only; signed/padded and full bootloader validation NOT RUN. No alternate-B flat/direct/symbol/image or actual runtime-archive owner audit; installed archive presence is not link provenance. Runtime/binary ABI equivalence and candidate selection NOT ATTESTED. Canonical C remains unchanged.

## Isolated ESP-DSP v1.8.2

Exact tag object `7a0f3edf86dd530f7a7f42a4b54eb04a0cd57384`, commit `a53a0756833c045311ea1d79a2badf495cdfde4c`, tree `f68540c0dfc7b312e8b750b3e1916b7634e6268a`. Independent receipt/log checks: 686/686 native progress, 143/143 bootloader, 116,704 B app; all six retained vendor address witnesses, five ANSI archive object owners and one AE32 assembly object owner. No FFT execution; 512-point caller-arena candidate (3,072 B) is not a measured runtime allocation or algorithm result. No timing, numeric equivalence, runtime stack/heap, licensing redistribution clearance, product integration or hardware acceptance.

## Canonical C boundary/ABI/reachability re-observation

Core 245 flat dependencies, 53 first-party headers; entry 332 flat dependencies, 90 first-party headers plus private API and ABI probes. Direct compiler trace: 145 observed first-party edges (131 distinct), 62 cross-module observations, 28 external observations (20 distinct). Core 53/23 cross-module and entry 92/39. Picolibc object ABI 160 B SHA256 `7d1bdc8d3450e2e2f7be635c02091a7365671f4dab135f2efc3c6a9d3c8123c2`, same as EV130A. app_main object/linked 340/304 B; composition 682/662 B; two relocation witnesses (.literal.app_main offset 68/type 1 and .text.app_main offset 181/type 11). Named restrictions absent within the audited scope; not full machine call graph, execution/I/O or complete native product closure. Board revision range 300–399 covers recorded reference revisions 300/301; no physical qualification.

## Canonical C selected runtime archives

Pinned Xtensa package 180,530,004 B SHA256 `3d50f5cd5f173acfd524e07c1cd69bc99585731a415ca2e5bce879997fe602b8`; SDK tools manifest Git blob `cb3c9af548a60af831b01b6032d7e3e87b5e97bc`, SHA256 `aa4269374b34b2e53838f3cc0c8fe05cd34d4251dba3fa2e978ce285bc167b86`. Five installed driver/archive files match tar member hashes: G++ 422,608 B, libgcc 693,578 B, libc 8,722,584 B, libm 1,452 B, libstdc++ 30,687,224 B. Four observed map archive paths match; LOAD row counts 4/2/1/2 respectively. libc: 16 observed member names, 159 nonzero-size input rows, 156 also nonzero address; no nonzero-size rows for the other selected archives in this bounded observation. No unresolved standard-runtime references reported. Representative selected archive provenance, not exhaustive link inputs, member implementation/driver execution, full SDK/toolchain lock or runtime ABI.

## Canonical C ELF-image mapped-section bytes

Receipt SHA256 `a84ec97fe9ed678956fd597e8d2b5b8bad8abd53a1490e8d53c103190c56db55` independently matches runtime and image audit references. BIN 123,760 B SHA256 `dcdae2ab1f9c092ba39f180c84988b21e095347a505fd3be25234c2577e13d49`; eight selected file-backed sections in six load segments: 123,640 section bytes (123,608 unchanged + 32-byte permitted app descriptor ELF SHA insertion), four zero word-padding bytes, zero MMU-alignment/tail padding bytes. Four NOBITS sections excluded. At image offset 176 / section offset 144 the ELF field was zero and the inserted SHA256 is `c35978ade37fcf6ad18357bf168bb12b5ce7719731779794d01ac1d0dd2502a0`. Chip 0, rev 300–399; unsigned headroom 1,435,996 B. Only bounded mapped content equivalence; complete serializer/generator authenticity, bootloader content and signed image NOT ATTESTED. Structural receipt's original full-equivalence limitation remains intact.

## Remaining gates

B02/B09 remain OPEN: complete dependency/toolchain/registry lock, managed MQTT/cJSON and integrated TLS/PSA/HTTP/WS candidate link proof, numeric/runtime/performance evidence, product composition, full SDK transitive guard and CI. All existing applicable physical, security, acceptance, release and authorization constraints remain unchanged. No DONE, flash, provisioning, pin actuation, product execution, merge or release. Prior evidence preserved.
