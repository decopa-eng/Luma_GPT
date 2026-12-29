> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/08-17-firmware-architecture-performance.md).

# 08–17 — Luma firmware mimarisi ve performans araştırması

Tarih: 2026-12-12. Durum: kaynak doğrulamalı tasarım girdisi; **donanım benchmark'ı, üretim onayı veya uygulanmış özellik değildir**. Kapsam: ESP32 (klasik) ve ESP32-S3, WS2812B RGB öncelikli; RGBW ayrı format senaryosu. Bu belge önceki 01–07 araştırmalarının tamamlayıcısıdır. Diğer dosyalara veya INDEX'e değişiklik yapılmaz.

## 1. Karar özeti ve kanıt standardı

Öneri: bağımsız ESP-IDF C/C++ firmware, bir çıkışlı RMT MVP; S3'te DMA destekli RMT seçeneğini, klasik ESP32'de non-DMA RMT ve SPI DMA alternatifini aynı donanımda ölç. Başlangıçta tek render/output sahibi, sabit boyutlu havuzlar, typed komutlar, sürüm kontrollü durum, monotonic frame clock, güvenli açılış. İkinci göreve ayrılan output pipeline, çoklu çıkış, LCD_CAM ve PSRAM optimizasyonu ancak ölçüm gerektiriyorsa eklenmeli. S3 N16R8 referans geliştirme profili öneridir; gerçek kart/modül henüz doğrulanmadı. 8 çıkış RMT ile S3'te doğrudan gerçekleştirilemez. Hiçbir kütüphaneye mutlak hız üstünlüğü atfedilmez.

Kanıt sınıfları: K = sabit commit üzerinden incelenen kaynak; D = resmi sürümlü doküman; I = issue/PR bildirimi, bağımsız reproduksiyon değil; H = teorik hesap; T = tasarım önerisi/hipotez; M = Luma üzerinde ölçüm (bu belgede yok). K kaynaklarının seçilen fonksiyonları incelendi; tüm bağımlılık ağacı ve her satır audit edilmedi. 'Bilinmiyor' sayısal veri olmadığını ifade eder. Sürüm/commit bilgisi performans sonucu değildir.

### Mevcut arşiv ile ilişki

| Belge | Blob SHA | Luma'ya aktarılan tasarım konusu |
|---|---|---|
| 01 | 2b283f0bf7de96bd107e090ebf3589dcdf986281 | WLED özellikleri/sürüm ve lisans sınırı |
| 02 | cddbee7b6da8900e5b1c11a9d472eb6ef8418785 | Kooperatif loop, segment, bus, realtime ownership |
| 03 | 9c7fbd387971ee77fdf73993336609e89da1f192 | Auth, persistence, allocation ve recovery riskleri |
| 04 | 540dff39ca2d5d734a68149f97ee938be6cd0f6c | Registry, stable effect ID, per-segment state |
| 05 | 996ef391c918f036d14e843a1102c87354fd17d0 | SoC/pin/bus kısıtları, donanım ve elektrik |
| 06 | 384ba3f106c6f570335534ad778e8a4b4ac767a7 | MVP sınırı, yerel kontrol, diagnostics |
| 07 | 8fe770210394526ab2d588c1865a544ac2c881c7 | Fork ve dış uygulama ekosistemi |
| INDEX | f98f8d8bb3c9ecb1086ccacf5a755ea5f806c8e3 | Arşiv kapsamı ve doğrulama sınırları |

Dosyalar GitHub'dan yeniden çekildi; yukarıdaki SHA'lar blob kimlikleridir, commit değildir. Bu çalışmada görülebilen içerik bölümleri ve önceki arşiv sonuçları kullanıldı; önceki tüm ham araştırma çıktıları ve sohbet raporunun tam metni erişilebilir değildi. Önceki CVE, yıldız sayısı, sürüm güncelliği gibi iddialar otomatik olarak doğrulanmış kabul edilmez.

## 2. Düzeltme kaydı

| Hatalı/genelleyici ifade | Doğru yaklaşım |
|---|---|
| 1000 RGBW LED tek/çift tampon 8000/16000 B | 4000/8000 B; 1000 RGB 3000/6000 B; RGBX dahili format 4000/8000 B, wire RGB yine 24 bit |
| Belleği FPS ile çarparak kapasite bulmak | Kapasite bayt; bant genişliği B/s = frame bytes × FPS; encoded/staging ayrı |
| 1000 toplam LED 8 hatta 2400 FPS | 125 LED/hat, 30 µs/RGB LED + 300 µs reset ile 246.9 FPS; 1000 LED/hat 33.0 FPS |
| RMT sembolü 16 bit | 32 bit word; iki duration/level çifti, duration alanları 15 bit |
| S3 8 bağımsız TX RMT ve her kanalda garanti DMA | 4 TX + 4 RX aday; native IDF 5.5.6/6.1.1 yalnız son TX kanalını DMA için tarıyor, S3 tek grup → en fazla bir native DMA TX (bkz. §20); non-DMA bellek blokları ve allocation ayrıca |
| ESP32-S3 I2S = klasik I2S LCD | S3 LCD_CAM ayrı periferal; klasik ESP32 I2S LCD mode; PARLIO bu iki hedefte yok (IDF 5.4.1 caps) |
| PSRAM her DMA için serbest veya hiçbir DMA için mümkün değil | Klasik internal DMA şartı; S3 GDMA external memory donanım yeteneği var, SDK/backend/cache/alignment kısıtları belirler |
| FreeRTOS SMP ilk IDF 6 ile geldi | ESP-IDF 5.x IDF FreeRTOS SMP, önceki çift çekirdek IDF FreeRTOS sürümleri de var; sürüm semantiğine bak |
| Adafruit ESP32 bit-bang | İncelenen esp.c Arduino 3.x RMT, legacy RMT yolu da var |
| ESP-IDF her zaman hızlı; led_strip en hızlı | Aynı SoC/sürücü/flags üzerinde benchmark gerektirir |
| WLED tek görevli | Uygulama loop kooperatif; ağ, RTOS, IRQ ve platform işleri ayrıca çalışır |
| Tüm shared data mutex ister | Tek sahiplik, immutable snapshot, queue, atomik/fence veya kısa lock; ISR mutex kullanmaz |
| FastLED tüm LCD backend'leri aynı ve tam-frame boyutu toplam LED × sabit | Backend ve commit ayrımı; max lane, bit cadence, bus width, padding, chunk ve buffer sayısı belirleyici; güncel RGB yolu aşağıda |
| Refresh async her zaman nonblocking | Kuyruk doluluğu ve completion wait ayrıca; led_strip seçilen snapshot'ta wait -1; HAL timeout tasarımı gerekli |

## 3. WLED sabit kaynak, sorunlar ve ihtiyaçlar

Baseline: [v16.0.1 commit 29b389df1c1aaec6ff53aea742d17063b985906c](https://github.com/wled/WLED/commit/29b389df1c1aaec6ff53aea742d17063b985906c), commit zamanı 2026-06-30. [Release kaydı](https://github.com/wled/WLED/releases/tag/v16.0.1) 2026-07-07 18:19:48 UTC yayınını doğruluyor; commit tarihi ayrıdır. GitHub repo metadata EUPL-1.2 doğruladı; dağıtım öncesi [LICENSE](https://github.com/wled/WLED/tree/29b389df1c1aaec6ff53aea742d17063b985906c) ve bundled bağımlılık lisansları kontrol edilmeli. WLED'in tüm özelliklerini taşımak gerekmiyor.

K: [loop 41–247](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled.cpp#L41-L247) usermod, playlist, preset ve strip.service() sıralamasını gösterir; [1318–1390](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L1318-L1390) segment yürütme, transition, show. Luma için bounded user callbacks, render deadline ve network ayrımı; WLED'in driver abstraction, stable feature discovery, segment mapping fikirleri korunmalı. Kod kopyalama kararı ayrı lisans ADR'si.

Aşağıdaki örnekler GitHub issue sorgusundan alınmıştır. Açık/kapalı bilgisi sorgu anı; tüm issue/PR evreni taranmamıştır. Raporlanan ölçüm M değildir.

| Issue / tarih / durum | Bildirilen ortam ve tekrar üretim | Kök neden güveni | Luma gereksinimi |
|---|---|---|---|
| [5264](https://github.com/wled/WLED/issues/5264) 2026-01-03 açık | 0.15.0 RMT flicker, rapora göre 0.15.3 yüksek öncelikli IRQ düzeltmesi; C3 farklı; portlar arası fark | Bildirenin ölçümü, fix commit bağımsız teyit edilmedi | IRQ latency ve farklı protokol tolerans testi, Wi-Fi/flash stress |
| [5358](https://github.com/wled/WLED/issues/5358) 2026-02-07 açık | ESP32-WROOM, 30 WS2813, GPIO33; I2S 3-step yaklaşık 417 ns T0H, RMT alternatifleri çalışmış | Bildirilen karşılaştırma, gerçek LED revizyonu teyitsiz | Chip-specific timing profili; scope ile T0H/T1H/reset |
| [5924](https://github.com/wled/WLED/issues/5924) 2026-10-21 açık | ESP32 Dig-Quad Ethernet, 16.0.0/16.0.1, 60 s preset UDP sync; bildirilen heap düşüşü ve reboot | Leak mekanizması doğrulanmadı | Per-event heap delta, bounded TX queue, 72 h sync soak |
| [4779](https://github.com/wled/WLED/issues/4779) 2025-07-17 açık | ESP32/S3, 32×32+ 2D, 1D FX, Aurora→Android, büyük segmentte crash | Hata raporu, kesin kök neden yok | Geometry invariant, allocation failure ve transition stress |
| [6023](https://github.com/wled/WLED/issues/6023) 2026-12-02, kapalı 12-03 | ESP32 varyantlarında realloc fallback | [kaynak](https://github.com/wled/WLED/blob/0e1f77a899d7fb02166418708e065ea94afb8c4e/wled00/util.cpp#L893-L919) d_realloc_malloc satır 895–898: realloc sonrası validate ve eski ptr free görülüyor; successful move + validation reject halinde eski ptr invalid olabilir. p_ yolu aynı snapshot'ta farklı; aynı hatayı otomatik varsayma. Fix [PR 6024](https://github.com/wled/WLED/pull/6024) ve merge bee516b220d0f948a0c719dbe9e2a77d9e7aed38 ile doğrulandı | Başarı sonrası eski pointer kullanılmaz; fault injection ve sanitizer |
| [5570](https://github.com/wled/WLED/issues/5570) 2026-05-05 açık | 16.0.0 TM1814, PSU ile erişim yok, USB ile erişim; 0.15.5 çalışmış | Elektrik/firmware ayrımı yapılmadan kök neden bilinmiyor | Brownout, rail ve reset reason birlikte ölç |
| [5931](https://github.com/wled/WLED/issues/5931) 2026-10-23 açık | ESP8266 50 WS2812B, audio, buffer RAM hatası | Luma hedefi değil, leak/fragmentation hipotezi | Fallback, heap watermark, uzun süreli audio testi |
| [5211](https://github.com/wled/WLED/issues/5211) 2025-12-19 açık | iki SM16825 portu, save sonrası flicker | Chip-specific, nedensellik belirsiz | Atomic reconfigure, port ownership |

### PR ve fix doğrulaması (12 Aralık 2026)

| PR | Tarih/durum ve merge | Kanıt ve Luma etkisi |
|---|---|---|
| [6024](https://github.com/wled/WLED/pull/6024/files) | 2026-12-03 main merged [bee516b](https://github.com/wled/WLED/commit/bee516b220d0f948a0c719dbe9e2a77d9e7aed38) | #6023 timeline ve diff doğrulandı; d_realloc_malloc reallocOK bilgisini validation öncesinde kaydediyor, old ptr ancak realloc failure durumunda free; iki fonksiyonda size=0 ayrı. Test: move/in-place/fail/zero/min-heap reject. Stable v16.0.1'den sonraki merge. |
| [5704](https://github.com/wled/WLED/pull/5704) | 2026-11-03 main merged [c827698](https://github.com/wled/WLED/commit/c82769893143b488cbd1f6f12abc13c454f08645) | Changed-files listesi yeni WLEDpixelBus ve RmtHiDriver, bus_wrapper/config, FX, settings değişikliklerini doğruluyor; PR açıklaması paralel ping-pong DMA, ayarlanabilir timing ve bazı durumlarda %30 FPS artışı iddia ediyor (I, bağımsız ölçüm değil). Stable NeoPixelBus mimarisi güncel main için otomatik geçerli değil. Luma: ikinci benchmark baseline olarak bu merge ve sonraki sabit main snapshot, timing profile, bounded DMA staging. |
| [5631](https://github.com/wled/WLED/pull/5631/files) | 2026-05-20 main merged [2d3c8c9](https://github.com/wled/WLED/commit/2d3c8c9920bf97c8545fbee560a6d59c44d3cfe2) | Diff: BFRALLOC_ENFORCE_PSRAM doğrudan SPIRAM-only malloc yerine p_malloc fallback; issue #5629 bağlantısı PR'da. Luma: strict DMA capability ile preferred PSRAM ayrı API; fallback internal reserve tüketimini sınırla. |
| [5691](https://github.com/wled/WLED/pull/5691) | 2026-11-04 closed, merged değil | C3 glitch azaltmak için LED idle wait önerisi; kapalı olması düzeltme garantisi değil; #5435 portu olarak tanımlanmış. |
| [5316](https://github.com/wled/WLED/pull/5316) | 2026-01-24 açıldı, açık | DMX channel bounds düzeltmesi önerisi; Luma kapsamı dışı protokol, ortak typed bounds validation gereksinimi. Diff doğrulanmadı. |

PR 6024 ve 5631 patch'leri doğrudan incelendi; diğerlerinin tüm diff'i veya merge ancestry release bazında henüz doğrulanmadı.

Topluluk kanıtı (I, kontrollü deney değil): [WLED #5264 tartışması](https://github.com/wled/WLED/issues/5264); [WLED #5198 ESP32-C3 WS2805 flicker bildirimi](https://github.com/wled/WLED/issues/5198); [WLED forum, Wi-Fi etkinliğinde analog PWM flicker](https://wled.discourse.group/t/analog-leds-flicker-when-esp32-has-wifi-activity/2576) — analog örnek WS2812B ile aynı kök neden değildir. [WLED release notes](https://github.com/wled/WLED/releases) 0.15.1'de RMT flicker/network yükü gerekçesiyle I2S önceliği bildiriyor. Sonuç: sürüm, IRQ, power, data level, kablo ve Wi-Fi testlerini faktöriyel ayır; forumdan hata yaygınlığı veya kesin kök neden hesaplama.

## 4. Rakip/ekosistem ayrımı

| Aday | Sınıf ve alınabilecek fikir | Maliyet/risk (T) |
|---|---|---|
| [WLED](https://github.com/wled/WLED), [MoonModules](https://github.com/MoonModules/WLED-MM) | Firmware/fork; metadata, efekt, gelişmiş UI/segment | Büyük kapsam, regression yüzeyi, upstream merge ve lisans |
| [ESPHome](https://esphome.io/components/light/) | Declarative device firmware; HA discovery ve YAML | Framework maliyeti; Luma özel render motoru için ölç |
| [Tasmota](https://github.com/arendst/Tasmota) | Firmware; lokal MQTT/kurulum | Genel IoT kapsamı, efekt hedefi farklı |
| [Pixelblaze](https://electromage.com/) | LED controller ürünü; canlı pattern editing, preview | Kapalı kaynak bölümler; benchmark olmadan runtime üstünlüğü yok |
| [ESPixelStick](https://github.com/forkineye/ESPixelStick) | Network pixel receiver firmware; stream ve sync | Lokal effect UX hedefi farklı |
| [xLights](https://xlights.org/), [FPP](https://github.com/FalconChristmas/fpp), [LedFx](https://github.com/LedFx/LedFx) | Harici sequencing/playback/audio host; Luma için DDP ve diğer stream interoperability | ESP32 firmware rakibiyle CPU/RAM doğrudan kıyaslanamaz |

GitHub repository metadata kontrolü (12 Aralık 2026): WLED ve MoonModules EUPL-1.2, Tasmota GPL-3.0; ESPHome NOASSERTION repo metadata; LICENSE dosyası runtime GPLv3/Python MIT ayrımını doğruladı (Bölüm 14). ESPixelStick için SPDX alanı yok, dosya düzeyi lisans doğrulaması gerekli. Rakiplerin güncel release ve kaynak içi CPU/RAM/flash ölçümleri bu turda doğrulanmadı. Ürün sınıfı karşılaştırması bir ön elemedir. Luma hedefi: yerel hızlı UI, güvenli config, p99 frame pacing, kaynak sınırları ve restore; özellik sayısı yarışı değil.

## 5. SoC ve SDK gerçekleri (K/D)

SDK sabit araştırma referansı: [ESP-IDF v5.4.1 / 4c2820d377d1375e787bcef612f0c32c1427d183](https://github.com/espressif/esp-idf/commit/4c2820d377d1375e787bcef612f0c32c1427d183). Bu sürüm üretim için güncel güvenlik önerisi değildir. Üretim seçimi desteklenen patch release ve security advisories değerlendirmesinden sonra yapılır.

| Özellik | ESP32 | ESP32-S3 |
|---|---|---|
| RMT | 8 ortak TX/RX adayı, toplam 8; 64 word/blok | 4 TX + 4 RX, 48 word/blok; TX sync desteği; native DMA TX en fazla 1 (§20) |
| RMT DMA | Yok | SOC_RMT_SUPPORT_DMA=1, driver ve DMA allocation'a bağlı |
| Paralel LCD yolu | I2S LCD mode | LCD_CAM I80/RGB ayrı; normal I2S audio seri çıkışla aynı değil |
| SPI | Genel amaçlı SPI host + DMA; flash bus ayrılır | Genel amaçlı SPI host + GDMA; flash/PSRAM cache bus ayrılır |
| PARLIO | Bu target'ta yok | Bu target'ta yok |
| PSRAM | Board'a bağlı; internal DMA staging; HIMEM > mapped aperture bank switch, sıradan pointer değil | SOC_PSRAM_DMA_CAPABLE ve AHB GDMA PSRAM desteği; DMA descriptor internal, alignment/cache ve backend şart |
| DMA contention | Peripheral-specific | 5 AHB GDMA pair, allocation ortak kaynak |

Kaynak: [ESP32 soc_caps 228–304](https://github.com/espressif/esp-idf/blob/4c2820d377d1375e787bcef612f0c32c1427d183/components/soc/esp32/include/soc/soc_caps.h#L228-L304); [S3 caps 31–58](https://github.com/espressif/esp-idf/blob/4c2820d377d1375e787bcef612f0c32c1427d183/components/soc/esp32s3/include/soc/soc_caps.h#L31-L58), [164–169](https://github.com/espressif/esp-idf/blob/4c2820d377d1375e787bcef612f0c32c1427d183/components/soc/esp32s3/include/soc/soc_caps.h#L164-L169), [275–305](https://github.com/espressif/esp-idf/blob/4c2820d377d1375e787bcef612f0c32c1427d183/components/soc/esp32s3/include/soc/soc_caps.h#L275-L305). Caps maksimum aday sayısıdır; actual DMA, RMT memory, pin ve IRQ tahsisi runtime'da doğrulanır. S3 DMA donanım desteği eski IDF 4.4/5.0 dokümanlarında henüz SDK destekli değildi; [5.4.1 PSRAM](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-guides/external-ram.html) kısıtları açıklıyor. Flash cache kapalıyken external RAM erişimi riskli; driver data/symbol/descriptor gereksinimlerini tek tek kontrol et. [ESP32 external RAM](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-guides/external-ram.html), [HIMEM](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/himem.html), [LCD FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/lcd.html), [RMT FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/rmt.html).

RMT: 10 MHz resolution örneğinde tick 100 ns; 1.25 µs bit periyodu tam tick karşılığı değildir. T0H/T0L/T1H/T1L ayrı profile, toplam period ve tolerans ölçümü şart. Klasik RMT ISR refill gecikirse yanlış pulse; S3 DMA ISR sıklığını azaltabilir ama gerçek bus/encoder latency ölçülmeli. RMT [ESP32](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/peripherals/rmt.html) / [S3](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-reference/peripherals/rmt.html) payload completion'a kadar immutable; encoder cache-safe yolunun çağırdığı tüm kod/veri IRAM/internal olmalı. ISR'de log, malloc veya blocking API yok. SPI bit expansion (3 bit/WS bit, nominal 2.4 MHz) 0=100, 1=110 örneği; 417/833 ns high, her revizyona uygun değil; CS'siz LED data hattına başka SPI transaction gitmemeli. SPI host'u dedicated ayır. Bit-bang Wi-Fi etkin MVP için önerilmez.

## 6. LED kütüphanesi kaynak karşılaştırması

Sabit snapshot'lar (K): FastLED aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33 (2026-12-11), NeoPixelBus 882b804205f537b12788978c1abb7cd50fefffd4 (2026-02-16), Adafruit 3a8bb927cfe1106f7c66856b18a5fbd7fedffa45 (2026-12-10), Espressif extra components 6e8245736dc39758e738a8ec21d4ea8b94f50d99 (2026-12-11). HEAD snapshot sabitlenmiş olsa da bir released component/SDK compatibility garantisi değildir.

| Backend | API/ownership ve RAM | CPU/latency risk | Lisans/bakım |
|---|---|---|---|
| ESP-IDF native RMT | rmt_transmit queue + encoder; caller payload immutable; completion fence; DMA S3 | Classic IRQ refill, S3 DMA; HAL finite timeout mümkün; CPU/flash ölçülmedi | IDF Apache-2.0 genel, dosya lisanslarını kontrol; düşük abstraction ihtiyacı |
| Espressif led_strip RMT | pixel_buf N×C; refresh, refresh_async, refresh_async_done, atomic trans_state; wait_all_done(-1) | blocking completion; encoder CPU ve RMT SRAM; finite wait için native HAL değerlendirilir | Component lisansı ve IDF compatibility manifest pinlenmeli |
| Espressif led_strip SPI | encoded buffer; DMA internal zorunlu bu implementation'da; async submit/completion; owns host | encode maliyeti, dedicated bus; incelenen wrapper portMAX_DELAY kullanır, native HAL'de finite timeout zorunlu (§21) | Aynı component; resource conflict testi |
| Adafruit NeoPixel | Arduino 3.x global show mutex, static expanded rmt_data_t buffer; rmtWrite WAIT_FOR_EVER; legacy RMT translator | Show seri, allocation on resize; 4 byte symbol ×8 ×N×C = 96N RGB /128N RGBW B expanded (H, Arduino3 path) | LGPL-3.0 genel bildirimi; exact lisans verify; Arduino API bağımlılığı |
| NeoPixelBus legacy RMT | editing/sending buffer swap, optional consistency copy, IsReadyToUpdate | IRQ refill, previous completion wait; IDF4 legacy API; IDF5 uyumu release bazında | LGPL-3.0 genel bildirimi, doğrula; geniş backend seçenekleri |
| FastLED LCD RGB | 16-bit parallel bitplanes, double frame, scratch copy, busy frame drop; PSRAM requested | encode+DMA; blank/reset/gap scope testi; current source legacy I80 files disabled | MIT genel bildirimi, doğrula; çok backend ve API değişimi |
| FastLED RMT/I2S ve NeoPixelBus I2S | alternatifler mevcut; güncel tüm paths ayrıntılı doğrulanmadı | CPU, buffer sizing, IRQ refill backend'e göre değişir | P1 benchmark, şimdilik MVP dependency değil |

Kaynaklar: [led_strip RMT L40–151](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_rmt_dev.c#L40-L151), [SPI L40–55](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_spi_dev.c#L40-L55), [SPI L133–243](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_spi_dev.c#L133-L243), [Adafruit esp.c L38–127](https://github.com/adafruit/Adafruit_NeoPixel/blob/3a8bb927cfe1106f7c66856b18a5fbd7fedffa45/esp.c#L38-L127), [legacy L164–250](https://github.com/adafruit/Adafruit_NeoPixel/blob/3a8bb927cfe1106f7c66856b18a5fbd7fedffa45/esp.c#L164-L250), [NeoPixelBus L595–688](https://github.com/Makuna/NeoPixelBus/blob/882b804205f537b12788978c1abb7cd50fefffd4/src/internal/methods/NeoEsp32RmtMethod.h#L595-L688).

### FastLED: önceki LCD formülünün kaynakla düzeltilmesi
[FastLED RGB LCD L210–365](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/lcd_cam/channel_driver_lcd_rgb.cpp.hpp#L210-L365), [scratch/encoding L367–450](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/lcd_cam/channel_driver_lcd_rgb.cpp.hpp#L367-L450). Bu snapshot'ta legacy I80 files .disabled uzantılı; eski README/release notundan aktif backend çıkarımı yapılmamalı. RGB LCD yolunda L=max lane RGB pixel sayısı, k=aktif lane, w=min(L,42), h=ceil(L/w), 96 samples/LED (24 bit ×4), 16-bit sample. Bir frame buffer=192wh bayt, double=384wh, scratch=3kL. Örnek 1000 toplam LED, 8×125: w=42, h=3, wh=126; double DMA framebuffer 48,384 B + scratch 3,000 B (render ve diğer driver maliyetleri hariç). 1000 tek lane w=42 h=24: double 387,072 B + scratch 3,000 B. Bu yol RGB'ye özel; RGBW hesabı başka backend'de doğrulanmadan uygulanmaz. Padding/blank fiziksel timing'i etkiler; exact wire FPS ölçülür. PSRAM requested true, gerçek allocation fallback ve peripheral DMA ayrıntısı ayrıca doğrulanmalı. Genel packed bitplane modelinde W byte/sample, q samples/bit, b bits/pixel, longest L için WqbL tek frame; chunked staging D buffers × Wqb × chunk_pixels; descriptor, alignment ve reset ek. Bu genel model ilgili kütüphane chunking implementasyonunun doğrulanması değildir.

### Performans ve bakım karar tablosu
| Aday | CPU/RAM/flash/gecikme/FPS | Kararlılık ve güvenlik | Geliştirme/bakım (T) |
|---|---|---|---|
| native RMT | CPU/flash/latency bilinmiyor; raw buffers 2NC; encoder staging ayrıca; FPS wire bound | allocation, cache/IRQ ve timeout test | orta, SDK API'ye yakın |
| led_strip | CPU/flash bilinmiyor; own pixel buffer; SPI 3×raw model | async wait timeout ve bus ownership audit | düşük başlangıç, orta integration |
| NeoPixelBus | CPU/flash bilinmiyor; iki raw buffer yolu; gerçek submit süresi bilinmiyor | legacy IRQ, driver/swap semantics | Arduino/IDF uyum maliyeti |
| Adafruit | CPU/flash bilinmiyor; expanded memory yukarıda; blocking | global mutex ve sınırsız wait | basit demo, pipeline için zayıf aday |
| FastLED | CPU/flash bilinmiyor; RGB LCD kesin formül yukarıda; wire bound | backend ve pin/PSRAM/IRQ çeşitliliği, regression | efekt araçları güçlü; output bağımlılığı karmaşık |

GitHub repository metadata: FastLED MIT, NeoPixelBus LGPL-3.0, Adafruit NeoPixel LGPL-3.0. Bunlar proje genelindeki SPDX etiketleridir, her dosya ve bağımlılık için lisans denetimi yerine geçmez. Espressif component manifest ve lisans doğrulandı (Bölüm 15).

Hiçbir CPU yüzdesi, FPS benchmark sonucu, binary boyutu veya hata oranı uydurulmadı. Güvenlik değerlendirmesi API/resource ownership riskidir, tam güvenlik denetimi değil.

## 7. Framework, build ve bağımlılıklar

| Seçim | Avantaj | Bedel | Karar |
|---|---|---|---|
| Native ESP-IDF | sdkconfig, driver/HAL, partition ve FreeRTOS kontrolü | CMake, SDK lifecycle bilgisi | P0 öneri |
| Arduino-ESP32 | hızlı prototip, kütüphane ekosistemi | core/SDK coupling, heap ve wrapper davranışı ölçülmeli | benchmark referansı |
| PlatformIO/pioarduino | çoklu board build orchestration | platform package pin ve upstream uyumu | WLED baseline; Luma zorunlu değil |
| Arduino as IDF component | seçili Arduino API + IDF | uyumlu sürüm eşleşmesi, ek binary ve bakım | ancak somut ihtiyaç |

SDK destek takvimini kontrol et; exact release, toolchain, components lock, board revision ve sdkconfig.defaults sürümle. IDF CMake component'leri: app, state, renderer, pixel_hal, persistence, transport, diagnostics. Public headers dar, internal dependencies tek yönlü. C++ RAII ve move-only ownership; exception/RTTI kapatma ancak kod uyumu ve map analizi ile; integer overflow guard, checked conversion. No per-frame allocation/log. Host build ve CI: unit, ASan/UBSan, static analysis, dependency license/SBOM, secret scan, per-board compile, size delta ve HIL gate. ESP-IDF [build system](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-guides/build-system.html). -Os baseline, -O2/-O3/LTO A/B aynı kaynak; p99 render, size, stack/IRAM, correctness kıyasla. LTO/debug symbol/IRAM attribution kontrol. idf.py size, size-components, size-files ve map dosyası arşivle. Üretim flags bu araştırmada denenmedi.

Flash örnek **plan** (MiB, 1 MiB=1048576 B), gerçek partition offsets/align/bootloader sınırı doğrulanmalı:
| Flash | bootloader/partition/config/NVS/otadata vb. rezerv | OTA A | OTA B | assets/diagnostics alanı | toplam |
|---|---:|---:|---:|---:|---:|
| 4 | 0.25 | 1.5 | 1.5 | 0.75 | 4 |
| 8 | 0.5 | 3 | 3 | 1.5 | 8 |
| 16 | 0.5 | 5 | 5 | 5.5 | 16 |

App image her slotun en fazla %80–85'i hedef (T); signed image overhead dahil. Bu tablo flash haritası değildir; partition CSV alignment (app 64 KiB) ve OTA rollback state IDF ile doğrulanmalı. 4 MiB profile sığmazsa güvenliği kaldırma: feature/asset azalt veya larger flash zorunlu kıl. [Partition guide](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-guides/partition-tables.html), [OTA](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/ota.html). Secure Boot/flash encryption manufacturing provisioning ve recovery ayrı ADR; irreversible eFuse işlemi yapılmadı.

## 8. FreeRTOS, state ve output pipeline

MVP iki uygulama görev sınıfı: scene/render+output tek owner, control/network worker. Network stack IDF kendi görevlerini yönetir; core 0 daima ağ, core 1 daima boş varsayılmaz. Önce unpinned/pinned A/B; Wi-Fi ve system priorities sdkconfig ve runtime trace ile kontrol. ISR allocation core init eden task'ın core'una göre olabilir; teardown aynı core kısıtını driver docs ile doğrula. [IDF FreeRTOS](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/freertos_idf.html), [interrupt allocation](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/intr_alloc.html), [watchdogs](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/wdts.html).

| Görev (T başlangıç) | Priority (0–24 config varsayımı) | Stack byte | Affinity ve iş |
|---|---:|---:|---|
| Render/output owner | 8 | 6144 | Core 1 adayı; scene state, frame, RMT completion |
| Control worker | 5 | 6144 | unpinned veya core 0 ölç; parser, bounded commands, revision |
| Persistence (P1 ayrı) | 3 | 4096 | low-priority, write coalescing, render'a flash operation notice |
| Output worker (P1 gerekirse) | 9 | 4096 | tek driver owner; completion notification, no rendering |
| Diagnostics (P1 gerekirse) | 2 | 3072 | counters snapshots, no secret |

Stack değerleri ölçüm değil; ESP-IDF task create stack parametresi byte, vanilla FreeRTOS sıklıkla word. Watermark API'nin hedef SDK birimini kontrol et; %25+ güvenlik payı hedef. Stack IRAM/internal planla, watchdog'a gerçek ilerleme bildir; watchdog feed ile deadlock gizleme. Mutex priority inheritance varsa bile uzun lock ve I/O altında lock yasak. Multi-core critical section spinlock kısa; volatile tek başına synchronization değil. Queue: state update 16×64 B örnek, network coalescing last-write-wins yalnız slider/brightness gibi idempotent komutlar; persist/OTA/admin sıra ve ack ayrı, drop edilmez (busy response). ISR task notification/event, bounded queue; priority inversion test. Frame mailboxes en fazla bir READY, latest-wins; DDP external owner lease/timeout, stale seq drop, local control arbitration açık.

Data flow:
HTTP/WS/MQTT/UDP -> auth + size/rate validation -> typed command -> owner apply at frame boundary -> monotonic revision -> immutable snapshot -> effect -> composite/brightness/current cap/color order -> output submit -> driver completion -> latch estimate -> diagnostics. Network ack accepted ile applied ayrı; output ack fiziksel ışığın doğrulandığı anlamına gelmez. Config write asynchronous validated transaction: temp/write/flush/readback/rename veya versioned records + checksum, restore last known good; power-cut test. OTA sırasında output pause/hold-last veya safe black policy; flash cache riskli non-DMA path'te active streaming durdurulur. BT gerekiyorsa coexistence ayrı benchmark, MVP kapalı.

Buffer state:
FREE -> RENDERING (yalnız renderer) -> READY (release publish) -> IN_FLIGHT (output owner acquire; immutable) -> FREE (completion + fence). READY replacement yalnız READY ise; IN_FLIGHT overwrite/free yasak. Timeout -> QUARANTINED -> stop/drain/reinitialize -> completion kesinleşince FREE, değilse safe reboot; reset sırasında DMA çalışıyorsa bellek serbest bırakılmaz. Double buffer ile bir in-flight bir render/ready; ikisi doluysa FREE buffer yoktur, render başlamadan READY atomik reclaim veya yeni render tick drop gerekir. IN_FLIGHT hiçbir zaman reclaim edilmez. Üçüncü buffer sadece ölçülen overlap/backpressure ihtiyacında. Driver kendi kopyasını alıyorsa fence kopya completion, fiziksel TX completion ayrıca tracked. Config generation ve frame sequence her submit'te; pin/bus change drain ile atomik; error rollback.

Frame scheduler: esp_timer_get_time monotonic µs, absolute deadline next += period, gecikmede missed deadlines say ve en yakın gelecekteki deadline'a atla; burst catch-up yok. dt clamp veya fixed timestep accumulator bounded, wall clock/NTP jump render fazını değiştirmez. Render FPS, submitted FPS, TX completion FPS, fiziksel latch FPS ayrı. E2E = arrival→accepted→applied→render done→submit→TX end+reset; logic analyzer/test pixel optik sensörü ile latch doğrulaması. Serial pipeline R+T <= period; overlap ideal max(R,T) <= period, fill/copy/IRQ margin ayrıca. 60 FPS 16.67 ms, 30 FPS 33.33 ms. 1000 RGB tek lane 30.3 ms wire: 30 FPS serial modelde ~3.03 ms render margin; 60 FPS imkansız. 4 eşit lane 7.8 ms wire, 60 FPS serial ~8.87 ms render+overhead. 4096 RGB 8 lane 15.66 ms wire: 60 FPS serial ~1.01 ms margin, overlap gerekebilir; driver lane feasibility ayrı.

## 9. Fiziksel FPS ve bellek bütçeleri

H: nominal 800 kbit/s, 1.25 µs/bit, RGB 24 bit, RGBW 32 bit, reset low 300 µs plan varsayımı. WS2812B RGB, RGBW SK6812 vb ayrı part. Eski datasheet reset >50 µs, bazı yeni revizyonlar >280 µs bildirir; kesin pulse limits ve reset satın alınan lotun datasheet'iyle doğrulanmalı. [Worldsemi ürün sitesi](https://www.world-semi.com/), [Espressif RMT LED example](https://github.com/espressif/esp-idf/tree/v5.4.1/examples/peripherals/rmt/led_strip). İki üretici datasheet kopyasının 3. sayfası hem metin hem sayfa görüntüsü üzerinden kontrol edildi (D): [eski WS2812B, Adafruit mirror](https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf#page=3) ve [V5/W V6.0, TME mirror](https://www.tme.eu/Document/83abb3faee82fb745a9fc1c574c0a8a3/WS2812B-V5W%20Datasheet_V6.0_EN.pdf#page=3). 300 µs ölçülmüş uygunluk değil.

| Veri sayfası | T0H ns | T0L ns | T1H ns | T1L ns | Reset | VIH min |
|---|---:|---:|---:|---:|---|---|
| Eski WS2812B | 250–550 | 700–1000 | 650–950 | 300–600 | >50 µs | 0.7 VDD |
| V5/W V6.0 | 220–380 | 580–1000 | 580–1000 | 580–1000 | >280 µs | 0.63 VDD |

Önemli: iki datasheet'in T1L kesişimi yalnız 580–600 ns; 3-step SPI 110 kodu yaklaşık 417 ns low ile V5/W dokümanına uymaz. 4-step 1100 (625/625 ns) eski T1H min 650 ns, eski T1L max 600 ns ile uyuşmaz. RMT 20 MHz tick 50 ns ve nominal 1.25 µs örnek 0=350/900 ns, 1=650/600 ns iki tablonun kesişiminde (T1H/T1L sınırında); tolerans marjı yetersiz olduğundan tek evrensel profil ilan etme. Ayrı profil + gerçek lot scope ölçümü. V5/W 5 V için VIH 3.15 V, eski 3.5 V; 3.3 V doğrudan çıkış V5/W için nominal eşik üzerinde ancak ESP32 VOH ve noise/ground marjı garantili değil; uygun level shifting. V5/W modelindeki PWM scan 2 kHz wire frame rate ile karıştırılmaz. Manufacturer [V6.1 PDF](https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf) önceki erişim başarısızlığı giderildi, resmi V6.1 PDF'nin s.3 tablosu doğrulandı; §19 güncel. [2017 Adafruit revision report](https://blog.adafruit.com/2017/05/03/psa-the-ws2812b-rgb-led-has-been-revised-will-require-code-tweak/) reset değişimini ayrıca bildiriyor. Tüm üretim revizyonları/lotları doğrulanmış değil. Formula T_us=ceil(N/k)×b×1.25+300; FPS=1e6/T. Gerçek asimetrik dağılımda max(N_i). Eşzamanlı başlangıç varsayımı; ardışık transferde süreler toplanır. Gösterilen RGB / RGBW FPS ceiling; render ve driver maliyeti hariç.

| Toplam N | 1 hat RGB / RGBW | 4 hat RGB / RGBW | 8 hat RGB / RGBW |
|---:|---:|---:|---:|
| 300 | 107.5 / 81.3 | 392.2 / 303.0 | 694.4 / 549.5 |
| 1000 | 33.0 / 24.8 | 128.2 / 97.1 | 246.9 / 188.7 |
| 2000 | 16.6 / 12.5 | 65.4 / 49.3 | 128.2 / 97.1 |
| 4096 | 8.1 / 6.1 | 32.2 / 24.2 | 63.9 / 48.1 |

Bu tablo tüm SoC'lerde fiziksel 8 lane destek iddiası değildir. Classic ESP32 8 RMT TX teorik aday ama IRQ/memory/pin allocation test; S3 4 RMT TX; S3 8 lane LCD only after proof. Tek hat 300 RGB yaklaşık 107.5 FPS, 1000 RGB 33.0 FPS. 4096 tek hat RGB ~8.1 FPS.

Raw bytes, exact H:
| N | RGB tek / çift B | RGBW tek / çift B |
|---:|---:|---:|
| 300 | 900 / 1800 | 1200 / 2400 |
| 1000 | 3000 / 6000 | 4000 / 8000 |
| 2000 | 6000 / 12000 | 8000 / 16000 |
| 4096 | 12288 / 24576 | 16384 / 32768 |

Encoded/staging: 32-bit full RMT symbol per bit -> 96N RGB, 128N RGBW, reset descriptor extra; native streaming RMT not necessarily full expansion. SPI 3-bit packed -> 9N RGB, 12N RGBW; reset/padding overhead, buffer copies actual. DMA descriptors/alignment separate. RMT hardware symbol block 64×4=256 B classic, 48×4=192 B S3, peripheral RAM not same as heap. RMT software DMA staging parameter e.g. 1024 symbols ×4 =4096 B for the single DMA TX in native S3 driver, split between two ping-pong nodes; descriptors/queue/context and aligned allocation overhead additional (see §20); avoid double counting DMA subset of internal heap.

### Internal RAM budget (T; not hardware capacity)

Plan in KiB. User-space plus SDK **reservation estimates**, static/resident reserve is part of total internal footprint; compare dynamic allocations with measured post-init usable heap, not the entire 196 KiB base against free heap (static/SDK usage already deducted). Fixed base categories: RTOS/SDK+static/resident system 64, Wi-Fi/lwIP baseline 48, control/API 16, task stacks/queues 20 (P0 two 6 KiB app stacks plus queues; P1 all five listed tasks sum 23 KiB stacks alone and require at least 3 KiB extra plus actual queue/TCB margin beyond this placeholder), effect+state+mapping 16, free/fragmentation reserve 32 =196 KiB. TLS/OTA transient extra 48 KiB; concurrency peak separately, not assumed simultaneously with full rendering unless measured. Proposed DMA staging pool classic 8 KiB, S3 16 KiB, included internal. Logical render pair 2NC, rounded up KiB. No PSRAM: total normal base+DMA+raw. S3 PSRAM: raw pair planned PSRAM if no cache-safe encoder direct read; internal staging copy included only up to pool, full-payload internal bounce may require additional NC (not guaranteed fits). PSRAM effect cache allowance 32 KiB separate. Classic PSRAM optional not relied upon. Tables show normal internal / OTA peak internal, rounded upward; RGB/RGBW worst-case separate.

| N | Classic no PSRAM RGB / RGBW internal | S3 no PSRAM RGB / RGBW internal | S3 PSRAM internal both + PSRAM RGB/RGBW |
|---:|---|---|---|
| 300 | 206/254; 207/255 | 214/262; 215/263 | 212/260 + 34/35 PSRAM KiB |
| 1000 | 210/258; 212/260 | 218/266; 220/268 | 212/260 + 38/40 PSRAM KiB |
| 2000 | 216/264; 220/268 | 224/272; 228/276 | 212/260 + 44/48 PSRAM KiB |
| 4096 | 228/276; 236/284 | 236/284; 244/292 | 212/260 + 56/64 PSRAM KiB |

Example 4096 RGBW S3 no PSRAM normal 244 KiB, OTA peak 292 KiB. These aren't available heap claims; IRAM/static/ROM allocations, Wi-Fi buffer configs and contiguous DMA may reduce fit. If measured internal free reserve <32 KiB or largest DMA block < next required aligned allocation + margin, refuse profile or downgrade; don't force allocation by evicting recovery buffers. For one lane vs 4/8, raw size fixed for same total N; if using per-channel full expansion or additional per-lane DMA staging, budget must add actual allocation. Proposed 8/16 KiB pool is a planning reservation, not a channel guarantee; native S3 RMT has only one DMA TX, multi-lane LCD/SPI staging and additional raw bounce must be budgeted per actual backend (see §20). PSRAM profile with 4/8 lanes likely needs internal bounce and cache/offline policy. No guarantee 4096 LEDs fits. Peak formula add driver raw copy, transition buffers, parser maximum, config staging, allocator metadata if actual differs; record map/static DRAM before dynamic plan.

Power/electrical separation: verify PSU voltage at far-end under worst pattern, common ground, level shifter, data rise/fall and overshoot, reset reason brownout, fuse and injection sizing per hardware research. Logic analyzer verifies timing but scope verifies levels. LED current estimate depends actual lot and brightness, not universal 60 mA. Firmware current limiting is not fuse. Separate no-LED logic analyzer reproduction from loaded-strip issue.

## 10. Benchmark protocol, acceptance and decisions

All criteria below are proposed gates, not measured results. Use same controller module, board rev, CPU freq, flash/PSRAM mode, power supply/cable, LED lot, GPIO route, lengths, temperature, Wi-Fi channel/RSSI, SDK/driver flags recorded; WLED stable pinned baseline plus Luma. Test comparable effect solid, rainbow, per-pixel noise, transition; if effects differ, identical synthetic raw frames and isolated render benchmark as well. 300/1000/2000/4096 × 1/4/8 lanes, classic/S3 no PSRAM/S3 PSRAM; unsupported combination record N/A rather than zero. 30/60 FPS only when wire feasible; 24/72 h representative profiles. Idle, HTTP slider 20/s, WS clients 1/4, UDP stream, Wi-Fi reconnect, config write, OTA, coexistence if enabled; fixed reproducible traffic seed and generator. 5 runs ≥10 min each after 60 s warmup, soak separate. Capture build hash, JSON counters, CSV timestamps and scope traces.

| Gate | Metric and proposed pass condition | Failure action |
|---|---|---|
| Wire integrity | 0 observed corrupted frames in 100k tested frames (not proof zero failure probability; independent Bernoulli assumption altında tek taraflı %95 upper bound yaklaşık 3/100000, burst-correlated faults için bu model geçersiz); datasheet timing and reset across voltage/temp | lower rate/change encoder/driver/check electrical |
| Frame pacing | feasible target, p50/p95/p99/p99.9 frame intervals; p99 interval <=1.2×period, missed deadlines <0.1% steady; count duplicate frames separately | profile render, cap effects or use parallel |
| Render | p99 render ≤0.7× available render budget, p99.9 recorded; CPU per core sampled with idle/system load | LUT/fixed point only if profiling supports |
| Latency | local control arrival→applied p95 ≤50 ms, p99 ≤100 ms at 300 LEDs, under defined LAN load; physical latch separately includes wire | queue coalescing, parse bounds, separate owner |
| Memory | min internal free >=32 KiB, largest DMA block enough for largest pending allocation +25%; stack watermark >=25% measured configured size; no monotonic unbounded heap loss after warmup | preallocate, reduce feature/clients or reject profile |
| Soak | 24 h smoke /72 h release, no unexpected reset, WDT, allocation fail or corruption; logged reconnects and recovery | block release and isolate issue |
| Reconnect | after AP restored, p95 ≤10 s on controlled LAN; render continues local unless safe policy triggers | separate network state machine/backoff |
| OTA/config | invalid image reject; rollback on bad health check; repeated randomized interrupted writes recover old/new valid config; no invalid partial apply | fix transaction and boot state |
| Abuse/fault | oversized JSON reject, fuzz host parser, queue full returns bounded busy, allocation failure safe output, forced TX timeout no UAF, GPIO reconfigure drain, brownout/power-cut safe boot | release block, reduce exposed interfaces |
| Binary | signed image <=85% chosen OTA slot; map regression reviewed; SBOM and license report | optimize or choose larger flash |

Metrics implementation: monotonic micros stamps with sequence ID and fixed histogram ring (no per-frame log); record p99.9 sample count, use nearest rank; CPU per core runtime stats/trace, heap_caps_get_free_size/minimum/largest by capability, stack watermark, reset reasons; don't treat total heap as DMA contiguous. Logic analyzer data pin plus debug pulse for render and submit, optional photodiode for actual display. Controlled fault injection in isolated bench; no production flash or destructive eFuse action. Host sanitizers and fuzz targets for parser, scene geometry, effects, arithmetic, ownership state transitions. OTA health check verifies driver, config and core services before mark-valid; network connection not sole criterion for offline user.

Decision matrix (T, ordinal 1 poor to 5 good, subjective, no measured speed):
| Design | Simplicity | Resource predictability | Expansion | Recovery | Weighted (35/25/15/25) |
|---|---:|---:|---:|---:|---:|
| A single owner native RMT | 5 | 4 | 3 | 4 | 4.20 |
| B separate render/output task native RMT | 3 | 4 | 4 | 4 | 3.65 |
| C full generic multi-backend/plugin engine upfront | 1 | 2 | 5 | 2 | 2.10 |
| D Arduino wrapper MVP | 4 | 3 | 3 | 3 | 3.35 |

Weights favor reliability/simplicity. Choose A for P0 (proposal); B if measured stalls exceed gates despite bounded effects; C deferred. S3 RMT DMA, classic RMT vs SPI DMA A/B selection via integrity and CPU/heap metrics. If 4+ lanes needed, choose LCD path only when waveform, DMA capacity, rollback/reconfigure and maintainability proven. Don't implement custom DMA driver just for theoretical FPS. Effects use fixed pools, no runtime plugin loading; compile-time registry stable IDs and typed metadata; ABI plugin SDK deferred.

## 11. ADR queue and phased plan

- ADR-FW-01 independent firmware vs fork, license review and maintenance; P0 proposed independent.
- ADR-FW-02 supported IDF patch/toolchain/board manifests, reproducible build and SBOM.
- ADR-FW-03 state owner, commands/revision, auth boundary and external stream lease.
- ADR-FW-04 RMT/SPI HAL contract, finite timeout, completion/fence and quarantine.
- ADR-FW-05 frame clock, buffer count, overload policy and metrics.
- ADR-FW-06 pixel formats, memory caps, PSRAM/flash cache policy and feature admission.
- ADR-FW-07 persistence/OTA partition and rollback, signed update lifecycle.
- ADR-FW-08 optional parallel LCD backend, bus ownership, proof of timing.
- ADR-FW-09 effect registry, deterministic tests, geometry and transition budgets.

P0: host model+tests, native RMT single output, known board, solid/rainbow, local control/auth, checked config and diagnostics. P1: profiling and test gates, compare RMT/SPI, add presets/segments and optional task split; OTA/rollback before distribution. P2: multi-output, DDP, S3 LCD, PSRAM effects if benchmark; P3 audio/matrix/plugin after capacity evidence. Actual implementation not started in this research task.

## 12. Completion audit and remaining validation

| Original research scope | State |
|---|---|
| Prior documents | fetched all eight, visible content reviewed; full line-by-line audit not claimed |
| WLED issue and source | İlk tur: 8 issue, 2 stable fonksiyon, historical allocator; 5 PR metadata, 2 PR diff. Sonraki kapsam ve release ancestry: §13, §19. |
| Competitors | categories and concepts, not exhaustive current version/license/code audit |
| Framework/FreeRTOS | design and official versioned references; exact patch security/support review and actual task affinity measurement pending |
| RMT/SPI/I2S/LCD/PARLIO | target caps verified at v5.4.1, detailed FastLED LCD RGB source, remaining FastLED RMT/I2S and NeoPixelBus I2S implementation audit pending |
| Library source | four pinned snapshots; selected source files compared; complete SDK compatibility/license and every dependency not verified |
| Memory/FPS | formulas, profile tables, separate DMA/internal/PSRAM, no measured heap capacity |
| Scheduler/modules/build | bounded architecture, test plan, ADR candidates; not implemented |
| Test and performance | measurement protocol and thresholds specified, **no hardware, compilation, flash, dynamic measurements performed** |
| WS2812B revs | iki üretici datasheet'i sayfa düzeyi doğrulandı, timing profile ayrımı; gerçek lot ve diğer revizyonlar açık |

Bu ara durum tablosu aşağıdaki 13–17. bölümler ile genişletilmiştir.

Next evidence gates: (1) identify exact module/flash/PSRAM/LED lot and maximum requested N/lanes; (2) verify remaining PR links, release ancestry and library compatibility/file-level licensing; (3) match actual LED lot to part-specific datasheets; (4) implement authorized minimal benchmark separately; (5) run HIL and compare WLED; (6) record actual ADR approval. No report should describe these as complete before evidence exists. This document is a usable engineering baseline, not a claim that all external evidence or physical validation is finished.

## 13. Genişletilmiş upstream kaynak denetimi — WLEDpixelBus

12 Aralık 2026 tarihinde HEAD tekrar çözümlendi: [bd325a45846fd5be1c95b877b299377d6a08be0e](https://github.com/wled/WLED/commit/bd325a45846fd5be1c95b877b299377d6a08be0e), commit tarihi 11 Aralık 2026. GitHub latest release endpoint'i stable v16.0.1 döndürdü; HEAD yayınlanmış stable ile karıştırılmaz. P0 benchmark stable + bu sabit development snapshot, ayrı raporlanacak. PR #5704 sonrası kaynak gözlemleri (K):

| Alan | Doğrulanan davranış | Luma kararı / açık test |
|---|---|---|
| [RMT](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_RMT.cpp#L65-L104) | TX channel allocation, beklenen channel sayısına göre memory block dağıtımı, RX kullanılmadığı varsayımı | HAL resource reservation; IR receiver ve RMT RX çakışması test |
| [RMT show/canShow](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_RMT.cpp#L186-L222) | In-band reset; Write ve nonblocking WaitForTxDone(0); S3 RMT GDMA uygulanmamış (L13) | Native S3 DMA A/B anlamlı; bounded wait ve stuck-channel recovery |
| [RmtHiDriver](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/RmtHiDriver.cpp#L20-L95) | IDF5 legacy type shim, RMTMEM ve LL register access, SoC-specific stop/status | Low-level optimizasyon bakım maliyeti; SDK API ile önce güvenilirlik |
| [S3 LCD GDMA](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.cpp#L134-L185) | GDMA channel alloc/connect, EOF callback | GDMA channel/descriptor ownership ve allocation rollback |
| [Classic I2S IRQ](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.cpp#L343-L376) | Level3 IRAM IRQ | Wi-Fi/flash/refill latency dağılımı |
| [DMA alloc](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.cpp#L464-L495) | aligned internal-cap DMA buffers + descriptors, allocation rollback | boot-time preallocation, no frame-time malloc |
| [Frame stage](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.cpp#L586-L621) | Tüm lane staged olmadan gönderim başlamaz; ring descriptors prefilled | frame ID/generation barrier; partial frame ve missing lane reject |
| [EOF/refill](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.cpp#L623-L684) | Completed descriptor'ı tespit edip refill; 3+ buffer ile catch-up; final DMA EOF idle, pin çıkışı biraz sonra biter | EOF ile wire end ayrı; missed EOF/underrun counter ve safe fence |
| [Parallel recovery](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_Parallel.h#L150-L174) | ensureIdle timeout abort; waitForIdle vTaskDelay(1) | timeout frame uzunluğuna bağlı; quarantine/drain; 1 tick render latency izle |
| [Encoded source](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus.h#L493-L510) | Internal 8-bit allocation, per-lane compact wire bytes, framing | source memory ISR erişim güvenliği, frame lifetime |
| [Clocked SPI](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_SPI.cpp#L181-L274) | synchronous show ve APA102/P9813 vb. framing | WS2812B SPI encoded-data ile bu clocked backend aynı değil |
| [Timing](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_Timings.h#L39-L81) | WS281x 300/900,700/500 ns (nominal 1.2 µs), reset 300 µs; scaling reset'i korur | Baseline wire süresini gerçek dalga üzerinden normalleştir; 1.25 µs tablo ile farklılık sürücü optimizasyonu sayılmaz |

[WLEDpixelBus.cpp L15–47](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus.cpp#L15-L47) geliştirici notlarında 16-parallel stress, DMA bellek hesaplarının gözden geçirilmesi ve RMT canShow timeout eksikliği açıkça var. Bu TODO'lar tek başına kanıtlanmış bug değildir; Luma test adayıdır.

### WLED DMA staging formülü (K/H)

[Header L51–65](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_I2S.h#L51-L65) etkin default 8 lane için **3**, 16 lane için **4** DMA buffer; .cpp başlığındaki eski double/triple açıklaması güncel makrolarla uyuşmuyor. [Sınırlar](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus.h#L92-L105): min128, max4092; classic default max4092, S3 default3072. [Hesap](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/WLEDpixelBus/WLEDpixelBus_Parallel.h#L293-L303): A=max lane wire bytes, q=32 (8 lane) veya 64 (16 lane), D=buffer count; S=align_down_q(clamp(align_up_4(floor(qA/D)),128,target_cap)). Ring=D*S, descriptor/metadata hariç. Örnek 8×125 RGB, A=375, q=32,D=3 -> classic S=4000, ring=12000; S3 S=3072, ring=9216. 8×512 RGB, A=1536 -> classic S=4064 ring=12192, S3 S=3072 ring=9216. Bunlara compact encoded raw sum 3N (3000 veya12288 B) + WLED render/segment/global buffers eklenir. 16-lane S3 saturation S=3072, ring=12288. Memory büyüklüğü lane uzunluğuyla başlangıçta artıp cap'e dayanır; "LED sayısından tamamen bağımsız" ifadesi yalnız cap sonrası staging için doğru. 
Nominal 1.25 µs/bit H: 3072/32=96 source byte -> 960 µs buffer wire zamanı; 3072/64=48 byte ->480 µs. 1.2 µs WLED timing kullanılırsa sırasıyla 921.6 ve460.8 µs. ISR bütçesi, ring overwrite'a kadar kalan süre, worst-case IRQ masking ve encode süresi ölçülür; D×wire time'ın tamamını güvenli refill bütçesi kabul etme. Hedef p99.9 refill execution+IRQ wait <0.5×tek chunk süresi, worst observed < deadline; hata halinde buffer count/size artır veya lane azalt; exact limit ölçümle.

### Upstream issue/PR genişletmesi

| Kaynak | Tarih/durum (GitHub API) | Test gereksinimi |
|---|---|---|
| [#4389](https://github.com/wled/WLED/issues/4389) | 2024-12-13 açıldı, 2025-09-17 kapandı; QuinLED Dig-Quad 0.15.0, 629/161/171 LED, iki port noise; 0.14.3 downgrade düzelmiş bildirimi | eşit olmayan lane, port ataması, regression |
| [#5266](https://github.com/wled/WLED/issues/5266) | 2026-01-03 açıldı, 02-14 kapandı; RMT default ve I2S opt-in talebi | kullanıcıya backend diagnostics, varsayılan değişikliği test |
| [#5592](https://github.com/wled/WLED/issues/5592) | 2026-05-10 açıldı, 09-17 kapandı; C3, 283/300 WS2812B, dev build'de uçta flicker | hedef dışı C3, tail/segment bounds ve regression fikri |
| [#5371](https://github.com/wled/WLED/issues/5371) | 2026-02-15 açık, C3 SK6812 aralıklı white flicker | Wi-Fi stress + static frame; elektrik testi |
| [PR #4980](https://github.com/wled/WLED/pull/4980) | 2025-10-05 0_15_x merged [4cee975](https://github.com/wled/WLED/commit/4cee97561fd2c1e7b11f95ce8fa8accf7ce4751c), #4890 backport | XTensa high priority IRQ fix iddiası; [release notes](https://github.com/wled/WLED/releases) 0.15.2/0.15.3 ayrımını gösterir; her koşulun düzeldiği sonucu çıkmaz |
| [PR #5435](https://github.com/wled/WLED/pull/5435) | 2026-03-28 0_15_x merged [4fb5fbe](https://github.com/wled/WLED/commit/4fb5fbeafbc6d2593d8428d6bfd554894a3ca921), #5427 potansiyel fix | file.close/getFreeHeap gibi işlemlerde output fence, cache/IRQ stall; PR açıklaması, diff tam denetlenmedi |

Toplam temsilî 12 issue/7 PR incelenmiştir. Issue closure ve merged PR ayrı; tüm tarihsel kayıtları satır satır taradığımız iddia edilmez.

## 14. Rakiplerin kaynak mimarisi — sabit snapshot'lar

| Firmware | Kaynak (K) | Tasarım sonucu |
|---|---|---|
| ESPHome HEAD 9c4537d377774c31e51f643f61ef56c2657c8aa0 | [RMT setup/encoder L35–128](https://github.com/esphome/esphome/blob/9c4537d377774c31e51f643f61ef56c2657c8aa0/esphome/components/esp32_rmt_led_strip/led_strip.cpp#L35-L128), [write_state L152–185](https://github.com/esphome/esphome/blob/9c4537d377774c31e51f643f61ef56c2657c8aa0/esphome/components/esp32_rmt_led_strip/led_strip.cpp#L152-L185): native IDF simple encoder, configurable DMA, calculated frame gate, completion poll(0), color->rmt memcpy, busy ise reschedule. [AddressableLight](https://github.com/esphome/esphome/blob/9c4537d377774c31e51f643f61ef56c2657c8aa0/esphome/components/light/addressable_light.cpp#L189-L233) transition/initialization guard | Native IDF RMT ve nonblocking reschedule uygulanabilir örnek. Luma raw pair vs driver-owned copy seçimi, actual bytes/frame instrumentation. ESPHome codegen mimarisini taşımak gerekli değil. |
| Tasmota HEAD 6e1905e04ffec8addf4f040363ab500d0af6d5d7 | [xdrv_04_light L1174–1420](https://github.com/arendst/Tasmota/blob/6e1905e04ffec8addf4f040363ab500d0af6d5d7/tasmota/tasmota_xdrv_driver/xdrv_04_light.ino#L1174-L1420), [LightSetPower/LightAnimate L1739–1954](https://github.com/arendst/Tasmota/blob/6e1905e04ffec8addf4f040363ab500d0af6d5d7/tasmota/tasmota_xdrv_driver/xdrv_04_light.ino#L1739-L1954): general light scheme, dimmer/color state ve animation path | IoT lighting control ile per-pixel renderer ayrı; typed API ve state update ilkeleri alınabilir. WS2812 low-level backend bu turda tam izlenmedi. |
| ESPixelStick HEAD f45195c8cead7b0b2ec4049f01bbf361e5123b39 | [OutputMgr L227–295](https://github.com/forkineye/ESPixelStick/blob/f45195c8cead7b0b2ec4049f01bbf361e5123b39/src/output/OutputMgr.cpp#L227-L295) static channel array, dynamic port driver allocation; [InputDDP L187–291](https://github.com/forkineye/ESPixelStick/blob/f45195c8cead7b0b2ec4049f01bbf361e5123b39/src/input/InputDDP.cpp#L187-L291) packet state, copy, offset/remainder clamp ve output channel data write | DDP bounded input ownership, packet size/offset validation; copy öncesi received length kontrolü ve packet concurrency ayrıca audit. Luma whole-frame commit/sequence lease, partial data policy. |
| WLED-MM HEAD 25a6073a61098deee4ed731c726f8e5a53db84bf | [loop L124–258](https://github.com/MoonModules/WLED-MM/blob/25a6073a61098deee4ed731c726f8e5a53db84bf/wled00/wled.cpp#L124-L258) suspend/reconfigure checks, [mutex L517–526](https://github.com/MoonModules/WLED-MM/blob/25a6073a61098deee4ed731c726f8e5a53db84bf/wled00/wled.cpp#L517-L526), [heap stats L372–383](https://github.com/MoonModules/WLED-MM/blob/25a6073a61098deee4ed731c726f8e5a53db84bf/wled00/wled.cpp#L372-L383) | Render ve state için çoklu recursive locks yerine explicit owner, internal largest-block diagnostics; fork feature scope büyüdükçe lock ordering maliyeti. |

Latest release API gözlemi: ESPHome 2026.11.3 (2026-12-10), Tasmota v16.0.0 (2026-10-16), ESPixelStick v3.2 (2020-11-06; aktif HEAD ile aynı değil); WLED v16.0.1 (2026-07-07). [ESPHome LICENSE](https://github.com/esphome/esphome/blob/9c4537d377774c31e51f643f61ef56c2657c8aa0/LICENSE) runtime GPLv3, Python ve diğer kısımlar MIT; Tasmota GPL-3.0, WLED-MM EUPL-1.2 repo metadata. ESPixelStick root LICENSE path 404; source headers explicitly grant broad use with attribution request, without warranty, non-SPDX custom text (see §20). Full distribution/third-party license review remains. Pixelblaze için [ürün](https://electromage.com/) ve [doküman](https://electromage.com/docs/) davranış referansı; kapalı firmware kaynak içi ölçüm yapılamaz. Harici sequencer'lar network interoperability hedefidir. CPU/flash/p99 kıyaslamaları M yok; farklı feature set ve render yükünde apples-to-apples sayı çıkarılmaz.

## 15. Kalan sürücü yolları ve SDK uyumluluk kapısı

| Backend | Kaynak davranışı (K) | Maliyet ve Luma etkisi |
|---|---|---|
| [FastLED RMT4](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/rmt/rmt_4/channel_driver_rmt4.cpp.hpp#L518-L589) | dead timeout slot reuse, internal payload allocation + memcpy | ekstra NC copy, legacy API; no automatic thread-safe guarantee |
| [FastLED RMT5](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/rmt/rmt_5/channel_driver_rmt.cpp.hpp#L264-L410), [IDF5.5 comment](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/rmt/rmt_5/channel_driver_rmt.cpp.hpp#L623-L644) | buffer/memory manager, DMA channel accounting, busy/draining/ready ayrımı; completion wait ve timeout cleanup; PM lock ve IDF5.5 ISR handoff race uyarısı | SDK pin ve timeout regression test; staged strips hardware channel sayısından fazla ise batching physical FPS düşürür. 10 s destructor bound production frame deadline değildir. |
| [FastLED I2S](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/platforms/esp/32/drivers/i2s/channel_driver_i2s.cpp.hpp#L378-L523) | backend buffer-size helper, double DMA buffers, encode back buffer while other in flight, waitTransmitDone(2000) before submit | memory = 2×actual helper result + scratch (L548–574) + raw frame; target-specific alignment/encoding; measured fit needed. |
| [NeoPixelBus I2S single](https://github.com/Makuna/NeoPixelBus/blob/882b804205f537b12788978c1abb7cd50fefffd4/src/internal/methods/NeoEsp32I2sMethod.h#L218-L299), [construct](https://github.com/Makuna/NeoPixelBus/blob/882b804205f537b12788978c1abb7cd50fefffd4/src/internal/methods/NeoEsp32I2sMethod.h#L336-L345) | raw allocation + one aligned full DMA encoded frame; wait loop before encoding/submit; reset appended | size source formula round_up4(q×(NC+settings)) + reset, q=T_CADENCE::DmaBitsPerPixelBit (bytes per source byte for this packed implementation); not chunked. Finite timeout needed. |
| [NeoPixelBus I2S mux](https://github.com/Makuna/NeoPixelBus/blob/882b804205f537b12788978c1abb7cd50fefffd4/src/internal/methods/NeoEsp32I2sXMethod.h#L431-L471), [edit buffer](https://github.com/Makuna/NeoPixelBus/blob/882b804205f537b12788978c1abb7cd50fefffd4/src/internal/methods/NeoEsp32I2sXMethod.h#L597-L630) | max single lane bytes×8×cadence×mux word bytes, aligned4; single DMA or additional full edit buffer | longest lane not total N; e.g. 8 lane×125 RGB, 4-step 1 byte/clock model=12000 B full encoded, extra edit=24000 B if method uses it, before raw. Verify selected alias and reset. |

ESP-IDF release policy official [versions](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/versions.html), [support policy](https://github.com/espressif/esp-idf/blob/master/SUPPORT_POLICY.md): major/minor line 30 months, maintenance limited fixes. Verified releases [5.5.4](https://github.com/espressif/esp-idf/releases/tag/v5.5.4) 2026-03-27 and [6.0.2](https://github.com/espressif/esp-idf/releases/tag/v6.0.2) 2026-06-29 are comparison anchors, **not latest assertions**. 5.4.1 historical SoC baseline remains valid only for that snapshot. Native SDK candidate: v5.5.6 and v6.1.1 as verified release anchors (see §18 advisory review); recheck newer patches/advisories before freezing. v5.5.4/v6.0.2 only historical comparison, not production recommendation. CI matrix builds same HAL on two selected tags, no legacy driver and native driver mixing in same build unless SDK supports it. Review [SoC compatibility](https://github.com/espressif/esp-idf/blob/master/COMPATIBILITY.md), [Arduino roadmap](https://github.com/espressif/arduino-esp32/wiki/Release-Roadmap-and-Management).
- [led_strip manifest](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/idf_component.yml): v3.1.1, IDF >=5.2; [LICENSE](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/LICENSE) Apache-2.0. [Encoder](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_rmt_encoder.c#L16-L70) tick rounding, duration range, IDF5.5 conditional IRAM macro, bytes/reset encoder. Manifest minimum != every newer IDF compile verified.
- GitHub latest release & library.properties verified FastLED 3.10.10 (2026-11-20), NeoPixelBus 2.8.4 (2025-05-02), Adafruit NeoPixel 1.16.0 (2026-12-11). HEAD same version string does not mean same release bytes. Legacy RMT APIs in NeoPixelBus and FastLED RMT4 do not establish 6.x support.
- Arduino-ESP32 latest API returned 4.0.0 (2026-11-19); [manifest](https://github.com/espressif/arduino-esp32/blob/4.0.0/idf_component.yml) LGPL-2.1, target list and transitive dependencies; declares IDF >=5.3,<6.2 and includes IDF6 conditional dependencies. This range is not a guarantee of successful build on every patch. Use matching core/SDK pair from release manifest, not arbitrary mixing.
- Release license gate: generate SBOM from *actual resolved* dependencies, SPDX file headers, license texts/NOTICE, copyleft obligations (including embedded/linking and distribution), provenance; do not assume repo-level license covers bundled files. No production dependency lock exists in this research; exact transitive graph cannot be certified yet.
- CPU model H: encode per source bit O(NC×8); parallel bit transpose O(k×L×C×8), padded lanes can inflate work; memory bandwidth includes each read, write, copy, and DMA transfer, not just raw bytes×FPS. 4096 RGB at 60FPS raw flow=737280 B/s per pass; 8-lane 4-step 8-bit full waveform approx 49152 B/frame, 2.95 MB/s at 60 FPS, versus 16-bit 98304 B/frame and 5.90 MB/s (reset overhead excluded). At nominal 3.2 MHz and 8-bit clock, continuous DMA throughput 3.2 MB/s. Profile actual CPU cycles/LED, cycles/source byte and peak IRQ utilization; no synthetic percentage claimed.
- Optional alternatives: [esp_lcd I80/RGB](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-reference/peripherals/lcd/index.html) public driver vs direct register access; LCD owns GPIO and GDMA. [SPI master](https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32s3/api-reference/peripherals/spi_master.html) queue DMA alignment and transaction ownership. MCPWM/LEDC PWM not direct arbitrary WS2812 frame engine; UART encoding awkward invert/start-stop; software bitbang incompatible with robust concurrent Wi-Fi unless separately proven; external coprocessor adds BOM/firmware/sync and not MVP. PARLIO on different SoC only. No need custom assembler before measured bottleneck.

## 16. LED revizyon denetimi ve matematik kontrolü

Önceki iki PDF bu turda yeniden açıldı ve 3. sayfa görüntüsü doğrulandı. Ek iki Worldsemi dokümanı metin + sayfa görüntüsüyle okundu:
| Parça / kaynak | T0H/T0L ns | T1H/T1L ns | Reset | VIH |
|---|---|---|---|---|
| [WS2812B V5, pp2–3](https://www.kiwi-electronics.com/image/catalog/pdf/WS2812B_EN.pdf#page=3) | 220–380 /580–1000 | 580–1000 /580–1000 | >280µs | 2.7V @5V |
| [WS2812B-2020 V1.0, p3](https://www.mouser.com/pdfDocs/WS2812B-2020_V10_EN_181106150240761.pdf#page=3) | 220–380 /580–1000 | 580–1000 /220–420 | >280µs | 0.7VDD |

V5 ve V5/W ile 2020 T1L aralıkları kesişmez (580–1000 vs 220–420); tek timing profile'ın tüm datasheet'lere uyduğu söylenemez. Datasheet'ler arasında terminoloji ve çelişkiler olabilir; actual decoder behavior test gerekir. V5/V5W için 12mA/channel test koşulu, 2020 için 16mA; akım boyutlandırması garanti max değildir. V6.1 üretici PDF önceki erişim hatası sonraki turda giderildi; §19 resmi tablo ve yeni V6/V7 karşılaştırması. Üretim lot listesi bilinmediği için bütün tarihsel/klon varyantları kapsama garantisi yok. HAL timing struct: high0/low0/high1/low1/reset, source part revision, allowed tolerance, clock rounding, strict profile admission. Parallel cadence quantization profile'a uymuyorsa reject, silent closest-match yok. RMT 20MHz örnekleri H: V5/W 0=300/950,1=650/600 ns; 2020 0=300/950,1=900/350 ns. V5/W örneğinde T1L minimuma yakın; ayrı period/timing optimizasyonu scope doğrulaması gerektirir. 300µs nominal reset minimumdan yalnız 20µs pay; test ile 350µs seçimi değerlendir (FPS yeniden hesapla). Last pixel propagation latency: incelenen datasheet'lerde belirtilen test koşulunda tPLZ max 300ns per stage; 4096 zincir için 4095×300ns = 1.2285ms ek gecikme örneği, tüm zincir için garanti değil; throughput ile aynı kavram değil. Scope ilk ve son pixel pinleri ve optik sensor ile kontrol.

### Bütünlük kontrolleri
- FPS tablo hücreleri nominal ceil(N/k)×bits×1.25+300 formülüyle yeniden hesaplandı.
- 1000 RGBW double 8000 B; 4096 RGB double 24576 B; 4096 RGBW double 32768 B.
- FastLED LCD RGB 8×125 double 48384 B + scratch3000 B; WLED capped staging farklı.
- Internal plan sums 64+48+16+20+16+32=196 KiB; classic+8=204, S3+16=212; transient+48; DMA included, not added twice. These estimates are not SDK memory measurements.
- Weighted design matrix recalculated: A4.20 B3.65 C2.10 D3.35. 4/8/16MiB flash planning sums checked.
- Distinguish 4096 RGB 8 lane ~63.9 theoretical wire FPS and actual 60 FPS feasibility, no claim of measured performance.
- Hardware benchmark remains separate; no compiled artifacts, flash or production code modifications.

## 17. Araştırma kapanış sınırı ve kanıt matrisi

Masa başı karar paketi bütün ana araştırma başlıklarını kapsıyor; "bütün upstream tarihçesi ve bütün kaynak kodu denetlendi" anlamına gelmiyor. Daha önceki 12. bölümün durum tablosunu bu bölüm günceller. 

| Kapsam | Sonuç | Kalan sınır |
|---|---|---|
| 01–07 + INDEX | arşiv snapshot'ları, kaynak bağlantıları ve mimari çıkarımlar | tüm önceki ham sohbetler yok |
| WLED | stable+HEAD, 12 issue,7 PR, yeni RMT/I2S/LCD ring/ownership | kapsamlı tarihsel issue/PR corpus ve her diff değil |
| Rakipler | 4 açık kaynak firmware snapshot, Pixelblaze ve dış controller ayrımı | proprietary internals, tüm alternatifler, ölçüm yok |
| Sürücüler | 4 kütüphane, RMT4/5, SPI, I2S, LCD RGB, mux, DMA caps | her backend/tüm dependencies audit ve compile matrix yok |
| SDK/lisans | release anchor, manifest, repo/license ve support policy | actual production lock, release-time security advisory review ve resolved SBOM |
| FPS/RAM/flash/architecture | H/T tabloları ve test gate | actual target fit ve hardware limits |
| LED revizyon | dört PDF profil, timing çelişkileri | actual lot, bütün üretim/klon revizyonları; V6.1 erişimi §19 ile giderildi |
| Validation | quantitative acceptance matrix, failure decision, fault injection | tüm gerçek HIL/CPU/latency/heap/power sonuçları |

Üretim kararları için zorunlu sonraki girdiler: kart/modül kimliği, flash/PSRAM, gerçek LED parça/lot, maksimum LED/hat ve test düzeneği. Bunlar olmadan fiziksel sonuç uydurulamaz; masa başı paketi P0 tasarımına temel olabilir, ürünün WLED'den üstünlüğü ancak aynı koşullarda ölçülür. Kapsamın dışına çıkılarak üretim kodu/flash işlemi yapılmadı.

## 18. Son bağımsız doğrulama: SDK güvenlik, kapasite ve kabul kapıları

Tarih 2026-12-12. Bu bölüm önceki SDK anchor önerilerini günceller. Güvenlik duyuruları [Espressif public advisories](https://github.com/espressif/esp-idf/security/advisories), [official security response policy](https://docs.espressif.com/projects/esp-product-security/en/latest/security-response.html) ve release kayıtları üzerinden incelendi. Patch önerisi hiçbir sürümde güvenlik açığı kalmadığının garantisi değildir.

### SDK sürüm seçimi

| Release | Yayın tarihi UTC | Commit | Karar |
|---|---|---|---|
| [v5.5.6](https://github.com/espressif/esp-idf/releases/tag/v5.5.6) | 2026-10-16 | [880a203ae603d08a94d06aa01e0d6761958e5e9e](https://github.com/espressif/esp-idf/commit/880a203ae603d08a94d06aa01e0d6761958e5e9e) | P0 native benchmark birinci aday |
| [v6.0.3](https://github.com/espressif/esp-idf/releases/tag/v6.0.3) | 2026-09-02 | [76f5dedd9950a3012fee8fb7d5586df21fc67802](https://github.com/espressif/esp-idf/commit/76f5dedd9950a3012fee8fb7d5586df21fc67802) | historical comparison, 6.0 line scope gate |
| [v6.1.1](https://github.com/espressif/esp-idf/releases/tag/v6.1.1) | 2026-11-16 | [051e4c4eb20346e043cdd47bc388fde75ff8af63](https://github.com/espressif/esp-idf/commit/051e4c4eb20346e043cdd47bc388fde75ff8af63) | newer API benchmark second candidate |

GitHub release tag endpoints for v5.5.7, v6.0.4, v6.1.2 returned 404 on this check; this does not establish that no other patch/tag exists. Earlier release anchors v5.5.4/v6.0.2 retained solely for historical reproducibility. Official support period 30 months from initial stable release; initial stable dates 5.5 2025-07-21, 6.0 2026-03-20, 6.1 2026-08-27 -> approximate support horizon Jan 2028, Sep 2028, Feb 2029 respectively; exact dates and policy changes checked at release freeze. [Versions policy](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/versions.html).

| Advisory (publication) | Relevance | Gate |
|---|---|---|
| [GHSA-ch63-jxm5-vmvf](https://github.com/espressif/esp-idf/security/advisories/GHSA-ch63-jxm5-vmvf), 2026-10-30 | lwIP DNS cache memory corruption; applies to affected SDK when multiple IP caching enabled, relevant to local devices with DNS/SNTP | 5.5.6/6.0.3 or corrected newer line; CONFIG_LWIP_DNS_MAX_HOST_IP=1 baseline; stack protection; regression for normal DNS/SNTP |
| [GHSA-rjvf-fxv5-x87j](https://github.com/espressif/esp-idf/security/advisories/GHSA-rjvf-fxv5-x87j), 2026-11-02 | Bluedroid BLE Mesh GATT, not ordinary non-Mesh Wi-Fi firmware | Mesh/BT off P0; if enabled, use fixed 5.5.6/6.0.3 or unaffected 6.1+ per advisory |
| [GHSA-v335-fxwc-rc44](https://github.com/espressif/esp-idf/security/advisories/GHSA-v335-fxwc-rc44), 2026-09-03 | Classic Bluetooth L2CAP disclosure; S3 lacks Classic BT hardware, classic ESP32 feature dependent | Classic BT disabled; 5.5.5/6.0.2/6.1.1 fixed anchors |
| [GHSA-xcpr-5mqp-9qvv](https://github.com/espressif/esp-idf/security/advisories/GHSA-xcpr-5mqp-9qvv), 2026-09-03 | Classic BT A2DP sink only | Disabled P0; 5.5.6/6.0.2/6.1.1 fixed anchors |
| [GHSA-c26h-gm53-qg83](https://github.com/espressif/esp-idf/security/advisories/GHSA-c26h-gm53-qg83), 2026-10-30 | OpenThread Border Router component, feature disabled by default | No Thread border router in P0; fixed 5.5.5/6.0.3, 6.1+ not affected per advisory |
| [GHSA-v6r2-f6p2-88cj](https://github.com/espressif/esp-idf/security/advisories/GHSA-v6r2-f6p2-88cj), 2026-06-22 | Hardware JPEG decoder parser (demonstrated on P4); not a reason to infer all software JPEG parsers affected | no network JPEG decoder MVP; verify target component exposure; fixed 5.5.5/6.0.2 |
| [GHSA-49x8-xqjg-2pjg](https://github.com/espressif/esp-idf/security/advisories/GHSA-49x8-xqjg-2pjg), 2026-10-27 | ESP-TEE RISC-V targets C5/C6/C61/H2; outside classic/S3 scope | Don't call this an ESP32/S3 vulnerability; future targets require 5.5.6/6.1.1 or verified fix |

Scope is selected architecture-relevant advisories, not exhaustive CVE database review or a certified SBOM. Recheck official advisory list, exact resolved SDK components, compile flags and reachable features before each release. Reject known reachable unfixed high/critical findings, document exceptions and mitigations; no unsupported backport or security bypass.

### Cross-version RMT verification

[v5.5.6 classic caps](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32/include/soc/soc_caps.h#L280-L283) confirms 8 shared candidate channels and 64 symbols/block; [S3 caps](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32s3/include/soc/soc_caps.h#L282-L296) confirms 4 TX+4 RX, 48 symbols/block and DMA support. [v6.1.1 classic](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/soc/esp32/include/soc/soc_caps.h#L250-L253) and [S3](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/soc/esp32s3/include/soc/soc_caps.h#L258-L263) confirm block size and S3 DMA; earlier channel-count macros are absent in these headers. Do not use the absence of a macro to infer absent hardware. Use public driver allocation and supported target-specific guards; any needed new 6.x macros must be verified during compile gate. [v5.5.6 RMT public header](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/include/driver/rmt_tx.h) directly confirms:
- queue_nonblocking flag, queue admission vs actual TX start, raw payload must remain valid until complete;
- mem_block_symbols in 32-bit symbols, DMA mode controls software DMA buffer size, non-DMA mode allocates peripheral blocks;
- callback ISR context, CONFIG_RMT_TX_ISR_CACHE_SAFE IRAM/SRAM requirements; finite wait timeout_ms, -1 infinite;
- sync manager requires enabled channels and hardware support; synchronization cannot be assumed on classic ESP32.

MVP native RMT HAL should use queue_nonblocking, depth=1 or measured bounded depth, one outstanding transaction per output, immutable payload, ISR-safe notification and task-side deadline. If async queue submission fails, no accepted frame/latch counter; retain or drop READY by policy. At completion, reset/latch semantics depend on actual encoder including reset symbol. A separate wire timestamp is needed if driver reports FIFO/DMA EOF early. A stuck frame timeout must use expected wire time plus measured margin, not arbitrary 1s; no free until channel stop/quiescence confirmed. GPIO safe low when unpowered/boot/reconfigure as board circuitry permits.

### Additional quantitative sensitivity (H)

Nominal 350µs reset instead of 300µs, same 1.25µs/bit. FPS RGB/RGBW:

| Total N | 1 lane | 4 lanes | 8 lanes |
|---:|---:|---:|---:|
| 300 | 107.0 / 81.0 | 384.6 / 298.5 | 671.1 / 534.8 |
| 1000 | 32.9 / 24.8 | 127.4 / 96.6 | 243.9 / 186.9 |
| 2000 | 16.6 / 12.4 | 65.1 / 49.1 | 127.4 / 96.6 |
| 4096 | 8.1 / 6.1 | 32.2 / 24.2 | 63.7 / 48.0 |

All four original datasheet timing tables were independently reopened and page images read (old WS2812B p3, V5/W V6.0 p3, V5 pp2–3, 2020 p3). The earlier V5/W V6.1 access limitation was resolved in §19. At 20MHz, for a V5/W-specific 1250ns nominal bit period, T1H=600ns,T1L=650ns is an alternative candidate, but both bounds are near limits; no assertion of universal compatibility. For common old+V5/W, the narrow T1L overlap and 20MHz quantization make robust universal timing especially problematic. Select per-lot profiles, then measure under temperature/voltage and clock tolerance. Do not infer protocol conformance from nominal FPS.
 
RAM admission: compute size using checked multiplication/addition, account for alignment and every extra owned driver buffer. Physical free heap after SDK init is the dynamic pool; static DRAM must not be charged a second time. If the full P1 task set is enabled, stack sum is 23 KiB before TCB/queues, so the 20 KiB P0 allowance is not sufficient. Prefer 2 tasks until profiling warrants more. With two render buffers and no FREE, reclaim only READY under ownership transition or skip the upcoming render; no allocation escape hatch. If DMA can still read memory after timeout, quarantine until confirmed hardware quiescence. 
   
### Operational acceptance procedure

At first prototype: choose exact board, clock, LED SKU/lot, wiring and target N/lanes; record flash/PSRAM mode and driver flags. Build only two known targets and pin SDK commits/toolchain. HIL compares WLED stable and development baseline vs Luma on identical harness. Capture wire timing, CPU, heap caps, p99 frame/latency, 100k integrity samples, soak and OTA rollback as defined in §10. Zero observed failures in 100k independent samples gives an approximate 95% upper rate of 0.003%, not absolute reliability. Correlated failures require separate stress runs. Actual measurements, production binary/lock, SBOM, signed image provisioning and exhaustive dependency audit cannot precede implementation/build. They are separate release gates; no production code was modified here.

### Closure classification

- Desk-research deliverable: substantive coverage of requested architecture topics, source snapshots, issue/PR samples, driver alternatives, formula and test gates. This is not a claim of an exhaustive historical crawl or perfect error-free proof.
- Rechecked in this pass: SDK version dates/commits and 7 public advisories, RMT caps across SDK generations and current header contract, four LED PDF timing/electrical tables, arithmetic sensitivity, stack/heap accounting, double-buffer backpressure, issue #5198 actual subject.
- Remaining evidence dependent on user/product: exact board and LED lot/target capacity, physical HIL measurements, production build/dependency lock, intended distribution/license decisions. V5/W V6.1 official PDF access resolved in §19. Proprietary firmware internals and all historical issues/PRs not comprehensively audited. No further production claims may be made without these inputs.

## 19. Kaynak boşluklarını kapatma ve son araştırma denetimi (2026-12-12)

Bu bölüm önceki tarihsel durum tablolarını günceller. Sekiz arşiv belgesi 01–07 ve INDEX yeniden çekildi; önceki okumaların kalan bölümleri incelendi. Blob SHA'ları §1 ile eşleşti. Özellikle 02'de segment composite belleği, routing worst-case O(NB), shared JSON lock ve network stream; 03'te persistence hata senaryoları; 04'te usermod yaşam döngüsü; 05'te GPIO ve resource ownership; 06'da P0 scope ve açık kart/LED kararları; 07'de kaynak kapsamı ve lisans/tarih sınırlamaları çapraz kontrol edildi. Diğer belgelerin bulguları burada bağımsız doğrulanmış gibi tekrar edilmez. Bu commit yalnız firmware araştırma dosyasını değiştirir.

### 19.1. Worldsemi'nin güncel birincil kaynakları

Önceki erişilemeyen resmi V5/W V6.1 PDF başarılı şekilde açıldı ve s.3 sayfa görüntüsü okundu. Ayrıca üreticinin 30 Eylül 2025 [ürün değişikliği bildirimi](https://www.world-semi.com/web/index.php?classid=22&id=587&lanstr=en&topclassid=19) ve yeni ürünlere ait PDF sayfaları açıldı. V5/W datasheet revision **V6.1** ile yeni **WS2812B-V6** parça adı aynı şey değildir.

| Parça / veri sayfası revizyonu (s.3–4) | T0H / T0L ns | T1H / T1L ns | Reset ve bit cycle | VIH min (25°C, 5V test) | Optik test kanal akımı |
|---|---|---|---|---|---|
| [V5/W belge V6.1](https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf#page=3) | 220–380 / 580–1000 | 580–1000 / 580–1000 | >280 µs; s.3'te ayrıca min cycle satırı yok | 0.63VDD | 12mA |
| [WS2812B-V6 belge V1.5](https://www.world-semi.com/downloads/datasheets/en/ws2812b-v6-1.0.pdf#page=4) | 220–380 / 580–1000 | 580–1000 / 580–1000 | >280 µs; Tdata ≥1250ns | 0.55VDD | 12mA |
| [WS2812B-V7 belge V1.3](https://www.world-semi.com/downloads/datasheets/en/ws2812b-v7-1.0.pdf#page=4) | 220–380 / 580–1000 | 580–1000 / 580–1000 | >280 µs; Tdata ≥1250ns | 0.55VDD | 16mA |
| [WS2812B-2020-V6 belge V1.4](https://www.world-semi.com/downloads/datasheets/en/ws2812b-2020-v6-1.0.pdf#page=4) | 220–380 / 580–1000 | 580–1000 / 580–1000 | >280 µs; Tdata ≥1250ns | 0.55VDD | 12mA |

Bunlar önceki dört veri sayfasına ek dört belge: toplam sekiz ayrı datasheet, her biri ilgili sayfa görüntüsüyle okundu. Yeni V6/V7 dokümanlarında mutlak VDD aralığı 3.3–5.3V, elektrik tablosu 5V/25°C koşulunda, tPLZ üst sınırı 300ns, quiescent ≤1µA yalnız sinyal yok ve RGB kapalı koşulunda. Ürün kataloglarında bazı 5.5V ifadeleri, V7 ürün sayfasındaki 12mA ile datasheet'in 16mA optik test koşulu ve 2025 bildiriminin 0.6VDD ile yeni PDF'lerin 0.55VDD değerleri arasında fark var. Bunları birleştirip garanti sınırı üretme. Satın alınan lotun kontrollü üretici spesifikasyonu ve sıcaklık/gerilim testlerini esas al; mutlak maksimum değer çalışma hedefi değildir. Akım ölçümü/koruma için optik test akımı kesin maksimum kabul edilemez. Luma universal board 5V level shifter ve bağımsız güç korumasını korumalı; yeni V6/V7 eşik avantajı tek başına tüm ESP32 GPIO seviyelerinde garanti değildir. 2025 bildirimi pinlerin değiştirilebilir olduğunu söyler, gerçek PCB pinout ve lot doğrulanmalı.

**Firmware çıkarımı:** WLED HEAD'in 300/900,700/500ns = 1.2µs nominal profile'ı yeni V6/V7/2020-V6 PDF'lerinde Tdata≥1.25µs ve T1L≥580ns şartlarını karşılamıyor. Bu yalnız dokümana göre timing mismatch; WLED'in gerçek şeritlerde çalışmadığının kanıtı değil. Klasik 3-step SPI ve bazı 4-step profilleri de revizyona göre yetersiz. Yeni profiller için 20MHz RMT clock'ta 0=350/950ns (7/19 ticks), 1=650/650ns (13/13 ticks), reset=350µs örnek H: 1.30µs bit süresi, T0H üst sınırına 30ns, T0L üst sınırına 50ns, T1H/T1L alt sınırına 70ns, minimum cycle'a 50ns nominal marj. Bu bir prototip test adayı, tolerans ve 800kbps nominal iletişim doğrulaması gerektirir; eski 2020 T1L şartına uymaz. Sabit 1.25µs sınırında çalışmak clock toleransına marj bırakmaz. Duty-cycle quantization ve worst-case sıcaklık/voltaj/jitter marjı ayrı kabul kapısıdır.

1.30µs/bit +350µs reset, RGB 24-bit eşit dağılımlı eşzamanlı çıkışlar için güncel duyarlılık tablosu (H; fiziksel ölçüm değil):

| Toplam RGB LED | 1 hat FPS | 4 hat FPS | 8 hat FPS |
|---:|---:|---:|---:|
| 300 | 102.99 | 371.75 | 651.21 |
| 1000 | 31.70 | 122.70 | 235.29 |
| 2000 | 15.94 | 62.70 | 122.70 |
| 4096 | 7.80 | 30.96 | 61.26 |

4096/8 için T=512×24×1.30+350=16324.4µs, 60FPS period 16666.7µs, serial render+overhead marjı ~342.3µs. Bu, 300µs resetli 1.25µs nominal modeldeki 1.01ms marjdan daha küçük; 60FPS'yi ürün garantisi yapma. Formüller her iki profile için yeniden hesaplanabilir. Fiziksel latch latency ve uzun zincir propagation ayrıca ölçülür.

### 19.2. WLED tarihsel arama kapsamı ve ek kanıt

GitHub issue search API, 2026-12-12, repo:wled/WLED. Arama anı sonuçları:
| Sorgu | total_count | Sonuç sayfaları alınan | Not |
|---|---:|---:|---|
| is:issue | 3789 | yalnız count | bütün geçmişin kapsamı |
| is:pr | 2184 | yalnız count | bütün geçmişin kapsamı |
| is:issue RMT | 78 | 78 | tüm sonuç metadata çekildi |
| is:pr RMT | 105 | 105 | iki sayfa metadata çekildi |
| is:pr DMA | 71 | 71 | tüm sonuç metadata çekildi |
| is:issue flicker | 227 | yalnız count | RMT ile kesişir |
| is:issue heap | 163 | yalnız count | RMT ile kesişir |

Her üç RMT/DMA metadata sorgusunda incomplete_results=false, kendi içinde unique sayısı total_count'a eşit. Bu 254 kayıt **sorgu eşleşmesi**, kesişim nedeniyle 254 benzersiz issue/PR değildir. Arama metadata çekimi tüm comment/diff ve kök neden denetimi değildir. Arama başlığı filtrelerinden ve önceki ilgili bulgulardan aşağıdaki ek teknik PR'lar seçildi. Toplam 12 önceki +5 yeni PR değil; önceki 7 +5 =12 PR ayrıntı kaydı. #5198 ayrı topluluk örneği olarak §3'te bulunmaktadır.

| PR / merge SHA | Doğrulama | Gereksinim |
|---|---|---|
| [#5969](https://github.com/wled/WLED/pull/5969/files), [ebdfe521](https://github.com/wled/WLED/commit/ebdfe5211b2431274c2d12ceb2292e14dccbf374), 2026-11-13 | Diff: I2S total EOF erken completion kullanımı kaldırılıyor, reset continuation koşulu ve watchdog başlangıcı düzeltiliyor, reset byte hesabına +4. PR yazarı S2/classic/S3 test bildirmiş; Luma ölçümü değil. | Final descriptor, FIFO drain, reset padding, missed/duplicate EOF, boundary-length tests; exact abort state. |
| [#5303](https://github.com/wled/WLED/pull/5303), [d1ed547](https://github.com/wled/WLED/commit/d1ed547a7cdf093f1bb56e44ac2d418980cc11b5), 2026-02-14 | PR açıklaması #4315 ve #5266 fix, default RMT, per-bus driver seçimi, buffer accounting. | Deterministic backend selection; UI ve firmware kapasite hesabı tek otorite; downgrade compatibility. |
| [#4890](https://github.com/wled/WLED/pull/4890), [b16fbaf](https://github.com/wled/WLED/commit/b16fbafd83aceccb3eb27ea240acff4934f4b864), 2025-09-17 | PR açıklaması vendor RmtHI; #4389 fix XTensa, C3 hariç. | SoC-specific IRQ test; high-priority interrupt yaklaşımı taşınabilir kabul edilmez. |
| [#4763](https://github.com/wled/WLED/pull/4763), [39f3c99](https://github.com/wled/WLED/commit/39f3c99cc13d4bbe912f049afe5f2e1adbbb27f0), 2025-07-16 | PR açıklaması mixed LED type parallel I2S engeli. | Shared timing group admission; explicit backend fallback. |
| [#5698](https://github.com/wled/WLED/pull/5698/files), [bc7a3b4](https://github.com/wled/WLED/commit/bc7a3b4e966bb2868f6f584b52aa579519642739), 2026-06-23 | platformio.ini diff NeoPixelBus a0919d1→1d7ff38 pin; PR açıklaması unmapped gap'lerde uninitialized buffer ve #5378 fix. | Her frame geometry coverage, initialize black, unmapped pixel policy; dependency commit pinning. |

Release ancestry GitHub compare API ile doğrulandı (base=fix commit, head=release/pinned HEAD, status=ahead ve behind=0). [RmtHI 0.15 backport→v0.15.3](https://github.com/wled/WLED/compare/4cee97561fd2c1e7b11f95ce8fa8accf7ce4751c...v0.15.3): ahead63; [pixelBus merge→HEAD](https://github.com/wled/WLED/compare/c82769893143b488cbd1f6f12abc13c454f08645...bd325a45846fd5be1c95b877b299377d6a08be0e): ahead88; [allocator fix→HEAD](https://github.com/wled/WLED/compare/bee516b220d0f948a0c719dbe9e2a77d9e7aed38...bd325a45846fd5be1c95b877b299377d6a08be0e): ahead30. Fix ancestry var demek tüm sorunlar çözüldü demek değil. PR #5969/5698 diff ve diğer üç PR metadata doğrudan okundu; her tarihsel diff ve comment tam denetlenmedi.

### 19.3. SDK security patch ancestry

[Espressif advisory GHSA-ch63-jxm5-vmvf](https://github.com/espressif/esp-idf/security/advisories/GHSA-ch63-jxm5-vmvf) yeniden okundu. Vendor affected ranges: 5.2.3–5.2.8, 5.3.2–5.3.6, 5.4–5.4.4, 5.5–5.5.5, 6.0–6.0.2. 5.2 EOL. CONFIG_LWIP_DNS_MAX_HOST_IP=1 default ve stack protection defense-in-depth; stack protection düzeltme yerine geçmez. Vendor fix commit ancestry:
- [5.5 fix af7543d→v5.5.6](https://github.com/espressif/esp-idf/compare/af7543d00a4d7b489e010a70b59fd3d8022a40f4...v5.5.6): compare ahead852 behind0.
- [6.1 fix 98e6e7a→v6.1.1](https://github.com/espressif/esp-idf/compare/98e6e7a08fca391563651a1e751cc45a3b27d18b...v6.1.1): compare ahead1730 behind0.
Ancestry doğrulaması vendor fix'in seçili tag geçmişinde bulunduğunu kanıtlar; regressions veya bütün SDK güvenlik durumu konusunda garanti vermez.

### 19.4. Araştırma kapanış kararı ve gerekli kullanıcı girdisi

Önceki bütün ana başlıklar için karar girdisi, yöntem, kaynak ve test kapıları mevcut. Son kalan belirli erişim engeli V5/W V6.1 kapatıldı. Tam upstream geçmişi 5973 issue/PR kaydı (3789+2184); 254 arama eşleşmesi metadata düzeyinde, seçili teknik kayıtlar kaynak/diff düzeyinde incelendi. Bütün geçmişin her satırını incelemiş olma iddiası yok; hareketli upstream ve kapalı firmware iç yapıları nedeniyle mutlak eksiksizlik/hatasızlık sertifikası verilemez. Üretim onayı için artık gereklilikleri somutlaştır:
1. Exact board/module model (classic ESP32 or ESP32-S3, flash/PSRAM configuration, available pins). Öneri S3 N16R8 reference + classic secondary, user-approved hardware değil.
2. Actual LED strip manufacturer/SKU/revision/lot, VDD and datasheet; unknown revision explicitly flagged. Strip length, total LED and number of outputs, desired frame rate.
3. Controlled hardware harness access: adequate PSU/level shift, logic analyzer/scope, voltage/current monitoring, serial logs, comparable WLED/Luma binaries; actual firmware implementation/compile/flash ayrı yetki ve aşama.

Bunlar olmadan fiziksel benchmark, üretim SDK dependency lock ve gerçek SBOM oluşturmak veya Luma'nın WLED'den üstünlüğünü kanıtlamak mümkün değil. Masa başı sonuçları GitHub'da tasarım referansı olarak korunur; fiziksel ölçüm yapılmış gibi raporlanmaz. Bu araştırma dosyası haricinde başka arşiv veya üretim kodu değiştirilmemiştir.

## 20. Son açık noktaların kapatılması: native DMA kanal sınırı, buffer sahipliği ve lisans

2026-12-12, source audit. Önceki rapor DMA yeteneğini SoC seviyesinde doğru ayırdı, fakat native driver'ın aynı anda tahsis edebildiği DMA TX sayısı belirsizdi. Bu belirsizlik doğrudan implementasyonla kapatıldı.

### Native RMT gerçek kapasite (K)

| Kaynak | Doğrulanan implementasyon |
|---|---|
| [ESP-IDF v5.5.6 rmt_tx.c L33–99](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_tx.c#L33-L99) | GDMA access_ext_mem=false, symbol DMA buffer aligned calloc INTERNAL+DMA, 2 ping-pong descriptor half-buffer, cache writeback/invalidate |
| [v5.5.6 L101–153](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_tx.c#L101-L153) | with_dma: scan starts at last TX candidate, one peripheral memory block; non-DMA can occupy contiguous adjacent blocks; occupied mask prevents concurrent conflicting channels |
| [v5.5.6 L244–281](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_tx.c#L244-L281) | symbols even and at least hardware block; cache-safe DMA requires GDMA ISR handler/control IRAM flags; descriptors internal |
| [v6.1.1 L32–116](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_driver_rmt/src/rmt_tx.c#L32-L116) | same internal symbol buffer and last-channel constraints, GDMA linked-list API changed |
| [v6.1.1 L118–168](https://github.com/espressif/esp-idf/blob/051e4c4eb20346e043cdd47bc388fde75ff8af63/components/esp_driver_rmt/src/rmt_tx.c#L118-L168) | last TX candidate per group via RMT_LL_GET; non-DMA block math retained |

S3 has one RMT group, 4 TX candidates, 48 symbols per block (v5.5.6 caps). Thus native driver offers **one concurrent DMA TX maximum**, not four; GDMA available pairs alone do not increase it. Other TX paths may be allocated non-DMA when peripheral memory/resources permit. Reserve DMA channel first if requested, then allocate remaining outputs; check allocation return values and never silently mark unsupported profile supported. Classic ESP32 lacks native RMT DMA. Non-DMA block allocation rounds up ceil(mem_block_symbols / symbols_per_block); increasing refill margin consumes adjacent channel slots. The exact GPIO availability and simultaneous channel allocation must be proven on the board.

Example S3 with 1024 DMA symbols: total symbol storage 4096 B, two 2048 B nodes sharing the buffer, each nominally 512 symbols = 640µs wire time at 1.25µs/bit. This is not two 4096 B buffers. Alignment, descriptor object, driver state, encoder, transaction queues and raw payload additional. At 1.30µs profile each half ~665.6µs. For non-DMA minimum 48 symbols, half-block 24 symbols ~30µs nominal; on classic minimum 64, half 32 ~40µs. These estimates describe data-symbol transmission duration, not measured ISR frequency, slack or latency. Reset symbols can represent longer durations. Increase blocks only after considering remaining TX/RX occupancy. For 1000 RGB LED one native DMA output, theoretical minimum planned logical pixel pair 6000 B + DMA symbol storage 4096 B =10096 B, excluding driver context, descriptor, alignment and any extra copies. If using component-owned additional raw pixel buffer, add 3000 B; if cache-safe encoding requires internal bounce, account for actual raw buffer placement, never count same buffer twice.

[led_strip RMT constructor L252–327](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_rmt_dev.c#L252-L327) uses calloc for object + pixel_buf, passes mem_block_symbols and with_dma, then creates encoder. Component raw buffer is not explicitly INTERNAL-cap allocated in this path; depending on malloc/PSRAM policy it might not satisfy cache-safe raw access requirements. Symbol DMA buffer remains internal in native driver. Native HAL explicit internal raw allocation is preferred P0; allow PSRAM scene data only with internal wire snapshot and confirmed encoder safety. Check arithmetic before allocation and enforce configured LED max. P0: one S3 DMA output vs non-DMA and classic baseline, same waveform. Multi-lane: up to 4 S3 RMT candidates (mixed DMA/non-DMA subject to allocation), 8 lane parallel LCD candidate only after HIL; if needed, evaluate dedicated SPI with encoding profile verification. Do not create a fictional four-channel RMT DMA design.

### ESPixelStick license follow-up (K)
Pinned repository tree was retrieved recursively, truncated=false; root LICENSE previously 404; bundled third-party license paths present. [OutputMgr.cpp L1–20](https://github.com/forkineye/ESPixelStick/blob/f45195c8cead7b0b2ec4049f01bbf361e5123b39/src/output/OutputMgr.cpp#L1-L20) and [InputDDP.cpp L1–17](https://github.com/forkineye/ESPixelStick/blob/f45195c8cead7b0b2ec4049f01bbf361e5123b39/src/input/InputDDP.cpp#L1-L17) contain custom permission wording, attribution request and warranty/liability disclaimer. [README](https://github.com/forkineye/ESPixelStick/blob/f45195c8cead7b0b2ec4049f01bbf361e5123b39/README.md) describes source availability, Arduino/PlatformIO and pixel refresh limits. This is not a standard SPDX license assignment or legal opinion. Luma independent implementation remains recommended; before copying any code, legal/distribution compatibility and all file/third-party license conditions must be reviewed. No code copied.

### Kapanış
Bu turda son raporun 19 bölümünün GitHub blob SHA'sı tekrar doğrulandı; 20. bölüm native driver kaynak doğrulaması ve lisans izini ekler. Fiziksel kart ve gerçek LED revizyonu olmadan performans sınırını kesinleştirmek mümkün değildir. Araştırma arşivi mühendislik tasarım girdisi olarak tamamlanmış kabul edilebilir; mutlak kapsam/hatasızlık iddiası yoktur. Üretime geçmeden önce kullanıcıdan gerekli olan tek karar kümesi: hedef kart/LED/kapasite profili (§19.4), ardından ayrı uygulama ve ölçüm aşaması. Bu turda test/flash/üretim kodu değişikliği yapılmadı.

## 21. Son tutarlılık denetimi: gerçek encoder zamanlaması ve kapatma kriterleri

### Sürücü varsayılanları ve gerçek zaman bütçesi (K/H)
[Espressif led_strip RMT model tablosu, sabit snapshot L203–248](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_rmt_dev.c#L203-L248): WS2812 default T0H/T0L=300/900ns (1200ns), T1H/T1L=900/600ns (1500ns), reset=280µs. LED_MODEL_CUSTOM ayrı. Default 10MHz clock ile bu değerler tam tick'lere dönüşür; yeni V6/V7 minimum Tdata 1250ns koşuluna zero-bit 1200ns uymaz, reset nominal değeri strict >280µs şartına marj bırakmaz. Bu yalnız datasheet uygunluk analizi, sahada çalışmadığı iddiası değildir. [Encoder L108–150](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_rmt_encoder.c#L108-L150) her high/low süresini yukarı yuvarlar, 1..32767 tick kontrol eder ve iki low duration'dan reset symbol oluşturur. Yuvarlama upper-bound ihlaline yol açabilir; yalnız minimumu karşılaması yeterli değil. Luma HAL gerçek clock üzerinden her iki sınırı doğrulamalı.

Asimetrik bit süreleri olan backend için önceki eşit-bit FPS tablosu doğrudan geçerli değildir. N piksel, b bit/pixel, Hamming weight w (bir frame'deki 1 sayısı), süre T_frame=(Nb-w)T0+wT1+Treset. Paralel lane'de max(T_i), serialized batch'lerde max sürelerin toplamı. Default RMT örneği 1000 RGB: 0-bit pattern 28.8ms+0.28ms=29.08ms (~34.39FPS); 1-bit pattern 36ms+0.28ms=36.28ms (~27.56FPS); yarı 1 bit pattern 32.4ms+0.28ms=32.68ms (~30.60FPS). Bunlar nominal wire bound; brightness/current scaling veri dağılımını değiştirebilir. Deadline admission all-ones worst-case + actual overhead kullanmalı; sabit-period özel encoder tercih edilir.

[Espressif SPI L20–70](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_spi_dev.c#L20-L70): default 2.5MHz (WS2816 2.7MHz), 100/110 code, actual 400/800ns high ve 800/400ns low nominal; 3 SPI bits/LED bit. 2.4MHz earlier example is illustrative, not this library's default. For new V6/V7 nominal 2.5MHz, T0H=400ns >380ns, T1L=400ns <580ns, Tdata=1200ns <1250ns. Source defines SPI_TRANS_TIMEOUT=portMAX_DELAY for queue and result; **not finite wait**, prior table corrected. [SPI L235–305](https://github.com/espressif/idf-extra-components/blob/6e8245736dc39758e738a8ec21d4ea8b94f50d99/led_strip/src/led_strip_spi_dev.c#L235-L305) uses dedicated host, CS absent, internal DMA memory if enabled, actual clock check requested ±300kHz, 10µs init delay; no per-frame reset padding in trans.length. Actual inter-frame low interval depends on MOSI idle and scheduling, so guarantee reset duration explicitly in Luma. Native SPI backend with finite result wait, GPIO idle low, per-lot encoding and measured actual clock only. Confirm 1000 RGB encoded buffer 9000 B (plus object and any reset padding); no automatic 3× raw copies in native RMT.
[IDF S3 caps L281–296](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32s3/include/soc/soc_caps.h#L281-L296) explicitly SOC_RMT_GROUPS=1. [Private header L80](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_private.h#L80) explicitly 2 DMA ping-pong nodes. These confirm §20 calculation. [Official RMT 6.1 docs](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html) distinguishes DMA and peripheral block mem_block_symbols semantics and allocation failures. Attempted old HAL path on 6.1.1 returned 404; do not claim source symbol path remained unchanged across migration.

### Reproducible timing sensitivity search (H, no hardware)
Illustrative engineering design search, **not** measured oscillator tolerance or certified datasheet compliance. Assume requested and realized RMT resolution equal, frequency error ±1%, zero additional jitter, same bit period for 0/1, nominal bit period 1200–1350ns in 25ns increments, legal high and low tick multiples, with V6/V7/2020-V6 Tdata≥1250ns imposed on modern and intersected profiles. For each candidate t, actual pulse spans [t/1.01,t/0.99]. Calculate signed min margin over four pulse lower and upper limits and modern minimum cycle (T/1.01−1250). Maximize minimum margin; ties choose first by total then T0H then T1H ascending. Negative means no feasible candidate in searched grid. Old and old-2020 rows use pulse bounds only; exact additional part-specific requirements still apply. All 12 combinations calculated programmatically from §9/16/19 pulse bounds.

| Profile | Nominal resolution | T0H/T0L ns | T1H/T1L ns | T nominal ns | Worst min margin ns |
|---|---:|---:|---:|---:|---:|
| Eski WS2812B | 10 MHz | 400/800 | 800/400 | 1200 | 92.08 |
| Eski WS2812B | 20 MHz | 400/850 | 800/450 | 1250 | 141.41 |
| Eski WS2812B | 40 MHz | 400/850 | 800/450 | 1250 | 141.41 |
| V5/W pulse + V6/V7 min cycle | 10 MHz | 300/1000 | 600/700 | 1300 | -10.10 |
| V5/W pulse + V6/V7 min cycle | 20 MHz | 350/950 | 650/650 | 1300 | 26.46 |
| V5/W pulse + V6/V7 min cycle | 40 MHz | 350/950 | 625/675 | 1300 | 26.46 |
| Eski 2020 | 10 MHz | 300/900 | 900/300 | 1200 | 76.97 |
| Eski 2020 | 20 MHz | 300/900 | 900/300 | 1200 | 76.97 |
| Eski 2020 | 40 MHz | 300/900 | 875/325 | 1200 | 76.97 |
| Eski + V5/W/V6/V7 kesişimi | 10 MHz | 300/1000 | 700/600 | 1300 | -10.10 |
| Eski + V5/W/V6/V7 kesişimi | 20 MHz | 350/950 | 700/600 | 1300 | -6.06 |
| Eski + V5/W/V6/V7 kesişimi | 40 MHz | 300/975 | 675/600 | 1275 | -6.06 |

This demonstrates why 10MHz rounding is not universally adequate and why old+modern overlap may fail even at higher tick resolution under the illustrative clock-error allowance. Even positive margin must budget rise/fall, propagation, actual peripheral clock selection, temperature, voltage, ISR stalls and measurement uncertainty. 40MHz candidate availability is not assumed; validate clock source/divider/actual resolution. No common profile exists between old-2020 T1L max420ns and modern min580ns irrespective of tick resolution. Expose explicit profiles and conservative unknown-lot mode (no guaranteed timing compatibility); don't auto-detect revision from RGB data without feedback. Default 350µs reset in modern candidate adds margin but still measure actual low duration. These are design candidates, not approved production timings.

### Research closure: distinct verification gates
All 20 preceding sections are retained. The research deliverable is now closed as a bounded, source-based architecture study: original 08–17 scope is mapped to framework/RTOS (§5,7,8,18), LED backends (§6,13,15,20,21), memory/FPS (§9,13,16,19,20,21), modularity/state machine (§8,10,11), build/security/licensing (§7,14,15,18,19,20), upstream/competitor review (§3,4,13,14,19), validation plan (§10,17,18,19). Prior open source findings and actual data gaps are distinguished; do not count repeated report revisions as independent experiments. No claim of absolute exhaustive coverage of every historical issue, every LED clone or proprietary implementation. No arbitrary further research cycle is required simply to increase report length.
 
Remaining evidence gates are separate from desk research:
- Actual product profile and electrical implementation: board/module, flash/PSRAM, available GPIOs, LED lot, max pixels/lane count, target refresh and supply. If user does not have these yet, keep parameterized profiles and label hardware unverified; do not invent inputs.
- Implementation/build: resolve dependencies from chosen code and SDK, compile actual target, generate SBOM and size/heap results, run host tests, verify security/recovery. Not part of this documentation-only change.
- Physical validation: comparative scope/HIL/soak and real measurements before promising supported capacity, performance or production reliability. If hardware/tests unavailable, release claims stay unverified. This limitation is not another research task that can be solved with public links.
- Every source claim remains falsifiable; subsequent upstream versions are separate snapshots, not an obligation to endlessly reopen a closed bounded study. The scope cannot honestly be certified 100% error-free; engineering gates replace that absolute assertion.

This final closure is an evidence-based documentation decision, not a user-approved hardware or software architecture mandate. No other file changed.
