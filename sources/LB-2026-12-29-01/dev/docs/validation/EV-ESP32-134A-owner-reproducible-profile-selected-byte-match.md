# EV-ESP32-134A — Actual opt-in reproducible profile, selected image/ELF/archive byte hashes match

2026-12-22 · WP02.15/T01/T08 research. Exact Luma source `853703e741a901154b726f3a18423d5bce7dedb0`, tree `16e9d37d02d049de192ac7f4aeb4c965f865005d`, SDK `051e4c4eb20346e043cdd47bc388fde75ff8af63`, tree `798452144f9675ca32cd3700eac2f0b961da279a`, 28 recursive submodule status entries, checkouts unchanged. Original owner ZIP `Luma-EV134-Result-20261222-085011.zip` 61,944 B SHA256 `1b1b393d1ef36f975be543174ad3f3f7fe4cec2ec1e653c807fc8423a2a47f52`; 19 unique members, CRC PASS, 18/18 manifest names/lengths/digests independently matched. **5/5 selected actual steps PASS**. Three inert fixture groups 11+12+12=35 and actual CMake/CLI negative boundary 14/14; both independently built profiles pass structural/profile audit and opt-in comparison. Optional retained EV133 old-output diagnosis and its fixture NOT RUN (not requested); no relabel of historical comparison FAIL. Full host, other optimization variants, prior DSP and network experiments, physical/release NOT RUN.

## Actual isolated C/Picolibc/-Os/IDF-reproducible profile

Two clean native builds actual uninterrupted Ninja 528/528 +143/143 bootloader each, run 40.937/42.332 s, outer 87.608 s exit0. Both 5,844 B structural receipts SHA256 `6e2efbcb152d4cbbbd07da97f527edb64c40d4508a8c16e643c75c38e6e99411` and `fea63060a0bb75ba297f337f16d3647c1e290a6dd2554c67bc214d42d8afd1ed`; exact log/receipt/11 audit-field bindings verified. Comparison report 48,202 B SHA256 `e3cfb36f97c557e59077276e54553196c3322d540ae912b76b2b916eceb74ff7` matches manifest/summary. Actual resolved values in both: CONFIG_APP_REPRODUCIBLE_BUILD=y, CONFIG_COMPILER_HIDE_PATHS_MACROS=y, CONFIG_APP_COMPILE_TIME_DATE=n, CONFIG_BOOTLOADER_COMPILE_TIME_DATE=n. Both app/boot generated headers reported enabled macros value 1 and date macros absent; exact SDK/project/build debug-prefix and generated Picolibc specs argument verified in two first-party compile rows each. Printed profile JSON equals matching receipt observations. SOURCE_DATE_EPOCH absent and not manipulated. Canonical defaults remain off. 

## Selected output identities

Both app BIN 123,696 B (chip 0 rev300–399, unsigned policy headroom 1,436,060 B), bootloader 25,856 B, same as paired image sizes. **9/11 raw audited artifact records equal; all 44/44 direct component archive digest/length records equal** (11,832,954 B direct archives per build). Five selected output SHA256 examples:

| Item | Bytes | Equal SHA256 |
|---|---:|---|
| App BIN | 123696 | `51271c107279d2b5b59fc38d6d4fb9cdc2690c76e1a6b02902c2ab587a84f768` |
| Bootloader BIN | 25856 | `8d6a85fb53a5e0fba33d403b6bc0125837f1feef7914be8a35dc7acaafee2229` |
| App ELF | 3360524 | `b06a7dcb245756073bb2cb19123d8c6b64fe872883df3fe6eba2711403fe276b` |
| GNU MAP | 2596694 | `ca024a8cd1d4c0a60e3bdfd3cdf38566dbf0e9d9d971119bab1c0960b63c1d84` |
| Partition BIN | 3072 | `56b98f322ec59721381a4835cfa5b3fee6cbd8a4569137aa7bb1c2e374b207bc` |

Also equal sdkconfig, ldflags, OTA initial BIN, flasher args. Owner recorded hashes and verified structural/log binding only; raw ELF/BIN/MAP/archive files not bundled, not independently rehashed by reviewers. Exact comparison indicates selected ELF/image/archive byte identity within these two builds, not entire reproducibility or source authenticity. Compared with EV133 canonical (different build selection and later source commit with qualification tooling edits), app -64 B, bootloader -48 B are observed size contrasts, not isolated performance or product budget measurements.

## Raw differing diagnostic files retained

Only compile_commands.json (7,690,415 B both) and cxxflags (236 B both) raw records differ. Compile DB literal own-root diagnostic equal, 455 rows, 2,570 replacements each, digest `d39b83095ce8e56f37eadfdeee5cfcebc0334612ca225a8ca7e9481a605d52a4`; raw DB itself not bundled. Independently decoded and SHA256-recomputed both sets of exact raw response/specs Base64 in comparison report. cxxflags actual raw difference **exactly one -specs absolute own build-root argument** repeat-a vs repeat-b; no other byte difference. cxxflags diagnostic own-root view equal (one replacement), ldflags24B raw equal; generated specs 3,114 B raw directly equal SHA256 `abf36c1f57d16d1244ee064ca9ec82180a167fac34c3dbc281ba470703a556fc`. Thus opt-in comparison state OBSERVED/PASS, same_path_normalized_inputs_observed true, original strict same_inputs_observed false, SELECTED_BYTES_DIFFER (all audited raw files), selected_image_bytes_equal true, selected_elf_image_archive_bytes_equal true; no timestamps or raw byte normalization. No config/structural input difference, non-path profile inputs equal. Actual path explanation applies to EV134 raw response bytes, not incontrovertibly to absent historical EV133 response/artifact bytes.

## Remaining scope

T08/full reproducibility NOT ATTESTED (same exact environment/canonical source, two repeats selected only); no independent cross-machine builds, complete toolchain/component lock or signed output. No -O2/LTO, actual product composition, full GCC/Clang, AE32, target runtime, hardware, security acceptance, licensing/registry/release claim. EV133A bounded host ANSI PASS preserved. B02/B07/B09 remain OPEN, no DONE, promotion, physical/flash/provision/merge authority.
