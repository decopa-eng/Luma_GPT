> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/76-independent-technical-audit.md).

# 76 — Bağımsız eleştirel teknik denetim
Tarih: 2026-12-12. Araştırma girdisi: Luma main `f27c464527f3f4c56a26d5874e6b258290cf3aef`. Durum: kaynak temelli tasarım/karar önerisi; üretim onayı veya uygulanmış firmware değildir.
Bu denetim önceki araştırmaların ayrı bir sentez turunda eleştirilmesidir; bağımsız insan uzman denetimi değildir. Tüm mevcut dosyalar sabit ref ile getirildi, kapanış bölümleri ve hedeflenen sözleşmeler incelendi. Her satır ve dış kaynak baştan audit edilmedi. İddia sınıfları: S=arşiv kaynak gözlemi, D=resmî doküman, H=analitik hipotez, M=bu tur çalıştırılmış soyut model. Firmware/HIL yok.

## Sabit girdi envanteri
| Dosya | Blob SHA | Byte |
|---|---|---:|
| [01-wled-overview.md](01-wled-overview.md) | `2b283f0bf7de96bd107e090ebf3589dcdf986281` | 3988 |
| [02-wled-source-architecture.md](02-wled-source-architecture.md) | `cddbee7b6da8900e5b1c11a9d472eb6ef8418785` | 8974 |
| [03-wled-security-reliability.md](03-wled-security-reliability.md) | `9c7fbd387971ee77fdf73993336609e89da1f192` | 6754 |
| [04-wled-effects-usermods.md](04-wled-effects-usermods.md) | `540dff39ca2d5d734a68149f97ee938be6cd0f6c` | 8452 |
| [05-wled-hardware.md](05-wled-hardware.md) | `996ef391c918f036d14e843a1102c87354fd17d0` | 9438 |
| [06-luma-design-directions.md](06-luma-design-directions.md) | `384ba3f106c6f570335534ad778e8a4b4ac767a7` | 4693 |
| [07-wled-related-projects.md](07-wled-related-projects.md) | `8fe770210394526ab2d588c1865a544ac2c881c7` | 13551 |
| [08-17-firmware-architecture-performance.md](08-17-firmware-architecture-performance.md) | `665679f8f69dcb776b5de80a315037c160a5e733` | 105564 |
| [18-27-effects-color-rendering.md](18-27-effects-color-rendering.md) | `02b3c51da39a4926680510105df2ab41c2744d79` | 96067 |
| [28-37-ui-ux-web-application.md](28-37-ui-ux-web-application.md) | `a3ee941bd683dd4610d2b911d0766ad217795ca4` | 204495 |
| [38-47-network-automation-integrations.md](38-47-network-automation-integrations.md) | `a7c1e42a159c5df303eb3574ac39f406e965f089` | 90461 |
| [48-57-hardware-electronics.md](48-57-hardware-electronics.md) | `42d487c1faa374f858717a4e7c1ed8c65a1806c7` | 71978 |
| [58-67-security-reliability-quality.md](58-67-security-reliability-quality.md) | `88762fa518ae644ee03e831c508c8d23556efd99` | 105166 |
| [78-92-inmp441-i2s-dsp-audio-reactive.md](78-92-inmp441-i2s-dsp-audio-reactive.md) | `f9cd50e974c45c23df543681cbf0832c85f434ae` | 213355 |
Önceki dosyalar değiştirilmez. 68–75 yeni ürün kararı, 77 yeni sentez.

## Çelişki çözümü ve karşıt görüşler
| ID | Kanıt / çelişki | En güçlü itiraz | Birleştirilmiş karar | Kapı |
|---|---|---|---|---|
| C01 | 06 ve 18–27 audio P2, 78–92 §22 D18 P0 | mikrofon ek yükü MVP'yi geciktirir | Kullanıcı şartı INMP441; local RMS/bands/bass P0; onset/BPM ve sync ayrı P2 | A04–06 |
| C02 | 05 WLED 12 digital budget vs 08–17 §20 one DMA TX | dört RMT kanalı = dört DMA sanılabilir | S3 native v5.5.6 tek DMA TX; 4 mixed hedef koşullu, P0 tek | A02 |
| C03 | 48–57 §54.2 vs 78–92 eski GPIO örnekleri | yanlış board pin, flash/USB çakışması | D02 ve §54.2 eşleşir, S3 15/16/17 ve LED4 aday; classic 14/26/35; board profile veto | A01 |
| C04 | 08–17 §21 modern timing vs generic 800k/300us | stock 10MHz encoder ve tüm lotlar uyumlu varsayımı | explicit timing/lot profile; unknown no qualified output; 1.30us +350us örnek, HIL | A02 |
| C05 | 18–27 RGB16 vs 08–17 raw RGB8 | fazla RAM, DMA/PSRAM cache risk | linear RGB16 composition, internal RGB8 wire ownership; admission per class, no forced PSRAM | A02,A25 |
| C06 | 38–47 DDP P0 vs 06/08 minimal P0 | UDP auth yok, backpressure/memory etkisi | P1 opt-in isolated lease after native core; A17 | A17 |
| C07 | 28–37 Preact earlier vs AB final vanilla | no npm/test environment | vanilla ES modules, native controls and deterministic gzip; no bundle claims | A11,A12 |
| C08 | browser trust, WLED legacy WS/HTTP vs 58–67 TLS | HTTPS local certificate trust UX unresolved | verify trust bootstrap; no bypass, no insecure admin; provisioning is critical gate, not solved by self-signed cert alone | A07 |
| C09 | 38–47 epoch/revision vs UI ACK | number precision/optimistic state | canonical uint64 decimal string + epoch; applied/durable/TX/optical separate | A08 |
| C10 | 03 global PIN/GET reset vs native | same-origin not auth | per-client auth + scoped mutation, CSRF/Origin and bounded requests | A07 |
| C11 | 48–57 estimated power vs measured current | software reset or OE does not extinguish last frame | estimate clearly labelled, independent fusing and risk-appropriate cutoff; no unsafe energization | A14 |
| C12 | 58–67 secure boot/antirollback vs recovery | eFuse irreversible, old slot may ineligible | no eFuse during research; signed A/B, explicit eligibility, verified recovery; no downgrade bypass | A10 |
| C13 | storage CRC vs adversary | CRC not cryptographic auth | integrity check and authenticated storage as threat model; generation and old compatible data; no auto-format | A09 |
| C14 | audio 24-bit transport vs acoustic resolution | mic clock/slot alignment and physical noise | 64 BCLK/frame, mono valid selected slot, 24k candidate, no stereo/ENOB claim | A04 |
| C15 | audio 93.75 features/s vs 10Hz preview | shared resource and privacy risk | audio snapshot internal, UI 10Hz latest derived only, ≤2 shared subscribers | A06,A15 |
| C16 | DSP synthetic beat successes vs negative examples §19–22 | metrical ambiguity and false triggers | no P0 automatic BPM/onset guarantee; experimental gate dataset+confidence | A23 |
| C17 | 18–27 dither vs instantaneous power | peak code can exceed average budget | defer until instantaneous bounds/flicker verified | A21 |
| C18 | WLED ID dynamic (04, JSON API) | imported preset may mean different effect | source version/build-specific mapping and dry-run, no macro execution | A18 |
| C19 | 28–37 99 P0 UX candidates vs small embedded MVP | features count and conditional horizontal requirements confused | cluster into core modules, conditional controls only when capability exists | A11,A12 |
| C20 | 01–03 historical CVE/release vs 58–67 later audit | unverified version/CVE in older snapshot | use 58–67 evidence for source-level design; no official CVE/severity or live exploit claim without independent verified record | A26 |
| C21 | diagnostics 32/40 KiB reserve | nominal free SRAM not DMA capacity | ≥40KiB post-peak initial target; largest-block/stack separately, early alarm not admission | A25 |
| C22 | hardware 4-lane Advanced vs physical test unavailable | theoretical FPS no field proof | exact board/lot/capacity remain unqualified; no actual product endorsement | A01,A02 |
| C23 | earlier full source/UI audit vs closed proprietary products | no dynamic competitor tests or full licenses | no superiority/legal conformance assertion; tests remain NOT RUN | A26,A27 |

## Independently rechecked primary evidence (this turn)
- [WLED settings](https://kno.wled.ge/features/settings/), [presets](https://kno.wled.ge/features/presets/), [JSON API](https://kno.wled.ge/interfaces/json-api/): JSON backup and command-bearing presets, custom palette ID version difference support bounded import, not full fixture conformance.
- [ESP-IDF S3 RMT](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html): DMA capability varies by chip. The single concurrent DMA TX conclusion is from 08–17 pinned driver source (v5.5.6 and v6.1.1), not inferred solely from public API. No source recompile.
- [ESP-IDF I2S](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/peripherals/i2s.html): standard two-slot mode/DMA; [TDK INMP441 datasheet page 11](https://invensense.tdk.com/wp-content/uploads/2015/02/INMP441.pdf#page=11) search index confirms signed 24-bit and 64 clocks. Full PDF open failed this turn; 78–92 prior primary review is input, no new full-page audit claim.
- [ESP-IDF OTA](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/system/ota.html): pending verify, explicit mark valid/rollback; [security](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/security/security.html), [flash encryption](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/security/flash-encryption.html): security mechanisms and target-specific irreversible provisioning. Latest docs not selected SDK.
- [WCAG 2.2](https://www.w3.org/TR/WCAG22/) single-pointer non-drag alternative; 44px product target distinct from AA minimum. [HA MQTT](https://www.home-assistant.io/integrations/mqtt/) and [light](https://www.home-assistant.io/integrations/light.mqtt/) discovery/availability/color mode; no integration tested.

## Executed calculations and counterexamples
This turn JS arithmetic 10 wire scenarios (N=100/300/600/1000/2000; bit=1.25/1.30us; reset .35ms) using T=N*24*bit/1000+.35 and FPS=1000/T:
| N | 1.25us ms / FPS | 1.30us ms / FPS |
|---:|---:|---:|
|100|3.35 / 298.51|3.47 / 288.18|
|300|9.35 / 106.95|9.71 / 102.99|
|600|18.35 / 54.50|19.07 / 52.44|
|1000|30.35 / 32.95|31.55 / 31.70|
|2000|60.35 / 16.57|62.75 / 15.94|
So 600px 60fps single lane impossible under either candidate, even before CPU overhead. 300px 60fps frame budget 16.667ms, wire 9.71ms, if sequential residual 6.957ms; overlap may help but not guarantee. 24k/512/256 gives 1.536MHz BCLK, 46.875Hz bins, 21.333ms window, 10.667ms hop, 93.75 features/s. 6*128*8=6144 bytes DMA; 19456+24*512+8=31752 bytes audio estimate. Actual hardware not measured. Import predicate 22/22 reference expectations (68 §68); not firmware/parser. All results are limited models, not independent third-party tests.

## Alternatives and veto
Fork WLED could accelerate compatibility and inherit proven features; disadvantages coupling/global state, upgrade merge, inherited licensing/architecture. Independent ESP-IDF wins proposed bounded contract control, loses mature ecosystem; do not claim lower latency before measurement. Arduino quicker bring-up; native driver ownership and explicit capability fit IDF. Native UI avoids npm but manual typing/maintenance risk; semantic HTML + JSDoc schema and test contract. One worker audio avoids copies but may overrun; bounded capture gap invalidation, split only after evidence. Simple fixed feature pipeline vs no-code graph reduces resource uncertainty. P0 TLS trust unresolved must be solved, not silently relaxed. Electrical safety and privacy can veto any score. No full compliance/certification claim.

## Closure
All 14 pre-existing reports accounted for at exact commit; major cross-domain contracts above, 68–75 research, acceptance and risk records created. Independent human review, target build, flash/PCB/logic-analyzer, real users, proprietary source/license access and full normative protocols not performed. Per user's constraint these are NOT RUN / external validation, not blockers to desk-report archiving. Critical unknowns remain release blockers; no production/implementation approval. No absolute error-free guarantee. This is a scoped critical audit, not exhaustive independent re-performance of every underlying research experiment. Decision hierarchy: explicit user requirements > physical safety/security/privacy > current 77 contract > historical suggestions; risk cannot be waived by precedence. See [risk register](RISK_REGISTER.md).
