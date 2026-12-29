# Test ve değişiklik etkisi

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Host unit/contract/architecture→integration/regression→HA system→real HIL/soak. Golden frames fixed seed/time/params/LED/audio, predeclared tolerance; intentional visual change review baseline. Fuzz API/schema/graph/MQTT, ASan/UBSan, static, fault injection, resource exhaustion, waveform/optical/power. Both builds and critical smoke every change, transitively affected tests: FFT→audio/effects/CPU; MQTT→HA/state/security/render peak; RMT→waveform/Wi-Fi/ownership; color→all effects/power; web→API/flash/HA; storage→migration/rollback; shared contract→all reverse dependencies. Profiler p50/p95/p99/max FPS/jitter/FFT/gaps/clipping/heap/min/largest/DMA/stack/CPU/queue/outbox/reconnect/OTA/reset/deadline/admission; bounded low-rate diagnostics default off high volume; 59.8 FPS/64KiB/3.2ms/1.4ms mock values not measurements. HA tests all NOT RUN:

| ID | Test | Phase |
|---|---|---|
| HA01 | Discovery | P0 applicable baseline |
| HA02 | Stable unique identity | P0 applicable baseline |
| HA03 | ON/OFF | P0 applicable baseline |
| HA04 | Brightness conversion | P0 applicable baseline |
| HA05 | RGB | P0 applicable baseline |
| HA06 | Effect list/change | P0 applicable baseline |
| HA07 | Preset | P0 applicable baseline |
| HA08 | Web→HA state | P0 applicable baseline |
| HA09 | HA→Web state | P0 applicable baseline |
| HA10 | HA restart | P0 applicable baseline |
| HA11 | Broker restart | P0 applicable baseline |
| HA12 | Wi-Fi reconnect | P0 applicable baseline |
| HA13 | QoS duplicates | P0 applicable baseline |
| HA14 | Retained/stale command | P0 applicable baseline |
| HA15 | Concurrent conflict | P0 applicable baseline |
| HA16 | Unauthorized ACL/TLS | P0 applicable baseline |
| HA17 | Invalid/oversize payload | P0 applicable baseline |
| HA18 | Entity addition/removal | P0 applicable baseline |
| HA19 | Identity after OTA | P0 applicable baseline |
| HA20 | Broker absent local core | P0 applicable baseline |
| HA21 | INMP441/render/web/MQTT stress | P0 applicable baseline |
| HA22 | Multi-device collision | P0 applicable baseline |
| HA23 | Mic privacy veto | P0 applicable baseline |
| HA24 | MQTT/native HA migration (P2) | P2 |
| HA25 | 24h HA soak | P0 applicable baseline |

Optional P1 entity-specific tests when shipped. Pin min/current HA and broker versions before qualification. Test both DEV-01 and DEV-02, A20 mandatory and A28 parity, A01–30 applicable, E01–11 retained. WLED matched comparison A27/E11 is mandatory for final owner quality qualification on both; superiority marketing additionally requires positive comparative evidence. Report commit, SDK, board/LED/mic lot, scenario/seed/environment, predeclared threshold, actual measured value, artifact hash, PASS/FAIL/NOT RUN/NA reason. 24h soak zero observed unexplained reset/leak/corrupt output goal, no absolute guarantee. Physical/actual HA not available in this task.

## Additional HA regression cases (NOT RUN)
| ID | Case | Phase |
|---|---|---|
| HA26 | Light transition disabled discovery and unsupported flash/modes rejection | P0 |
| HA27 | Preset select sentinel/manual, rename/delete/empty catalog and no hidden ON | P0 |
| HA28 | Duplicate interleaved after a newer command, old epoch/ACL and residual replay risk | P0 |
| HA29 | MQTT fragmented/oversized message, retained state freshness, QoS1 outbox peak | P0 |
| HA30 | Broker CA/hostname/time failure, renewal, no silent fallback | P0 |
| HA31 | Broker reset retains online while device dead; stale availability vs safe state | P0 |
| HA32 | Current limits clamp brightness, no feedback loop or per-frame publishes | P0 |
| HA33 | HA discovery list changes, stable canonical wire IDs, localization | P0 |
| HA34 | User disables integration, broker offline cleanup/revoke, local core unaffected | P0 |

Design checks vs actual checks: host reference fixtures cannot prove target timing, HA behavior, flash durability or physical safety. Define real test prerequisites and applicable phase; use explicit NOT RUN when unavailable. E11/A27 owner quality gate; G3 no release without applicable P0. Additional HA cases expand original HA01–25; HA24 remains P2.


EV-HOST-024 host-only partial F02/A02/T04 coverage: independently unpacked candidate waveform and literal golden GRB frame, 1–64 chunk capacity tests, exact token/early completion/stop quarantine negatives, sanitizer positives and exact-exit mutation variants. Actual target continuous waveform under Wi-Fi/I2S/TLS stress, measured jitter, deadline, idle/reset, native callback/stop ACK and independent cutoff still mandatory on both; host tests do not prove physical acceptance. Full host CTest/source guard NOT RUN in this increment; see evidence index.


EV-HOST-025 partial host-only F02/A02/T04 regression: actual coordinator + reusable portable platform adapter with synthetic native port. Independent 300px black/color waveform oracle at 48/64 chunk capacities (28,800 data words, four resets), strict partial/error/early/stale/timeout/starvation/stop negatives and 13 exact-exit mutants, ASan/UBSan on positive host binaries. Exact host include guard executed on 5 local TUs, 14 guard fixtures; full host suite and native target builds/physical continuous waveform, actual ACK, IRAM, mixed load and all product gates still NOT RUN. No gate change.


EV-HOST-026: SPSC inbox host positives, exact-exit mutations, threaded publication and GCC TSan are partial evidence for R04/R09/R32/R33. Explicit loss, stale/malformed event and notice-vs-ACK tests with real portable adapter; test thread handshake avoids intentional overflow in concurrent loop, sequential overflow tested separately. Target callback lifetime, producer serialization, IRQ/IRAM/DRAM/atomic codegen, refill continuity under mixed load, actual stop/idle/reset and independent cutoff still mandatory. No host sanitizer or queue test substitutes for target/HIL.


EV-HOST-027 partial host owner tests: bounded budget with stale event, literal black/color waveform, historical completion after OFF, partial handoff, deadline equality, early/fault event, sticky idle/active loss, resource generation and size veto, clock regression, exact attempted native token when admission revoked before start and verified absence before detach. 52 assertion groups, nine exact-exit mutants both compilers, direct previous regression and partial guard. Host Port observations synthetic, actual native atomic lease, proof lifetime/deregistration, non-DMA refill continuity under load, independent cutoff and target timing remain required. No host result substitutes for HIL.


EV-HOST-028: 58 host assertion groups, 255 exclusive generations, 11 exact-exit new mutations, previous golden/lease/owner/inbox/driver regression and two controlled real thread races (overlap and detach while admitted callback executes), GCC TSan. Tests include premature synthetic detach/release flags while callback in flight, delayed wrong epoch, stale stop, new attempted stop after prior stop, malformed sequence, registration failure and retained revoked credits. No actual native ISR/register/unregister, electrical safe-state, native atomic resource interlock or measured scheduler/target timing; full repository and HIL remain mandatory.


EV-HOST-029: 63 host assertion groups and 11 exact-exit mutants with real portable runtime/owner/leased port/issuer, synthetic Safety/backend proofs; normal black/color dispatch, under-credit/overflow, explicit authorization, clock and service-gap deadline, sticky protection across real host thread, independent cutoff/audio/global quiescence, stop/detach/release ordering and no old runtime reopen. Prior 49 mutations and golden/ownership positives rerun both compilers, GCC scheduler TSan. Host thread notification is not ISR, physical safety or full concurrency proof. Target mixed-load service/refill, real I2S/DMA/RTOS/cache-off barriers, actual held worker admission/physical cutoff and storage/OTA fault tests still mandatory.


EV-HOST-030: 64 actual host assertion groups and 16 new exact-exit mutations, 31 directly affected prior mutants per compiler. Tests cover seal with retained bound/unbound claims, wrong runtime/capture epoch/issuer/generation, local consent, ambiguous audio/registration failure, separate stop and release/absence proofs, reentrant worker scope, missing pre/post worker idle, expiry/protection during chunk, no old runtime reopen. GCC TSan controlled real thread notification, not target ISR or full race schedule proof. Partial positive golden/ownership regression and include guard PASS. Real native I2S/DMA lifecycle, hardware safe release/cutoff, held external admission, actual worker/cache-off/RTOS latency and both target gates remain mandatory.


EV-HOST-031: real portable audio test 63 groups, signed24 extreme/padding cases, exhaustive 65536 Q15 upper-code conversion, golden constant min/half/zero and smaller levels, owned copy, exact epoch, gap/size/timestamp/full/age/mute and proof negatives, 10000 controlled threaded producer/consumer hops, 200 mute/publication race iterations, actual interlock consent/under-credit/revoke/failure/stop-release/absence integration, 15 exact-exit mutants and 16 affected previous interlock mutants per compiler. GCC TSan no observed diagnostic, not exhaustive interleavings, native ISR or physical stop proof. Native qualified slot selection and clock, mixed-load DMA/stop/delete/producer quiescence, physical privacy, actual feature consumer/decay, ESP-DSP numerical oracle/timing and both target gates mandatory.


EV-HOST-032: actual 31 streaming groups and updated ingress67 groups, 512 Hann coefficient comparisons (half-LSB tolerance), extreme sample headroom, constant DC golden, overlap stamp/clipping and gap/epoch/time failures, 128 deterministic synthetic windows and 65536 independent Float64 sample comparisons with 2 Q15-unit tolerance for sample/RMS/peak. Cross-thread value mailbox contention (20000 attempted publications), close and cross-thread mute, warm-up/stale/future/token/consent, interlock-gated snapshot and native-proof purge. 8 new and 15 affected prior mutants per compiler, GCC TSan stream and ingress. Not all possible signals or interleavings, not target runtime/IRQ/actual physical privacy. Actual FFT/ESP-DSP equivalence/bands, render modulation/stale decay, fresh authorized restart, real mixed-load latency and both target gates mandatory.


EV-HOST-033: 41 actual spectral numbered groups, 512 cosine coefficients, real-input DC/Nyquist endpoint checks, 12 deterministic silence/DC/impulse/sine/cosine/Nyquist/mixed/off-bin/noise signals, 6144 complex bins versus independent Float64 DFT/N (each component <=5 Q15 units), 48 energy comparisons against Float64 DFT of exact prepared samples and independently computed overlap/normalization (each max200000 Q30 or 2% oracle). Bass/mid/treble dominance, saturation and invalid input/backend proof, gap/epoch/age/mute, default invalid spectrum, actual capture/lease credit and synthetic stop/release integration. 10 new+23 affected exact-exit mutants each compiler, existing mailbox/ingress GCC TSan and golden/ownership partial positives. Fixture tolerance not universal bound, no native ESP-DSP/hardware timing or all-interleavings proof. Actual target scale/order/bands/quiet/noise/calibration, candidate window/filter comparison, render modulation/stale decay/privacy, mixed load and both target gates mandatory.


EV-HOST-034: actual reconciled source 5347b4e plus timing fix, 27 new groups and 65,792 attenuation cases per compiler; same final test fails baseline at assertion2, tests 1/17us cadence partition, direction reset, settled target reset, huge elapsed wrap, stamp equivocation, stale/clock/neutral. Preserved 48 consumer and43 actual dispatch groups including synthetic GRB waveform, mute/protection at selection/submit/start, stop/release/reader proof and separate fresh composition. 40,960 DC oracle samples and 512 coefficients each Hann plus measured synthetic15Hz/1kHz response; not qualified DSP. 76 exact-exit mutants per compiler; partial positives and real include guard, GCC TSan consumer/ingress/stream. Actual target mixed-load DSP/RTOS/latency/privacy, production effect integration and same-runtime capture restart mandatory before product gate.


EV-HOST-035: 66 actual restart groups, 34 sequential same-address lifetimes in one main LED runtime, exact initial/restart consent generation/epoch/lease/expiry, old reference and stale consumer rejection, two actual threads holding old ingress across stop then joining before proof, stop/release/readers separately withheld, resident charge, under-credit/absence rollback, ambiguous attach, expiry/mute/protection during start, LED arm/no auto ON and maintenance closure. 13 new exact-exit mutants and 70 selected affected prior mutants per compiler. Prior mailbox fixture made deterministic (two successful handoffs before 20000 contention attempts); no production mailbox change. GCC restart/stream TSan. Native actual stop/delete, all callbacks/reader context, authentication, physical privacy and timing remain mandatory.

EV-HOST-038: actual stable capture/scheduler/consumer/LED wire integration, 80 groups (migrated 66+14) incl same-runtime 34 lifetimes in main sequence, actual producer/reader threads and retained proof; 144 consent groups (126+18), scoped transaction 70 groups. GCC/Clang ASan/UBSan 6/6 each; GCC TSan restart PASS; 35 consent + 14 restart + 22 scoped exact-exit mutants per compiler (restart first 12 then corrected expected exit 11 and last 2 rerun). Partial actual guard 6 TUs/36 edges/14 fixtures each; Node operational 42. Native proof/identity synthetic, full transitive tests, real SDK/target/device NOT RUN.
