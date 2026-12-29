# Fault isolation, lifecycle and recovery

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Shared address space means no true process isolation. Memory corruption can propagate; bounds/watchdog/sanitizers/independent electrical protection. Failure matrix:

| Fault | Expected behavior |
|---|---|
| HA/broker or Wi-Fi down | local render; web works when local network reachable; bounded reconnect/backoff+jitter, no replay |
| Flood | quota, reject, OFF reserved |
| Mic/gap/invalid FFT | invalid epoch, decay normal animation, consent veto |
| Effect deadline | no partial frame, last safe or defined safe-off, counters |
| Admission | reject, old safe state |
| Torn preset/flash | previous valid generation, no format-on-failure |
| OTA | eligible rollback + compatible data or authorized wired recovery |
| RMT | quiesce/quarantine, bounded recovery/safe-off |
| Boot loop/brownout/watchdog | safe mode, reset reason, no unsafe energization |
| Memory integrity | stop unsafe work, controlled reset or hardware veto |

UNINITIALIZED→INITIALIZED→RUNNING; RUNNING→DEGRADED→RECOVERING→RUNNING or SAFE_MODE; normal STOPPING→STOPPED→INITIALIZED. Dependency init/reverse shutdown, partial init cleanup, idempotence, max retries/cooldown/escalation by severity. Pure math no service lifecycle. DMA/RMT buffers free only after confirmed quiescence. WS2812B may retain last frame on reset, software OFF not guaranteed power cut. No automatic eFuse. [58–67](../research/58-67-security-reliability-quality.md) FMEA retained.
