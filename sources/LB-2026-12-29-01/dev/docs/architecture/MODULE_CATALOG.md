# Modül kataloğu

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

| Grup | Mantıksal sorumluluklar | Sınır |
|---|---|---|
| contracts | Public ports/types (32 işlev dışında yardımcı) | SDK-free |
| domain | Color, Palette, Segment Manager | saf hesap |
| effects | Effect Engine, Animation Engine | per-instance state, IO yok |
| audio_dsp | DSP, Audio Modulation | bounded features |
| render | Composer, Transition, LED Engine, Power Manager | single frame owner |
| control | State, Configuration, Automation, Preset, Scene Manager | single config writer |
| resources | Resource Manager | leases, peak admission |
| lifecycle | Scheduler, Event, Recovery Manager | bounded tasks/events/recovery |
| storage | Storage Manager | generations |
| security | Security Manager | consent/trust/auth |
| network | Network Manager | Wi-Fi/reconnect |
| transport_adapters | API Gateway, Web Server, Integration Manager | REST/WS/MQTT/HA translate |
| platform | Audio Capture, HAL, Board Profiles, Update Manager | target ports |
| diagnostics | Diagnostics Manager | redacted telemetry |
| app | Luma Core | wiring |

32 sorumluluk korunur, gruplar gerektiğinde ölçüm/ADR ile ayrılır. Luma Connect, Effect/Color/Audio Engine, Composer, Studio, Signature, Virtual Device, Guard, Diagnostics aynı ürün bileşenleridir. Efekt registry/contracts/primitives/classic/atmospheric/organic/particles/audio_reactive/signature/tests. Compile-time registry, stable ID, version, schema, units/ranges/defaults, seed, cost, minimum LED, required caps, supported targets. Örnek aurora-borealis 1.0.0, atmospheric, 1D, audio_modulation=true, deterministic=true, active target esp32, both physical board profiles (hedef, test değil; ADR0080). Firmware/web/HA aynı registry; canonical wire name ayrı localized display name. Yeni efekt yalnız algoritma/state/manifest/golden/çift target; 15 Signature ve 100 aday hedefi korunur. [Efekt vizyonu](../research/LUMA_EFFECT_ENGINE_VISION.md).
