# EV-ESP32-132 — Transport compile/link, ESP-DSP host ANSI and partial provenance candidates

2026-12-21 · WP02.11/.12/.14; WP07.07/.08 research only. Parent evidence `1d06d0073699efe7c50dd512553318e8247d9403`, EV131A actual 18/18 remains exact and unchanged. One active ESP32 target; both physical reference boards still require separate qualification. No product source behavior changed, new dependencies promoted or release authorization.

## Candidate sources

- SDK-only isolated `qualification/sdk-transport`, `tools/qualify_sdk_transport.py`: exact SDK/Mbed TLS commit/tree plus 19 selected pinned blobs, 12 TLS/HTTPS/WS/PSA address witnesses, effective C++20/-Os/no exceptions/no RTTI, selected compiler rows, linked range, object relocation and map owner checks. Requires TLS1.2, certificate-time support, WS pre/post callbacks and stricter RFC6455 configuration; disallows specified insecure/skip/optional server-auth settings. No API calls, callback registration, network connection, credential, trust or authorization action. Actual native compile/link and map checks NOT RUN here. [Pinned source note](../research/SDK_TRANSPORT_CANDIDATE.md).
- Separate `qualification/managed-components`, `tools/qualify_managed_components.py`: exact local mqtt root ESP-MQTT v1.0.0 `2c3e1e0942afcc5b3cea2710ffe220fe699da02a`, tree `f3b5a05eccfc42412d055f7afed8c02859565918`; cJSON wrapper `0f5afa2f5be33f4f4979238041d5c38f3694ed13`, tree `787af03eda6a982e1988afa3979b544c022e37e2`; nested cJSON `b2890c8d76bbb64e710585ebc0a917196b9c67e7`, tree `ab2a8925131e889e06c7925f3fcd613ce094c1dd`. Component manager disabled. Nine API addresses and exact selected source/compiler/link owners, MQTT candidate 3.1.1/TLS feature, no MQTT WS, cJSON candidate 16/32 depth/circular limits with vendor compile macros. No parser execution, actual TLS/session/fragment/outbox/HA behavior, registry artifact lock or release selection. Real target NOT RUN.
- `qualification/esp-dsp-host/host_ansi.cpp`, `tools/qualify_esp_dsp_host.py`: optional true Linux x86_64 GNU host execution of selected exact ESP-DSP v1.8.2 ANSI functions only; prior native link witness preserved. Ten deterministic 512-point complex inputs bounded to +/-8192 component units, independent direct DFT/N, predeclared research tolerance 24 LSB/component, exact repeat, independent bit reversal, canaries, caller/vendor allocator lifecycle observations and length/uninitialized negatives. First-party C++20, vendor C/CPP, explicit narrow host header substitutes, exact compiler dependency and input hash checks; ASan+UBSan required, no target macros, no source algorithm substitution. NOT RUN real compiler/numeric/sanitizer experiment here: Windows managed runner lacks host GCC/G++, WSL access rejected. Research tolerance not product numerical acceptance, bounded vectors not full Q15/saturation proof, and host ANSI is not AE32/ESP32 timing/heap/stack or physical behavior.
- [Partial source/license inventory](../planning/DEPENDENCY_PROVENANCE_CANDIDATE.md): owner-observed selected runtime/archive bytes differentiated from immutable source observations, unapproved candidate source associations and unknowns. Source LICENSE blobs and recipe refs, no complete binary-to-source attestation, SBOM, legal clearance or advisory absence claim; B07 remains OPEN.

## Local execution

All four new inert Python fixture groups independently executed in the integrated workspace (Python 3.14.7): SDK transport 8/8, managed components 7/7, DSP host orchestration/guards 8/8, batch 13/13 = **36/36 PASS**. Integration review caught enriched SDK receipt vs baseline identity comparison mismatch; corrected to independently re-observe pinned SDK/Mbed TLS selected bytes pre/post and require exact enriched identity for SDK receipt, baseline exact identity for managed receipt; new regression covers altered/missing evidence. No real target/toolchain/host FFT test in those fixtures.

Ten prior selected inert/static groups rerun exit 0 (147 checks: libc 11, DSP link 8, runtime archive 24, image 15, prior batch 8, ABI 8, flat 28, direct 15, symbol 18, manifest 12). Four Node reference checks exit 0: decision consistency, operational contracts, work plan consistency, dual-platform models. These are supplemental Windows checks, not new full host GCC/Clang, actual qualification builds or CI.

## Focused owner batch

`tools/run_transport_research_batch.py` performs four fixture groups plus required SDK transport native build, optional managed build (both paths required together), optional DSP host experiment (required if path supplied). Explicit source commit and activated pinned SDK, fresh absolute ZIP, bounded allowlisted logs/receipts and digest manifest, no automatic package install/download, no flash. Example runs inside Linux/WSL after activating existing SDK and obtaining exact separate vendor checkouts:
```bash
python3 tools/run_transport_research_batch.py --source-commit FULL_LUMA_COMMIT_SHA \
  --mqtt "$HOME/projects/luma-ev132/mqtt" \
  --cjson-wrapper "$HOME/projects/luma-ev132/idf-extra-components" \
  --esp-dsp "$HOME/projects/esp-dsp" \
  --output /absolute/new-owner-result.zip
```
No need to replay EV131A or full host in this focused experiment. The batch reports omitted options NOT RUN, requested failures FAIL, exact scope only. Do not execute or flash qualification firmware. No source/SDK release lock, network/runtime/interoperability/authentication, hardware/physical/product/CI, legal approval, signed release or promotion. B02/B07/B09 remain open; all other applicable blockers unchanged. No DONE.
