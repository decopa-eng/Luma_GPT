> **ADR0080 current hardware override (2026-12-17):** DEV-01 ESP32-D0WD-V3 rev3.1, DEV-02 ESP32-D0WD-V3 rev3.0, both ESP-IDF `esp32`, distinct physical profile/JEDEC and two-board HIL acceptance; earlier C3 references in legacy evidence are historical, **not** active device requirements. [Decision](../adr/0080-corrected-two-esp32-reference-boards.md).

# LUMA — Gereksinim, görev, risk ve test izlenebilirliği

2026-12-13 · Kullanıcı onaylı iş planı · Başlangıç main: `d6d2bfa3a5e806b286452d76dfb66a5087995b71`. İlk planlama kaydı; 2026-12-13 itibarıyla B01 kapsamında geliştirme/build yetkisi verilmiştir. Donanım/release ve diğer ayrı izinler saklıdır.

[Features](../research/FEATURE_DECISIONS.md), [acceptance](../research/ACCEPTANCE_CRITERIA.md), [risk register](../research/RISK_REGISTER.md), [effect gates](../research/LUMA_EFFECT_ENGINE_VISION.md), [HA tests](../architecture/TEST_STRATEGY.md), [C tests](../architecture/TECHNOLOGY_STACK.md), [T tests](../architecture/TOOLCHAIN_QUALIFICATION.md), [HW tests](../research/DUAL_PLATFORM_TEST_PLAN.md). [WP görevleri](WORK_PACKAGES.md). Bir ana sorumlu, ortak/yardımcı testleri dışlamaz. Kapı tanımları bu matriste yeniden yazılmaz. Tüm gerçek testler NOT RUN.

## F01–51
| ID | Özellik | Phase | Ana paket | Kaynak kapı |
|---|---|---|---|---|
| F01 | Güvenli board profile ve admission | P0 | WP05 | A01 |
| F02 | Tek WS2812B çıkış ve RMT | P0 | WP06 | A02 |
| F03 | Temel renk/parlaklık, sahne | P0 | WP06 | A03 |
| F04 | INMP441 local capture | P0 | WP07 | A04 |
| F05 | RMS/VU/spectrum/bass | P0 | WP07 | A05 |
| F06 | Gizlilik ve gerçek mikrofon durumu | P0 | WP07 | A06 |
| F07 | Per-session admin, güvenli yerel kanal | P0 | WP04 | A07 |
| F08 | Sürüm kontrollü tek state owner | P0 | WP03 | A08 |
| F09 | Transactional config ve kurtarma | P0 | WP08 | A09 |
| F10 | İmzalı A/B OTA | P0 | WP12 | A10 |
| F11 | Local web ve IP fallback | P0 | WP09 | A11 |
| F12 | Basit segment/palette/preset | P0 | WP06 | A03 |
| F13 | Temel erişilebilir UI/TR-EN | P0 | WP09 | A12 |
| F14 | Sınırlandırılmış diagnostics/export | P0 | WP11 | A13 |
| F15 | Güç tahmini ve parlaklık clamp | P0 | WP06 | A14 |
| F16 | 1D dijital preview | P0 | WP09 | A15 |
| F17 | Temel timer | P0 | WP11 | A16 |
| F18 | DDP giriş | P1 | WP14 | A17 |
| F19 | WLED preset import (statik altküme) | P1 | WP14 | A18 |
| F20 | WLED JSON compatibility | P1 | WP14 | A19 |
| F21 | HA MQTT discovery, light + preset | P0 | WP10 | A20, applicable HA01–34 (HA24 P2) |
| F22 | Crossfade, curated palettes | P1 | WP14 | A21 |
| F23 | Auto sensitivity calibration | P0 | WP07 | A05 |
| F24 | INA226 measured current/NTC | P1 | WP14 | A14 |
| F25 | Ek 1D çıkışlar (yalnız talep ve ölçüm) | P1 | WP14 | A02 |
| F26 | Gelişmiş parçacık ve noise (temel bounded noise P0 F03) | P1 | WP14 | A21 |
| F27 | 1D typed parametric graph | P2 | WP15 | A22 |
| F28 | 2D/3D/matrix/HUB75 | X | WP03 (ret) | A03 P0 rejection; A22 scope/graph |
| F29 | Tempo/BPM/beat | P2 | WP15 | A23 |
| F30 | Audio feature sync | P2 | WP15 | A24 |
| F31 | Multi-device groups | P2 | WP15 | A24 |
| F32 | Temporal dithering | P2 | WP15 | A21 |
| F33 | Timeline/keyframes | P2 | WP15 | A22 |
| F34 | Adaptif kalite/enerji profili | P1 | WP14 | A25 |
| F35 | Deterministic generative scenes | P1 | WP14 | A21 |
| F36 | WLED legacy full clone | X | WP14 (ret) | A19 |
| F37 | Unrestricted native plugin or JS | X | WP03 (ret) | A26 |
| F38 | Cloud required / raw PCM upload | X | WP04 (ret) | A06 |
| F39 | Per-pixel OKLab every frame | X | WP06 (ret) | A21 |
| F40 | 2D/3D grid/fluid simulation | X | WP03 (ret) | A03 P0 rejection; A22 scope/graph |
| F41 | Art-Net/E1.31 | P2 | WP15 | A17 |
| F42 | Matter-over-Wi-Fi / external gateway feasibility | P3 | WP15 | A26 |
| F43 | Arbitrary remote macro/import execution | X | WP08 (ret) | A18 |
| F44 | Automatic context via explicit local rule | P1 | WP14 | A16 |
| F45 | Voice/speaker recognition | X | WP07 (ret) | A06 |
| F46 | Versioned effect SDK metadata | P1 | WP14 | A26 |
| F47 | Native arbitrary GPU shader | X | WP03 (ret) | A22 |
| F48 | Recovery bundle + migration undo | P0 | WP08 | A09 |
| F49 | Signed firmware supply chain/SBOM | P0 | WP02 | A26 |
| F50 | Automatic physical LED lot detection | X | WP05 (ret) | A02 |
| F51 | Bounded 1D preset playlist | P1 | WP14 | A16 |

## A01–30
| Gate | Kapsam | Ana paket | İlgili F-ID (doğrudan kaynak referansı) |
|---|---|---|---|
| A01 | Board capability & boot | WP05 | F01, F21 |
| A02 | LED output capacity | WP06 | F02, F25, F50 |
| A03 | Basic control/scenes | WP06 | F03, F12 |
| A04 | INMP441 capture | WP07 | F04 |
| A05 | DSP & calibration | WP07 | F05, F23 |
| A06 | Microphone privacy | WP07 | F06, F38, F45 |
| A07 | Auth/trust | WP04 | F07 |
| A08 | State/queues | WP03 | F08 |
| A09 | Persistence/recovery | WP08 | F09, F48 |
| A10 | OTA | WP12 | F10 |
| A11 | Local UX/network | WP09 | F11 |
| A12 | Accessibility/usability | WP09 | F13 |
| A13 | Diagnostics | WP11 | F14 |
| A14 | Power/physical safety | WP06 | F15, F24 |
| A15 | Preview | WP09 | F16 |
| A16 | Timer/rules | WP11 | F17, F44, F51 |
| A17 | DDP/stream | WP14 | F18, F41 |
| A18 | Migration | WP14 | F19, F43 |
| A19 | Legacy adapter | WP14 | F20, F36 |
| A20 | MQTT/HA | WP10 | F21 |
| A21 | Render quality | WP06 | F22, F26, F32, F35, F39 |
| A22 | Advanced 1D graph/timeline and geometry rejection | WP15 | F27, F28, F33, F40, F47 |
| A23 | Tempo/onset | WP15 | F29 |
| A24 | Audio/group sync | WP15 | F30, F31 |
| A25 | Whole-system resources | WP13 | F34 |
| A26 | Supply chain/development | WP02 | F37, F42, F46, F49 |
| A27 | Comparative claims | WP13 | Çapraz sistem |
| A28 | Product parity | WP13 | Çapraz sistem |
| A29 | HWDiag and backup isolation | WP05 | Çapraz sistem |
| A30 | Silicon revision and image guard | WP02 | Çapraz sistem |

## R01–38 (all OPEN)
| Risk | Kapsam | Ana paket | Kaynak gate |
|---|---|---|---|
| R01 | Both board/pin/lot or module provenance mismatch | WP05 | A01,A02 |
| R02 | Overcurrent/thermal/ground bounce | WP05 | A14 |
| R03 | LED holds frame after reset | WP05 | A14 |
| R04 | Both non-DMA RMT refill/ISR starvation | WP06 | A02,A25 |
| R05 | I2S gap/clock alignment/noise | WP07 | A04,A05 |
| R06 | PCM leakage/backfeed or false mute | WP04 | A06 |
| R07 | TLS trust/provisioning unresolved | WP04 | A07 |
| R08 | Unauthorized state/reset, CSRF | WP04 | A07 |
| R09 | State race/stale revision | WP03 | A08 |
| R10 | Queue starvation, heap fragmentation | WP03 | A25 |
| R11 | Config torn write or schema rollback | WP08 | A09 |
| R12 | OTA invalid image/eFuse recovery lock | WP12 | A10 |
| R13 | DDP/legacy unauth stream | WP14 | A17,A19 |
| R14 | Import dynamic commands/palette mismatch | WP14 | A18 |
| R15 | False beat/BPM, aggressive flash | WP06 | A21,A23 |
| R16 | INMP441 lifecycle NRND/obsolete/authentic lot | WP05 | A04 |
| R17 | Supply-chain/CVE/license uncertainty | WP02 | A26 |
| R18 | Unvalidated UX/competitor superiority | WP09 | A12,A27 |
| R19 | Network loss/time invalid | WP11 | A11,A16 |
| R20 | Feature creep/maintenance | WP01 | A22,A26 |
| R21 | Audio sync replay/clock drift | WP15 | A24 |
| R22 | Preview/client flood | WP09 | A15,A25 |
| R23 | Incompatible rollback data/no eligible slot | WP08 | A09,A10 |
| R24 | Power estimation mistaken for measurement | WP05 | A14 |
| R25 | two ESP32 physical-board CPU/DSP/ISR contention | WP07 | A05,A25,A28 |
| R26 | ESP32 rev3.0/3.1 image/header or wrong board profile | WP02 | A10,A26,A30 |
| R27 | Cross-target feature divergence | WP13 | A28 |
| R28 | Backup identity mixup or unverified DEV-02 backup | WP05 | A29,A30 |
| R29 | HA/TLS peak exhaustion on either ESP32 reference board | WP10 | A20,A25,HA21 |
| R30 | Retained/duplicate commands energize output | WP10 | A20,HA13–16 |
| R31 | Ghost/duplicate entities and identity | WP10 | A20,HA02,HA18,HA19,HA22,HA24 |
| R32 | Architecture drift | WP03 | A26 |
| R33 | False fault isolation or early DMA free | WP03 | A02,A25 |
| R34 | Independent implementation license/provenance unresolved | WP01 | A26 |
| R35 | HA availability or replay ambiguity after reconnect/broker restart | WP10 | A20,HA28,HA31,HA34 |
| R36 | Firmware validity committed but data selector not yet committed | WP12 | A09,A10 |
| R37 | Divergent duplicate sources of truth / agent changes stale branch | WP01 | A26 |
| R38 | Physical test environment unavailable | WP05 | A01,A02,A04,A14,A25,A27,A29 |

## Alt kapılar ve çapraz sahiplik
| Test ailesi | Uygulama sahibi / çapraz doğrulama |
|---|---|
| E01–03 | WP06, WP03/08 (registry, schema, golden, frame-rate) |
| E04–06 | WP06, WP05/07/13; E04 P0 renk/güç, P1 blend/mask applicable |
| E07 | WP07, WP06/04 privacy |
| E08 | WP13, WP02/03/06/07/10/12 resource and maintenance |
| E09 | WP08/06/03; P0 input/geometry, WP15 P2 graph |
| E10 | WP09, WP06 |
| E11 | WP13 matched WLED A27 |
| HA01–23, HA25–34 | WP10, WP04/06/07/08/09/11/12/13; applicable P0 both |
| HA24 | WP15 P2 native migration |
| C01–02 | WP02, WP03 |
| C03–04 | WP03, WP05/06/07/08/12 |
| C05 | WP07, WP02/13 |
| C06 | WP02, WP13 |
| T01–03 | WP02, WP05/12/13 |
| T04 | WP05/06/07/12, WP13 |
| T05 | WP04/10/09/12, WP13 |
| T06 | WP07, WP02/13 |
| T07–08 | WP13 with all relevant packages |
| HW-01–05 | WP05, WP02/06/07 |
| HW-06–10 | WP13, WP05/04/06/07/08/10/12 |
| H/V/N/UX/G and other applicable specialist gates | WP05/07/10/09/04/13 by domain; retain original source test ID and applicability, link evidence, no implied waiver |

F12 preset/segment/palette WP06 + WP08; F49 supply-chain WP02 + WP12; A14 independent physical safety WP06 + WP05/04; A22 P0 geometry rejection WP03/06 even though P2 graph owner WP15; A18 P0 safe data import/undo under A09, optional WLED import WP14. R assignments are planning lead disciplines, not named owners or closure. Cross-effects follow reverse dependency and resource analysis. A20/A27/A28 and all applicable P0 tests not deferred. P0 full coverage does not mean implementation complete.

51 F, 30 A, 38 R checked for unique main package. P0/P1/P2/P3/X counts from repository, not guessed. [Plan evidence](../validation/EVIDENCE_INDEX.md).

EV-HOST-020 partial implementation evidence for F03/F12 and applicable E01/E02/E04: candidate Solid/Gradient, palette, typed preparation and deterministic golden/oracle host tests. No change to task ownership/IDs, feature phase or gate criteria. See [evidence index](../validation/EVIDENCE_INDEX.md); target, UI/HA/schema parity, calibration/power and physical acceptance remain open.

EV-HOST-021 partial F15/WP06.10 host implementation evidence: final-code PowerGovernor estimate and conservative per-port/total clamp, idle/shared load and final-byte check. F15 scope/priority unchanged; no physical A14 acceptance, R02/R03/R24 remain open. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-022 partial WP06.04/.11/.12/.17 host evidence for F02/A02, F15/A14 and related A25/A28: absolute pacing and host composition completion/blackout fixture; no physical LED/target/throughput or acceptance closure. See [evidence index](../validation/EVIDENCE_INDEX.md).

EV-HOST-023 partial WP06.04/.10/.12/.17 evidence for F02/A02 and F15/A14, A25/A28: host OutputCoordinator with fresh admission, final-code guard, correlated TX and priority blackout. No change to scope, phase or gate criteria. See [evidence index](../validation/EVIDENCE_INDEX.md).


EV-HOST-024 partial WP06.01/.04/.17 and WP03.15 for F02/A02, A25/A28/T04 and R04/R33: bounded portable wire encoding, candidate datasheet timing, golden and mutation tests; real native adapters and qualification not yet implemented/tested. A14 and linked safety risks remain open; no changed gate/phase. See [evidence index](../validation/EVIDENCE_INDEX.md).


EV-HOST-025 partial WP06.01/.04/.17 and WP03.15 evidence for F02/A02, F15/A14, A25/A28/T04, R04/R33 and linked safety/resource risks: reusable platform adapter, triple token and exact handoff, synthetic idle/completion/stop, actual coordinator host integration. Common FinalRgb8 avoids third conversion buffer. No native adapter, physical or gate closure; see evidence index.


EV-HOST-026 partial WP06.01/.04/.17, WP03.15 for F02/A02, A25/A28/T04 and R04/R09/R10/R32/R33: bounded native event publication and sticky loss with exact token. Actual callback/ISR integration, measured target queue/refill, safety and resource admission open. No changed ownership, phase or gate criteria.


EV-HOST-027 partial WP06.01/.04/.12/.17 and WP03.15 for F02/A02, A25/A28/T04, R04/R09/R10/R32/R33: private app owner composition, bounded event pump, attempted-start token/dual quarantine and detach proof boundary. Actual native port, callback deregistration, resource issuer, independent cutoff and target gates open; no ownership/phase changes.


EV-HOST-028 partial WP03.04/.07/.08/.15 and WP06.01/.04/.12/.17 evidence for F02/A02, A14/A25/A28/T04 and R04/R09/R10/R32/R33: real portable exclusive resource claim and callback lifetime fence, app port binding with exact stop/absence and detach/release proof boundary. Actual native acquisition, board mask, physical proof, scheduling/ISR and gates remain open; no ownership/phase changes.


EV-HOST-029 partial WP03.04/.07/.08/.15, WP06.04/.12/.17, WP08.13, WP12.05/.06 host implementation: bounded service, independent safety notification, monotonic epoch, checked runtime credit minimum and one-way maintenance proof boundary. Related A02/A04/A10/A14/A25/A28/T04 and R04/R09/R10/R32/R33 remain open; actual native/audio/global worker and physical proof unimplemented. No ownership/phase/gate changes.


EV-HOST-030 partial WP03.04/.07/.08/.15, WP07.01/.14/.16, WP08.13, WP12.05/.06 with existing WP06 output composition: held same-issuer admission, exact epoch/generation and audio capture lease/stop, verified unbound rollback, bounded synchronous maintenance worker proof lifetime. Related A02/A04/A10/A14/A25/A28/T04 and R04/R09/R10/R32/R33 remain open. No ownership/phase/gate changes.


EV-HOST-031 partial WP03.05/.07/.12/.15, WP07.01/.03/.04/.06/.13/.14/.16, WP12.05/.06: real local bounded PCM ingress, signed24/Q15 candidate, exact capture token and feature age, minimum resource admission, mute/loss and verified stop/delete/absence. F04/F06/A04/A05/A06/A25/A28/T04/T06 and R05/R06/R09/R10/R32/R33 remain open. No ownership/phase/gate changes.


EV-HOST-032 partial WP03.05/.07/.12/.15, WP07.05/.06/.08/.13/.14/.16 and WP12.05/.06: actual streaming N512/H256 preparation, integer mean/Hann/half-scale, Float64 oracle, clipping/gap and value mailbox, interlock checked snapshot and cleanup. F04/F06/A04/A05/A06/A25/A28/T04/T06 and R05/R06/R09/R10/R32/R33 remain open. WP07.07/.09 actual FFT/bands not yet implemented. No ownership/phase/gate changes.


EV-HOST-033 partial WP03.05/.07/.12/.15, WP07.07/.08/.09/.13/.14/.16 and WP12.05/.06: real reference FFT and bounded spectral workspace, normalized fractional bands, independent DFT oracle, opt-in feature validity and capture/interlock integration. F04/F06/A04/A05/A06/A25/A28/T04/T06 and R05/R06/R09/R10/R32/R33 remain open. WP07.07 actual ESP-DSP target implementation/qualification not completed; WP07.17/.18 measured target timing not run. No status promotion or changed gates.


EV-HOST-034 partial WP03.05/.07/.12/.15, WP06.17/.18, WP07.05/.08/.10/.12/.13/.14/.15/.16, WP12.05/.06: concurrent 5347b4e source reconciled, consumer/dispatch/reader lifetime and candidate filter evidence, fractional timing and selected-amplitude stamp regression. F04/F06/A04/A05/A06/A25/A28/T04/T06 and R05/R06/R09/R10/R32/R33 remain open. No gate or status promotion.


EV-HOST-035 partial WP03.05/.07/.12/.15, WP06.17/.18, WP07.01/.03/.13/.14/.15/.16 and WP12.05/.06: actual stable restartable capture composition, fresh consent/epoch/lease, held proof and same-address reuse, resident credit accounting, native-proof/ambiguous attach/absence rollback and scheduler/consumer integration. F04/F06/A04/A05/A06/A25/A28/T04/T06 and R05/R06/R09/R10/R32/R33 remain open. No status promotion.
