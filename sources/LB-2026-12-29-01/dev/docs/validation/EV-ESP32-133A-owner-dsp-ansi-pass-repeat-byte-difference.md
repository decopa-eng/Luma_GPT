# EV-ESP32-133A — Actual HOST ANSI DSP PASS; canonical repeat builds PASS, comparison FAIL

2026-12-21 · WP02.11/.15, WP07.07/.08 research. Exact source `a24090daabec4ae08a2d6260548430bffed1febc`, tree `e47ba0e539581d218b18751376b9682d13ec0f10`; SDK `051e4c4eb20346e043cdd47bc388fde75ff8af63`, tree `798452144f9675ca32cd3700eac2f0b961da279a`, 28 recursive submodule status entries. Checkouts unchanged. Original owner ZIP `Luma-EV133-Result-20261221-221025.zip`, 69,059 B SHA256 `64772759a10c9230fc3dff64131fdc79bd2e377a3452f7d0171a98051c023938`, 20 unique members, CRC and 19/19 manifest names/lengths/SHA256 independently verified. Overall **4/5 selected required PASS, FAIL only repeat comparison**; owner actual inert fixtures 10+10+12 = 32/32 PASS, real DSP host PASS and both repeat native builds structurally PASS. Full host/product/network/target DSP/optimization/physical/release NOT RUN.

## Actual bounded ESP-DSP HOST ANSI

Receipt 21,075 B SHA256 `013ebc931a9dd652c49ac47c8e56aa885b84767ba25cb3f0d1a133b166870d60`, matches owner summary and manifest; step 7.645 s, exit0. Exact ESP-DSP1.8.2 commit `a53a0756833c045311ea1d79a2badf495cdfde4c`, tree `f68540c0dfc7b312e8b750b3e1916b7634e6268a`. Actual x86_64 Linux GCC/G++15.2.0, 11/11 process steps exit0 (six identification, three compiler, one link, one executable); ASan+UBSan flags and empty actual execution stderr, all 11 argv independently agree with raw log. Local two first-party bytes Git blob/SHA256 and four shim SHA256 match; raw harness JSON and stdout digest `3988089bcced2a73745a48f83777b53d89a870eb0e3216203e8e1bf0491c16ad` agree. Raw objects/executable not bundled, recorded digests only.

New depfile evidence independently reconstructed and hashed (1,116/493/629 B), ANSI/common/harness prerequisite occurrences 15/6/8, per-TU unique 14/6/8, total 29 occurrences, 28 per-TU unique, 16 path union (11 vendor, four shim, one harness). All recorded path digests match selected pinned inputs. ANSI `dsp_err.h` occurs twice in actual depfile; the EV133 correction is necessary and accepts repeated valid tokens while verifying each. Do not retroactively claim the EV132 missing raw depfile was independently observed.

Ten deterministic complex vectors N=512, component amplitude bounded +/-8192, independent direct DFT/N, predeclared 24 LSB research-only per-component tolerance:

| Vector | Max absolute error LSB |
|---|---:|
| zero | 0 |
| dc_complex | 0 |
| impulse_origin | 0 |
| impulse_shifted | 0.838243356767 |
| bin_complex | 0.971098798438 |
| bin_real | 0.981576509818 |
| off_bin | 1.536738560447 |
| alternating | 0 |
| low_level | 0.991322344346 |
| seeded_complex | 1.328125 |

10/10 vectors and exact repeated outputs PASS, bit reversal/canaries/invalid length/uninitialized checks PASS. Caller table lifecycle 0 wrapped memalign/free; re-init retains table; after deinit stale pointer/size observation, no free. Vendor-owned path one 1024 B 16-byte-aligned allocation and one free; repeated deinit does not free again. These are actual bounded host GNU ANSI results, not full Q15/overflow envelope, comprehensive allocator telemetry, target ESP32 AE32, performance/latency, product algorithm integration, physical measurement, release or license clearance.

## Actual repeat build experiment — two successful structural receipts, byte differences

Two fresh C/Picolibc/-Os builds from identical pinned source and SDK both exit0 57.985s/53.627s, actual Ninja 528/528 native +143/143 bootloader each (every index recovered), structural audit PASS. Repeat A and B receipts 5,844 B each, SHA256 `67ba68521da7f2b5927e2ad4fd9a2d2b043ff0c5ca7bbf877bd5548538b9f8b4` and `00087c67649eedfa2d8f654762f25d6fc6bf56c8e9fbba6e910609eb78f5c7e1`; both receipt/log bindings and all 11 audit-artifact digest links verified. Report 47,286 B SHA256 `a2a4d4e8ed6bd32a341bd59b81bc3561521860d78e0bf320c7a98a527b87e4de`; outer step 115.711s exit1. Both two first-party C++ TUs, same recorded compiler f556eb8b..., app 123,760 B chip0 rev300–399 unsigned policy headroom 1,435,996 B; boot25,904 B. Config-value and structural-input differences none; literal own-build-path diagnostic compile DB equal (455 rows, 2,116 replacements each, digest `942f0ff11325e07fe3cc142439de8d851c5d9ae87834e31abe89eb2d9272fc33`).

**Raw byte results: 5/11 differ and 44/44 selected direct component archive hashes differ.** Six equal raw items: sdkconfig, ldflags, MAP, flasher args, OTA and partition BIN. Differing items (equal sizes, different hashes):

| Item | Bytes | A SHA256 | B SHA256 |
|---|---:|---|---|
| app BIN | 123760 | 9cdd2a69d45b235d42090c902df6ff20d5587883f5efbb9f437b525efa194b92 | 375a7a7328491f778dc742abb68a65cee427750064754f36b62035498b9ce510 |
| bootloader BIN | 25904 | c847026c4b68ffe2ec697e34e97563c33f1a71581fadfa71e0ff4573e733d1f5 | 51d6a5355fca275d0dfa7aca25d6068449c33b94a9d8bc73b6051dab155e52bd |
| ELF | 3449748 | f5f60383d9b04fd02cbadf1d09116a308d1e6dc06ee03539391581c411a1f187 | 796c4bed324cb26a767ba35d17183e62c0e01c392a7a19a1a88ce815ffefbc56 |
| compile DB | 3934343 | 4d83e3896fc91e247c26b54e3e266afeac8c9a3a122b898a7933e578b1583b3c | 139bf1e5735f925e1c294ad7a15f44f4a6d0e6a9284f19abbfdf0ba62fbd96ee |
| cxxflags | 228 | b0bee933d8d00b9f177eb003045bf843e2fba203b1a3def92d02181735d4dd81 | 95deb1f99dd6e0e4830b33121640e404032574e7e35e126b6d808919f6496658 |

Comparison state OBSERVED, same_inputs_observed false because raw cxxflags digest differs; byte_reproducibility SELECTED_BYTES_DIFFER, selected_image_bytes_equal false, selected_elf_image_archive_bytes_equal false. Raw cxxflags/ELF/BIN/MAP/archive/DB not included, so exact differing bytes or causes not independently attested. Distinct build root path and timestamp effects require actual byte analysis; no normalization of raw differences, no equivalence claim. Full reproducibility/T08/optimization/physical/product/release NOT ATTESTED/NOT RUN. B02/B07/B09 open; no DONE or authority changes.
