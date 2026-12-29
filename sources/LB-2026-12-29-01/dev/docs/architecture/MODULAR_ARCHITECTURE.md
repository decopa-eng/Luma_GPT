# Modüler sistem mimarisi

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Modüler monolit + hafif ports/adapters + contract-first + single state owner + resource-bounded real time. Tek firmware/target, static composition root, saf SDK-free domain/effects/DSP; 32 mantıksal görev, 15 başlangıç grubu, ayrı task/buffer zorunlu değil. Merkezi politika, dağıtılmış yürütme; God Object, ağır DI, mikroservis, arbitrary native plugins yok.

```mermaid
flowchart TD
 UI[Web / Studio] --> REST[REST / WS]
 HA[Home Assistant] --> MQTT[MQTT adapter]
 REST --> C[Command gateway / control]
 MQTT --> C
 C --> S[Immutable scene snapshot]
 S --> R[Render / effects / composer]
 MIC[INMP441 / I2S] --> DSP[Audio features]
 DSP --> R
 R --> P[Color / physical mapping / power]
 P --> LED[RMT / WS2812B]
 C --> RES[Resource / lifecycle / storage ports]
```
Akış bağımlılık grafiği değil; [matris](DEPENDENCY_MATRIX.md) derleme sınırıdır. Adapters sadece protokol dönüştürür; iş mantığı kopyalamaz. HA kaldırılmış test build'inde core çalışmalı; normal P0 ürün HA destekler.

Hedef repo ağacı (boş üretim klasörü açma):
```text
firmware/main/ # app composition root
firmware/components/{contracts,domain,effects,audio_dsp,render,control,resources,lifecycle,storage,security,network,transport_adapters,platform,diagnostics}/
firmware/components/transport_adapters/{rest,websocket,mqtt,home_assistant}/
firmware/components/platform/{esp32,host}/ # active esp32 target; historical C3 portability fixtures may remain
firmware/{boards,configs}/
web/{components,state,api,effects,preview,studio}/
integrations/home_assistant/ # P2 native
schemas/{api,mqtt,effects,presets,scenes,hardware}/
simulator/; diagnostics/ # separate HWDiag
 tests/{unit,contracts,integration,regression,golden,security,fuzz,performance,home_assistant,hardware}/
tools/{architecture_guard,schema_validation,build,release}/
docs/{architecture,adr,research,api,user-guide}/
.github/workflows/
```
Public include/private src/tests/contract per component; ESP-IDF REQUIRES/PRIV_REQUIRES plus actual include analysis. app wiring only. New effect→effects+metadata/golden; FFT→DSP+audio-reactive contract; mic→capture/HAL; web→web/API; MQTT→transport/HA; LED→HAL/render; color→domain/render/power; storage→adapter/migration; SDK→platform + both builds; security→security/transport; OTA→lifecycle/storage/platform. Transitively affected tests and resource contention always evaluated. [V5](../research/DUAL_PLATFORM_BASELINE.md), [effects](../research/LUMA_EFFECT_ENGINE_VISION.md), [08–17](../research/08-17-firmware-architecture-performance.md).
