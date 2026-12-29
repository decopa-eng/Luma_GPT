# EV-ESP32-133 — DSP dependency parser repair and focused retry/repeat-build candidate

2026-12-21 · WP02.11/.15, WP07.07/.08 research. Parent `d97382465abea76db9340807956ab4d4ac57c4f4`. EV132A actual two transport builds PASS; focused batch FAIL 6/7 because DSP dependency parsing stopped after first successful ANSI compile before numeric execution. Preserve exact original error and evidence; raw original depfile was not bundled, so duplicate/empty input branch cannot be independently distinguished. No change to product code, target scope, authorized actions or numeric gate.

## Evidence crosschecks completed after EV132A record

Independently fetched exact immutable upstream files and compared Git blob SHA1 and content SHA256: SDK/Mbed TLS 19/19 (14 SDK +5 nested), MQTT/cJSON wrapper/submodule 14/14; both local first-party link witness TUs also match exact candidate content digests (SDK `fd9f1bf1e70f867a4dd592bf96b89aa67c8a5d946a5ad456f019f37ff1aa868a`, managed `ae128b86bc117cbcdf33c3c8b339ca2fc4a05bfc2d3334ad73d6f78936bdf93c`). Actual raw Ninja progress markers every index once: 641/641 and 645/645 plus 143/143 bootloaders each. Raw outputs/ELF/map/object/DB absent: independent source/log/receipt consistency, not independent artifact rerun.

## Focused correction

- `tools/qualify_esp_dsp_host.py` permits repeated well-formed Make prerequisites, checks every occurrence against exact real absolute eligible file and digest, requires repeated observed digests equal, records unique path/hash set and separate occurrence counts; empty/unknown/aliased/malformed/unexpected paths still fail closed. Bounded raw generated depfile (128 KiB maximum, +1 sentinel) bytes/count/SHA256 emitted to log before parsing, UTF-8 escaped exact contents or base64 if malformed, explicit count and unique count. No parser bypass, unsupported quote/backslash forms rejected. Depfile observation provides next failure root-cause evidence.
- Original 10 vectors/N512, component amplitude bound 8192, predeclared 24 LSB DFT/N research tolerance, independent bit reversal, exact repeat, canaries, caller/vendor allocation checks, ASan+UBSan and source/header pin rules unchanged. Independent source peer review confirmed expected invalid-input order, repeated init/deinit/global lifecycle and table size; separate source-derived model suggests bounded vector maximum ~1.54 LSB, not actual vendor C/C++ execution or accepted DSP measurement. No extra patch justified before real owner retry.
- No target DSP AE32, full-Q15 stress, hardware/performance, native heap, actual product FFT integration, security/release proof. New actual ANSI GCC compile/link/numeric and sanitizer execution NOT RUN here.

## Controlled reproducibility observation

`tools/run_reproducibility_comparison.py`: two fresh sequential canonical C/Picolibc/-Os ESP32 qualification builds using unchanged source and exact existing SDK. Repeat independent structural audit, verify audit-bound 11 raw artifact lengths/digests (ELF/BIN/MAP/config/compile DB/response/flasher/boot/OTA/partition), bounded direct esp-idf component lib*.a archive identities (not full link closure), compare resolved config and first-party input structures. Diagnostic compile DB path view substitutes only literal exact own build root and orders JSON keys; no raw byte or timestamp normalization, no claim path affects behavior negligibly. Explicit raw artifact/archive differences, selected image byte equality, selected ELF/image/archive equality and SELECTED_BYTES_EQUAL/DIFFER separate from experiment PASS (requires both observations and observed same inputs). No full reproducibility, authenticity, T08 closure, installed toolchain lock, signed/release evidence, -O2/LTO comparison or physical execution. Actual repeat builds NOT RUN here.

## Focused batch and local tests

`tools/run_dsp_recheck_batch.py`: two always-required fixture groups and real exact DSP host retry; optional `--reproducibility` adds repeat-build fixture and actual two-build observation. No replay of EV132 transport/managed or previous full host/native. DSP-only does not need SDK; reproducibility requires activated exact SDK. Exact clean source/vendor/header and optional SDK identities pre/post, enriched receipt verification including scope and actual ten-vector result, per-repeat raw receipt/log digests; bounded allowlisted ZIP with manifest, retains failure logs/receipts. No download/installation or firmware execution.
 
Executed in integrated managed Windows workspace: revised DSP fixture 10/10, repeat-build fixture 10/10, batch fixture 12/12 = 32/32 PASS. Four prior groups (DSP link 8, EV132 wrapper 13, EV131 wrapper 8, libc compare 11) = 40/40 PASS; four Node design/reference checks exit 0. Real host compiler/target/physical/CI evidence remains NOT RUN here. Candidate source/tooling only. 

Owner command inside Ubuntu WSL, after activating existing candidate SDK for optional repeat builds:
```bash
python3 tools/run_dsp_recheck_batch.py --source-commit FULL_LUMA_COMMIT_SHA --esp-dsp "$HOME/projects/esp-dsp" --reproducibility --output /absolute/fresh.zip
```
B02/B07/B09 and all applicable physical/runtime/product/security/release gates OPEN. No DONE, merge, flash, provisioning, pin actuation or promotion.
