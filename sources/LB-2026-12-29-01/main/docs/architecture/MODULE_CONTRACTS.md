# Modül sözleşmeleri ve veri sahipliği

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Her port id/version, input/output type/unit/range, error, owner/lifetime, task/ISR, deadline/timeout/cancel, memory/cost, permission, dependency, migration ve negative test içerir. Shared types küçük ve SDK-free; raw pointer persistence/network yok. FFT değişimi yalnız band meanings, units, normalization, validity, timing/tolerances korunursa uyumlu.

| Contract | Sahip ve anlam |
|---|---|
| ControlCommand | scoped principal, absolute patch, expected revision/requestId/epoch where supported, finite bounds |
| StateSnapshot | control immutable revision+epoch; requested/accepted/effective/durable ayrı |
| SceneSnapshot | effect stable IDs, params, immutable resource lease |
| AudioFeatures | DSP timestamp, sample epoch, valid/stale, RMS/peak/bass/mid/treble, optional beat confidence, tolerances |
| RenderFrame | render immutable physical buffer lease, sequence, length/format |
| DriverCompletion | driver token/epoch/status; duplicate ignored, not optical proof |
| DeviceCapabilities | qualified board limits, nominal vs measured, unknown pins fail closed |
| ResourceReservation | reserve/prepare/commit/release, owner, bytes/cycles/peripheral/expiry |
| StorageTransaction | gen/schema/CRC/commit/readback, old valid retained |

State revision decimal uint64 string + epoch; no assumption of atomic uint64 access on 32-bit CPU, explicit safe snapshot lease/copy and memory ordering. Error codes invalid/unauthorized/conflict/busy/resource_limit/unsupported/timeout/driver_fault; redacted details. Canonical schemas and generated validators when implemented; backward-compatible semantic tests, not signature-only. Accepted/applied/durable/TX completed/optical separate. Owner acquires/releases explicitly; no UAF.
