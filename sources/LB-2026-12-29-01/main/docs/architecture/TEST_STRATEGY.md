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
