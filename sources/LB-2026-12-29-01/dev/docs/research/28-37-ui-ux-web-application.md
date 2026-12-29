> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/28-37-ui-ux-web-application.md).

# 28–37 — LUMA: Premium UI/UX ve yerel web uygulaması

Tarih: 2026-12-12 | Durum: COMPLETE-DESK-RESEARCH — kullanıcı tarafından belirlenen kaynak temelli kapsamda tamamlandı. Geçerli kapanış ve mimari karar: AA–AE (belgenin sonunda); önceki bekleyen deney koşulları araştırma teslim şartı değildir.
Hedef: ESP32 + WS2812B, internet ve hesap zorunluluğu olmadan, ilk defa kullanan kişiye basit, uzman kullanıcıya güçlü kontrol. Bu belge nihai frontend kodu veya ürün onayı değildir.

## 0. Kapsam, yöntem ve dürüstlük
Önceki Deep Research raporunun tamamı erişilebilir değildi; hedef GitHub dosyası 404 döndürdü. Bu nedenle önceki metni birebir birleştirmek yerine bağımsız, bütünleşik bir araştırma oluşturuldu. Luma main üzerindeki 01–07 ve INDEX belgelerinin erişilen içerikleri incelendi; kaynaklar aşağıda belirtilmiştir. WLED v16.0.1 kaynakları GitHub üzerinden okundu; ayrıca güncel dokümantasyon ve issue örnekleri araştırıldı. Sürüm farklılıkları gözetildi. Ticari uygulamalar fiziksel cihazlarda denenmedi. Adım sayıları doküman temelli alt sınır veya tasarım hedefidir; sahte kullanıcı testi, anket, ölçüm ya da pazar istatistiği üretilmedi. Gerçek derleme, AT (yardımcı teknoloji), güç ve gecikme ölçümleri açık iş kalemidir.

Kanıt etiketleri: K = doğrudan kaynak; D = doküman; A = münferit kullanıcı bildirimi; H = mühendislik hipotezi/hedefi; T = henüz yapılmamış test. Kaynaklar 12 Aralık 2026 tarihinde erişildi. Ticari ürünlerde model, işletim sistemi, sürüm ve bölge farkları bulunabilir.

## 28. WLED kaynak ve UX denetimi
Referans [v16.0.1](https://github.com/wled/WLED/tree/v16.0.1); hareketli main ayrı kaynak olarak kullanıldı.
| Kaynak (stable) | Gözlem | Tasarım sonucu |
|---|---|---|
| [index.htm L330–333](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.htm#L330-L333) | Colors, Effects, Segments, Presets ayrı sekmeler | İş akışı bağlamında renk ve efekt birlikte; sekmeler bağımsız veri tipleri yerine kullanıcı amacı |
| [index.js L748+](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L748), [L1287+](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L1287) | Segment oluşturma ve UI eşitleme ayrı fonksiyonlar; 3622 satırlık JS | Typed state store, küçük bileşenler, seçili kapsam her ekranda görünür |
| [index.js L1427+](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L1427), [L1753+](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L1753) | WS ve JSON komut yolları; görünürlük dönüşünde state isteği (L66) | Revision, idempotency, ACK ve yeniden bağlanmada snapshot |
| [index.js L1630+](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L1630) | Efekt parametreleri dinamik | Metadata-driven, birimli ve açıklamalı kontroller |
| [index.js L2061–2142](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L2061-L2142) | Preset düzenleme/kaydetme | Değişen alanları göster, kaydetme kapsamını açık seçtir |
| [settings_leds.htm L47](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_leds.htm#L47), [L923](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_leds.htm#L923) | Bus türleri backend'den gelir, dropdown dinamik | Board capability ve config şeması tek otoriteden |
| [wled_server.cpp L83–134](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L83-L134) | ETag, gzip var; WLED zaten optimizasyon yapıyor | Bunları koru; hashed asset, build uyumluluğu |
| [wled_server.cpp L342](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L342), [L718–727](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L718-L727) | wildcard CORS ve PIN temelli koşul; ayar JS üretimi | Same-origin, JSON schema, role ve istemciye bağlı auth |
| [ws.cpp L133–255](https://github.com/wled/WLED/blob/v16.0.1/wled00/ws.cpp#L133-L255) | durum yayını ve canlı LED akışı | Kontrol ile preview ayrı limit; en son frame |
| [tools/cdata.js L151–172](https://github.com/wled/WLED/blob/v16.0.1/tools/cdata.js#L151-L172) | build-time gzip | ESP32 sıkıştırma yapmasın |

WLED'nin olumlu yanları: yerel web, güçlü efekt ve palet kataloğu, segment, preset ve API, dinamik efekt parametreleri, önizleme, cache; bunlar kaybedilmemeli. Kaynak gözlemi otomatik olarak kullanıcıya yaşatılmış hata anlamına gelmez. WCAG ihlali, güvenlik açığı veya FPS düşüşü dinamik doğrulama olmadan kesin ilan edilmez.

### Kullanıcı sorunları ve regresyon hipotezleri
| Kanıt | Sinyal | Luma karşılığı/test |
|---|---|---|
| [#5792](https://github.com/wled/WLED/issues/5792), 2026-08-08, RFC | Ayar formu, JS üretimi, parse ve persistence çoğaltması; öneri, uygulanmış özellik değil | Tek şema, backend validasyonu; 1 alan ekleme contract testi |
| [#3041](https://github.com/wled/WLED/issues/3041), 0.14 döneminden | API'den segment ekleme ile UI uyuşmazlığı bildirimi | İki istemci + API değişimi, revision testi |
| [openHAB #17964](https://github.com/openhab/openhab-addons/issues/17964) / WLED #4420 | Preset/playlist UI geri dönüyor bildirimi | ACK sonra authoritative state; stale update reddi |
| [Reddit segment yardım](https://www.reddit.com/r/WLED/comments/1hputsv) | Kaydetme kapsamı karışıklığı | Açık scene scope ve fark ekranı |
| [Reddit preset görünürlüğü](https://www.reddit.com/r/WLED/comments/1qdbd6d/why_cant_i_save_preset_and_why_do_presets_get/) | Kaydetme ve görünürlük problemi | Kalıcı kayıt teyidi ve filtre sıfırlama |
| [Reddit freeze](https://www.reddit.com/r/WLED/comments/1pj5gtc/is_it_possible_to_use_multiple_segment_configs_on/) | Freeze anlamı belirsiz | Duraklat/devam, açıklama ve durum metni |
| [Reddit eksik segment kapanması](https://www.reddit.com/r/WLED/comments/1objtge) | Preset kapsamı veya sürüm kaynaklı davranış | Replace vs merge açık, eksik zone politikası |
| [WLED FAQ](https://github.com/wled/WLED-Docs/blob/main/docs/basics/faq.md) | Boot preset ayrı ayar, master ve segment parlaklığı çarpılır | Başlangıç sahnesi doğrudan seç; efektif parlaklığı göster |

Örneklem amaçlı ve küçük; frekans/prevalans çıkarılamaz, açık-kapalı issue durumları zamanla değişir. Özellikle eski sürümlerdeki üst üste segment kısıtları v16 layering ile aynı değildir. [Güncel segments](https://github.com/wled/WLED-Docs/blob/main/docs/features/segments.md). İleriki araştırma: release bazında 100 issue + 100 topluluk gönderisi, tekrarları birleştir; problem kodları (kurulum, state, kayıt, kapsam, performans, erişim), iki bağımsız kodlayıcı, oran ve çelişki raporu. Bu örneklem henüz toplanmadı.

## 29. Rakipler ve görev adımları
Sayım protokolü: cihaz eklenmiş, uygulama ana ekranında; her navigasyon, seçenek seçimi, onay veya tamamlanmış giriş 1 eylem; açma işlemi sayılmaz; parametre düzenlemeleri ayrı eylemler. Dokümanda bitiş yoksa sayı alt sınırdır; N/A = bilinmiyor, 0 değildir. Karşılaştırma aynı görev olmadıkça üstünlük iddiası kurulmaz.
| Ürün ve kaynak | Dokümante edilmiş örnek | Sayım | Alınacak fikir / alınmayacak |
|---|---|---|---|
| [Hue Android release notes](https://www.philips-hue.com/tr-tr/support/release-notes/android) | Oda/zone → + → sahne galerisi veya oluştur | ≥3, kayıt dahil değil | Oda bağlamı, hazır sahne; hesap zorunluluğu yok |
| [Govee Home](https://uk.govee.com/pages/govee-home-app) | DIY renk, hız, parlaklık, kaydet | N/A navigasyon belirsiz | Amaca göre efekt kategorileri, kısa parametreler; aşırı promosyon yok |
| [Nanoleaf](https://support.nanoleaf.me/hc/en-us/articles/36067889374356-In-the-App-Feature-Create-Edit-Delete-or-Upload-Scenes) 2026-02-23 | cihaz → Scene → + → tür → renk | ≥5; hareket ve kaydet ekstra; düzenle 2 | Tür seçimi ve canlı düzenleme; AI varsayılanı yok |
| [Twinkly](https://help.twinkly.com/hc/en-gb/articles/18277831859741-how-do-i-map-my-twinkly-device) 2026-11-24 | Layout → Map Lights → strateji → başlat → Save and Apply | 5, kamera izni/tekrar hariç | Mapping preview ve doğrulama; kamera özelliği ilk sürümde yok |
| [SignalRGB](https://docs.signalrgb.com/guides/device-configuration/about-layouts/) | cihazların koordinat düzeni | N/A | Ortak mantıksal sahne koordinatları; PC bağımlılığı yok |
| [OpenRGB](https://gitlab.com/OpenRGBDevelopers/OpenRGB-Wiki/-/blob/stable/User-Documentation/OpenRGB-Settings.md) | Zone, boyut, profil | N/A | Donanım esnekliği ve profil; yanlış cihazda riskli ayar yok |
| [QLC+](https://docs.qlcplus.org/v5/virtual-console/cue-list) | cue list, chaser, çalışma modu | N/A | Edit/Operate ayrımı, cue ve sahne kilidi |
| [WLED presets](https://kno.wled.ge/features/presets/) | Presets → Create Preset → kapsam/ad → Save | ≥4; kapsam ile ad ayrılırsa ≥5 | Kapsam esnekliği; numerik slot kullanıcıdan saklanır |

Luma hedefleri (aynı başlangıç; mevcut görünümden): güç 1; parlaklık 1; hızlı renk 2; favori sahne 1–2; mevcut görünümü yeni adla kaydet 3 (Kaydet, ad, onay); yeni segment 4–6 (Bölgeler, ekle, aralık, ad, kaydet; varsayılan adla 4); güvenli ilk kurulum 5–7 ekran; geri yükleme 4–5 (dosya seç, incele, onay, sonuç; gerekiyorsa ayarlar). Tam akışlar aşağıda. Rekabet üstünlüğü henüz ölçülmedi. Uygulama sürümü, ekran kaydı, görev videosu, yanlış dokunma, geri dönme, süre, yardım ihtiyacı, hata kurtarma kaydedilmeli. Ürün başına aynı fiziksel yeteneğe sahip donanım ve platformda test; karşılaştırılamayanlar N/A.

## 30. Bilgi mimarisi, mobil deneyim ve kullanıcı senaryoları
Ana navigasyon: Kontrol / Efektler / Sahneler / Daha fazla. Daha fazla: Bölgeler, Cihazlar (tek cihazda yalnız bilgi ve eşleştirme bağlantısı), Otomasyon (destek varsa), Ayarlar, Tanılama. Desktop yan menü ve sağ inspector; mobil 4 ana sekme, alt güvenli alan. Mobilde minimum 320 CSS px taşmasız, 360–430 tasarım hedefi; yatay ve tablet destek. Sticky master power sadece Kontrol/Efektler/Sahneler; kritik işlem açıkken yanlış dokunmayı engelle. Her görünümde aktif cihaz, kontrol kapsamı ve bağlantı durumu. Donanım ayarı günlük kontrolden ayrı; görünmeyen yetenek sahte kontrol olarak sunulmaz.

Başlangıç kullanıcısı: QR/IP ile yerel cihaz → dil → korumalı eşleştirme → ağ → şerit testi → hazır sahne. İlk ışık hedefi 3 dk, destek almadan başarı ≥90%. Günlük: aç, parlaklık, sakin renk, favori. Jargon yok; LED sayısı ve pin yalnız donanım sayfasında. Usta: isimli bölgeler → görsel sınırlar → iki katman → palet → önizleme → kapsam seçimi → sahne → geri al. Profesyonel: cihaz capability ve mapping → cue list → timeline → dry-run → uygula → performans göstergesi → yedek. Render otoritesi ve realtime sahipliği açık; operatör ile admin rolleri ayrı.

### Wireframe'ler (metin, ölçeksiz)
```text
MOBİL — KONTROL (390 px)
┌──────────────────────────────┐
│ Luma / Salon ▾      Yerel ● │
│ [Güç: açık]    [Tüm şerit ▾]│
│ ━━━━━ LED şerit önizleme ━━━│
│ Parlaklık  42%    ━━●━━━━━━│
│ Etkin: Gün batımı  [Kaydet] │
│ [Sıcak] [Soğuk] [Renk seç]  │
│ Favoriler                   │
│ [Akşam] [Okuma] [Kapalı]    │
│ Kontrol Efektler Sahneler … │
└──────────────────────────────┘
MOBİL — EFEKTLER
┌──────────────────────────────┐
│ Salon / Masa bölgesi ▾       │
│ [Arama] [Sakin] [Dinamik]    │
│ [Önizleme: simülasyon]       │
│ Aurora / Palet ▾             │
│ Hız 0.5x     Yoğunluk 60%    │
│ [Daha fazla parametre]       │
│ [Cihazda dene] [Sahne kaydet]│
└──────────────────────────────┘
MOBİL — BÖLGELER
│ LED 1 ━━━ A ━━━ B ━━━ 300 │
│ A 1–150 [düzenle]           │
│ B 151–300 [düzenle]         │
│ [+ Bölge] [Değişiklikleri uygula] │
DESKTOP — STÜDYO
┌───────────┬──────────────────────────────┬───────────────┐
│ Cihazlar  │ Preview / layout             │ Inspector     │
│ Sahneler  │ [Simüle] [Gerçek]             │ Parametreler  │
│ Katmanlar │ ── A ────── B ────────       │ Palet / Blend │
│           │ Timeline 0s  5s  10s         │ Keyframe      │
│           │ A      ◆────◆──────          │ Kaynak uyarı  │
│           │ B      ─────◆────◆─          │               │
├───────────┴──────────────────────────────┴───────────────┤
│ [Geri al] [Oynat] [Durdur] [Taslak] [Uygula]             │
└──────────────────────────────────────────────────────────┘
KURULUM:  Dil → Eşleştir → Wi-Fi → Donanım → RGB test → Bitti
HATA:     [Çevrimdışı · 12 sn önce] [Yeniden bağlan] [Tanıla]
          Taslak tarayıcıda; cihaz durumu teyit edilemedi.
```

### Tasarım sistemi
CSS custom properties. Sistem fontu (ağ isteği yok), 12/14/16/20/24/32 px, body 16; line-height 1.45–1.6. 4/8/12/16/24/32 boşluk, 12 px radius, 44×44 px hedef dokunma, focus 2 px. Örnek koyu tokenlar: bg #101318, surface #1B2028, text #F2F5F8, muted #ADB6C3, accent #77B9FF, danger #FF9292, warning #FFD38A; açık: bg #F6F8FB, surface #FFFFFF, text #18202A, muted #526071, accent #155BB0, danger #A32020. Kombinasyonlar kontrast testinde onaylanmadan kesin değil. Status renk + ikon + metin. Renk seçici numeric RGB/hex ve klavye girdisi; gradient dışında renkleri ayırt ettir. Türkçe ve İngilizce ilk sürüm; string ID, çoğul kuralları Intl, dinamik uzunluk ve RTL hazırlığı; cihazdaki kalıcı isimler çevrilmez. Unicode ve NFC normalizasyonu; byte limit açık. Efekt simülasyonu arayüzün tamamını animasyon yapmaz. prefers-reduced-motion, önizleme durdurma ve yanıp sönme sınırları; kullanıcının fiziksel ışık efektini de önceden uyar. WCAG 2.2 AA hedefi; 4.5:1 normal metin, 3:1 büyük metin ve gerekli UI sınırları, 24×24 AA minimum ve istisnaları; ürün hedefi 44. Native form label, fieldset, aria-live (yalnız önemli değişim), keyboard, Escape, focus restore; sürüklemenin sayı girişi ve yön tuşu alternatifi.

## 31. Frontend seçimi — karar kapısı
| Seçenek | Artı | Risk | Karar |
|---|---|---|---|
| Vanilla JS | Runtime ek bağımlılık yok | büyük projede state ve DOM bakımı | Baseline ve recovery |
| Vanilla TS | tipler build-time, küçük runtime | bileşen disiplinini ekip kurar | Baseline aday |
| Preact + TS | JSX, küçük core, bileşen ve test ekosistemi | router/compat/bağımlılık büyümesi | Birincil POC |
| Lit + TS | Web Components, ~5 KB resmi çekirdek beyanı | shadow DOM, form/AT ve CSS öğrenimi | İkinci POC |
| Svelte + TS | derleyici yaklaşımı | üretilen kod ve runtime uygulamaya göre büyür | Üçüncü POC |
| Alpine / benzeri | küçük etkileşimlerde hızlı | büyük state machine için yapı, CSP kontrolü | Recovery dışı öncelik düşük |
| React/Vue full ecosystem | ekip ve kütüphane verimi | şişme riski, yine ölçüme bağlı | baseline üstüne gerekçe olmadan alma |

TypeScript dil; runtime framework alternatifi değildir. Resmî [Lit](https://lit.dev/), [Svelte compiler](https://svelte.dev/docs/svelte/svelte-compiler), [Preact](https://preactjs.com/). Kütüphane pazarlama boyutu üretim bundle değildir. Nihai karar ölçümsüz verilmez. Eşdeğer POC: kontrol, 60 efekt metadata, 12 bölge, 20 sahne, Türkçe/İngilizce, WS mock, form validasyonu, keyboard. Aynı Node/LTS, lockfile, target, minifier, icon set, browser; production sourcemap hariç. gzip -9 ve brotli -q 11 build-time çıktıları, raw, JS parse/execute, cold/warm load, INP, heap, a11y, bakım için component değişiklik süresi. Her adayın SHA/build komutu kaydedilir. Seçim skoru: erişilebilirlik/işlev %25, bakım %25, gzip %20, runtime %15, güvenlik %10, test %5. P0 zorunluluk geçmezse elenir. Gerçek paket ölçülmedi; hedefler bölüm 32.

## 32. Asset, flash, RAM, CPU, ağ
ESP32 HTML/JS dosyası servis eder; JS çalıştırma, CSS/layout, Canvas, arama, timeline ve edit tarayıcıda. Cihaz: render, sürücü, authoritative state, schema validation, auth, config/preset storage, ağ ve opsiyonel downsample. Donanım pin/akım sınırları UI ile atlatılamaz.
- Build-time gzip varsayılan. Brotli ancak istemci Accept-Encoding ve güvenli origin desteği doğrulanırsa, kazanç flash'ta iki kopyayı haklı çıkarırsa. HTTP LAN'da Brotli varsayma. Doğru Content-Type, Content-Encoding, Vary: Accept-Encoding; ETag varyanta özgü; destek yoksa identity fallback veya uyumlu minimal sayfa.
- Hashed static assets Cache-Control: public,max-age=31536000,immutable; index/manifest no-cache + ETag; private state/config/secret no-store. HTTP cache, Service Worker Cache API ile aynı değildir. OTA sonrası asset/API epoch eşleşmezse reload/recovery; eski taslağı koru. CDN, web font, telemetry yok.
- P0 UI firmware içine versioned precompressed readonly assets; minimal recovery de firmware içinde. LittleFS sahneler, kullanıcı verisi ve bounded export; bağımsız asset partition ancak OTA atomik version manifest ve rollback ile. LittleFS rename atomikliği tek işlem düzeyindedir; birden çok dosya/config için nesil, doğrulama, sync/close ve crash test şart.
- Flash örnek bütçe (hedef, partition değil): başlangıç asset gzip ≤80 KiB, ek ekranlar ≤120 KiB, tüm P0 ≤200 KiB, recovery ≤15 KiB; stüdyo opsiyonel ≤150 KiB ekstra; metadata/locale limit dahil. OTA iki slotun her birinde image + embedded assets + imza/alignment + %15 boşluk hedefi. 4 MiB ve 16 MiB gerçek partition tabloları ayrı incelenecek; flash 4 MiB tek başına uygunluk kanıtı değildir.
- Statik asset send chunk 2–4 KiB hedef, büyük buffer oluşturma yok; per-client sınırlı socket/WS heap ölçümü. P0 en az 2 control client; üst sınır başlangıç 4 (TLS ölçümüne bağlı). Ek UI heap hedefi 24 KiB (TLS hariç), min internal heap ≥32 KiB ve largest DMA-capable block sürücü ihtiyacı üstünde. TLS ayrı heap/soket bütçesi; PSRAM DMA/internal RAM yerine varsayılmaz. Her build heap_caps watermark ve fragmentation log.
- Frame deadline: network UI kapalı/açık p99 render farkı ≤%5, dropped frames <1% (ölçülebilir referans yükte); network task render kilidi tutmaz. Backpressure: preview latest frame only, control ayrı öncelik, enqueue limit, timeout. Hidden tab preview durur.
- Örnek hesap: 128 RGB örnek + 16 B header = 400 B/frame; 10 Hz = 4000 B/s ≈3.91 KiB/s/client; 2 client 8000 B/s, WS/TCP/IP/TLS overhead hariç. 1000 piksel tam RGB 30 Hz = 90,000 B/s/client (header hariç). Downsample ile 22.5× payload farkı. 128*3*2 = 768 B çift buffer sadece örnek verisi; heap/socket/stack ayrı. 80 KiB asset 1 Mbit/s ideal transfer ≈0.655 s; RTT ve parse hariç. WS2812B 800 kbit/s varsayımıyla 24 bit/piksel ~30 µs, 1000 piksel ~30 ms + reset; tek hatta 60 FPS vaadi gerçekçi değil. Donanım revizyonu ve paralel sürücü ölçülmeli.
- Slider browser render 60 Hz mümkünse; coalesce state command 10–20 Hz, final pointerup zorunlu ve ACK, flash write yok. Save yalnız explicit işlem veya sınırlı coalescing. HTTP fallback 1–2 s poll yalnız aktif görünüm; exponential backoff + jitter.

Kaynaklar: [ESP-IDF HTTP server](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/protocols/esp_http_server.html), [MDN cache](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/Caching), [littlefs README](https://github.com/littlefs-project/littlefs), [littlefs design](https://github.com/littlefs-project/littlefs/blob/master/DESIGN.md), [MDN WS bufferedAmount](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket/bufferedAmount).

## 33. Canlı önizleme
Üç farklı mod etiketli: Simülasyon (browser tahmini), Gerçek dijital frame (cihazdan, sensör ölçümü değil), Cihazda dene (fiziksel çıkışı değiştirir). Browser Canvas 2D, requestAnimationFrame, resize/DPR cap, 1D linear ve basit 2D mapping. Canvas'ta erişilebilir text/table alternatifi ve bölge seçiminde klavye. WebGL2 ancak 2D yüzlerce/ binlerce LED profilinde gerçek kazanım; context loss fallback. OffscreenCanvas/worker feature detect ve main-thread fallback. Algoritma parity: ortak tanım, seed, monoton zaman, fixed input, gamma ve power-limit farkı etiketli; cihazın sürücü sıralaması preview mantığından ayrı. 100 golden frame test; deterministik efektlerde RGB farkı için tolerans efekt bazında. Ekran rengi fiziksel LED spektrumu ve güç sınırlamasını garanti etmez.
Gerçek preview binary header örneği: version/flags, count, frame sequence, monotonic ms, payload RGB8, mapping revision; bounds ve endianness belirlenmeli. 128 örnek/10Hz varsayılan; 32/5Hz degradation; 1D min-max veya blok ortalaması, 2D aspect korunur. En fazla 2 abonelik, queue=1, slow client drop/close. Control mesajı öncelik. Abone yoksa hiç sampling yok. WS'nin native backpressure garantisi olmadığından application-level limit gerekir. [WLED WebSocket](https://kno.wled.ge/interfaces/websocket/), [MDN WS](https://developer.mozilla.org/en-US/docs/Web/API/WebSockets_API).

## 34. Efekt, sahne, timeline editörleri
Efekt katalog metadata: stable string id, version, localizable label, type, min/max/step/unit/default, enum, dependency, capability, estimatedCostClass, safety flag, seed support. UI sadece geçerli alanları üretir; unsupported field backend reddeder; raw JSON görünümü uzman modda. Arama isim, mood ve parametre; favori, son kullanılan, karşılaştırma A/B, reset. Efekt: palet, hız, yoğunluk; genişletilmiş: parametre ve blend. Arbitrary JS/C++ yükleme yok; kısıtlı DSL ancak sandbox ve maliyet doğrulama P3.
Sahne = görünüm snapshot (id, version, zones ref, effect params, palette, transition, scope, checksum); donanım config ayrıdır. Apply scope: değişen alanlar göster; replace/merge, kapsanmayan bölge keep/off, etkin realtime kaynak, master brightness; varsayılan güvenli ve açık. Taslak local, explicit save; duplicate, rename, delete undo/confirm. Restore preview ve version migration. Scene editor kaydetme başarısını kalıcı ACK'ten önce ilan etmez.
Timeline P2: zone/layer track; keyframe time ms ve typed value; step, linear, ease-in/out; renk interpolation renk bilimi araştırmasıyla uyumlu; enum step. Browser zoom/snap, loop range, playhead, scrub yalnız simülasyon varsayılanı, numeric edit, undo/redo. Firmware'e her frame komut değil, doğrulanmış bounded sequence gönderilir; monotonic clock, stable IDs, max süre ve event count, scheduler. POC limit 8 track, toplam 128 keyframe, 30 dk, 16 KiB JSON; cihaz capability daha düşük olabilir. 128×24 B packed kayıt varsayımında 3072 B event payload, index/strings/allocator hariç; gerçek ölçüm şart. Konflikt, çoklu cihaz sync ve RAM kabul kapısı; internet yokken fiziksel sahne sürer. Operate modu düzenlemeyi kilitler, Stop ile güvenli state; grup apply başarısı cihaz bazında, atomiklik vaat edilmez.

## 35. Onboarding, provisioning, hata giderme
1. Cihazı isim/model/benzersiz QR ile tanıt; yakınlık kanıtı, rastgele cihaz-başına setup secret. Korumalı SoftAP (WPA2 veya uygun güçlü mod), süreli açılma ve fiziksel düğme. PIN/PoP, Wi-Fi WPA2'nin yerine geçmez. ESP-IDF Security 2 SRP6a + AES-GCM, seçilen SDK ve istemci protokolü doğrulanır; SoftAP WPA2 tek başına uygulama uçtan uca kimliği değildir. Browser-only P0 ve native BLE/PoP alternatifini test; native istemci olmadan BLE her tarayıcıda mümkün varsayma. HTTP plain LAN güven sınırı açık; hassas admin işlemi güvenli kanal veya fiziksel yetkilendirme; plaintext parola yollamayı varsayılan yapma.
2. Dil, SSID taraması, manuel hidden SSID, şifre (asla loglama), desteklenen bant açıklaması. İnternet captive portal testleri OS bazında; otomatik açılmazsa IP/QR. Wi-Fi dene → eski config korunur → yeni bağlantı teyidi → commit. Timeout 60 s hedef; AP geri dönüşü, parola yeniden giriş, fiziksel recovery. Captive portal minimal, TLS sertifika uyarısını atlatma talimatı yok.
3. Cihaz keşfi: mDNS .local ve IP/QR/manual fallback; browser genel mDNS/UDP taraması yapamaz; cihaz listesi için yerel gateway/native opt-in. IP değişiminde kimlik doğrula, MAC/ID karışıklığı engelle. İnternet ve hesap yok.
4. Board profile, LED türü (WS2812B 5V varsayılan ama teyit), count, GPIO, color order, PSU A, voltaj, güç bütçesi. Backend pin ownership, valid output, max LEDs; kullanıcıya neden ver. İlk RGB testi düşük parlaklıkta, kırmızı-yeşil-mavi sırayla; kanal yanlışsa renk sırası düzelt; sayı için ilk/son LED işaretle. Akım tahmini, gerçek ölçüm değildir; bağımsız sigorta ve uygun kablo zorunlulukları açıklanır. Bilinmeyen kartta pin tahmini yok. Test timeout ve Stop. Güvenli boot.
5. İlk sahne, ad, zaman/dil; cihaz erişim linki ve backup isteğe bağlı. Setup bitince AP kapanır veya açıkça yapılandırılmış recovery dışında süreli olur.

Hata sözlüğü: NETWORK_NOT_FOUND (SSID/bant kontrolü); AUTH_FAILED (parola yeniden gir, gizli tut); DEVICE_OFFLINE (son doğrulanma zamanı, IP/AP); REVISION_CONFLICT (yeni snapshot, fark, yeniden uygula); POWER_LIMIT (istenen/uygulanan parlaklık, tahmin); PIN_CONFLICT (neden, board profili); STORE_FULL (gerekli/boş, export/silme); SAVE_FAILED (taslak korunur, tekrar); UPDATE_MISMATCH (reload/recovery, geri dönüş); STREAM_ACTIVE (sahip/kalan süre, kontrol talep et); API_INCOMPATIBLE (sadece güvenli okuma/recovery). Mesaj: ne oldu, etkisi, tek güvenli sonraki işlem, ayrıntı kodu. Diagnostic export redacted, kullanıcı onayı; SSID/parola/token/kişisel ağ bilgisi default çıkmaz.
[Espressif provisioning](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/provisioning/provisioning.html).

## 36. PWA, offline, erişilebilirlik, güvenlik
İnternet yok ama cihaz LAN erişilebilir = tam yerel kontrol. Cihaz da erişilemiyor = son teyitli snapshot + browser taslağı; fiziksel komutlar gönderilmez ve uygulanmış görünmez. Tarayıcı depolama kota/silme hatası ve private mode fallback; draft export; gizli veri localStorage/IndexedDB'ye konmaz. Geri bağlanınca revision karşılaştır; offline komutları otomatik replay etme, özellikle güç/pin/config.
Service Worker HTTPS güvenli origin veya browserın güvenli saydığı loopback istisnasını gerektirir; ESP32'nin http://192.168.x.x veya http://luma.local adresi localhost değildir. HTTP P0 responsive + normal cache; PWA install/Service Worker garanti edilmez. HTTPS P1: güvenilen yerel sertifika yönetimi veya yerel gateway/native wrapper; karma içerik ve private-network politikaları test edilir; certificate warning bypass yok. Application Cache (AppCache) kullanılmaz. SW varsa yalnız versioned static assets, navigation network-first + offline shell; control/config/auth network-only; update banner, staged cache, rollback. [MDN secure contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [MDN Cache](https://developer.mozilla.org/en-US/docs/Web/API/Cache).
State API öneri: GET /api/v1/capabilities, /state, /effects; POST /commands {requestId,baseRevision,patch}; WS event {epoch,revision,type,payload}; ACK {requestId,status,revision,code}; 409 stale, 422 invalid, 429 overload, 503 unavailable. Firmware authoritative, boot epoch değişirse tam snapshot. Optimistic slider yalnız pending indicator; final ACK veya reconcile. Retry idempotent ve bounded; no implicit retry of destructive ops. Separate config transaction test/apply/confirm/rollback. Same-origin, Origin/Host validation + CSRF defenses, per-client auth/role and expiry, rate limits, no GET mutations, reject oversized and unknown fields. CORS allowlist if explicitly configured. Safe textContent, CSP self + no inline/eval where feasible; no secrets in URL/cache/log; TLS limitations documented, isolated LAN mode not Internet-facing. Authentication/transport/security research ile final review.
Erişilebilirlik test: [WCAG 2.2](https://www.w3.org/TR/WCAG22/), keyboard-only, NVDA/Firefox, VoiceOver/Safari iOS, TalkBack/Chrome Android, 200% text, 400% reflow, high contrast, reduced motion, locale uzunlukları. Automated axe yalnız başlangıç; AT manual zorunlu. Canvas edit numeric fallback, focus order, error association, disable yerine açıklamalı durum, no color-only state. Fiziksel strobe effect default kapalı, uyarı, emergency stop. WCAG AA uygunluğu henüz onaylanmadı.

## 37. Seçenek eleme, yol haritası, kabul testleri
Aşağıdaki fikir envanteri bu çalışmada oluşturulan 200 farklı öneriyi içerir. Sınıflandırma nitel masa başı kararı: P0 = doğrudan görev/safety, P1 = doğrulanmış iş akışına yüksek potansiyel, P2 = prototip/ölçüm sonrası, X = reddedildi veya hedef dışı. Eşikler: yerel çalışma, güvenlik ve erişilebilirlik veto; değer/erişim sıklığı/kanıt/uygulama maliyeti ve cihaz bütçesi. Bu tablo 200 kullanıcı testi veya nicel puan iddiası değildir. Yüksek değerli işlevler sade modda, uzman seçenekleri progressive disclosure. Her fikir ayrı aday; nihai backlog birleştirilir.


| Alan | 10 aday (durum: fikir) |
|---|---|
| Günlük kontrol | P0:Güç düğmesi; P0:master parlaklık; P0:hızlı renk; P0:aktif kapsam; P0:etkin sahne adı; P1:favori kısayol; P1:son kullanılan; P1:gece düşük limit; P2:kişiselleştirilebilir ana ekran; X:sürekli animasyonlu ana ekran |
| Navigasyon | P0:dört ana sekme; P0:cihaz bağlamı; P0:geri navigasyonu; P0:deep link; P1:uzman görünümü; P1:ayar arama; P1:breadcrumb desktop; P2:komut paleti; X:zorunlu gesture; X:her özellik için sekme |
| Renk | P0:RGB sayı girişi; P0:hex girişi; P0:renk seçici; P0:kanal testi; P1:palet düzenleme; P1:renk geçmişi; P1:renk isimleri; P2:OKLCH edit; P2:gradient stop edit; X:zorunlu renk algısı testi |
| Efekt keşfi | P0:arama; P0:metadata parametreleri; P0:parametre açıklaması; P0:default reset; P1:kategori; P1:favori efekt; P1:benzer efekt; P1:duraklatılan thumbnail; P2:yerel mood önerisi; X:AI zorunlu öneri |
| Bölge | P0:aralık validasyonu; P0:bölge adı; P0:seçili bölge metni; P1:renkli aralık barı; P1:gruplama; P1:reverse/mirror; P1:çakışma uyarısı; P2:katman sırası; P2:blend inspector; X:otomatik rastgele bölümleme |
| Sahne | P0:adıyla kaydet; P0:save ACK; P0:scope seçimi; P0:uygulanmayan bölge politikası; P1:duplicate; P1:scene diff; P1:etiket; P1:geri al silme; P2:sahne versiyon geçmişi; X:sınırsız cloud gallery |
| Zaman | P1:basit playlist; P1:duration birimi; P1:transition; P2:cue list; P2:timeline; P2:keyframe; P2:loop region; P2:snapping; P2:easing editor; X:cihaza frame-by-frame timeline polling |
| Önizleme | P0:simülasyon etiketi; P0:preview stop; P0:visibility pause; P1:gerçek frame; P1:1D mapping; P1:downsample; P1:frame age; P2:WebGL; P2:2D mapper; X:zorunlu kamera |
| Kurulum | P0:dil; P0:cihaz kimliği; P0:setup secret; P0:ağ tarama; P0:gizli SSID; P0:ağ rollback; P0:IP fallback; P0:kurulum progress; P1:QR erişim; X:hesap zorunluluğu |
| Donanım | P0:board profil; P0:pin validation; P0:LED count; P0:color order; P0:PSU bütçesi; P0:düşük ışık testi; P0:Stop; P1:ilk/son piksel; P1:wiring yardım; X:otomatik tehlikeli pin tahmini |
| Güvenlik | P0:rol ayrımı; P0:session expiry; P0:origin kontrol; P0:CSRF savunma; P0:rate limit; P0:gizli veri maskeleme; P0:fiziksel recovery; P1:session listesi; P1:yerel güvenilen HTTPS; X:global admin unlock |
| Bağlantı | P0:offline indicator; P0:last seen; P0:revision; P0:ACK; P0:reconnect; P0:epoch; P0:conflict dialog; P1:stream owner; P1:client listesi; X:offline güç komutu otomatik replay |
| Erişilebilirlik | P0:label; P0:focus; P0:kontrast; P0:44 px hedef; P0:klavye; P0:reflow; P0:reduced motion; P0:renk dışı status; P1:screen reader preview özeti; X:yalnız drag-drop |
| Yerelleştirme | P0:TR; P0:EN; P0:string ID; P0:Intl format; P0:uzun string reflow; P1:RTL altyapısı; P1:dil export workflow; P1:glossary; P2:community translations; X:runtime cloud çeviri |
| Depolama | P0:checked save; P0:version schema; P0:rollback; P0:quota uyarısı; P0:explicit save; P1:backup; P1:restore diff; P1:draft export; P2:scene import compatibility; X:slider her adım flash write |
| Performans | P0:gzip build; P0:hashed asset; P0:bounded queue; P0:system font; P0:coalesced slider; P0:lazy advanced; P1:dynamic import; P1:worker; P2:Brotli ölçümü; X:runtime gzip |
| Tanılama | P0:anlamlı hata kodu; P0:recovery page; P0:firmware sürümü; P0:API compatibility; P1:heap watermark; P1:FPS/dropped frame; P1:redacted export; P1:Wi-Fi RSSI; P1:storage capacity; X:zorunlu telemetry |
| Çoklu cihaz | P1:manual IP; P1:stable device id; P1:mDNS host; P2:gateway discovery; P2:grup sahne; P2:per-device result; P2:clock sync status; P2:layout canvas; P2:role per device; X:browser UDP scan varsayımı |
| Otomasyon | P1:boot scene; P1:timer; P1:schedule editor; P1:timezone; P1:automation owner; P2:HA integration; P2:MQTT UI; P2:dry run; P2:conflict policy; X:bulut otomasyonu zorunlu |
| Stüdyo ve kapsam | P2:edit/operate ayrımı; P2:layer lock; P2:undo history; P2:A/B comparison; P2:asset import validator; P2:capability cost badge; P2:deterministic seed; X:arbitrary uploaded JS; X:3D dashboard dekorasyonu; X:marketplace ilk sürüm |


Toplam: 200; P0 84, P1 57, P2 36, elenen 23. P0 adayı her zaman ayrı ekran/feature değildir; çoğu sistem gereksinimi. Örneğin no-cloud, reduced motion ve rollback temel ilkedir. X gerekçeleri sırasıyla dekorasyon, güvenlik, yanlış varsayım, flash aşınması, gecikme, zorunlu servis, erişilemez etkileşim veya doğrulanmamış fayda. P1/P2 feature flag ve bütçe kapısı.

### Uygulama sırası (tahmini bağımlılıklar; takvim vaadi değil)
- G0: cihaz capability / security / revision contract ve gerçek kart/partition seçimi.
- G1: aynı görevli frontend POC, statik gzip, recovery, WCAG kontrol bileşenleri.
- G2: onboarding ve kontrol + hata kurtarma; elektrik/güç ve state testleri.
- G3: sahne/segment/efekt, backup, preview; WLED regresyon karşılaştırması.
- G4: gerçek kullanıcı görev testi, soak, OTA cache/rollback; P0 release gate.
- G5: ölçüme bağlı stüdyo, timeline, çoklu cihaz, PWA ve gateway. Her adım önceki gating sonuçlarını geçmeli.

### Ölçülebilir kabul kriterleri (tamamı hedef, ölçülmedi)
| ID | Görev / ölçüm | Hedef | Protokol |
|---|---|---|---|
| UX01 | İlk kurulum | ≥90% yardım almadan; medyan ≤3 dk | en az 12 novice, sıfırdan, güvenli board |
| UX02 | Güç, renk, parlaklık | ≥95% başarı, güç 1, renk ≤2, slider 1 eylem | novice+advanced, günlük görevler |
| UX03 | Mevcut sahne kaydet | ≥90%, ≤3 eylem | yeniden başlatınca kalıcılık doğrula |
| UX04 | 2 bölge tanımlama | ≥90%, medyan ≤60s | 12 advanced, hatalı bounds dene |
| UX05 | Yanlış Wi-Fi kurtarma | ≥90%, veri kaybı 0 | SSID yok/yanlış şifre/AP timeout |
| UX06 | Conflict anlamı | ≥90% doğru karar | 2 client + automation injection |
| UX07 | Profesyonel cue | ≥90% doğru 3 cue ve stop | 12 profesyonel, sim vs real |
| UX08 | SUS | medyan ≥80 (anket hedefi) | her profil ayrı dağılım, ham veri anonim |
| UX09 | WCAG | P0 akışta AA ihlali 0 | axe + manuel AT, keyboard, zoom |
| UX10 | Yerellik | WAN kapalı tüm P0 kontrol | DNS ve external request log; 0 zorunlu dış istek |
| UX11 | UI cold/warm | p95 ≤2.5s / ≤1s | 1 Mbit/s, 80 ms RTT emülasyon; gerçek LAN ayrıca |
| UX12 | Input | p95 visual feedback ≤100ms; authoritative ACK ≤200ms | referans yerel ağ, 2 client, render aktif |
| UX13 | Asset | initial gzip ≤80 KiB, P0 ≤200 KiB | üretim build report; 4M/16M partition |
| UX14 | RAM/render | ek heap ≤24 KiB TLS hariç, p99 frame artışı ≤5%, drop <1% | 100/300/600/1000/2000 LED, desteklenen config |
| UX15 | Preview | ≤4 KB/s/client payload, frame age p95 ≤300ms | 128 RGB 10Hz; 2 abonelik |
| UX16 | Reconnect | stabil LAN döndükten p95 ≤3s, state eşit | 100 disconnect, reboot epoch |
| UX17 | Durability | başarısız kayıt başarı görünümü 0 | 100 fault/power-loss denemesi, checksum/reboot |
| UX18 | OTA | karışık build asset/state 0 | eski tab, A/B upgrade/rollback, cache |
| UX19 | Güvenlik | auth bypass, secret log, invalid pin mutation 0 | API/WS/CSRF/Origin/oversize/role test |
| UX20 | Soak | 24h crash/watchdog 0, heap sürekli düşmez | 2–4 client, slider spam, preview, render |

Örneklem başlangıç 36 (12/profile), ölçülen sonuç yok; küçük örneklemde %90 eşiği 11/12 olarak yorumlanır, güven aralığı ve hata dağılımı raporlanır. WLED karşılaştırmalı within-subject test sırası dengelenmeli; benchmark mobil Chrome/Android, iOS Safari, desktop Chrome/Firefox/Edge; düşük seviye telefon dahil. 30 tekrar/koşul başlangıç, percentile güvenilirliği için 100+; sıcak/soğuk cache, RTT, RSSI, board/SDK/firmware SHA, LED sayısı, client count kaydedilir. Cihazda 24 saat soak ve donanım laboratuvarı, güç ve pin güvenliğini doğrular. Sonuçlar medyan/p95/p99 ve hata sayısı olarak saklanır; başarısız veya unsupported durumlar dışlanmaz.

## Kaynak ve ilişki kaydı
Luma arşivinin incelenen blob kimlikleri: 01 2b283f0bf7de96bd107e090ebf3589dcdf986281; 02 cddbee7b6da8900e5b1c11a9d472eb6ef8418785; 03 9c7fbd387971ee77fdf73993336609e89da1f192; 04 540dff39ca2d5d734a68149f97ee938be6cd0f6c; 05 996ef391c918f036d14e843a1102c87354fd17d0; 06 384ba3f106c6f570335534ad778e8a4b4ac767a7; 07 8fe770210394526ab2d588c1865a544ac2c881c7; INDEX f98f8d8bb3c9ecb1086ccacf5a755ea5f806c8e3. Bunlar commit SHA değildir. Özellikle 03 güvenlik ilkeleri ve 06 state/render ayrımı, 05 kart farkları, 04 metadata ve stable effect key bu tasarıma taşındı. Önceki arşivde doğrulanmamış CVE iddiası tekrar edilmedi.
WLED stable blob: index.htm 09207f06d6a3329bd5defada69ebaf16b7aac20e; index.js da73a0e5eba2f8751ced0ec9a91ef61065eebb54; settings_leds.htm 03fae259c4ce3f8473ebbba29a886a2430cc36ca; settings_wifi.htm d06d50108749a7286d4ed312e7d5e61c18392d9e; tools/cdata.js 5ae7088b3ebfca9a1b87f23bf94f8df1f48dbe6d; ws.cpp 6e9038c10160b7a6e0f287ae0b4f45e419645b2b; wled_server.cpp 0b4d0fb54678986384d65421e64f776c7439c1f8. Kaynak linkleri ilgili bölümlerde. Upstream kod kopyalanmadı; lisans değerlendirmesi uygulama aşamasında ayrı.
Ek referanslar: [WLED JSON API](https://kno.wled.ge/interfaces/json-api/), [WLED custom features](https://github.com/wled/WLED-Docs/blob/main/docs/advanced/custom-features.md), [SignalRGB layout](https://docs.signalrgb.com/guides/device-configuration/about-layouts/), [QLC+ Virtual Console](https://docs.qlcplus.org/v5/virtual-console).

## Kapanış
28–37 başlıklarının her biri için araştırma, öneri ve doğrulama yöntemi mevcut. Fakat tüm rakiplerde gerçek cihazla işlem sayımı, geniş sistematik şikayet taraması, eşdeğer framework üretim build'leri, ESP32 HIL ölçümü ve kullanılabilirlik/AT testleri yapılmadı. İlk Deep Research metni erişilemediği için birebir korunduğu iddia edilemez. Bu belge karar girdisi olarak kullanılabilir; release veya nihai frontend seçimi için G0–G4 kapıları açık. Başka research dosyaları ve ortak INDEX değiştirilmemelidir.


---

# İkinci tur — Kaynak doğrulama, ayrıntılı tasarım, risk ve karar denetimi
2026-12-12. Bu ek bölüm önceki hipotezleri genişletir ve uyuşmazlık halinde daha yeni, açıkça gerekçelendirilmiş karar üstün gelir. Durum: desk research genişletildi; fiziksel/insan testi açık; nihai frontend seçimi açık. İlk Deep Research metni halen erişilebilir değil.

## A. Yeniden üretilebilir issue taraması

GitHub araması: repo:wled/WLED is:issue created:>=2024-01-01 ve 7 ayrı terim: preset, segment, "web ui", wifi, "live preview", "accessibility", "settings". Her sorgu en fazla 15, best-match varsayılan sıralama, açık ve kapalı durumlar birlikte; 79 hit, 71 benzersiz issue (issue ID ile dedup). Arama indeksinin zamanla değişmesi ve ilk 15 sınırı nedeniyle bu bir sistematik örneklem değil; sorgu-temelli amaçlı kapsam taraması. Sayısal prevalans veya ürün kalitesi karşılaştırması çıkarılamaz. Gövde ve başlık örnekleri okundu; issue bildirimleri bağımsız reproduksiyon değildir, kapalı issue bug'ın tüm sürümlerde düzeldiği anlamına gelmez. Aşağıdaki kategori ve regresyon yönlendirmeleri tek analistin nitel kodlamasıdır. Tablo dışı önceki 8 örnek bu sayıya katılmadı.
| Issue | Oluşturma | Durum | Başlık | Kategori | Luma sonucu / test |
|---|---|---|---|---|---|
| [#4348](https://github.com/wled/WLED/issues/4348) | 2024-12-05 | open | Handle preset deletion asynchronously for consistency with preset saving | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#6003](https://github.com/wled/WLED/issues/6003) | 2026-11-29 | open | Missing WebSocket state notification when switching between GIF presets | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5836](https://github.com/wled/WLED/issues/5836) | 2026-09-07 | open | The "Time Controlled Presets" dropdown is unclear/misleading | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#6018](https://github.com/wled/WLED/issues/6018) | 2026-12-02 | open | Applying a brightness-only preset stops the running playlist (regression since 0.15.0-b1, #3827 fix) | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5841](https://github.com/wled/WLED/issues/5841) | 2026-09-08 | open | ​Presets UI sorting is confusing | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#4288](https://github.com/wled/WLED/issues/4288) | 2024-11-16 | open | Default presets and playlist in Firmware (Factory Default Filesystem) | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5959](https://github.com/wled/WLED/issues/5959) | 2026-11-05 | open | Folders or sub-sections for saved presets that are used by a playlist | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#3773](https://github.com/wled/WLED/issues/3773) | 2024-02-24 | open | Rearranging presets | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#6007](https://github.com/wled/WLED/issues/6007) | 2026-11-30 | open | FW1906 RGBCCT lights go dark when adjusting brightness or color after upgrading to 16.0.1 | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5703](https://github.com/wled/WLED/issues/5703) | 2026-06-25 | open | Using np in preset doesn't work when triggered by button | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5868](https://github.com/wled/WLED/issues/5868) | 2026-09-25 | open | Allow applying an existing preset to a specific segment via JSON API | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5840](https://github.com/wled/WLED/issues/5840) | 2026-09-08 | open | Time Controlled Presets/macros drop-downs do not populate on some devices | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5977](https://github.com/wled/WLED/issues/5977) | 2026-11-17 | open | Timer & macros - sunset timer is changed to 254 and turns red | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5275](https://github.com/wled/WLED/issues/5275) | 2026-01-05 | open | presets corrupted after saving without "Overwrite with state" (esp32, needs large presets file or slow flash mode) | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5924](https://github.com/wled/WLED/issues/5924) | 2026-10-21 | open | [16.0.0 / 16.0.1] ESP32: free heap leaks on every UDP sync notification sent → reboot every ~40 min on the sync master | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5942](https://github.com/wled/WLED/issues/5942) | 2026-10-31 | open | Short UDP sync packets can read beyond segment data | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5705](https://github.com/wled/WLED/issues/5705) | 2026-06-26 | open | v16.0 - sync across multiple controllers / segments losing colour | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#3719](https://github.com/wled/WLED/issues/3719) | 2024-01-25 | open | Emulate Alexa devices per segment | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5951](https://github.com/wled/WLED/issues/5951) | 2026-11-03 | open | esp32: UDP SYNC (notifier) sends second packet with random data when MAX_NUM_SEGMENTS > 39 | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#4116](https://github.com/wled/WLED/issues/4116) | 2024-08-25 | open | many segment's one relay | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5952](https://github.com/wled/WLED/issues/5952) | 2026-11-03 | open | UDP sync: current problems and proposal for a v2 protocol | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5940](https://github.com/wled/WLED/issues/5940) | 2026-10-30 | open | EFFECT DMX modes read beyond short Art-Net/E1.31 packets | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#4564](https://github.com/wled/WLED/issues/4564) | 2025-02-17 | open | Fading transition on external segment renaming | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5135](https://github.com/wled/WLED/issues/5135) | 2025-11-30 | open | Add Delay Between Segment or Effect Activations | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#4619](https://github.com/wled/WLED/issues/4619) | 2025-03-28 | open | Seven Segment Display Reloaded - Send string over MQTT | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#4468](https://github.com/wled/WLED/issues/4468) | 2025-01-08 | open | Sync segments names in a sync group with UDP | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5979](https://github.com/wled/WLED/issues/5979) | 2026-11-17 | closed | Make a segment for each output - after power cycle, segments delete | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#5904](https://github.com/wled/WLED/issues/5904) | 2026-10-14 | open | AudioReactive UDP Send causes high ping latency and slow web UI on ESP32 | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5570](https://github.com/wled/WLED/issues/5570) | 2026-05-05 | open | [16.0.0] ESP32 crashes (?) when powered through something other than USB | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5941](https://github.com/wled/WLED/issues/5941) | 2026-10-30 | open | Matter over Thread | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5999](https://github.com/wled/WLED/issues/5999) | 2026-11-28 | open | Feature Request: Automatically Trim Whitespace from mDNS Hostnames / sanitize mDNS Hostname | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#6011](https://github.com/wled/WLED/issues/6011) | 2026-12-01 | open | ESP8266: stuck in eboot copy stage after OTA, application never starts (17.0.0-dev) | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#5716](https://github.com/wled/WLED/issues/5716) | 2026-07-02 | open | Promote WireGuard from usermod to a core feature? | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5562](https://github.com/wled/WLED/issues/5562) | 2026-05-04 | open | "Power button preset override" for on/off are retained after Factory Reset | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#4959](https://github.com/wled/WLED/issues/4959) | 2025-09-24 | open | Better error logging / info for users | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5200](https://github.com/wled/WLED/issues/5200) | 2025-12-16 | open | Glitch when starting playlist after "on":false state | Sahne/zaman | scene scope, stable ID, durable ACK, bağımsız automation owner; UX03/06/17 |
| [#4774](https://github.com/wled/WLED/issues/4774) | 2025-07-14 | open | Discussion: unified JSON REST-type api calls for page submissions (for UART-over-BLE)  | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5913](https://github.com/wled/WLED/issues/5913) | 2026-10-19 | closed | Web UI: power toggle hidden when the only segment is off (bri 255) – no way to turn it back on | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5285](https://github.com/wled/WLED/issues/5285) | 2026-01-08 | open | Extend configurability for Analog Clock overlay | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5619](https://github.com/wled/WLED/issues/5619) | 2026-05-16 | open | Incorrect "relay off" handling when controlled by HyperHDR (since 16.0.0) | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5887](https://github.com/wled/WLED/issues/5887) | 2026-10-04 | open | Add native support for UCS2904 RGBW LEDs | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5792](https://github.com/wled/WLED/issues/5792) | 2026-08-08 | open | RFC: Schema-driven settings UI rewrite (and finishing LED bus type self-description) | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5945](https://github.com/wled/WLED/issues/5945) | 2026-11-01 | open | random crashes (ESP32-C5) when changing from 2.4Ghz to 5Ghz Wi-Fi (same network name) | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#6032](https://github.com/wled/WLED/issues/6032) | 2026-12-04 | open | WPS connect | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#5678](https://github.com/wled/WLED/issues/5678) | 2026-06-11 | open | ESP32-S3 Wifi/Firmware installation Issue | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#6013](https://github.com/wled/WLED/issues/6013) | 2026-12-01 | open | [16.0.1] OTA refused from WLED's own AP when "Only allow update from same network/WiFi" is on | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#5762](https://github.com/wled/WLED/issues/5762) | 2026-07-30 | open | WLED-AP still active when connected over ethernet - expected to deactivate Wifi completely | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#5811](https://github.com/wled/WLED/issues/5811) | 2026-08-18 | open | PPP Network Transport for ESP32 - gauging upstream interest | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5568](https://github.com/wled/WLED/issues/5568) | 2026-05-04 | open | esp32 cannot connect to WPA3/PMF Wi-Fi network on v16 (used to work on v15.4) | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#6033](https://github.com/wled/WLED/issues/6033) | 2026-12-04 | open | support DHCP supplied NTP server | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#4990](https://github.com/wled/WLED/issues/4990) | 2025-10-08 | open | Request: WIFI Toggle via Button | Kurulum/kurtarma | capability, network trial/rollback, AP policy, OTA recovery; UX05/16/18 |
| [#5709](https://github.com/wled/WLED/issues/5709) | 2026-06-28 | open | UDP Sync between two esp32 does not work in AP mode | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5582](https://github.com/wled/WLED/issues/5582) | 2026-05-09 | open | Support Esp32-c5 as wifi co-processor for P4 | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5816](https://github.com/wled/WLED/issues/5816) | 2026-08-24 | open | (WLEDMM backport) change DDP/E1.31/Art-Net output driver to AsyncUDP (instead of WiFiUDP) for improved performance | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#5755](https://github.com/wled/WLED/issues/5755) | 2026-07-23 | open | DDP-over-ws: handle fragmented (multi-part) messages | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5903](https://github.com/wled/WLED/issues/5903) | 2026-10-13 | open | Some 2D effects don't work well on large panels (width >= 128 pixels) | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#4308](https://github.com/wled/WLED/issues/4308) | 2024-11-23 | closed | API Command to get all current colors | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#3708](https://github.com/wled/WLED/issues/3708) | 2024-01-20 | closed | Enhancement, allow nodes buttons to be opened in new target, or copy ip address | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5883](https://github.com/wled/WLED/issues/5883) | 2026-10-03 | open | Partial POST /json/cfg resets unrelated settings (linked remotes, FPS, auto-white mode, gamma, I2C, 2D setup, some usermod settings) | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5747](https://github.com/wled/WLED/issues/5747) | 2026-07-19 | open | wled 16.0.x: esp8266 analog pin cannot be chosen in settings | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#4117](https://github.com/wled/WLED/issues/4117) | 2024-08-26 | open | Dynamic UI for LED settings  | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#6034](https://github.com/wled/WLED/issues/6034) | 2026-12-05 | open | Overlapping UDP ports | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#6057](https://github.com/wled/WLED/issues/6057) | 2026-12-08 | open | Toggling Sync receive in HA resets Sync Group setting | Ağ/senkron | bounded queue, revision, explicit source/ownership; UX06/14/20 |
| [#4132](https://github.com/wled/WLED/issues/4132) | 2024-09-07 | open | Correct mA/LED settings for WS2805 (RGB+WW+CW)? | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#6029](https://github.com/wled/WLED/issues/6029) | 2026-12-03 | open | Investigate potential cross-task race in bus configuration handoff | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#4351](https://github.com/wled/WLED/issues/4351) | 2024-12-06 | open | More customization for usermod configuration, short of a custom settings page | UI/API | schema, hata ve erişim durumu, snapshot, cache; UX02/06/09/12 |
| [#5867](https://github.com/wled/WLED/issues/5867) | 2026-09-25 | open | Version 17 - key features | Kapsam dışı/sonraki | P0'a taşınmaz; capability/entegrasyon araştırması |
| [#5772](https://github.com/wled/WLED/issues/5772) | 2026-08-05 | open | When selecting LED GPIO the grayed options can be locked as the "-" button is clicked. | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#6000](https://github.com/wled/WLED/issues/6000) | 2026-11-29 | open | Config is corrupted (garbage pin, 0 LEDs) when a digital bus pin cannot be allocated | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#5993](https://github.com/wled/WLED/issues/5993) | 2026-11-25 | open | WLED SM16825 RGB+CCT compatibility with new GOVEE H706C Outdoor Lights Pro | Donanım | pin/board/driver capability, validate-then-commit; UX19 |
| [#6001](https://github.com/wled/WLED/issues/6001) | 2026-11-29 | open | AudioReactive keeps GPIO15 allocated on ESP32-S3 even when disabled | Donanım | pin/board/driver capability, validate-then-commit; UX19 |

Özellikle #5913 kapalı: master power ile zone power birbirinden bağımsız görünür; tüm zonelar off iken enable yolu korunur. #5841/#3773: ID sıralama bağımsız. #6018: brightness-only patch playback owner değiştirmemeli. #5275/#4348: atomik depolama ve iş kuyruğu. #5883: PATCH semantiği, eksik alan resetlenmez. #6000/#5772: başarısız GPIO tahsisi ve kaldırılan çıkışın reservation rollback testi. #5840: timer listesi stale browser cache'den değil cihazdan; offline seçenek disabled. #5977: güneş saati ayrı enum, magic number yok. #5904/#5924: UI yükü ile render ve ağ soak birlikte. #6034: bind/protocol çakışma doğrulaması. #3708: cihaz linkleri gerçek href/copy ile erişilebilir. #6003: state event bütünlüğü, sadece değişen filename bile revision artırır. #4959: toast tek başına yeterli değil, kalıcı redacted error list. #6013: recovery AP'de OTA policy açık ve testli; security bypass yapılmaz.

## B. Stable kaynak ekran haritası ve karşıt inceleme

[WLED stable data dizini](https://github.com/wled/WLED/tree/v16.0.1/wled00/data). Statik kaynak denetimi; tarayıcı DOM/AT ölçümü yerine geçmez. Dosyalar GitHub üzerinden okunmuştur.
| Sayfa/kaynak | Konum | Gözlem, olumlu yön ve risk | Luma gereksinimi |
|---|---|---|---|
| index.htm | [22–36](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.htm#L22-L36) | Power/Timer/Sync/Peek/Info/Nodes/Config/PC Mode; hızlı erişim var, yoğun toolbar | 4 görev sekmesi, görünür master power, ikinci seviye araçlar |
| index.htm | [51–82](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.htm#L51-L82) | H/S/V/K/R/G kontrolleri; renk uzmanlığı iyi, birim öğrenme yükü | Quick swatch, uzman numeric, RGB strip için Kelvin yaklaşımı etiketi |
| index.js | [258–297](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L258-L297) | PC mode UA/localStorage, preset signature cache | responsive breakpoint/explicit tercih, epoch ve cache guard |
| index.js | [473–490](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js#L473-L490) | clipboard/restore metni | doğrulanmış dosya/önizleme ve rollback |
| settings.htm | [43–53](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings.htm#L43-L53) | 10 ayar grubu, kapsamlı ama teknik | Ayarlar arama, P0'da 4 amaç grubu, unsupported gizle/yardım |
| settings_wifi.htm | [209–312](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_wifi.htm#L209-L312) | Scan, Ethernet, DNS/mDNS, AP, power, ESP-NOW, Save & Connect | setup ve gelişmiş ağ ayır; trial config, timeout, AP fallback |
| settings_leds.htm | [1004–1093](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_leds.htm#L1004-L1093) | form, output +/- , advanced, colors, buttons | capabilities, named output, pin conflict, transactional save |
| settings_ui.htm | [125–161](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_ui.htm#L125-L161), [222–279](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_ui.htm#L222-L279) | browser preference ve cache reset; cihaz/browsere ait ayarın sınırı belirsiz olabilir | cihaz adı ile tarayıcı tema ayarı ayrılır, reset kapsamı açık |
| settings_sync.htm | [75–269](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_sync.htm#L75-L269) | broadcast, group, receive/send, realtime, MQTT, voice | opt-in adapter kartı, conflict/owner, QoS ve port validation |
| settings_time.htm | [40](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_time.htm#L40), [365–452](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_time.htm#L365-L452) | cached preset list, time/macro/timer | stable scene ref, named timer, timezone/DST, next run |
| settings_sec.htm | [43–91](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_sec.htm#L43-L91) | security, update, preset/config restore | ayrı admin, signed update, checked restore diff |
| settings_2D.htm | [252–309](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_2D.htm#L252-L309) | matrix generator, panel layout, gap file | P2 mapper, accessible numeric alternative |
| settings_dmx.htm | [51–70](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_dmx.htm#L51-L70) | optional DMX sayfası ve kanal | P0 WS2812B scope dışında, capability gate |
| settings_pin.htm | [16–21](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_pin.htm#L16-L21) | settings PIN form | ayrı session ve role, rate limit |
| liveview.htm | [dosya](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/liveview.htm) | dedicated preview | same-origin bounded preview, stop, age |
| common.js | [110–135](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/common.js#L110-L135) | local IP ve toast işlevi | address fallback, structured error, no silent failure |

Usermods için tahmin edilen settings_usermods.htm adı 404 verdi; /settings/um navigasyonu settings.htm'de doğrulandı, gerçek implementasyon ayrıca bulunmalı. Pin Info, DMX mapping, update ekranı, upstream mobile/native app, bütün dinamik modallar ve görsel DOM snapshot'ları tam denetlenmedi. WCAG ihlali tespiti sadece statik satırdan kesinleştirilmez.

## C. Rakip görev karşılaştırmasının ikinci geçişi
Kaynak doğrulaması: [Hue release notes](https://www.philips-hue.com/tr-tr/support/release-notes/android) oda/zone → + → sahne galerisi/oluştur; [Hue app](https://www.philips-hue.com/en-us/explore-hue/apps/bridge) rooms/zones ve sahne galerisi; [Twinkly mapping](https://help.twinkly.com/hc/en-gb/articles/18277831859741-how-do-i-map-my-twinkly-device) kamera taraması + Save and Apply; [Twinkly layout](https://help.twinkly.com/hc/en-gb/articles/18277846949021-what-does-layout-mean) mapping opsiyonel, Squares istisnası; [SignalRGB layouts](https://docs.signalrgb.com/guides/device-configuration/about-layouts/) layout ve ortak efekt koordinatı, konumlandırma, save. Bu sayfalar 2. turda erişildi. Govee, Nanoleaf, OpenRGB ve QLC+ için önceki bağlantılar bu turda yeniden tam okunmadı; link ve adım iddiaları bağımsız teyit bekliyor. Asıl tabloya göre geçerli doğrulanmış alt sınır: Hue sahne seçimine erişim 3; Twinkly mapping kaydetme belgeli akış 5 (izin/yeniden deneme hariç), gerçek fiziksel görevler farklı. Kullanıcının cihaz ve OS versiyonu belirtilmeden gerçek adım sayısı yayınlanmaz.

| Görev | WLED statik | Hue doküman | Twinkly doküman | SignalRGB doküman | Luma hedefi |
|---|---|---|---|---|---|
| Güç | ana toolbar 1 | UI kontrol var, sayı N/A | N/A | N/A | 1 |
| Parlaklık | ana range 1 | slider mevcut, başlangıç N/A | N/A | N/A | 1 |
| Sahne oluştur | ≥4 | giriş ≥3; save N/A | N/A | N/A | 3 mevcut görünüm |
| Bölge düzenleme | Segments, Add; tamamı N/A | room/zone, sayı N/A | mapping farklı | layout farklı | 4–6 |
| Fiziksel mapping | 2D settings, sayı N/A | N/A | ≥5 | Layout + düzenle + Save ≥3, cihaz başına ek | P2, fiziksel 1D test P0 |
| Hata sonrası kurtarma | kaynak sayfalar var, süre N/A | N/A | restart scan var | refresh list var | tek eylem öner + güvenli rollback |

Sayıların ölçülmemiş olması rakiplerin Luma'dan kötü olduğu anlamına gelmez. Eşit görev ve cihaz yeteneği yoksa N/A korunur.

## D. Ekran kataloğu, navigasyon ve wireframe kapsamı

Her satır bir ekran/overlay durumunun metin wireframe şartnamesidir. Sıra üstten alta; desktop aynı içeriği sidebar + ana alan + inspector ile gösterir. "*" uzman, "!" admin, "?" opsiyonel capability. P0 olmayan ekranlar tasarım girdisi, uygulama zorunluluğu değil.
| ID | Ekran | Wireframe / hiyerarşi | Giriş → çıkış | Empty/error/geri |
|---|---|---|---|---|
| S01 | İlk açılış | logo/cihaz kimliği → dil → başla | QR/IP → S02 | erişim yok → S19 |
| S02! | Eşleştirme | cihaz adı + fiziksel doğrulama → secret → doğrula | S01 → S03 | yanlış secret, cooldown, geri |
| S03! | Ağ | SSID listesi → manuel → şifre → dene | S02/S17 → S04 | hidden SSID, scan fail, AP fallback |
| S04! | Kart/şerit | board → çıktı pin → LED count → PSU → test | S03 → S05 | unknown board, invalid GPIO, no apply |
| S05! | RGB testi | güvenlik uyarısı → R/G/B → first/last → stop | S04 → S06 | yanlış renk → order, stop timeout |
| S06 | Tamamlandı | cihaz adı → ilk sahne → bağlantı adresi | S05 → S07 | commit fail → korunmuş config |
| S07 | Kontrol | cihaz+online → master power → scope → preview → slider → scene → favori | ana sekme → S08/S10/S11 | offline last snapshot; no replay |
| S08 | Renk sheet | scope → swatches → picker → RGB/hex → uygula | S07 → geri | invalid hex, pending |
| S09 | Efektler | arama/chip → kartlar → preview → params → dene | ana sekme → S10 | no match, unsupported effect |
| S10 | Kaydet sheet | isim → kapsam/replace → diff → save | S07/S09 → S11 | çakışan isim, no storage |
| S11 | Sahneler | favori → arama/filtre → list → apply | ana sekme → S12 | boş liste → ilk sahne |
| S12 | Sahne detay | scope/diff → apply, duplicate, edit, delete | S11 → S10/S07 | missing zone, old schema |
| S13* | Bölgeler | strip map → zone list → add → apply | daha fazla → S14 | max zones, overlap warning |
| S14* | Bölge edit | ad → start/end → color → order → save | S13 → geri | invalid interval, no silent clamp |
| S15? | Cihazlar | active device → manual add → result | daha fazla → S07 | timeout, identity mismatch |
| S16 | Daha fazla | günlük olmayan görev → ayar/tanılama/stüdyo | ana sekme → S17–S28 | yetki/capability açıklaması |
| S17! | Ayarlar | search → donanım/ağ/güvenlik/veri | S16 → S03/S04/S18/S20 | dirty form leave guard |
| S18! | Güvenlik | role → session → revoke → provisioning lock | S17 → geri | session expire; pending draft |
| S19 | Tanılama | online → son hata → bağlan → cihaz stats → export | S07/S16 → geri | device unavailable, cached label |
| S20! | Yedek | seç kapsam → export; restore file → validate | S17 → S21 | quota/invalid format |
| S21! | Restore diff | version/changes/secrets → onay → progress | S20 → result/reboot | old version, rollback |
| S22! | OTA | version/board/signature → onay → progress → reboot | S17 → recovery | power loss, fail/rollback |
| S23 | Tercihler | tema/dil/motion → browser storage status | S16 → geri | quota fallback |
| S24*? | Otomasyon | schedule list → next run → enable | S16 → S25 | clock unknown, no execution |
| S25*? | Timer edit | scene ref → trigger → tz → priority → save | S24 → geri | DST ambiguity, missing scene |
| S26*? | Studio | preview → layers → timeline → inspector | S16 → S27 | no capability, budget exceeded |
| S27*? | Keyframe edit | time/value/unit/easing → apply → undo | S26 → geri | out of range, duplicate time |
| S28*? | Realtime owner | source + remaining → release/request → status | S07/S26 → geri | unauthorized, timeout |
| S29 | Conflict overlay | current vs proposed diff → reload/reapply | herhangi edit → previous | no forced destructive overwrite |
| S30 | Recovery shell | build ID → reconnect → safe update/reset | failed boot/asset → setup | physical confirmation, no secret |
| S31 | Yardım/about | firmware/API/license → local help → copy diagnostic | S16 → geri | link external ise açık uyarı |
| S32! | Factory reset | silinecek kapsam → export → physical confirmation | S17 → S01 | cancel; no hidden leftovers |

Nav invariants: ekran başlığı ve aktif cihaz sabit, Escape yalnız modalı kapatır, history back tehlikeli işlem tetiklemez, unsaved draft warning; route change focus heading. P0 tek cihaz 1D. Mobil 320, 360, 390, 430, tablet 768, desktop 1280 CSS px tasarım noktaları; breakpoint içerik temelli. Landscape 568×320 minimum kısa viewport test. Bottom nav safe area, sticky header focused element'i örtmez. Slider, select, drawer, list key controls klavye erişimli; 2D/drag için numeric ve click-to-move.

## E. Bileşen sözleşmesi ve matematiksel kontrast kontrolü

| Bileşen | Normal / loading | Error / disabled | Klavye/AT ve kabul |
|---|---|---|---|
| Button | text + icon, pending spinner ve metin | retry, disabled reason yakınında | Enter/Space, 44 px, focus visible |
| Toggle | on/off/mixed, pending ayrımı | state unknown ayrı | native checkbox veya switch semantics, name |
| Slider | value/unit, local immediate, ACK pending | conflict/revert authoritative | arrows/Home/End; numeric alternative |
| Color picker | swatch+numeric | invalid hex inline | label, numeric, no color-only |
| Zone range | bar+start/end | bounds/pin overlap explain | numeric buttons; no drag-only |
| Text/number input | label/unit/help | aria-describedby error; no silent clamp | label+autocomplete uygun |
| Select/combobox | filter, stable ID | no match/unavailable | native preferred, escape focus |
| Dialog/sheet | heading, focus trap, explicit primary | cancel no mutation | Escape, focus return |
| Toast/banner | noncritical kısa bildirim | critical persistent + action | polite status, urgent alert ölçülü |
| Badge/status | icon+text+age | stale/unknown | not color only; aria label |
| Progress | stage and determinate if known | timeout/rollback | progressbar, no fake percent |
| Scene card | name/scope/source | missing dependency | list/button semantic, explicit apply |
| Preview | sim/real label, frame age | paused/unsupported | text summary, stop |
| Timeline | time ruler, track, keyframe | budget/conflict | numeric editor, single pointer alternative |
| Empty | reason + one action | no false empty offline | heading, button link |
| Error log | code, local time, effect, remedy | redacted export | copy selectable, no secret |
| Destructive action | scope diff + confirm | reject if no authority | focus cancel, physical confirmation where necessary |
| File upload | size/type/validate | oversize, invalid, storage full | native file input, progress |
| Nav | selected item and title | disabled capability reason | nav landmark, aria-current |
| Table/list | sticky headers if safe | empty/filter/reset | sort announced, proper header |

WCAG sRGB relative luminance formula: c<=0.04045?c/12.92:((c+0.055)/1.055)^2.4; L=0.2126R+0.7152G+0.0722B; contrast=(Lmax+0.05)/(Lmin+0.05). Aşağıdaki statik token çiftleri JavaScript ile hesaplandı; tüm komponentlerin WCAG uygunluğu değildir.
| Çift | Ön plan | Arka plan | Hesap | Karar |
|---|---|---|---|---|
| Koyu metin | #F2F5F8 | #101318 | 17.01:1 | AA normal metin |
| Koyu ikincil | #ADB6C3 | #1B2028 | 7.99:1 | AA normal metin |
| Koyu vurgu | #77B9FF | #1B2028 | 7.92:1 | AA normal metin |
| Koyu hata | #FF9292 | #1B2028 | 7.62:1 | AA normal metin |
| Koyu uyarı | #FFD38A | #1B2028 | 11.63:1 | AA normal metin |
| Açık metin | #18202A | #FFFFFF | 16.42:1 | AA normal metin |
| Açık ikincil | #526071 | #F6F8FB | 6.04:1 | AA normal metin |
| Açık vurgu | #155BB0 | #FFFFFF | 6.66:1 | AA normal metin |
| Açık hata | #A32020 | #FFFFFF | 7.54:1 | AA normal metin |
| Beyaz vurgu metni | #FFFFFF | #155BB0 | 6.66:1 | AA normal metin |
| Koyu vurgu metni | #101318 | #77B9FF | 9.01:1 | AA normal metin |
| Yanlış: beyaz açık mavi üstüne | #FFFFFF | #77B9FF | 2.07:1 | Normal metin için reddet |

[WCAG 2.2](https://www.w3.org/TR/2023/REC-WCAG22-20231005/) ve [G219](https://www.w3.org/WAI/WCAG22/Techniques/general/G219) kaynakları 2. turda doğrulandı. Ek gereksinim: focus not obscured (2.4.11 AA), 24 px min target ve istisnalar (2.5.8), tek pointer drag alternative (2.5.7), erişilebilir auth (3.3.8), redundant entry (3.3.7), status messages (4.1.3), 320 CSS px reflow (1.4.10), 200% text (1.4.4), pause/stop/hide (2.2.2), flash (2.3.1). 2 px focus ürün hedefi, AA'nın her durumda 2 px zorunluluğu değildir. WCAG ekranda görülen içerik standardıdır; fiziksel ışıkta fotosensitivite riski ayrıca güvenlik tasarımı ve test gerektirir.

## F. Hata ve uç durum matrisi

| ID | Olay | Beklenen davranış | Kabul/öncelik |
|---|---|---|---|
| E01 | Setup secret yanlış/tekrar | cooldown, güvenli retry, log redacted | no brute force P0 |
| E02 | SSID hidden/yok | manuel giriş, bant ve ülke uyumu | no destructive save P0 |
| E03 | Şifre yanlış | AP geri dönüşü, önceki network korunur | UX05 P0 |
| E04 | DHCP yok/IP değişti | hostname/IP/QR fallback, ID teyidi | UX16 P0 |
| E05 | Captive portal kapanır | manual URL ve step resume | UX01 P0 |
| E06 | Yeni config ile bağlantı kaybolur | trial timeout/rollback, fiziksel recovery | UX05 P0 |
| E07 | LED count 0/max+1 | açık validation, sürücü config değişmez | UX19 P0 |
| E08 | Reserved/strap/occupied pin | board reason, reject or explicit supported warning | UX19 P0 |
| E09 | Pin allocate fail | eski driver/state korunur, reservation rollback | UX19 P0 |
| E10 | RGB order yanlış | düşük parlaklık test, stop, config correction | UX01 P0 |
| E11 | ABL limit altında | istenen/uygulanan ayrımı, gerçek ölçüm değil | UX02 P0 |
| E12 | Master on, tüm zone off | her iki power kontrolü erişilir | UX02 P0 |
| E13 | Slider pointercancel | son kabul edilmiş değer, pending komut iptali | UX12 P0 |
| E14 | ACK kayıp | requestId dedup, read snapshot before retry | UX06 P0 |
| E15 | WS duplicate/out of order | revision kontrolü, full snapshot on gap | UX06 P0 |
| E16 | Boot epoch değişir | eski pending sil, no replay, sync | UX16 P0 |
| E17 | Concurrent command | conflict diff, reapply explicit | UX06 P0 |
| E18 | Tab background | preview stop, foreground resync | UX15 P0 |
| E19 | Preview slow consumer | drop old, cap memory, disconnect if needed | UX14/15 P0 |
| E20 | Malformed binary frame | discard, rate limit, no crash | UX19 P0 |
| E21 | Effect unsupported | no fake success, compatible fallback explicit | UX02 P0 |
| E22 | Zone overlap | capability/blend açıklaması; valid bounds | UX04 P0 |
| E23 | Scene missing zone | diff + merge/replace/keep/off choice | UX03 P0 |
| E24 | Scene ID referenced by timer delete | dependency warning; block or explicit rebind | UX17 P1 |
| E25 | Save power-loss | old or validated new generation, never mixed | UX17 P0 |
| E26 | FS full | required/available, keep draft, no success | UX17 P0 |
| E27 | Restore wrong schema/board | reject or safe explicit migration preview | UX19 P0 |
| E28 | Imported malicious name | text only, bounded UTF-8, no HTML/JS | UX19 P0 |
| E29 | OTA wrong image | verified board/signature; reject | UX18 P0 |
| E30 | OTA power-loss | valid boot slot/rollback, recovery shell | UX18 P0 |
| E31 | Old cached assets | build/API mismatch guard, fresh reload | UX18 P0 |
| E32 | Storage disabled/private mode | in-memory preferences, export draft | UX09 P0 |
| E33 | Clock invalid | disable time automation with reason, no random run | UX07 P1 |
| E34 | DST repeated/missing time | explicit once/skip/next policy, next run display | UX07 P1 |
| E35 | Owner realtime active | visible ownership, stop/request control policy | UX06 P1 |
| E36 | Session expiry while editing | preserve nonsecret draft, reauth no auto-apply | UX19 P0 |
| E37 | CSRF/CORS/DNS rebinding | origin/host/session checks, deny action | UX19 P0 |
| E38 | DNS unreachable WAN down | local P0 no WAN dependencies | UX10 P0 |
| E39 | Reduced motion / AT | static or stopped preview, semantic alternative | UX09 P0 |
| E40 | Emergency stop while preview/editor | physical master stop prioritized, automation policy clear | UX19 P0 |
| E41 | Two devices partial apply | per-device result; no global success | UX06 P2 |
| E42 | Timeline budget exceeded | before apply reject, cost and smaller option | UX07 P2 |
| E43 | WebGL context loss | fallback 2D/text, no device mutation | UX15 P2 |
| E44 | Device ID mismatch at reused IP | verify identity, no credentials or mutation to wrong device | UX19 P0 |
| E45 | Factory reset interrupted | recovery generation; secrets and config scope explicit | UX17 P0 |
| E46 | Brightness-only update during playlist | preserves owner/time unless explicit switch | UX06 P0 |
| E47 | Port overlap | transport+interface conflict validation | UX19 P1 |
| E48 | Input NaN/Infinity/overflow/invalid UTF-8 | reject before transaction, no crash | UX19 P0 |
| E49 | Excess parallel clients | 429/503 or close, render protected | UX14 P0 |
| E50 | Permission revoked mid-request | authorization on commit, no admin state change | UX19 P0 |

## G. 200 adayın tekil ön değerlendirmesi

Önceki adayların sırası ve P0/P1/P2/X sınıfı korunur. 1–5 ölçek: V=potansiyel görev değeri, F=öngörülen kullanım/önem, E=kanıt gücü (1 öneri, 2 tasarım hipotezi; 3+ ancak aday bazında doğrudan doğrulama sonrası), C=uygulama maliyeti. Skor 3V+2F+E−2C. Bu sayılar kural tabanlı ilk tahminlerdir, uzman paneli, kullanıcı oylaması, ölçüm veya bağımsız kişi değerlendirmesi değildir. V/F öncelik sınıfına bağlı başlangıç varsayımıdır; dolayısıyla skor önceliği bağımsız doğrulamaz. Her adayın kapsam ve test bağlantısı bulunur; reddedilenler için somut veto. P0/P1/P2 ayrımı yalnız skor değil bağımlılık/kapasite/güvenlik ile belirlenir. İleri aşamada ayrı analist ve gerçek kullanım verileriyle puan güncellenir.
| ID | Alan | Aday | V/F/E/C | Skor | Durum | Gerekçe | İzlenebilirlik |
|---|---|---|---|---|---|---|---|
| I001 | Günlük kontrol | Güç düğmesi | 5/4/2/2 | 21 | P0 | en sık yapılan doğrudan ışık görevi; temel akış için | Kontrol; UX02 |
| I002 | Günlük kontrol | master parlaklık | 5/4/2/2 | 21 | P0 | en sık yapılan doğrudan ışık görevi; temel akış için | Kontrol; UX02 |
| I003 | Günlük kontrol | hızlı renk | 5/4/2/2 | 21 | P0 | en sık yapılan doğrudan ışık görevi; temel akış için | Kontrol; UX02 |
| I004 | Günlük kontrol | aktif kapsam | 5/4/2/2 | 21 | P0 | en sık yapılan doğrudan ışık görevi; temel akış için | Kontrol; UX02 |
| I005 | Günlük kontrol | etkin sahne adı | 5/4/2/2 | 21 | P0 | en sık yapılan doğrudan ışık görevi; temel akış için | Kontrol; UX02 |
| I006 | Günlük kontrol | favori kısayol | 4/3/2/2 | 16 | P1 | en sık yapılan doğrudan ışık görevi; ölçüm ve kullanıcı faydasıyla | Kontrol; UX02 |
| I007 | Günlük kontrol | son kullanılan | 4/3/2/2 | 16 | P1 | en sık yapılan doğrudan ışık görevi; ölçüm ve kullanıcı faydasıyla | Kontrol; UX02 |
| I008 | Günlük kontrol | gece düşük limit | 4/3/2/2 | 16 | P1 | en sık yapılan doğrudan ışık görevi; ölçüm ve kullanıcı faydasıyla | Kontrol; UX02 |
| I009 | Günlük kontrol | kişiselleştirilebilir ana ekran | 3/2/2/4 | 7 | P2 | en sık yapılan doğrudan ışık görevi; POC sonrası | Kontrol; UX02 |
| I010 | Günlük kontrol | sürekli animasyonlu ana ekran | 1/2/1/2 | 4 | X | boşta GPU/batarya tüketimi; görev kazancı yok | Kontrol; UX02 |
| I011 | Navigasyon | dört ana sekme | 5/4/2/2 | 21 | P0 | yön bulma ve ekranlar arası bağlam; temel akış için | IA; UX02/09 |
| I012 | Navigasyon | cihaz bağlamı | 5/4/2/2 | 21 | P0 | yön bulma ve ekranlar arası bağlam; temel akış için | IA; UX02/09 |
| I013 | Navigasyon | geri navigasyonu | 5/4/2/2 | 21 | P0 | yön bulma ve ekranlar arası bağlam; temel akış için | IA; UX02/09 |
| I014 | Navigasyon | deep link | 5/4/2/2 | 21 | P0 | yön bulma ve ekranlar arası bağlam; temel akış için | IA; UX02/09 |
| I015 | Navigasyon | uzman görünümü | 4/3/2/2 | 16 | P1 | yön bulma ve ekranlar arası bağlam; ölçüm ve kullanıcı faydasıyla | IA; UX02/09 |
| I016 | Navigasyon | ayar arama | 4/3/2/2 | 16 | P1 | yön bulma ve ekranlar arası bağlam; ölçüm ve kullanıcı faydasıyla | IA; UX02/09 |
| I017 | Navigasyon | breadcrumb desktop | 4/3/2/2 | 16 | P1 | yön bulma ve ekranlar arası bağlam; ölçüm ve kullanıcı faydasıyla | IA; UX02/09 |
| I018 | Navigasyon | komut paleti | 3/2/2/4 | 7 | P2 | yön bulma ve ekranlar arası bağlam; POC sonrası | IA; UX02/09 |
| I019 | Navigasyon | zorunlu gesture | 1/2/1/2 | 4 | X | motor erişilebilirliğini engeller | IA; UX02/09 |
| I020 | Navigasyon | her özellik için sekme | 1/2/1/2 | 4 | X | navigasyon kalabalığı ve öğrenme yükü | IA; UX02/09 |
| I021 | Renk | RGB sayı girişi | 5/4/2/2 | 21 | P0 | renk hassasiyeti ve yanlış kanal önleme; temel akış için | Renk; UX02/19 |
| I022 | Renk | hex girişi | 5/4/2/2 | 21 | P0 | renk hassasiyeti ve yanlış kanal önleme; temel akış için | Renk; UX02/19 |
| I023 | Renk | renk seçici | 5/4/2/2 | 21 | P0 | renk hassasiyeti ve yanlış kanal önleme; temel akış için | Renk; UX02/19 |
| I024 | Renk | kanal testi | 5/4/2/2 | 21 | P0 | renk hassasiyeti ve yanlış kanal önleme; temel akış için | Renk; UX02/19 |
| I025 | Renk | palet düzenleme | 4/3/2/2 | 16 | P1 | renk hassasiyeti ve yanlış kanal önleme; ölçüm ve kullanıcı faydasıyla | Renk; UX02/19 |
| I026 | Renk | renk geçmişi | 4/3/2/2 | 16 | P1 | renk hassasiyeti ve yanlış kanal önleme; ölçüm ve kullanıcı faydasıyla | Renk; UX02/19 |
| I027 | Renk | renk isimleri | 4/3/2/2 | 16 | P1 | renk hassasiyeti ve yanlış kanal önleme; ölçüm ve kullanıcı faydasıyla | Renk; UX02/19 |
| I028 | Renk | OKLCH edit | 3/2/2/4 | 7 | P2 | renk hassasiyeti ve yanlış kanal önleme; POC sonrası | Renk; UX02/19 |
| I029 | Renk | gradient stop edit | 5/2/2/4 | 13 | P2 | renk hassasiyeti ve yanlış kanal önleme; güvenlik/tutarlılık kapısı | Renk; UX02/19 |
| I030 | Renk | zorunlu renk algısı testi | 1/2/1/2 | 4 | X | kurulum engeli; kullanıcı ihtiyacı yok | Renk; UX02/19 |
| I031 | Efekt keşfi | arama | 5/4/2/2 | 21 | P0 | katalogdan seçim ve parametre öğrenme; temel akış için | Efekt; UX02/12 |
| I032 | Efekt keşfi | metadata parametreleri | 5/4/2/3 | 19 | P0 | katalogdan seçim ve parametre öğrenme; temel akış için | Efekt; UX02/12 |
| I033 | Efekt keşfi | parametre açıklaması | 5/4/2/2 | 21 | P0 | katalogdan seçim ve parametre öğrenme; temel akış için | Efekt; UX02/12 |
| I034 | Efekt keşfi | default reset | 5/4/2/2 | 21 | P0 | katalogdan seçim ve parametre öğrenme; temel akış için | Efekt; UX02/12 |
| I035 | Efekt keşfi | kategori | 4/3/2/2 | 16 | P1 | katalogdan seçim ve parametre öğrenme; ölçüm ve kullanıcı faydasıyla | Efekt; UX02/12 |
| I036 | Efekt keşfi | favori efekt | 4/3/2/2 | 16 | P1 | katalogdan seçim ve parametre öğrenme; ölçüm ve kullanıcı faydasıyla | Efekt; UX02/12 |
| I037 | Efekt keşfi | benzer efekt | 4/3/2/2 | 16 | P1 | katalogdan seçim ve parametre öğrenme; ölçüm ve kullanıcı faydasıyla | Efekt; UX02/12 |
| I038 | Efekt keşfi | duraklatılan thumbnail | 4/3/2/2 | 16 | P1 | katalogdan seçim ve parametre öğrenme; ölçüm ve kullanıcı faydasıyla | Efekt; UX02/12 |
| I039 | Efekt keşfi | yerel mood önerisi | 3/2/2/4 | 7 | P2 | katalogdan seçim ve parametre öğrenme; POC sonrası | Efekt; UX02/12 |
| I040 | Efekt keşfi | AI zorunlu öneri | 1/2/1/2 | 4 | X | yerel ve deterministik seçim hedefiyle uyumsuz | Efekt; UX02/12 |
| I041 | Bölge | aralık validasyonu | 5/4/2/2 | 21 | P0 | kapsam hatası ve fiziksel geometri; güvenlik/tutarlılık kapısı | Bölgeler; UX04/19 |
| I042 | Bölge | bölge adı | 5/4/2/2 | 21 | P0 | kapsam hatası ve fiziksel geometri; temel akış için | Bölgeler; UX04/19 |
| I043 | Bölge | seçili bölge metni | 5/4/2/2 | 21 | P0 | kapsam hatası ve fiziksel geometri; temel akış için | Bölgeler; UX04/19 |
| I044 | Bölge | renkli aralık barı | 4/3/2/2 | 16 | P1 | kapsam hatası ve fiziksel geometri; ölçüm ve kullanıcı faydasıyla | Bölgeler; UX04/19 |
| I045 | Bölge | gruplama | 4/3/2/2 | 16 | P1 | kapsam hatası ve fiziksel geometri; ölçüm ve kullanıcı faydasıyla | Bölgeler; UX04/19 |
| I046 | Bölge | reverse/mirror | 4/3/2/2 | 16 | P1 | kapsam hatası ve fiziksel geometri; ölçüm ve kullanıcı faydasıyla | Bölgeler; UX04/19 |
| I047 | Bölge | çakışma uyarısı | 4/3/2/2 | 16 | P1 | kapsam hatası ve fiziksel geometri; ölçüm ve kullanıcı faydasıyla | Bölgeler; UX04/19 |
| I048 | Bölge | katman sırası | 3/2/2/4 | 7 | P2 | kapsam hatası ve fiziksel geometri; POC sonrası | Bölgeler; UX04/19 |
| I049 | Bölge | blend inspector | 3/2/2/4 | 7 | P2 | kapsam hatası ve fiziksel geometri; POC sonrası | Bölgeler; UX04/19 |
| I050 | Bölge | otomatik rastgele bölümleme | 1/2/1/2 | 4 | X | öngörülemez fiziksel kapsam | Bölgeler; UX04/19 |
| I051 | Sahne | adıyla kaydet | 5/4/2/2 | 21 | P0 | kalıcı görünüm ve kaydetme güveni; temel akış için | Sahneler; UX03/17 |
| I052 | Sahne | save ACK | 5/4/2/2 | 21 | P0 | kalıcı görünüm ve kaydetme güveni; güvenlik/tutarlılık kapısı | Sahneler; UX03/17 |
| I053 | Sahne | scope seçimi | 5/4/2/2 | 21 | P0 | kalıcı görünüm ve kaydetme güveni; güvenlik/tutarlılık kapısı | Sahneler; UX03/17 |
| I054 | Sahne | uygulanmayan bölge politikası | 5/4/2/2 | 21 | P0 | kalıcı görünüm ve kaydetme güveni; temel akış için | Sahneler; UX03/17 |
| I055 | Sahne | duplicate | 4/3/2/2 | 16 | P1 | kalıcı görünüm ve kaydetme güveni; ölçüm ve kullanıcı faydasıyla | Sahneler; UX03/17 |
| I056 | Sahne | scene diff | 4/3/2/2 | 16 | P1 | kalıcı görünüm ve kaydetme güveni; ölçüm ve kullanıcı faydasıyla | Sahneler; UX03/17 |
| I057 | Sahne | etiket | 4/3/2/2 | 16 | P1 | kalıcı görünüm ve kaydetme güveni; ölçüm ve kullanıcı faydasıyla | Sahneler; UX03/17 |
| I058 | Sahne | geri al silme | 4/3/2/2 | 16 | P1 | kalıcı görünüm ve kaydetme güveni; ölçüm ve kullanıcı faydasıyla | Sahneler; UX03/17 |
| I059 | Sahne | sahne versiyon geçmişi | 3/2/2/4 | 7 | P2 | kalıcı görünüm ve kaydetme güveni; POC sonrası | Sahneler; UX03/17 |
| I060 | Sahne | sınırsız cloud gallery | 1/2/1/2 | 4 | X | yerellik ve depolama sınırı ihlali | Sahneler; UX03/17 |
| I061 | Zaman | basit playlist | 4/3/2/2 | 16 | P1 | zamanlı sahne düzenleme; ölçüm ve kullanıcı faydasıyla | Stüdyo; UX07 |
| I062 | Zaman | duration birimi | 4/3/2/2 | 16 | P1 | zamanlı sahne düzenleme; ölçüm ve kullanıcı faydasıyla | Stüdyo; UX07 |
| I063 | Zaman | transition | 4/3/2/2 | 16 | P1 | zamanlı sahne düzenleme; ölçüm ve kullanıcı faydasıyla | Stüdyo; UX07 |
| I064 | Zaman | cue list | 3/2/2/4 | 7 | P2 | zamanlı sahne düzenleme; POC sonrası | Stüdyo; UX07 |
| I065 | Zaman | timeline | 3/2/2/3 | 9 | P2 | zamanlı sahne düzenleme; POC sonrası | Stüdyo; UX07 |
| I066 | Zaman | keyframe | 3/2/2/4 | 7 | P2 | zamanlı sahne düzenleme; POC sonrası | Stüdyo; UX07 |
| I067 | Zaman | loop region | 3/2/2/4 | 7 | P2 | zamanlı sahne düzenleme; POC sonrası | Stüdyo; UX07 |
| I068 | Zaman | snapping | 5/2/2/4 | 13 | P2 | zamanlı sahne düzenleme; güvenlik/tutarlılık kapısı | Stüdyo; UX07 |
| I069 | Zaman | easing editor | 3/2/2/4 | 7 | P2 | zamanlı sahne düzenleme; POC sonrası | Stüdyo; UX07 |
| I070 | Zaman | cihaza frame-by-frame timeline polling | 1/2/1/3 | 2 | X | ağ/CPU yükü ve jitter | Stüdyo; UX07 |
| I071 | Önizleme | simülasyon etiketi | 5/4/2/2 | 21 | P0 | fiziksel çıktıyı ve tahmini ayırma; temel akış için | Preview; UX15 |
| I072 | Önizleme | preview stop | 5/4/2/2 | 21 | P0 | fiziksel çıktıyı ve tahmini ayırma; güvenlik/tutarlılık kapısı | Preview; UX15 |
| I073 | Önizleme | visibility pause | 5/4/2/2 | 21 | P0 | fiziksel çıktıyı ve tahmini ayırma; temel akış için | Preview; UX15 |
| I074 | Önizleme | gerçek frame | 4/3/2/2 | 16 | P1 | fiziksel çıktıyı ve tahmini ayırma; ölçüm ve kullanıcı faydasıyla | Preview; UX15 |
| I075 | Önizleme | 1D mapping | 5/3/2/3 | 17 | P1 | fiziksel çıktıyı ve tahmini ayırma; güvenlik/tutarlılık kapısı | Preview; UX15 |
| I076 | Önizleme | downsample | 4/3/2/2 | 16 | P1 | fiziksel çıktıyı ve tahmini ayırma; ölçüm ve kullanıcı faydasıyla | Preview; UX15 |
| I077 | Önizleme | frame age | 4/3/2/2 | 16 | P1 | fiziksel çıktıyı ve tahmini ayırma; ölçüm ve kullanıcı faydasıyla | Preview; UX15 |
| I078 | Önizleme | WebGL | 3/2/2/3 | 9 | P2 | fiziksel çıktıyı ve tahmini ayırma; POC sonrası | Preview; UX15 |
| I079 | Önizleme | 2D mapper | 3/2/2/4 | 7 | P2 | fiziksel çıktıyı ve tahmini ayırma; POC sonrası | Preview; UX15 |
| I080 | Önizleme | zorunlu kamera | 1/2/1/2 | 4 | X | izin, cihaz uyumluluğu ve gizlilik | Preview; UX15 |
| I081 | Kurulum | dil | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; temel akış için | Wizard; UX01/05 |
| I082 | Kurulum | cihaz kimliği | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; temel akış için | Wizard; UX01/05 |
| I083 | Kurulum | setup secret | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; güvenlik/tutarlılık kapısı | Wizard; UX01/05 |
| I084 | Kurulum | ağ tarama | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; temel akış için | Wizard; UX01/05 |
| I085 | Kurulum | gizli SSID | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; güvenlik/tutarlılık kapısı | Wizard; UX01/05 |
| I086 | Kurulum | ağ rollback | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; güvenlik/tutarlılık kapısı | Wizard; UX01/05 |
| I087 | Kurulum | IP fallback | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; güvenlik/tutarlılık kapısı | Wizard; UX01/05 |
| I088 | Kurulum | kurulum progress | 5/4/2/2 | 21 | P0 | ilk bağlantı ve geri dönüş; temel akış için | Wizard; UX01/05 |
| I089 | Kurulum | QR erişim | 4/3/2/2 | 16 | P1 | ilk bağlantı ve geri dönüş; ölçüm ve kullanıcı faydasıyla | Wizard; UX01/05 |
| I090 | Kurulum | hesap zorunluluğu | 1/2/1/2 | 4 | X | yerel ilk kurulum hedefini bozar | Wizard; UX01/05 |
| I091 | Donanım | board profil | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; temel akış için | Hardware; UX19 |
| I092 | Donanım | pin validation | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; güvenlik/tutarlılık kapısı | Hardware; UX19 |
| I093 | Donanım | LED count | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; temel akış için | Hardware; UX19 |
| I094 | Donanım | color order | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; temel akış için | Hardware; UX19 |
| I095 | Donanım | PSU bütçesi | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; temel akış için | Hardware; UX19 |
| I096 | Donanım | düşük ışık testi | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; temel akış için | Hardware; UX19 |
| I097 | Donanım | Stop | 5/4/2/2 | 21 | P0 | pin, akım ve çıktı güvenliği; güvenlik/tutarlılık kapısı | Hardware; UX19 |
| I098 | Donanım | ilk/son piksel | 4/3/2/2 | 16 | P1 | pin, akım ve çıktı güvenliği; ölçüm ve kullanıcı faydasıyla | Hardware; UX19 |
| I099 | Donanım | wiring yardım | 4/3/2/2 | 16 | P1 | pin, akım ve çıktı güvenliği; ölçüm ve kullanıcı faydasıyla | Hardware; UX19 |
| I100 | Donanım | otomatik tehlikeli pin tahmini | 1/2/1/2 | 4 | X | donanım güvenliği veto | Hardware; UX19 |
| I101 | Güvenlik | rol ayrımı | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; temel akış için | Auth; UX19 |
| I102 | Güvenlik | session expiry | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; temel akış için | Auth; UX19 |
| I103 | Güvenlik | origin kontrol | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; temel akış için | Auth; UX19 |
| I104 | Güvenlik | CSRF savunma | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; güvenlik/tutarlılık kapısı | Auth; UX19 |
| I105 | Güvenlik | rate limit | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; temel akış için | Auth; UX19 |
| I106 | Güvenlik | gizli veri maskeleme | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; güvenlik/tutarlılık kapısı | Auth; UX19 |
| I107 | Güvenlik | fiziksel recovery | 5/4/2/2 | 21 | P0 | yetkisiz veya hatalı işlem önleme; güvenlik/tutarlılık kapısı | Auth; UX19 |
| I108 | Güvenlik | session listesi | 4/3/2/2 | 16 | P1 | yetkisiz veya hatalı işlem önleme; ölçüm ve kullanıcı faydasıyla | Auth; UX19 |
| I109 | Güvenlik | yerel güvenilen HTTPS | 5/3/2/3 | 17 | P1 | yetkisiz veya hatalı işlem önleme; güvenlik/tutarlılık kapısı | Auth; UX19 |
| I110 | Güvenlik | global admin unlock | 1/2/1/2 | 4 | X | istemci izolasyonunu ihlal eder | Auth; UX19 |
| I111 | Bağlantı | offline indicator | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; temel akış için | State; UX06/16 |
| I112 | Bağlantı | last seen | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; temel akış için | State; UX06/16 |
| I113 | Bağlantı | revision | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; güvenlik/tutarlılık kapısı | State; UX06/16 |
| I114 | Bağlantı | ACK | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; güvenlik/tutarlılık kapısı | State; UX06/16 |
| I115 | Bağlantı | reconnect | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; temel akış için | State; UX06/16 |
| I116 | Bağlantı | epoch | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; güvenlik/tutarlılık kapısı | State; UX06/16 |
| I117 | Bağlantı | conflict dialog | 5/4/2/2 | 21 | P0 | otoriter durum ve kopma yönetimi; temel akış için | State; UX06/16 |
| I118 | Bağlantı | stream owner | 4/3/2/2 | 16 | P1 | otoriter durum ve kopma yönetimi; ölçüm ve kullanıcı faydasıyla | State; UX06/16 |
| I119 | Bağlantı | client listesi | 4/3/2/2 | 16 | P1 | otoriter durum ve kopma yönetimi; ölçüm ve kullanıcı faydasıyla | State; UX06/16 |
| I120 | Bağlantı | offline güç komutu otomatik replay | 1/2/1/2 | 4 | X | beklenmedik fiziksel durum | State; UX06/16 |
| I121 | Erişilebilirlik | label | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I122 | Erişilebilirlik | focus | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I123 | Erişilebilirlik | kontrast | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; güvenlik/tutarlılık kapısı | Tüm ekranlar; UX09 |
| I124 | Erişilebilirlik | 44 px hedef | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I125 | Erişilebilirlik | klavye | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; güvenlik/tutarlılık kapısı | Tüm ekranlar; UX09 |
| I126 | Erişilebilirlik | reflow | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I127 | Erişilebilirlik | reduced motion | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I128 | Erişilebilirlik | renk dışı status | 5/4/2/2 | 21 | P0 | alternatif erişim ve WCAG; temel akış için | Tüm ekranlar; UX09 |
| I129 | Erişilebilirlik | screen reader preview özeti | 4/3/2/2 | 16 | P1 | alternatif erişim ve WCAG; ölçüm ve kullanıcı faydasıyla | Tüm ekranlar; UX09 |
| I130 | Erişilebilirlik | yalnız drag-drop | 1/2/1/3 | 2 | X | tek pointer ve klavye alternatifi yok | Tüm ekranlar; UX09 |
| I131 | Yerelleştirme | TR | 5/4/2/2 | 21 | P0 | dil ve format bariyeri azaltma; temel akış için | Locale; UX09 |
| I132 | Yerelleştirme | EN | 5/4/2/2 | 21 | P0 | dil ve format bariyeri azaltma; temel akış için | Locale; UX09 |
| I133 | Yerelleştirme | string ID | 5/4/2/2 | 21 | P0 | dil ve format bariyeri azaltma; temel akış için | Locale; UX09 |
| I134 | Yerelleştirme | Intl format | 5/4/2/2 | 21 | P0 | dil ve format bariyeri azaltma; temel akış için | Locale; UX09 |
| I135 | Yerelleştirme | uzun string reflow | 5/4/2/2 | 21 | P0 | dil ve format bariyeri azaltma; temel akış için | Locale; UX09 |
| I136 | Yerelleştirme | RTL altyapısı | 4/3/2/2 | 16 | P1 | dil ve format bariyeri azaltma; ölçüm ve kullanıcı faydasıyla | Locale; UX09 |
| I137 | Yerelleştirme | dil export workflow | 4/3/2/2 | 16 | P1 | dil ve format bariyeri azaltma; ölçüm ve kullanıcı faydasıyla | Locale; UX09 |
| I138 | Yerelleştirme | glossary | 4/3/2/2 | 16 | P1 | dil ve format bariyeri azaltma; ölçüm ve kullanıcı faydasıyla | Locale; UX09 |
| I139 | Yerelleştirme | community translations | 3/2/2/3 | 9 | P2 | dil ve format bariyeri azaltma; POC sonrası | Locale; UX09 |
| I140 | Yerelleştirme | runtime cloud çeviri | 1/2/1/2 | 4 | X | offline ve gizlilik riski | Locale; UX09 |
| I141 | Depolama | checked save | 5/4/2/2 | 21 | P0 | veri bütünlüğü ve kurtarma; temel akış için | Storage; UX17/18 |
| I142 | Depolama | version schema | 5/4/2/2 | 21 | P0 | veri bütünlüğü ve kurtarma; temel akış için | Storage; UX17/18 |
| I143 | Depolama | rollback | 5/4/2/2 | 21 | P0 | veri bütünlüğü ve kurtarma; güvenlik/tutarlılık kapısı | Storage; UX17/18 |
| I144 | Depolama | quota uyarısı | 5/4/2/2 | 21 | P0 | veri bütünlüğü ve kurtarma; temel akış için | Storage; UX17/18 |
| I145 | Depolama | explicit save | 5/4/2/2 | 21 | P0 | veri bütünlüğü ve kurtarma; temel akış için | Storage; UX17/18 |
| I146 | Depolama | backup | 5/3/2/2 | 19 | P1 | veri bütünlüğü ve kurtarma; güvenlik/tutarlılık kapısı | Storage; UX17/18 |
| I147 | Depolama | restore diff | 4/3/2/3 | 14 | P1 | veri bütünlüğü ve kurtarma; ölçüm ve kullanıcı faydasıyla | Storage; UX17/18 |
| I148 | Depolama | draft export | 4/3/2/2 | 16 | P1 | veri bütünlüğü ve kurtarma; ölçüm ve kullanıcı faydasıyla | Storage; UX17/18 |
| I149 | Depolama | scene import compatibility | 3/2/2/3 | 9 | P2 | veri bütünlüğü ve kurtarma; POC sonrası | Storage; UX17/18 |
| I150 | Depolama | slider her adım flash write | 1/2/1/2 | 4 | X | flash aşınması ve gecikme | Storage; UX17/18 |
| I151 | Performans | gzip build | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I152 | Performans | hashed asset | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I153 | Performans | bounded queue | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I154 | Performans | system font | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I155 | Performans | coalesced slider | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I156 | Performans | lazy advanced | 5/4/2/2 | 21 | P0 | cihaz bütçesi ve tepki süresi; temel akış için | Build/Runtime; UX11–15 |
| I157 | Performans | dynamic import | 4/3/2/3 | 14 | P1 | cihaz bütçesi ve tepki süresi; ölçüm ve kullanıcı faydasıyla | Build/Runtime; UX11–15 |
| I158 | Performans | worker | 4/3/2/3 | 14 | P1 | cihaz bütçesi ve tepki süresi; ölçüm ve kullanıcı faydasıyla | Build/Runtime; UX11–15 |
| I159 | Performans | Brotli ölçümü | 3/2/2/4 | 7 | P2 | cihaz bütçesi ve tepki süresi; POC sonrası | Build/Runtime; UX11–15 |
| I160 | Performans | runtime gzip | 1/2/1/2 | 4 | X | render CPU ve heap rekabeti | Build/Runtime; UX11–15 |
| I161 | Tanılama | anlamlı hata kodu | 5/4/2/2 | 21 | P0 | hata nedenini öğrenme ve onarma; temel akış için | Diagnostics; UX05/20 |
| I162 | Tanılama | recovery page | 5/4/2/2 | 21 | P0 | hata nedenini öğrenme ve onarma; güvenlik/tutarlılık kapısı | Diagnostics; UX05/20 |
| I163 | Tanılama | firmware sürümü | 5/4/2/2 | 21 | P0 | hata nedenini öğrenme ve onarma; temel akış için | Diagnostics; UX05/20 |
| I164 | Tanılama | API compatibility | 5/4/2/3 | 19 | P0 | hata nedenini öğrenme ve onarma; temel akış için | Diagnostics; UX05/20 |
| I165 | Tanılama | heap watermark | 4/3/2/2 | 16 | P1 | hata nedenini öğrenme ve onarma; ölçüm ve kullanıcı faydasıyla | Diagnostics; UX05/20 |
| I166 | Tanılama | FPS/dropped frame | 4/3/2/2 | 16 | P1 | hata nedenini öğrenme ve onarma; ölçüm ve kullanıcı faydasıyla | Diagnostics; UX05/20 |
| I167 | Tanılama | redacted export | 4/3/2/2 | 16 | P1 | hata nedenini öğrenme ve onarma; ölçüm ve kullanıcı faydasıyla | Diagnostics; UX05/20 |
| I168 | Tanılama | Wi-Fi RSSI | 4/3/2/2 | 16 | P1 | hata nedenini öğrenme ve onarma; ölçüm ve kullanıcı faydasıyla | Diagnostics; UX05/20 |
| I169 | Tanılama | storage capacity | 4/3/2/2 | 16 | P1 | hata nedenini öğrenme ve onarma; ölçüm ve kullanıcı faydasıyla | Diagnostics; UX05/20 |
| I170 | Tanılama | zorunlu telemetry | 1/2/1/2 | 4 | X | gizlilik/yerellik veto | Diagnostics; UX05/20 |
| I171 | Çoklu cihaz | manual IP | 4/3/2/2 | 16 | P1 | cihazlar arası koordinasyon; ölçüm ve kullanıcı faydasıyla | Devices; UX06/16 |
| I172 | Çoklu cihaz | stable device id | 4/3/2/2 | 16 | P1 | cihazlar arası koordinasyon; ölçüm ve kullanıcı faydasıyla | Devices; UX06/16 |
| I173 | Çoklu cihaz | mDNS host | 4/3/2/2 | 16 | P1 | cihazlar arası koordinasyon; ölçüm ve kullanıcı faydasıyla | Devices; UX06/16 |
| I174 | Çoklu cihaz | gateway discovery | 3/2/2/3 | 9 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I175 | Çoklu cihaz | grup sahne | 3/2/2/4 | 7 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I176 | Çoklu cihaz | per-device result | 3/2/2/4 | 7 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I177 | Çoklu cihaz | clock sync status | 3/2/2/3 | 9 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I178 | Çoklu cihaz | layout canvas | 3/2/2/3 | 9 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I179 | Çoklu cihaz | role per device | 3/2/2/4 | 7 | P2 | cihazlar arası koordinasyon; POC sonrası | Devices; UX06/16 |
| I180 | Çoklu cihaz | browser UDP scan varsayımı | 1/2/1/2 | 4 | X | standart web API ile genel UDP tarama yok | Devices; UX06/16 |
| I181 | Otomasyon | boot scene | 4/3/2/2 | 16 | P1 | tekrarlı görevlerin güvenli yürütümü; ölçüm ve kullanıcı faydasıyla | Automation; UX06/07 |
| I182 | Otomasyon | timer | 4/3/2/2 | 16 | P1 | tekrarlı görevlerin güvenli yürütümü; ölçüm ve kullanıcı faydasıyla | Automation; UX06/07 |
| I183 | Otomasyon | schedule editor | 4/3/2/2 | 16 | P1 | tekrarlı görevlerin güvenli yürütümü; ölçüm ve kullanıcı faydasıyla | Automation; UX06/07 |
| I184 | Otomasyon | timezone | 4/3/2/2 | 16 | P1 | tekrarlı görevlerin güvenli yürütümü; ölçüm ve kullanıcı faydasıyla | Automation; UX06/07 |
| I185 | Otomasyon | automation owner | 4/3/2/2 | 16 | P1 | tekrarlı görevlerin güvenli yürütümü; ölçüm ve kullanıcı faydasıyla | Automation; UX06/07 |
| I186 | Otomasyon | HA integration | 3/2/2/4 | 7 | P2 | tekrarlı görevlerin güvenli yürütümü; POC sonrası | Automation; UX06/07 |
| I187 | Otomasyon | MQTT UI | 3/2/2/4 | 7 | P2 | tekrarlı görevlerin güvenli yürütümü; POC sonrası | Automation; UX06/07 |
| I188 | Otomasyon | dry run | 3/2/2/4 | 7 | P2 | tekrarlı görevlerin güvenli yürütümü; POC sonrası | Automation; UX06/07 |
| I189 | Otomasyon | conflict policy | 3/2/2/4 | 7 | P2 | tekrarlı görevlerin güvenli yürütümü; POC sonrası | Automation; UX06/07 |
| I190 | Otomasyon | bulut otomasyonu zorunlu | 1/2/1/2 | 4 | X | yerel otomasyon hedefini bozar | Automation; UX06/07 |
| I191 | Stüdyo ve kapsam | edit/operate ayrımı | 3/2/2/4 | 7 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I192 | Stüdyo ve kapsam | layer lock | 3/2/2/4 | 7 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I193 | Stüdyo ve kapsam | undo history | 3/2/2/3 | 9 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I194 | Stüdyo ve kapsam | A/B comparison | 3/2/2/4 | 7 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I195 | Stüdyo ve kapsam | asset import validator | 3/2/2/3 | 9 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I196 | Stüdyo ve kapsam | capability cost badge | 3/2/2/4 | 7 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I197 | Stüdyo ve kapsam | deterministic seed | 3/2/2/4 | 7 | P2 | profesyonel düzenleme ve kapsam kontrolü; POC sonrası | Studio; UX07/19 |
| I198 | Stüdyo ve kapsam | arbitrary uploaded JS | 1/2/1/2 | 4 | X | sınırsız kaynak ve güvenlik riski | Studio; UX07/19 |
| I199 | Stüdyo ve kapsam | 3D dashboard dekorasyonu | 1/2/1/2 | 4 | X | göreve katkısı belirsiz, GPU maliyeti | Studio; UX07/19 |
| I200 | Stüdyo ve kapsam | marketplace ilk sürüm | 1/2/1/2 | 4 | X | güvenlik, moderasyon ve kapsam yükü | Studio; UX07/19 |

## H. Frontend gerçek derleme denemesi ve teknik kaynak kontrolü

Yerel çalışma ortamı Node v22.16.0, npm 10.9.2, /usr/bin/chromium mevcut. npm cache listesi boştu. `npm view preact version --fetch-retries=0 --fetch-timeout=5000`, Lit ve Svelte için eşdeğer komutlar çalıştırıldı; üçü de registry.npmjs.org DNS EAI_AGAIN hatası verdi. Bu nedenle gerçek framework bağımlılıkları temin edilemedi; paket boyutu/parse/heap karşılaştırması yapılmadı. Preact+TS yalnız hipotez. Nihai uygulama yazılmadı. Sonraki ortamda kilitli paketler/registry erişimiyle aşağıdaki deney tekrarlanır: aynı işlev, aynı 60 efekt/12 zone/20 sahne fixture, aynı compiler target, production minification, gzip ve brotli, Chrome trace/PerformanceObserver, 30 cold/warm tekrar; artifact SHA, npm lock, browser/OS, median/p95, accessibility tree, test result. Sadece framework core boyutu karşılaştırılmaz. Framework eşdeğer uygulama yoksa sayısal karşılaştırma N/A.

Kaynaklar 2. tur:
- [ESP-IDF v5.3 provisioning](https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32/api-reference/provisioning/provisioning.html) ve [stable provisioning](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/provisioning/provisioning.html): Security 2 SRP6a/AES-GCM; SDK pinlenince sürüm bazında API doğrulanır.
- [ESP-IDF protocomm](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/provisioning/protocomm.html): üretimde security0 kullanmama. Browser-only SRP implementation hazır ve güvenli varsayılmamalı. P0 provisioning kararının güvenlik gate'i, explicit trusted transport ve fiziksel yakınlık; plaintext admin HTTP güvenli varsayılamaz.
- [MDN Secure Contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [Service Worker](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API), [Local Network Access](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Local_network_access): HTTP özel IP, loopback değildir; secure origin, izinler, browser sürümü, mixed content ve worker koşulları birlikte test edilir.
- [WCAG 2.2](https://www.w3.org/TR/WCAG22/): erişilebilirlik testleri için normatif temel; statik kontrast hesapları yeterli değil.

## I. Karşıt inceleme ve revizyon kararları

Tek analistin self-review'ı bağımsız inceleme değildir. Aşağıdaki açık riskler test olmadan kapatılmaz:
1. Raporun önceki "stable/main okundu" genellemesi: ikinci turda stable dosya okumaları yapıldı; main hareketli ve issue'lar farklı sürümlerden. WLED tüm UI/AT denetimi tamamlandı denmez.
2. Rakip adım sayıları ölçüm değil ve görev başlangıcı değişebilir. Alt sınırlar ve N/A'lar korunur, Luma üstünlük iddiası yok.
3. 80/200 KiB bütçeleri ve 24 KiB ek heap cihaz kapasitesi değil. OTA slot/driver/TLS bütçesi verilmeden release olmaz.
4. Preact önceliği bağlayıcı değil; npm DNS engeli ile gerçek POC açık.
5. Browser cache offline kontrol değildir. Offline güç replay reddedilir. Güvenli origin yoksa SW/PWA garanti yok.
6. 44px, contrast, focus tokenları aday; AA uygunluk ilanı yok.
7. 128 RGB×3+16=400 B; 10Hz=4000 B/s (SI), 3.90625 KiB/s; tam RGB karşılaştırması 90,000 B/s. 22.5× iki farklı sampling hızı/çözünürlüğü örneği, eşdeğer görüntü kalitesi değildir.
8. "GPIO riskli pin" hükmü board bazlı, MCU datasheet tek başına değil; pin allocation rollback zorunlu.
9. Düşük parlaklık test donanımsal güvenliğin yerine geçmez; gerçek PSU, sigorta, wire gauge ve strip revision hardware araştırmasına bağlı.
10. Fiziksel Stop ile off-state, driver fault ve automation restart politikası firmware/hardware ortak karar; UI kapatma fiziksel elektriği kesmez.
11. "Tüm P0 fikirleri" tek başına feature değildir. Güvenlik ve erişilebilirlik yatay gereksinimlerdir.
12. Uygulama kabul hedefi UX01–20 ölçüm değildir; n=12/profil ile güven aralığı raporlanır, büyük örneklemde tekrar.
13. İki kişi kodlaması, topluluk/Reddit geniş örneklem ve bağımsız karşıt inceleme bu oturumda yapılmadı.
14. İlk Deep Research metni erişilebilir değil; önceki raporun bütün bulgularının korunduğu kanıtlanamaz.

## J. Kapanış kapıları ve kullanıcıdan gerekecek girdiler
Masa başı kapsam önemli ölçüde genişletildi; "hatasız ve eksiksiz" onayı yok. Önceki 200 aday tablosu korundu, yeni tekil değerlendirme satır sayısı 200, issue register 71, ekran kataloğu 32, edge-case 50, bileşen 20, kontrast 12. Öncelik sırası: (1) kalan upstream/rakip kaynakları ve community örneklemi; (2) registry erişimiyle eşdeğer POC ve browser test; (3) board/strip revizyonu + PSU + partition + firmware build ile HIL, (4) gerçek novice/advanced/pro katılımcılarla görev/AT testi; (5) bağımsız inceleme, güvenlik/firmware/hardware research ile cross-review. Bu maddelerden 2 ortam erişimi, 3 fiziksel donanım/firmware, 4 katılımcılar, 5 ayrı inceleyici gerektirir. Kullanıcıdan zorunlu olmayan tasarım tercihi istenmedi. Şu anda ürün koduna geçilmedi. Yalnız bu dosya değiştirilmeli.


---

# Üçüncü tur — Kalan kaynaklar ve kapanış denetimi

## K. Ek upstream ve rakip doğrulaması
Önceki kaynak haritasında eksik olan [settings_um.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_um.htm) (387 satır, blob 023fff3f058df557a54e6fb4c0fd7c878115d4bd) doğrulandı: dinamik usermod formu, pin owner kontrolü, capability, dropdown ve typed field oluşturma. Luma: plugin settings schema; arbitrary HTML/JS değil, bounded typed metadata. [update.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/update.htm) (173 satır, blob 3465d6b74cae05ce5ce8691d79440d1b6535222d): autoUpdate, local upload, download/upload status ve aria-label'lı yardım; Luma bunları koruyup imza/board/rollback kontrolü, WAN bağımsız yerel yükleme ve durum teyidi eklemeli. [dmxmap.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/dmxmap.htm) (24 satır, blob 2b821c1e7756ca3133ed8b42fe17408719d193d4) ayrı DMX mapping sayfası; P0 dışı. settings_pins.htm tahmini 404; Pin Info dinamik route olabilir, tam implementasyon doğrulanmadı. WLED bütün dinamik DOM/AT ve native app denetimi açık.

Kalan dört rakibin resmi destek/dokümanları üçüncü turda kontrol edildi (hepsi fiziksel test değil):
- [Govee US app](https://us.govee.com/pages/govee-home-app), [UK app](https://uk.govee.com/pages/govee-home-app): DIY'da renk, hız, parlaklık, kaydetme destekleniyor; gerçek navigasyon sayısı N/A. [Govee community chase örneği](https://community.govee.com/posts/setting-lights-in-a-chase-pattern/284366) arama özeti DIY → + → efekt → kaydet/ad sinyali veriyor; sayfa açıldığında tam metin erişilemedi, sayısal kıyas yapılmaz.
- [Nanoleaf Scenes](https://support.nanoleaf.me/hc/en-us/articles/36067889374356-In-the-App-Feature-Create-Edit-Delete-or-Upload-Scenes?sort_by=votes), güncelleme 2026-02-23: cihaz → Scene → + → Paint/Dynamic/AI/Playlist türü → renk; en az 5 eylem, kaydetme dokümanda açık değil. Edit: üç nokta → kalem (giriş 2), Delete: üç nokta → çöp kutusu (giriş 2). 2026-10-17 tarihli yorumda sahne kaydetme ve UI tutarsızlığı bildiriliyor; tek kullanıcı bildirimi, reproduksiyon değil. Luma: kaydetme durumu ve offline farkı, edit ve apply ayrımı.
- [OpenRGB settings](https://gitlab.com/OpenRGBDevelopers/OpenRGB-Wiki/-/blob/stable/User-Documentation/OpenRGB-Settings.md): zone ölçüsü, custom matrix map, segment, adlandırma, profil ve ayarların yerel saklanması dokümante. Adım sayısı N/A; donanım map'i ile görünüm profili ayrımı örnek alınır.
- [QLC+ v5 Virtual Console](https://docs.qlcplus.org/v5/virtual-console), [Cue List](https://docs.qlcplus.org/v5/virtual-console/cue-list), [Web Interface](https://docs.qlcplus.org/v5/advanced/web-interface), [Web API](https://docs.qlcplus.org/v5/advanced/web-interface/web-api): tasarlama/çalıştırma bağlamı, cue next, klavye ve WS durum eşitlemesi, rol sınırı. Luma stüdyo için edit/operate, GO/stop, keyboard alternative; QLC+ PC sınıfı özellikler ve kaynak gereksinimleri ESP32'ye doğrudan taşınmaz.
- [Twinkly mapping](https://help.twinkly.com/hc/en-gb/articles/18277831859741-how-do-i-map-my-twinkly-device), 2026-11-24, Gen I/II ve app 3.19: 2D Easy Mapping için internet gerekmiyor; Fast Cone yerel olabilir, bazı 3D yöntemleri internet istiyor. Bu ayrım bütün Twinkly işlemlerinin bulut zorunlu olduğu iddiasını engeller. Luma manuel map ve duraklatılabilir ilerleme tasarımı alabilir; kamera/AI zorunlu değil.
Böylece sekiz ürün için temel özellik dokümanı erişilebilir; Govee/OpenRGB tam görev adımları ve tüm ürünlerin gerçek UI iş akışları hâlâ N/A.

## L. Ek issue taraması ve topluluk sinyalleri
A bölümünün 71 benzersiz kayıt kümesi dışında altı ek sorgu: "mobile", "websocket", "ui" "effect", "backup", "onboarding", "browser"; her biri top10, aynı tarih filtresi. 52 sonuç, önceki kayıt ve kendi iç tekrarları çıkarılınca 29 yeni kayıt. A ve L birlikte en az 100 benzersiz kayıt (ilk rapordaki başka ID'ler ayrıca sayılmadı); iki turda search ranking zamanla değişebilir. Sınıflandırma başlık/gövde sinyallerinden, tek analistin regression önerisi; kapsamlı istatistik değil.
| Issue | Tarih | Durum | Başlık | Luma yönlendirme |
|---|---|---|---|---|
| [#6009](https://github.com/wled/WLED/issues/6009) | 2026-11-30 | open | Support for SM18124P Chips (Asahome Glow) | Scope dışı chipset |
| [#5799](https://github.com/wled/WLED/issues/5799) | 2026-08-14 | open | Has PDM microphone been attempted with an esp32-c3? | Scope dışı microphone |
| [#4068](https://github.com/wled/WLED/issues/4068) | 2024-07-22 | open | TM512AC or DMX512 Led control | Scope dışı DMX |
| [#5711](https://github.com/wled/WLED/issues/5711) | 2026-06-30 | open | Improved Nodes/Instances page | Device list identity + link |
| [#4448](https://github.com/wled/WLED/issues/4448) | 2025-01-02 | open | IPv6 Support is not planned (yet) | IP address family capability |
| [#4063](https://github.com/wled/WLED/issues/4063) | 2024-07-19 | open | Implement ESP-NOW broadcast on selected channel | ESP-NOW capability |
| [#4118](https://github.com/wled/WLED/issues/4118) | 2024-08-27 | open | Remote WebSocket Connection | Remote gateway opt-in, auth |
| [#5141](https://github.com/wled/WLED/issues/5141) | 2025-12-01 | open | Send Websocket message when device name changes | Tüm visible state revision |
| [#4008](https://github.com/wled/WLED/issues/4008) | 2024-05-29 | open | add param for read current color temperature (Kelvin) JSON API / WebSocket | RGB için Kelvin tahmini etiketi |
| [#6065](https://github.com/wled/WLED/issues/6065) | 2026-12-11 | open | distorted downsampled 2D Peek preview, and incorrect frame size calculation | Frame shape, stride, count golden tests |
| [#5510](https://github.com/wled/WLED/issues/5510) | 2026-04-17 | open | Some effect options not being synchronized/syncing does not always work | Effect metadata state parity |
| [#5674](https://github.com/wled/WLED/issues/5674) | 2026-06-08 | open | Errors in Home assistant integration on ESP8266 (possibly caused by /json response buffer overflow) | Bounded JSON + integration validation |
| [#5727](https://github.com/wled/WLED/issues/5727) | 2026-07-09 | open | Permission to publish a TypeScript port of the effects (FX.cpp) for browser previews, under EUPL-1.2 | Clean-room preview, upstream license review |
| [#5797](https://github.com/wled/WLED/issues/5797) | 2026-08-11 | open | BSSID entered with ':' or '-' separators is silently parsed wrong (pinning never matches) | BSSID format validation |
| [#4978](https://github.com/wled/WLED/issues/4978) | 2025-10-03 | open | Consolidate Redundant Effects (and Enhance Other Effects) with "Color Count" | Effect catalog dedup, migration |
| [#4197](https://github.com/wled/WLED/issues/4197) | 2024-10-17 | open | Incorrect localTime when enabling countdown | Clock/time correctness |
| [#4941](https://github.com/wled/WLED/issues/4941) | 2025-09-18 | open | Add internal user backup | Versioned internal backup |
| [#5581](https://github.com/wled/WLED/issues/5581) | 2026-05-08 | open | [dev] fix broken "the favicon changes" testcase | Asset cache/favicon regression |
| [#4582](https://github.com/wled/WLED/issues/4582) | 2025-03-02 | open | Show custom palettes in json/pal | Custom palettes stable ID |
| [#5006](https://github.com/wled/WLED/issues/5006) | 2025-10-16 | open | Notify users on config restore about possible default passwords | Restore sonrası credential policy |
| [#5518](https://github.com/wled/WLED/issues/5518) | 2026-04-19 | open | (AI analysis) Audit & reduce JSON_BUFFER_SIZE: global buffer usage analysis with chunk-processing candidates | Bounded JSON; AI iddiası reproduksiyon bekler |
| [#3762](https://github.com/wled/WLED/issues/3762) | 2024-02-16 | open | Presets fail to save/fail to load messages | Save error persistent |
| [#5463](https://github.com/wled/WLED/issues/5463) | 2026-03-30 | open | Release bin strategy | Release/build compatibility |
| [#4833](https://github.com/wled/WLED/issues/4833) | 2025-08-12 | closed | [Feature request] Native Matter-over-Wi-Fi support in WLED (post Matter 1.4.2) | Matter P2 ve capability |
| [#4952](https://github.com/wled/WLED/issues/4952) | 2025-09-22 | closed | Captive portal not completed properly | Captive portal manual fallback |
| [#4085](https://github.com/wled/WLED/issues/4085) | 2024-08-03 | open | Playlist Stops Changing When Timer Set and Browser Closed | Automation bağımsız browser |
| [#5029](https://github.com/wled/WLED/issues/5029) | 2025-11-01 | open | possible CSS mistake - #pql and  #rgbwrap div not hidden by default | Initial CSS state regression |
| [#5740](https://github.com/wled/WLED/issues/5740) | 2026-07-17 | open | Can't add negative value in Longitude | Signed coordinate bounds |
| [#4277](https://github.com/wled/WLED/issues/4277) | 2024-11-13 | open | Disabling brightness limiter requires additional changes before saving | Power cap UI and backend invariant |

Topluluk için iki arama: site:reddit.com/r/WLED preset segments save UI confusing wifi connection WLED app; site:reddit.com/r/WLED web ui slow mobile WLED interface issue. Arama sonuçlarından 12 ayrı başlık, eski sürümler dahil; snippet-temelli, tamamı yorumlarıyla okunmadı. Farklı kullanıcıların frekansını ya da kök nedenini kanıtlamaz.
| Kaynak | Gözlenen sorun/sinyal | Test/karar |
|---|---|---|
| [1q6w8lr](https://www.reddit.com/r/WLED/comments/1q6w8lr/newbie_question_saving_settings/) | tüm durumu kaydetme anlaşılmıyor | scene scope, UX03 |
| [1ifpkod](https://www.reddit.com/r/WLED/comments/1ifpkod) | preset sıralama sonrası donma/offline | no data loss, UX16/17 |
| [wzbmdz](https://www.reddit.com/r/WLED/comments/wzbmdz) | reboot'ta segment kaybı | boot scene, UX17 |
| [1gsnmeb](https://www.reddit.com/r/WLED/comments/1gsnmeb) | preset segment kaydetmiyor | merge/replace, UX03 |
| [1giwgb1](https://www.reddit.com/r/WLED/comments/1giwgb1) | LED uzunluğu değişince eski preset yeniden düzenleme | geometry migration |
| [1hbfuuw](https://www.reddit.com/r/WLED/comments/1hbfuuw/cause_of_random_flash_between_some_presets_during/) | playlist arası beklenmedik flash | transition safety |
| [zlhpvp](https://www.reddit.com/r/WLED/comments/zlhpvp) | preset yükleme sorunu, kopma şüphesi | checked save/rollback |
| [15k9gb0](https://www.reddit.com/r/WLED/comments/15k9gb0) | router yokken preset kullanımı sorusu/olumlu örnek | WAN bağımsız execution |
| [1o7g9dk](https://www.reddit.com/r/WLED/comments/1o7g9dk) | scroll sorunu | mobile layout/scroll regression |
| [1lg6vc2](https://www.reddit.com/r/WLED/comments/1lg6vc2/bug_web_interface_no_longer_work/) | eksik asset/blank UI bildirimi | recovery shell/transfer test |
| [z6h8i4](https://www.reddit.com/r/WLED/comments/z6h8i4) | tüm LED varsayılan kapsamı anlaşılmıyor | scope always visible |
| [tvru83](https://www.reddit.com/r/WLED/comments/tvru83) | segment reset ve boot preset gizli ayar | named startup scene |
Pozitif sinyal: AP/offline preset çalışma modeli değerli; yalnız negatif kayıt seçilmemeli. 100 topluluk kaydı ve iki kodlayıcılı analiz yapılmadı; bu 12 snippet aynı GitHub issue setiyle toplanıp tek oran olarak raporlanmaz.

## M. Kapanışta izlenebilirlik ve test ayrımı
S01–S32 ekran şartnamesi; E01–E50 hata matrisi; I001–I200 aday kaydı; UX01–UX20 ölçülebilir kabul hedefleri. 2. tur kontrast 12 token çifti aritmetik hesap, 11 normal metin AA oranı üstünde ve bir olumsuz örnek reddedildi. P0 ekranları için release öncesi her interaktif bileşenin default/hover/pressed/focus/pending/error/disabled/offline karşılığı tasarım dosyası ve AT testinde doğrulanır.
Önceki Kapanış/J'deki "kalan dört rakibin kaynaklarını kontrol et" ve üç upstream sayfa eksikleri K'da giderildi; Pin Info dinamik kaynak, native app, gerçek DOM ve rakip cihaz testleri açık. npm erişim hatası çözülemedi; framework seçimi açık. Kullanıcıdan şu anda tercih/karar talep edilmiyor. Ancak üretim ölçümü için registry erişimi veya bağımlılıkları önceden yüklenmiş çalışma ortamı; HIL için kesin ESP32 kart modeli/flash/PSRAM, WS2812B revizyonu, güç altyapısı ve çalışan firmware; gerçek UX testi için katılımcı/cihaz gerekir. Bağımsız analist incelemesi yapılmadı. Bu rapor araştırma ve tasarım şartnamesi seviyesindedir; tüm araştırmanın hatasız/eksiksiz veya release-ready olduğunu iddia etmez.


---

# Dördüncü tur — Araştırmalar arası uyum, kaynak kapsamı ve çalıştırılmış kontroller
Tarih: 2026-12-12. Bu bölüm önceki önerilerdeki uyuşmazlıklara açıklık getirir. Çelişki durumunda aşağıdaki daha güvenli ortak başlangıç gereksinimi esas alınır; diğer araştırma dosyaları değiştirilmez. Nihai ürün ADR'leri henüz onaylı değildir.

## N. Diğer Luma araştırmalarıyla çapraz inceleme
Güncel main dizini GitHub contents API ile listelendi. Önceki 01–07 ve INDEX yanında dört yeni araştırma bulundu; tamamı getirildi, ilgili bölümleri ve kabul tabloları yeniden okundu. 48–57 hardware araştırması bu liste anında mevcut değildi; 05 hardware ve 58–67 reliability referans alınmıştır. Aşağıdaki blob SHA'lar okunan içerikleri tanımlar, commit değildir.

| Belge | Blob SHA | İlgili bölümler | Uyum veya düzeltme |
|---|---|---|---|
| [08–17 firmware](08-17-firmware-architecture-performance.md) | f9ebbe41ea578f4ebb858146cf77865a7722a91e | 151–159, 168–176, 228–256 | Tek state owner, ayrı accepted/applied/TX anlamı, 85% OTA slot, 72h firmware release soak |
| [18–27 effects](18-27-effects-color-rendering.md) | d0ee3e1b363623b82eec4f758950238269f62829 | 53–83, 186–241, 279–298, 445–458, 530–542 | sRGB browser giriş/çıktı, linear render, profile LUT, typed metadata, bounded preview |
| [38–47 network](38-47-network-automation-integrations.md) | 2d1e818f8c44500ad5d5ecf017d476613d958282 | 45–72, 109–110, 141–158, 211–236 | epoch+revision, configRevision, stream lease, 4 WS/2 preview, auth ve reconnect |
| [58–67 security](58-67-security-reliability-quality.md) | d894ca08a733e9cf6cfd0d99661bbbc0d7a578c8 | 38–83, 95, 105–138, 142–165 | production trusted TLS, signed OTA, physical provisioning, stronger quality gates |

### N.1 Farkların çözümü ve öncelik
| ID | Önceki UI önerisi / diğer belge | Ortak gereksinim (öneri) | Test |
|---|---|---|---|
| C01 | UX12 ACK p95 200 ms; network N02/security G07 100 ms | UX12: normal tanımlı LAN'da browser input visual feedback p95 ≤100ms, roundtrip applied ACK p95 ≤100ms ve p99 ≤250ms; 300 RGB/60fps clean N02 ingress→applied p95≤30ms/p99≤75ms; fiziksel latch ayrı | correlation requestId, clock domain |
| C02 | min heap 32 KiB UI/firmware vs security G08 40 KiB | Üretim profilinde worst-case TLS+render+storage min internal ≥40 KiB, largest ≥24 KiB ve en büyük gelecek DMA allocation+25% margin hangisi daha sıkıysa; development 32 KiB erken alarm, geçiş değil | heap_caps, internal DMA ayrı |
| C03 | UI 24 KiB ek heap TLS hariç | delta yalnız UI asset/control path, aynı bağlantı/render referansı; TLS handshake, preview socket, config OTA ayrı ölç; toplam G08 geçmeden release yok | paired profiling |
| C04 | UI reconnect ≤3s, firmware ≤10s, network ≤30s, security ≤15s | UI WS reconnect p95≤3s sadece LAN/IP/socket hazır olduktan sonra; AP restored → IP + control usable p95≤10s clean hedefi; G12 15s release üst gate; N06 degraded fault profile ≤30s ve ölçüm raporu. Aynı denominator değil | timestamp AP ready, DHCP, WS snapshot |
| C05 | UI 24h soak, firmware 72h, security 168h RC | 24h smoke; 72h nightly/engineering; release candidate 168h ≥3 kart/profil G06. Unresolved reset/leak yok, post-warmup drift ≤2% | soak CI/HIL |
| C06 | UI 100 persistence fault/power-cut, security G04 500 | 100 UI smoke; en az 500 gerçek random persistence kesintisi/profil release; OTA 100/profil G03 ayrı | persistence old/new generation |
| C07 | 15% OTA slot headroom | firmware signed image ≤85% slot, assets dahil; recovery statik embedded. Ayrı asset partition yalnız versioned transactional rollback ispatlanınca | size map + actual partition |
| C08 | P1 HTTPS / LAN plain HTTP P0 | Güvenli ürün profilinde yönetim plaintext yasak, TLS güveni kurulmadan Wi-Fi/admin parolası aktarılmaz. P0 güvenli provisioning kapısı; legacy development/izole LAN ayrı açık risk profili, default üretim değil. PWA ayrı opsiyon | threat model G01/N15 |
| C09 | 60s network trial, 5–10min provisioning | 60s ilk test hedefi, confirmation/rollback ≤120s; pairing fiziksel 5dk öneri, AP session ≤10dk açık süre ve activity policy. Farklı timer'lar isimli; en kısa güvenli policy | wrong credentials/failure |
| C10 | 2 control client / 4 üst sınır | 4 WS toplam başlangıç hipotezi, 2 preview subscribers bu limit içinde, TLS sınırlı SKU 1–2; capability'de gerçek kapasite | N09/G08 |
| C11 | master brightness ve preview renk gösterimi | RGB8 wire colorSpace açık; UI hex sRGB, internal linear, LED kodu measured optical inverse LUT. Browser gerçek dijital RGB frame fiziksel algı eşdeğeri değil; capture stage/profile revision etiketli | golden frame, calibrated hardware |
| C12 | grafik 10–20 Hz preview | 128 RGB @10Hz default; 32 @5Hz degrade; 20Hz yalnız ölçümle opt-in. 1 latest frame/client, kontrol önceliği | UX15/N09 |
| C13 | UI P1 timer/boot scene; network P0 local presets/timers | named startup scene ve basit yerel timer temel P0 işlevi (time validity gate); ileri DST/kural editörü P1. Sahne silme ve schedule ref güvenli. Ürün geliştirme sırası ADR'de kesinleşir | N18/UX07 |
| C14 | timeline event count/süre/byte limit | 128 keyframe/8 track/16 KiB/30 dk yalnız POC üst sınırı; command body başlangıç 4096 B olduğundan timeline ayrı bounded import/compile transaction veya daha küçük belge; genel command limit aşılmaz | 413/capability |
| C15 | OFF/Stop ve stream | OFF her kaynakta öncelikli; eski stream generation geçersiz, TTL önerisi 2s (max10s), OFF sonrası delayed frame relight etmez. Fiziksel elektrik kesme ayrı donanım interlock | N10/G13 |
| C16 | state revision sayı örnekleri | v1 decimal string uint64 temsil, JS Number'a dönüşüm yok, canonical parse + BigInt veya eşdeğer comparison; epoch rotate, configRevision ayrı, stream frames revision artırmaz | P01–P06 aşağıda |
| C17 | UI retry/no replay | idempotency key principal+epoch+requestId, aynı ID farklı payload 409; bounded cache 64/60s başlangıç; ambiguous ACK snapshot ile uzlaştır; eski destructive command replay yok | N08 |
| C18 | UX17 save success | accepted ≠ applied ≠ durable commit ≠ TX complete ≠ optik doğrulama; UI her işlemi kendi aşamasına göre gösterir | crash/ACK fault |

Bu tablo ölçülmüş sonuç değil, mevcut araştırmaların tasarım farklarını uzlaştıran öneri. G0 firmware/network/security ADR imzalanmadan final ürün kapasitesi ilan edilmez. Diğer araştırmalar daha sonra değişirse bu tablonun yeniden karşılaştırılması gerekir.

## O. WLED stable web kaynak envanteri — eksik sayfaları kapatma
GitHub contents API ile v16.0.1 wled00/data listelendi: 29 dosya, 5 alt dizin (cpal, icons-ui, pixart, pixelforge, pxmagic). Tahmin edilen settings_pins.htm adı yerine settings_pininfo.htm bulundu. Aşağıdaki dosyalar doğrudan getirildi. Bu kaynak denetimi çalışır tarayıcıda tüm dinamik ekranların çalıştığına dair test değildir.
| Dosya | Blob SHA | Kaynak gözlemi / Luma kararı |
|---|---|---|
| [settings_pininfo.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/settings_pininfo.htm#L24-L25) | a8389057f55eaa5abfb7f24add5ffd468a02e750 | /json/pins; donanım inspector'ında pin sahibi, reservation, neden ve geçerli alternative göster |
| [welcome.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/welcome.htm#L54-L61) | 3c9f0a74e0f26583233bcf409db7cb2a0376db02 | WiFi settings veya controls; Luma guided wizard + direct offline control, güvenlik gate'i |
| [edit.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/edit.htm#L266-L304) | 31a51e231a01a6ac6047118848a27f4be9b20002 | tree/download/delete; P0 genel file editor yok, scoped backup/import admin |
| [liveviewws2D.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/liveviewws2D.htm#L28-L32) | 2b66b47724cd454a2f2d2f15128436788f6e4fe6 | canvas setup; dimensions+stride+sample count, 2D parity |
| [404.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/404.htm#L43-L45) | caf6856def62bfc7a4be105f3bf68e601320bc76 | back to controls; Luma no broken nav, build/route mismatch |
| [msg.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/msg.htm) | 4bd58919a565506a0c0d90931a65db799f6bc88b | message/back/settings; structured error action |
| [usermod.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/usermod.htm) | 53aca464cbe74f2704778cc0c33f6283af6df0ac | 6 satırlık placeholder; plugin-specific UI yalnız supported capabilities |
| [index.css](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.css#L1528-L1598) | f1cab8f6154e900c5892c7f6240d5adb6796143a | çoklu breakpoint ve hover medya sorguları var; responsive yok iddiası doğru değil. Focus kuralları da mevcut. Luma tek düzen sistemi + test |
| [cpal/cpal.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/cpal/cpal.htm#L26-L58) | 841c95be3286e48dc1e279d5a05dc1da09ae9963 | generate/distribute/copy/paste/delete/download; local palette editor, numeric stop, undo; external download explicit |
| [pixart/pixart.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/pixart/pixart.htm#L179-L203) | 8c0e9773d86089bb6c4e101f0c3fd14986507d7b | convert/copy/send JSON canvas; P2 bounded image import |
| [pixart/pixart.js](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/pixart/pixart.js#L129-L129) | 7c347f19a77636541da7bcb0da027db43fc2a040 | target HTTP URL; Luma same-origin default, approved target, no arbitrary network writes |
| [pixelforge/pixelforge.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/pixelforge/pixelforge.htm#L249-L272) | e8fb27b674411f3ed89ad91548137d5643b236b5 | image/text tools, target segment, upload, crop/adjust; P2 browser-side processing, size/decode limit, explicit apply |
| [pxmagic/pxmagic.htm](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/pxmagic/pxmagic.htm#L794-L830) | f8de51198a00a6d16e8ad4d39c7c991f4164af43 | generate/copy/save/download/simulate; Luma simulation vs physical apply clearly separate |

[index.js](https://github.com/wled/WLED/blob/v16.0.1/wled00/data/index.js) dynamic DOM: line 367 toast innerHTML; 425 overwrite warning; 600 quick presets; 631 preset container; 647 name; 740 info; 896 segment; 920 map; 972 effects; 991 palettes; 1146 nodes; 1261 length; 1411 live source; 1630 parameter update. Use safe text rendering, stable component identity/focus across patch, no untrusted HTML. Presence of innerHTML alone does NOT prove exploitable XSS: escaping, input provenance, CSP, auth and actual execution need separate security audit. Static CSS rules alone don't prove accessibility pass/fail. Main 17.dev features and native mobile app not exhaustively reviewed; images/third-party helper libraries not counted as UX screens. No upstream code copied.

### O.1 Ek ekran ve akış kararları
- Pin inspector: read-only board profile → available/reserved/allocated → reason → copy diagnostics; admin change via S04 only. No hidden unsafe force option.
- Palette editor (P1): gradient stops + add/delete/reorder numeric fields + distribution, undo, preview, save-as. Minimum two stops if effect requires; supported types and endpoint semantics explicit. Zero duplicate stop ambiguity unless step mode defined. Keyboard alternative to dragging.
- Image/PixelForge equivalent (P2): choose file → dimension/decoded memory validation → crop/aspect → map preview → estimate device bytes → explicit apply/save. File MIME and extension are not validation; parse actual format, cap decompression and output count. GIF/animated assets independent decoder/flash budget, no autoplay on import. No arbitrary fetch. External palette gallery optional, offline base remains functional.
- File/backup: restricted names, size limits, version and schema, checked write, restore diff; no raw root filesystem editor in default UI.
- Initial screen: offline states and pairing trust visible; skip Wi-Fi means protected AP-only mode, not open AP. Clear distinction device admin vs browser preferences.
- 404/recovery: recovery shell independent of main assets, build/API version, retry and correct authenticated route, no credential in diagnostic URL.

## P. Ek kaynaklar ve karşılaştırma
Resmi WLED [Web UI](https://kno.wled.ge/basics/web-ui/) kontrol, Peek, palette ve file tools davranışını destekler; önceki WLED audit'in avantajları korunur. [Pixelblaze UI](https://electromage.com/docs/user-interface), [code](https://electromage.com/docs/code/getting-started), [WebSocket](https://electromage.com/docs/websockets-api/): cihaz içi web app, pattern edit, live feedback ve pattern-defined controls. Dokümanda Edit sekmesine bir eylemle ulaşım mümkün; kaydetme/ilk pattern oluşturma adımı sayısı bilinmiyor. Cloud discovery opsiyonel olarak tarif edilmiş, Luma yerel IP/QR varsayılanını korur. Özgün bounded declarative editor önerisi, arbitrary JavaScript upload değil. [xLights sequencer](https://manual.xlights.org/xlights/chapters/chapter-four-sequencer/adding-an-effect), [views](https://manual.xlights.org/xlights/chapters/chapter-four-sequencer/views), [keyboard shortcuts](https://manual.xlights.org/xlights/appendicies/keyboard-shortcuts): model/timing row, effect drag, keyboard alternatives. Desktop show tool; Luma timeline için davranış referansı, ESP32 runtime kıyaslaması değil. Rakip kapsamı artık 10 ürün/araç (WLED dahil; 8 önceki + 2 ek), bütün görevlerin cihazla sayımı açık.

Teknik kaynakların yeni kontrolü:
- [MDN secure contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [Service Worker](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API), [Local network access](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Local_network_access). LNA izin ve mixed content istisnaları tarayıcı/sürüm/secure context ile değişir; bunlar düz ESP32 HTTP origin'ini otomatik güvenli yapmaz. Browser vendor support test gate.
- [MDN WebSocket](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket) backpressure yok; latest-wins queue, kontrol olayları güvenilir ve gap resync.
- [MDN HTTP caching](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/Caching), [Cache-Control](https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Cache-Control): no-cache revalidate, no-store storage restriction, immutable hashed assets. Public cache yalnız gerçekten herkese açık statik asset; authenticated responses private/no-store. SW Cache API ayrı ve explicit rules.
- [Preact guide v11](https://preactjs.com/guide/v11/getting-started/), [Lit v3](https://lit.dev/docs/v3/) (vendor beyanı ~5KB minified+compressed), [Svelte FAQ](https://svelte.dev/docs/svelte/faq) (shared runtime + compiled component). Svelte sıfır runtime iddiası yapılmaz; vendor core size production bundle eşdeğeri değildir.

Ek community taraması (web sonuçları snippet düzeyinde; karma örnekler, sürüm ve kök neden doğrulanmamış):
| Kaynak | Sinyal | Karar |
|---|---|---|
| [1b0um57](https://www.reddit.com/r/WLED/comments/1b0um57) | palette editor ve mobil slider güçlüğü; aynı kullanıcı genel WLED kullanımını olumlu değerlendiriyor | numeric alternative; slider tap vs drag |
| [1wtkygt](https://www.reddit.com/r/WLED/comments/1wtkygt/pghwebled_preview_wled_presets_in_your_browser/) | preview üçüncü parti araçta control box kayması ve parity çalışması | layout stability, golden frames |
| [1wru5ad](https://www.reddit.com/r/WLED/comments/1wru5ad/transition_per_segment/) | per-segment transition için playlist workaround | typed per-zone transition, ownership |
| [1oqyt0j](https://www.reddit.com/r/WLED/comments/1oqyt0j) | fiziksel playback/remote çalışırken GUI bağlantısı yok | render/network bağımsız state |
| [1nusmni](https://www.reddit.com/r/WLED/comments/1nusmni) | mobil app çalışır, desktop browser erişmez; cache/extension ihtimali | browser diagnostic, no unsupported root cause |
| [17o5ovc](https://www.reddit.com/r/WLED/comments/17o5ovc) | eski iOS/sürüm GUI loading | platform smoke, fallback |
| [1ftqjb3](https://www.reddit.com/r/WLED/comments/1ftqjb3) | AP mode çalışır, STA erişilemez | network trial and identity |
| [18m3p96](https://www.reddit.com/r/WLED/comments/18m3p96) | ağ sorunu sonrası erişim | diagnostic connectivity class |
| [1ujw6vt](https://www.reddit.com/r/WLED/comments/1ujw6vt/wled_palette_online_editor_upload_images_drag_and/) | alternatif palette editing tool | palette UX gerekçesi, no compulsory external tool |
| [1r4lgt6](https://www.reddit.com/r/WLED/comments/1r4lgt6/control_wled_with_my_pc_connected_via_lan/) | PC multiple-interface erişim sorunu | gateway/IP help; web interface olumlu öneri |
| [1f4wuau](https://www.reddit.com/r/WLED/comments/1f4wuau) | loading web UI, HA intermittent | distinguish unavailable from stale |
| [146ofhu](https://www.reddit.com/r/WLED/comments/146ofhu) | eski iOS app sorunu; Safari olumlu fallback | no app dependency |
Bu 12 ek URL L tablosunda listelenen 12 URL ile farklıdır; toplam 24 amaçlı community örneği. İlk rapordaki başka örnekler ayrı; sayı prevalans veya kullanıcı sayısı değildir. 100 GitHub issue register zaten A+L'de doğrulanmıştır. Tek analist, örnekleme ve seçilim yanlılığı devam eder. 100 Reddit örneği hedefi gerçekleşmedi; keyfi sayı doldurmak yerine doğrulanmış sinyaller saklanır.

## Q. Çalıştırılmış izole referans model testleri ve gerçek engeller
Node v22.16.0, npm 10.9.2, Chromium 144.0.7559.96, Playwright Python mevcut. Bu turda npm cache listesi boş, npm view preact version --fetch-retries=0 --fetch-timeout=5000 tekrar EAI_AGAIN registry.npmjs.org. Chromium/Playwright ile yerel HTTP server üzerinde secure context/serviceWorker/cache API probe başlatıldı; ilk localhost navigation net::ERR_BLOCKED_BY_ADMINISTRATOR döndürdü. Güvenlik politikası atlatılmadı, diğer originlere yönelik sonuç alınmadı. Önceki raporun Lit/Svelte denemelerini bağımsız doğruladığını iddia etmez; yeni doğrulanan Preact DNS engeli.
Node assert/strict ile çalıştırılan izole referans model kontrolleri (production UI/firmware testi değil):
| ID | Girdi / yöntem | Beklenen ve gözlenen |
|---|---|---|
| P01 | current epoch e1 revision "9007199254740992"; next revision "9007199254740993" prev=current | apply |
| P02 | duplicate rev=current | ignore |
| P03 | older rev<current | ignore |
| P04 | gap prev!=current, next newer | resync |
| P05 | new epoch e2 | resync |
| P06 | Number("9007199254740992") === Number("9007199254740993") | true; precision failure proof, decimal string gerekir |
| P07 | 10,000 sequential queue=latest overwrite | final seq 9999 |
| P08 | (128×3+16)×10 | 4000 B/s payload |
| P09 | (1000×3×30)/4000 | 22.5 |
| P10 | floor(1.5 MiB slot×0.85 -215 KiB assets) | 1090 KiB kalan signed app overhead dahil |
| P11 | floor(3 MiB slot×0.85 -215 KiB assets) | 2396 KiB kalan |
11/11 assert geçti. Queue modeli ağ backpressure test etmez, bir elemanlık overwrite invariant'ını gösterir. P01–05 fonksiyon örneği: epoch farkı => resync; BigInt(event.rev)<=BigInt(current.rev) => ignore; event.prevRevision!=current.rev => resync; else apply. Canonical unsigned decimal uint64 validation ve schema guard production'da zorunlu; bu model malformed parse'ı test etmedi. P10/P11 firmware belge örnek slotları (1.5 ve 3 MiB), P0 200 KiB+recovery15 KiB muhafazakar üst toplam varsayımı; embedded assets iki slotta tekrar, gerçek alignment/signature/bootloader ile map gerekir. Bunlar gerçek build boyutu değil. Bu çalışma sırasında nihai frontend kodu yazılmadı ve cihaz programlanmadı.

## R. Fikir ve kabul kriteri ikinci eleştirisi
I001–I200 satırları mevcut; ikinci turdaki ordinal skorların öncelik sınıfından türetildiği ve bağımsız kanıt olmadığı doğru şekilde belirtilmişti. Bu turda özellikle hatalı regex etkisi gözlendi: I068 snapping sözcüğü "pin" eşleşmesi nedeniyle safety işaretlenmiş; güvenlik fonksiyonu değildir. G tablosu tarihsel ön değerlendirme, aşağıdaki düzeltme geçerli.
| ID | Eski | Yeni karar / gerekçe |
|---|---|---|
| I068 snapping | V5/F2/E2/C4, 13, safety | V3/F2/E1/C3, 8, P2; hassas timeline editör kolaylığı, güvenlik değil |
| I109 trusted HTTPS | P1 | üretim management için P0 release veto; secure pairing/transport ADR, geliştirme izole legacy ayrı |
| I129 screen-reader preview summary | P1 | preview P0/P1 hangi sürümdeyse aynı sürümde zorunlu nonvisual equivalent; canlı renklerin her frame okunması gerekmez |
| I146 backup / I147 restore diff | P1 | ilk kullanıcı verisi kalıcı hale geldiğinde release için recovery/export P0; kapsamlı history P2 |
| I173 mDNS host | P1 | network P0 mDNS+manual IP fallback; browser general network discovery değil |
| I061 basit playlist / I181 boot scene / timer | P1 | startup scene P0, basit local timer P0 time-validity gate ile; playlist/studio ileri işlevleri ölçüm sonrası |
| I048 layer ordering / I049 blend inspector | P2 | effect research P1 curated layers mümkün; UI sadece supported capability; core P0 zorunluluğu yok |
| I072 preview stop | P0 | yalnız görsel önizlemeyi durdur; fiziksel STOP ayrı düğme ve semantik |
| I089 QR erişim | P1 | pairing için per-device unique secret/QR veya güvenli alternatif P0; QR convenience ayrı |
Bu değişiklikler orijinal 84/57/36/23 sınıf sayılarını tarihsel yapar. Yeni birleşik backlog sayısı çıkarmak için kararlar issue/ADR'ye dönüştürülmeli; overlapping horizontal requirement'lar ayrı feature sayılmaz. 200 fikrin hepsine kullanıcı faydası kanıtlanmış gibi skor vermek yerine P0 task/safety veto, P1/2 evidence gate. Yüksek değerli adayların kabul testi yukarıdaki C01–C18 ile güncellendi. Nicel kullanıcı verisi olmadan 200 aday için bağımsız istatistiksel sıralama yapılamaz.

## S. Kapanış denetimi (bu tur)
- Orijinal 28–37 konu kapsamı belge düzeyinde mevcut; WLED stable önemli ekranları, 10 karşılaştırma referansı, 100 GitHub issue ve 24 amaçlı community örneği, 32 temel ekran şartnamesi + O.1 ek akışlar, 50 hata senaryosu, 20 bileşen, 200 aday, 20 UX kabul hedefi, 18 çapraz uyum kararı ve 11 çalıştırılmış izole kontrol kayıtlı.
- Kapsam eksikliği: native WLED app ve her dinamik DOM etkileşimi, rakip tüm görevlerin fiziksel ölçümü, 100 Reddit örneği hedefi, kullanıcı/AT, eşdeğer framework bundle ve gerçek ESP32 HIL testleri, bağımsız review. Önceki Deep Research tam metni yok.
- İlerleme kapıları: A) bağımlılıklara erişen, yerel HTTP browser testine izin veren ortam (veya önceden güvenli paketler); B) gerçek board/strip/PSU ve firmware build; C) cihazları ve katılımcıları olan UX test lab; D) bağımsız review ve G0 ortak ADR. Bu ihtiyaçlar olmadan doğrulanmış başarı veya hatasızlık garantisi yok. Kaynaklar hareketlidir ve source snapshot değişirse audit tekrarlanır.
- Bu belge araştırma ve karar girdisidir. G0–G4 release gate açık, nihai frontend yazılmadı. Kullanıcı tercih sorusu gerekmiyor; ölçüm erişimi gerekiyor. 48–57 dosyası eklendiğinde donanım çapraz denetimi yapılmalı.


---

# Beşinci tur — Tamamlanma denetimi, donanım uyumu ve yerel mobil uygulama

## T. Sabit depo snapshot'ı ve yeni araştırmalar
12 Aralık 2026, main commit b9dd6788d6b562e2ce6dc3487564a3383008c0b8. Bu snapshot üzerinde yeni donanım araştırması ve diğer dört belgenin güncellenen içerikleri getirildi. İlgili bölümler kontrol edildi; N'deki önceki snapshot korunur.
| Belge | Okunan blob SHA | UI kararı |
|---|---|---|
| [08–17 firmware](https://github.com/decopa-eng/Luma/blob/b9dd6788d6b562e2ce6dc3487564a3383008c0b8/docs/research/08-17-firmware-architecture-performance.md) | 345725b98707613bf3964b70dd363b43b0bd046a | SDK seçim ve security advisory, DMA/stack bütçeleri; UI device capabilities; kesin kapasite ölçmeden gösterilmez |
| [18–27 effects](https://github.com/decopa-eng/Luma/blob/b9dd6788d6b562e2ce6dc3487564a3383008c0b8/docs/research/18-27-effects-color-rendering.md) | 02b3c51da39a4926680510105df2ab41c2744d79 | linear sRGB/D65, measured LED profile, dither sonrası cap, frame completion optik doğrulama değil |
| [38–47 network](https://github.com/decopa-eng/Luma/blob/b9dd6788d6b562e2ce6dc3487564a3383008c0b8/docs/research/38-47-network-automation-integrations.md) | 8b273792ce07091172e957fbc0c4a2ac31ba04bc | strict DDP varsayılan, legacy ayrı opt-in; SignalRGB/OpenRGB gerçek capture bekler, UI unsupported feature iddiası yok |
| [48–57 hardware](https://github.com/decopa-eng/Luma/blob/b9dd6788d6b562e2ce6dc3487564a3383008c0b8/docs/research/48-57-hardware-electronics.md) | 041ca66fdd2d102210dc2d06334dd8fe1d20729a | Basic/Advanced sensor policy, power/voltage/thermal/fault, örnek board pin profile ve H01–H16 |
| [58–67 security](https://github.com/decopa-eng/Luma/blob/b9dd6788d6b562e2ce6dc3487564a3383008c0b8/docs/research/58-67-security-reliability-quality.md) | 7141c777c4c240b9680ff97ceda89f40c495e0e5 | security G17–G20, dependency manifest/SBOM, trusted recovery; 4 KiB/depth8 native command ve 16 KiB genel cap ayrı |

### T.1 Donanım güvenliği ve UI capability sözleşmesi
| ID | UI bilgi/eylem | Kaynak / kural | Test bağı |
|---|---|---|---|
| HWUI01 | Basic sensör yok: "Tahmini akım", ölçülen değer yok | 48–57 §51–52; model gerçek ölçüm değil | H02, UX02 |
| HWUI02 | Advanced: A/V/°C, sensör adı, sample age, valid/stale/saturated | §51; gerçek örnek timestamp; zero current != missing | H03/H10 |
| HWUI03 | İstenen/uygulanan parlaklık, global/dal limit ve limiter reason | §52: min validated limits; guard; dither sonrası model yeniden kontrol | H11 |
| HWUI04 | Critical fault latched banner, normal power toggle engelli; fiziksel kontrol ve yetkili reset yolu | §52; UI latch'i temizleyemez; arıza otomatik remote retry yok | H07/H10/G13 |
| HWUI05 | Sensor required ve stale/invalid => Advanced off; Basic bilinçli sensorless profile | §52/H10; örnek timeout 100ms, UI polling süresi değildir | H10 |
| HWUI06 | Board model/revision/flash/PSRAM ve allowed pins, reservation reason | §54.2; örnek pinler default otomatik uygulanmaz | UX19/H16 |
| HWUI07 | Tel süresi, hedef FPS ve gerçekten teslim edilen FPS ayrımı | §54.1, 800kbps/30µs per pixel, reset revision; longest lane | H01/H09 |
| HWUI08 | PSU, dal ve sigorta sınıfı kullanıcıya açıklanır; bilinmeyen değerle riskli apply yok | §49/52; yazılımsal tahmin bağımsız fuse/eFuse yerine geçmez | H04/H05/H07 |
| HWUI09 | Brownout/watchdog/driver failure reason ve last valid config | §52; hardware default-off EN/OE, bağımsız watchdog | H08/H15 |
| HWUI10 | Kalibrasyon "tahmini/nominal" veya "ölçülmüş profil", tarih/lot; gerçek dijital frame optik garanti değil | 18–27 §G.2; 48–57 §57 | H14 |
| HWUI11 | OFF her kaynağı inhibe eder; LED'lerin fiziksel gücü kesildi iddiası yalnız feedback/interlock doğrulaması varsa | §52, network lease; user command != electrical verification | N10/G13 |
| HWUI12 | Sensör ve cihaz offline iken son teyitli veri + age; canlı ölçüm görünümü yok | §51; no phantom success | UX16/H10 |

Önerilen telemetry şeması (üretim contract değil): source: estimated/measured/unavailable; validity: valid/stale/saturated/fault; sampleAgeMs, frameId, profileId, currentMilliamp, voltageMillivolt, temperatureDeciC, userBrightness, effectiveBrightness, limiterReasons[], faultLatched, outputInhibited, hardwarePowerFeedback (supported ise). Birimler wire integer; null ile 0 ayrılır. Read-only telemetry ayrı, hiçbir kullanıcı isteği hardware latch veya hard cap'i bypass etmez. Arıza görüntüleme ve kontrol yetkisi ayrı. Basic/Advanced farkı capability descriptor ile belirlenir, kullanıcı checkbox ile güvenliğin zorunlu sensörünü kapatamaz. Tasarımda live telemetry sıklığı 1–2Hz başlangıç hedefi; alarm event ayrı, preview 10Hz ile birleşmez. 100ms sensor stale tepki cihazda; browser bağlantısı güvenlik döngüsü değildir. Voltaj drop ancak remote-end measurement varsa "ölçüldü" denir.

## U. WLED resmi native uygulama — seçili kaynak denetimi
[Moustachauve/WLED-App](https://github.com/Moustachauve/WLED-App/tree/b8971665f7e46154cf94ccb46af3741ac30e9cfb), main snapshot b8971665f7e46154cf94ccb46af3741ac30e9cfb. Repo tree recursive, truncated=false. README Android/iOS resmi uygulamasını tanımlar. Android ve iOS discovery, manual add, connection management, WebView yolları seçilerek okunmuştur; tüm repo, build ve mobil cihaz testleri yapılmadı. URL'ler bu sabit snapshot'a bağlıdır.
| Kaynak | Doğrudan gözlem | Luma sonucu |
|---|---|---|
| [Android DeviceAddViewModel.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/homeScreen/deviceAdd/DeviceAddViewModel.kt#L38-L80) | input validation, first contact, error form | manual IP/hostname validasyon, yanlış adres ve bağlantı hatası ayrı |
| [DeviceAdd.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/homeScreen/deviceAdd/DeviceAdd.kt#L118-L121) | inline address error | label+error relation, draft korunur |
| [LocalNetworkPermissionController.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/homeScreen/LocalNetworkPermissionController.kt#L24-L45) | permission request ve explicit retry state | izin reddi ile cihaz offline karıştırılmaz; kullanıcıya OS action |
| [Android DeviceList.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/homeScreen/list/DeviceList.kt#L67-L132) | 60s offline grace, refresh, preference | grace sırasında uncertain status, never fake online |
| [DeviceWebsocketListViewModel.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/homeScreen/list/DeviceWebsocketListViewModel.kt#L85-L105) | brightness/power/refresh shared manager | duplicate state stores önle; global coordinator |
| [Android DeviceWebview.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/app/src/main/java/ca/cgagnier/wlednativeandroid/ui/components/DeviceWebview.kt#L110-L123) | Android WebView wrapper | native shell alternatif, UI ortak kalabilir; navigation origin/auth gate gerekir |
| [AndroidDeviceDiscovery.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/shared/src/androidMain/kotlin/ca/cgagnier/wlednativeandroid/service/AndroidDeviceDiscovery.kt#L23-L43) | NsdManager, permission, resolve queue | browser genel discovery yapamaz, native/gateway opsiyonel |
| [DeviceConnectionManager.kt](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/shared/src/commonMain/kotlin/ca/cgagnier/wlednativeandroid/service/DeviceConnectionManager.kt#L48-L70) | shared realtime coordinator, optimistic commands | pending UI, authoritative applied ACK; connection lifecycle |
| [iOS DiscoveryService.swift](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/iosApp/wled/Service/DiscoveryService.swift#L21-L47) | NWBrowser, local network permission callback | OS permission ve manual fallback |
| [iOS DeviceAddViewModel.swift](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/iosApp/wled/View/DeviceAdd/DeviceAddViewModel.swift#L31-L69) | validation/connect error ve localized text | localized actionable message, connection step |
| [iOS WebView.swift](https://github.com/Moustachauve/WLED-App/blob/b8971665f7e46154cf94ccb46af3741ac30e9cfb/iosApp/wled/View/WebView.swift#L14-L59) | WKWebView config, navigation/error binding | optional native host, not P0 mandatory |

Kaynak ağacında Android screenshot tests, historical device database migrations tests, API snapshot tests, DeviceConnectionManagerTest, iOS navigation/snapshot/Discovery tests mevcut; dosya adı varlığı başarılı test anlamına gelmez. Luma için aynı tür state and navigation regression suite önerilir. Native app ayrı ürün maliyeti ve store/permissions getirir; P0 web, native P2 kullanıcı ihtiyacı ve kaynak ölçümüyle. Browser-only IP/QR fallback bu nedenle korunur.

## V. Web standardı tekrar doğrulaması ve cache kararları
Bu turda resmi [WCAG 2.2](https://www.w3.org/TR/WCAG22/), [dragging movements açıklaması](https://www.w3.org/WAI/WCAG22/Understanding/dragging-movements), [MDN Secure Contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [Service Worker API](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API), [Local network access](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Local_network_access), [WebSocket](https://developer.mozilla.org/en-US/docs/Web/API/WebSocket), [HTTP caching](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/Caching), [Cache-Control](https://developer.mozilla.org/en-US/docs/Web/HTTP/Reference/Headers/Cache-Control), [Lit docs](https://lit.dev/docs/) ve [Preact v11 upgrade guide](https://preactjs.com/guide/v11/upgrade-guide/) sonuçları tekrar kontrol edildi. LNA mixed-content gevşemeleri bazı izinli istekler içindir, HTTP private origin'i secure context yapmaz. WebSocket bfcache davranışı tarayıcıya göre değişebilir; pagehide/freeze sırasında preview ve socket policy, pageshow persisted durumunda snapshot + epoch check. no-cache history navigation'da kesin revalidation garantisi değildir; auth/logout/restore ve epoch kontrolü istemci state machine'de zorunlu. no-store gizli endpoint'ler için, geçmişte cache edilmiş veri temizleme garantisi değil; SW API'nin explicit cache policy'si ayrı. Lit yaklaşık 5KB vendor core beyanı, final bundle değil. Preact major upgrade migration riskleri var; pinned lock + reproducibility + SDK security gate. WCAG dragging alternative yalnız klavye değil tek pointer ile sürüklemeden gerçekleştirilebilen seçenek de gerektirir. Geniş release accessibility testi açık.

## W. Yeni izole referans testleri (gerçekten çalıştırıldı)
Node v22.16.0, node:assert/strict. 20/20 kontrol geçti (önceki Q'daki 11'den ayrı; toplam 31 çalıştırılmış model assertion, benzersiz coverage sayısı değil). Model firmware veya browser değildir; fiziksel latch/sensor/driver davranışını kanıtlamaz. Decimal uint64 için type=string, regex ^(0|[1-9][0-9]{0,19})$, BigInt <=18446744073709551615n. Event modeli önce schema guard, epoch farkında resync, eski/eşit rev ignore, prev mismatch veya rev != current+1 resync, kalan apply. Bu referans modeli tek artımlı state delta varsayar; batch olay desteklenirse ayrı açık aralık sözleşmesi veya snapshot gerekir. Power modeli: latched || critical || (requiredSensor && !sensorValid) => inhibited; requestedOff => off; budget<=idle => inhibited; else on. Donanım doğrulaması değil, UI/firmware sözleşmesi için en küçük güvenlik mantığı.
| Test | Girdi | Gözlenen |
|---|---|---|
| W01 | rev uint64 max | valid |
| W02 | max+1 | invalid |
| W03 | leading zero 01 | invalid |
| W04 | exponent 1e3 | invalid |
| W05 | JSON number 1 | invalid |
| W06 | -1 | invalid |
| W07 | leading whitespace | invalid |
| W08 | empty string | invalid |
| W09 | 9007199254740992 → 9007199254740993, correct prev | apply |
| W10 | next revision skips one | resync |
| W11 | epoch changed | resync |
| W12 | duplicate current revision | ignore |
| W13 | malformed prev | reject |
| W14 | Basic sensorless, requested on, positive budget | on |
| W15 | Advanced required sensor invalid | inhibited |
| W16 | hardware fault latched | inhibited |
| W17 | critical fault | inhibited |
| W18 | requested off | off |
| W19 | budget 0.05 < idle 0.1 | inhibited |
| W20 | Advanced sensor valid and safe budget | on |

npm cache listesi yine boş; `npm view preact version --fetch-retries=0 --fetch-timeout=5000` yeniden çalıştırıldığında registry.npmjs.org EAI_AGAIN. Önceki tarayıcı localhost politika engeli bu turda tekrar denenmedi; herhangi bir erişim politikası atlatılmadı. Eşdeğer bundle için çalışma ortamı erişimi hâlâ dış bağımlılık. Nihai frontend yazılmadı.

## X. 200 fikrin tekil, aday-özel nitel karar kaydı
G'nin otomatik ordinal skorları bağımsız nicel veri değildir. R'deki düzeltmelere ek olarak aşağıda bütün adayların ayrı görev/değer/risk gerekçesi verilir. Orijinal sınıf ve tarihsel skor korunur ancak Uygulama G0–G4 kapıları, C01–C18 ve HWUI01–12 geçerlidir; bu nitel karar tablosu skorları doğrulamış gibi kullanılmaz. Kullanıcı sıklığı bilinmeyen özelliklerde test koşulu açık. Adayları P0/P1/P2 olarak nihai ürün taahhüdüne dönüştürmeden önce ortak ADR ve ölçüm gerekir.
| Aday ID | Aday | Tekil gerekçe / kapı |
|---|---|---|
| I001 | Güç düğmesi | En sık komut; zone off iken dahi master erişilir; UX02 |
| I002 | master parlaklık | Tüm zone için tek üst sınır; efektif değerden ayrı |
| I003 | hızlı renk | Renk menüsüne girmeden sık renk seçimi; UX02 |
| I004 | aktif kapsam | Yanlış zone mutasyonunu önler; UX04 |
| I005 | etkin sahne adı | Görünen etkin snapshot ile otomasyon kaynağını ayırt eder |
| I006 | favori kısayol | Tekrarlı scene görevini kısaltır; kullanım sıklığı ölç |
| I007 | son kullanılan | Son kullanılanlar yeniden aramayı azaltabilir; privacy/local storage |
| I008 | gece düşük limit | Gece parlama riskini azaltır; fiziksel güvenlik limiti yerine geçmez |
| I009 | kişiselleştirilebilir ana ekran | Farklı görev profillerine fayda; öğrenme/ayar maliyeti test |
| I010 | sürekli animasyonlu ana ekran | Boşta CPU/GPU ve dikkat maliyeti; kullanıcı görevi yok |
| I011 | dört ana sekme | Dört görev grubu ile yer bulma; IA test |
| I012 | cihaz bağlamı | Yanlış cihaz kontrolünü önler; sabit identity |
| I013 | geri navigasyonu | Browser back ve modal close ayrımı; veri kaybı olmamalı |
| I014 | deep link | Doğrudan destek/ekran erişimi; auth ayrı |
| I015 | uzman görünümü | Uzman ayarları saklama, temel kontroller görünür; discoverability test |
| I016 | ayar arama | Teknik ayar bulma süresini azaltır; indeks boyutu ölç |
| I017 | breadcrumb desktop | Desktop derin ekran konumu; mobilde nav yeterli olabilir |
| I018 | komut paleti | Çok sayıda uzman komutu için P2; keyboard/role |
| I019 | zorunlu gesture | Gesture-only motor erişimini engeller |
| I020 | her özellik için sekme | Her özellik için sekme öğrenme yükü ve taşma |
| I021 | RGB sayı girişi | RGB8 kanal hassas ayarı; valid 0–255 |
| I022 | hex girişi | Paylaşılabilir altı hex hane; sRGB semantiği |
| I023 | renk seçici | Hızlı görsel keşif; numeric alternative |
| I024 | kanal testi | Düşük parlaklıkta fiziksel kanal sırası teyidi |
| I025 | palet düzenleme | Tekrar kullanılabilir renk gradyanı; stop sayısı sınırlı |
| I026 | renk geçmişi | Tekrarlı renk seçimi; local quota/privacy |
| I027 | renk isimleri | Adlandırma öğrenme kolaylığı; isim renk tek başına değil |
| I028 | OKLCH edit | Uzman algısal kontrol; gamut mapping ve kullanıcı faydası ölç |
| I029 | gradient stop edit | Palet edit hassasiyeti; numeric stop P1 palet ile ortak |
| I030 | zorunlu renk algısı testi | Kurulum bariyeri; kullanıcıya zorunlu test yok |
| I031 | arama | Katalog büyüdükçe ismi bulma; fixture 60 |
| I032 | metadata parametreleri | Backend capability ile form üretimi, drift azaltma |
| I033 | parametre açıklaması | Birimi ve fiziksel/efekt anlamını açıklar |
| I034 | default reset | Bir parametreyi güvenle varsayılana döndür; tüm sahne reset değil |
| I035 | kategori | Mood/tür ile keşif; yanlış kategori test |
| I036 | favori efekt | Sık kullanılan efektlere erişim |
| I037 | benzer efekt | Gerçek metadata benzerliği varsa fayda; gereksiz öneri kaldır |
| I038 | duraklatılan thumbnail | Animasyon durdurulur, render ve data maliyeti azaltılır |
| I039 | yerel mood önerisi | Yerel metadata ile öneri; başarısı kullanıcı testine bağlı |
| I040 | AI zorunlu öneri | Zorunlu AI yerellik ve deterministik kontrolü bozar |
| I041 | aralık validasyonu | Out-of-bounds ve boş/ters aralık reddi |
| I042 | bölge adı | İndeks yerine görev ismi; stable ID ayrı |
| I043 | seçili bölge metni | Renk/power yanlış alana uygulanmasın |
| I044 | renkli aralık barı | Fiziksel aralık ilişkisini göster; text/numeric eşdeğer |
| I045 | gruplama | Tekrarlı LED paterni; fixture ve mapping maliyeti |
| I046 | reverse/mirror | Fiziksel yön uyumsuzluğunu config ile gider |
| I047 | çakışma uyarısı | Overlap destekli ise bilinçli seçim, değilse reject |
| I048 | katman sırası | Compositing görünür, P1/P2 capability; render ölç |
| I049 | blend inspector | Blend anlamı, opacity ayrı; karmaşık modlar ertelenir |
| I050 | otomatik rastgele bölümleme | Rastgele bölümleme fiziksel kapsamı öngörülemez kılar |
| I051 | adıyla kaydet | Slot numarası yerine anlaşılır isim ve stable ID |
| I052 | save ACK | Flash durable ACK gelmeden başarı yok |
| I053 | scope seçimi | Kaydedilen alanlar ve hedef zone açık |
| I054 | uygulanmayan bölge politikası | Merge/replace, keep/off varsayımı görünür |
| I055 | duplicate | Benzer sahne için güvenli kopya; yeni ID |
| I056 | scene diff | Önceki/mevcut farkı yanlış apply azaltır |
| I057 | etiket | Büyüyen katalog filtreleme, gereksiz başlangıç yükü yok |
| I058 | geri al silme | Kazara silmede bounded undo ve dependency kontrolü |
| I059 | sahne versiyon geçmişi | Geçmiş veri flash/budget; ancak gerçek ihtiyaç varsa |
| I060 | sınırsız cloud gallery | Sınırsız cloud zorunlu kaynak, privacy ve quota sorunu |
| I061 | basit playlist | Kısa yerel sıralı oynatma, browser bağımsız; advanced timeline ayrı |
| I062 | duration birimi | ms/s gösterimi ve canonical integer time; overflow guard |
| I063 | transition | Geçiş ani değişimi azaltabilir; power cap öncelikli |
| I064 | cue list | Profesyonel GO/Stop ihtiyacı varsa; P2 |
| I065 | timeline | PC/tablet düzenleme; bounded compiler gerektirir |
| I066 | keyframe | Tekrarlanabilir zaman+parametre; duplicate time policy |
| I067 | loop region | Tekrar aralığı ve stop; finite bounds |
| I068 | snapping | Hassas hizalama kolaylığı; güvenlik değil |
| I069 | easing editor | Algısal geçiş; monotonic ve interpolation tipi açık |
| I070 | cihaza frame-by-frame timeline polling | Frame başı ağ polling jitter/CPU; cihaz schedule |
| I071 | simülasyon etiketi | Simülasyonun fiziksel görünüm olmadığını belirt |
| I072 | preview stop | Tarayıcı animasyonu durdur, fiziksel ışık ayrı |
| I073 | visibility pause | Hidden tab sampling ve GPU yükünü durdur |
| I074 | gerçek frame | Dijital frame kaynağı; optik ölçüm iddiası yok |
| I075 | 1D mapping | Şerit yönü ve zone konumu anlaşılır; MVP basit |
| I076 | downsample | Payload ve queue sınırla; kalite kaybını etiketle |
| I077 | frame age | Eski frame yeni gibi görünmesin; zaman ve mode |
| I078 | WebGL | 2D performans kanıtlanırsa; context loss fallback |
| I079 | 2D mapper | Geometrik kurulum; 1D MVP sonrası |
| I080 | zorunlu kamera | Kamera izin ve erişilebilirlik engeli; manuel eşdeğer |
| I081 | dil | İlk ekrandan anlaşılabilir dil; çevrim dışı |
| I082 | cihaz kimliği | IP/isim değişse de yanlış cihaz pairing önle |
| I083 | setup secret | Per-device secret ve fiziksel izin; TLS trust |
| I084 | ağ tarama | SSID seçimi yazım hatasını azaltır; scan failure |
| I085 | gizli SSID | Hidden SSID için manuel giriş zorunlu |
| I086 | ağ rollback | Yanlış parola yeni ağda kilitlemesin; eski config |
| I087 | IP fallback | mDNS başarısızsa manual IP; identity check |
| I088 | kurulum progress | Uzun işlemde aşama ve hata görünür; fake progress yok |
| I089 | QR erişim | QR convenience; unique secret güvenlik işlevi ayrı |
| I090 | hesap zorunluluğu | Yerel ilk kurulumda hesap zorunluluğu yok |
| I091 | board profil | Board/revision ile capability ve reserved pins |
| I092 | pin validation | Backend pin ownership/strap risk; no unsafe override |
| I093 | LED count | Doğru piksel aralığı ve resource admission |
| I094 | color order | Kanal eşleme fiziksel testle; RGB/GRB |
| I095 | PSU bütçesi | PSU/dal/termal/user minimum limit; tahmin ayrı |
| I096 | düşük ışık testi | İlk ışık kontrollü; donanım koruması şart |
| I097 | Stop | STOP physical output command; fault latch bypass yok |
| I098 | ilk/son piksel | İlk/son piksel ile count/map kontrolü |
| I099 | wiring yardım | Wiring sınırı ve sigorta hakkında anlaşılır yerel yardım |
| I100 | otomatik tehlikeli pin tahmini | Board bilinmeden pin tahmini ve otomatik enable güvensiz |
| I101 | rol ayrımı | Admin/control/viewer/stream ayrımı; default deny |
| I102 | session expiry | Süresi dolmuş yetki ile mutasyon yok |
| I103 | origin kontrol | Cross-origin/Host kontrolü, DNS rebind savunması |
| I104 | CSRF savunma | Cookie auth varsa CSRF; WS handshake ayrı |
| I105 | rate limit | Burst/flood kaynak tüketimini sınırla |
| I106 | gizli veri maskeleme | Secrets log/URL/export dışı |
| I107 | fiziksel recovery | Ağ yokken güvenli fiziksel recovery; açık AP değil |
| I108 | session listesi | Aktif session revoke; kullanıcı ihtiyacı ve RAM ölç |
| I109 | yerel güvenilen HTTPS | Üretim yönetim için güvenilen TLS P0 veto; sertifika bypass yok |
| I110 | global admin unlock | Global unlock diğer istemcileri yanlış yetkilendirir |
| I111 | offline indicator | Offline ve stale state görünür, phantom success yok |
| I112 | last seen | Son doğrulama yaşı; clock domain açık |
| I113 | revision | Canonical revision; yanlış sıra/gap engeli |
| I114 | ACK | Accepted/applied/durable farklı |
| I115 | reconnect | Backoff+snapshot; yeni epoch eski command yok |
| I116 | epoch | Reboot state reset ayrımı, retry cache scoped |
| I117 | conflict dialog | Concurrent edit diff, destructive overwrite default yok |
| I118 | stream owner | Stream lease ve source görünür; OFF üstün |
| I119 | client listesi | Client listesi/role, privacy ve resource cap |
| I120 | offline güç komutu otomatik replay | Offline güç otomatik replay beklenmedik ışık açabilir |
| I121 | label | Her kontrol name/unit/role, AT |
| I122 | focus | Visible ve unobscured focus; modaldan restore |
| I123 | kontrast | Ölçülen token çiftleri, her gerçek state test |
| I124 | 44 px hedef | 44 CSS px ürün hedefi; WCAG AA min istisnaları ayrı |
| I125 | klavye | Bütün P0 görevleri keyboard, drag alternatifi |
| I126 | reflow | 320px reflow, 200% text ve zoom |
| I127 | reduced motion | Animasyon durdurma ve reduced motion; fiziksel flash ayrı |
| I128 | renk dışı status | Status metin+ikon; renge tek başına güvenme |
| I129 | screen reader preview özeti | Preview varsa nonvisual equivalent aynı sürümde |
| I130 | yalnız drag-drop | Drag-only WCAG erişim ve tek pointer engeli |
| I131 | TR | Türkçe doğal terim, uzun string ve i/İ testi |
| I132 | EN | İngilizce başlangıç locale; fallback |
| I133 | string ID | Hard-coded string yerine ID; schema ID çevrilmez |
| I134 | Intl format | Sayı/tarih/çoğul locale; canonical wire ayrı |
| I135 | uzun string reflow | Kırpılmayan hata ve form layout |
| I136 | RTL altyapısı | RTL ihtiyacında logical CSS; dil kapsamı ayrı |
| I137 | dil export workflow | Çeviri review ve missing key kontrolü |
| I138 | glossary | Teknik terim tutarlılığı; novice testi |
| I139 | community translations | Community katkısı kalite ve lisans review sonrası |
| I140 | runtime cloud çeviri | Runtime cloud çeviri yerel işlevi ve privacy bozar |
| I141 | checked save | Checked durable commit + readback; hatalı success yok |
| I142 | version schema | Versioned schema ve migration/unknown version reject |
| I143 | rollback | Last valid generation, old slot uyumu |
| I144 | quota uyarısı | Boş alan ve gerekli byte; kullanıcı taslağı korunur |
| I145 | explicit save | Slider anlık flash yazmaz, explicit save |
| I146 | backup | Kalıcı kullanıcı verisi olduğunda export/recovery P0 |
| I147 | restore diff | Restore diff, board/scope ve secrets; güvenli import P0 |
| I148 | draft export | Cihaz erişilemezse nonsecret taslağı export; local quota |
| I149 | scene import compatibility | Eski format dönüştürücü ayrı schema ve test |
| I150 | slider her adım flash write | Her slider adımında flash aşınması ve gecikme |
| I151 | gzip build | Build-time gzip; CPU/render rekabeti yok |
| I152 | hashed asset | Content hash ve asset/API epoch, OTA reload |
| I153 | bounded queue | Sınırlı bellek, kontrol önceliği |
| I154 | system font | Web font isteği yok, offline ve layout |
| I155 | coalesced slider | 20Hz aday, final ACK; load ve render testi |
| I156 | lazy advanced | İlk kontrol işlevini ağır editörden ayır |
| I157 | dynamic import | Gerçek bundle bölme faydası, request overhead ölç |
| I158 | worker | Worker browser CPU faydası; fallback ve memory cap |
| I159 | Brotli ölçümü | Brotli kazancı/çift kopya flash maliyeti ölçülmeden yok |
| I160 | runtime gzip | Runtime gzip gereksiz MCU CPU/heap |
| I161 | anlamlı hata kodu | Ne oldu/etki/sonraki eylem; durable errors |
| I162 | recovery page | Main bundle bozuksa minimal versioned shell |
| I163 | firmware sürümü | Build ID ve API capability, destek/rollback |
| I164 | API compatibility | Mismatch'te güvenli okuma/recovery, mutation yok |
| I165 | heap watermark | Free/min/largest internal+DMA ayrımı |
| I166 | FPS/dropped frame | Requested/delivered/drop ve frame zamanı |
| I167 | redacted export | Redaction, kullanıcı seçimi ve export limit |
| I168 | Wi-Fi RSSI | RSSI tek başına bağlantı kalitesi değil; sınıflandırma |
| I169 | storage capacity | Free/used/reserved, FS quota, write error |
| I170 | zorunlu telemetry | Zorunlu telemetry yerellik ve privacy veto |
| I171 | manual IP | mDNS başarısızsa adres ekle; identity teyidi |
| I172 | stable device id | UUID IP ve isimden bağımsız; collision |
| I173 | mDNS host | mDNS P0 network capability; browser scan değil |
| I174 | gateway discovery | Çoklu cihaz gerekirse gateway/native permission; opt-in |
| I175 | grup sahne | Grup uygulama partial/strict, timing gate |
| I176 | per-device result | Her cihaz sonucu, global phantom success yok |
| I177 | clock sync status | Monotonic/UTC uncertainty, senkron iddiası ölçüme bağlı |
| I178 | layout canvas | Virtual layout P2; fiziksel 1D mapping P0 |
| I179 | role per device | Device-specific auth; gateway trust boundary |
| I180 | browser UDP scan varsayımı | Browser genel UDP scan API varsayımı geçersiz |
| I181 | boot scene | Açılış sahnesi P0, safe output ve invalid time policy |
| I182 | timer | Basit yerel timer P0; browser kapanınca devam |
| I183 | schedule editor | Zamanlama editor P1; DST ve missing scene |
| I184 | timezone | Timezone explicit; RTC/NTP yoksa untrusted |
| I185 | automation owner | Manual/automation/stream owner; OFF üstün |
| I186 | HA integration | HA adapter opsiyonel, broker yoksa yerel devam |
| I187 | MQTT UI | MQTT credentials/ACL, retained set replay yok |
| I188 | dry run | Dry-run sonuç tahmini; fiziksel apply ayrı |
| I189 | conflict policy | Eşzamanlı rule conflict, hop limit, priority |
| I190 | bulut otomasyonu zorunlu | Zorunlu cloud otomasyon yerellik veto |
| I191 | edit/operate ayrımı | Edit ve operate ayrımı yanlış canlı değişimi azaltır |
| I192 | layer lock | Yanlış layer edit engeli; role ve lock scope ayrı |
| I193 | undo history | Non-destructive bounded undo; durable restore ayrı |
| I194 | A/B comparison | Kullanıcı karşılaştırması; sim/real farkı açık |
| I195 | asset import validator | Import byte/decode/format validation; dosya boyutu yeterli değil |
| I196 | capability cost badge | Capability rejection ve maliyet etiketi; ölçülmemiş kesin sayı yok |
| I197 | deterministic seed | Parity ve tekrar üretim; seed/version aynı |
| I198 | arbitrary uploaded JS | Arbitrary JS upload güvenlik ve kaynak sınırı ihlali |
| I199 | 3D dashboard dekorasyonu | 3D dekorasyon görev katkısı kanıtlanmamış, GPU maliyeti |
| I200 | marketplace ilk sürüm | İlk sürüm marketplace moderasyon, güvenlik, bakım yükü |

## Y. Araştırma kapanış sınıflandırması ve gerekli erişim
İlk talebin 10 başlığının her biri için uygulanabilir tasarım, erişilebilir kaynak, risk, hedef ve doğrulama yöntemi belgelenmiştir. Doküman araştırması **mimari karar girdisi olarak teslim edilebilir**. Sınırsız kaynak, her historical issue/PR, tüm proprietary UI etkileşimleri, gerçek kullanıcı sayıları veya sıfır hata garantisi ilk kaynak araştırmasının kanıtından çıkarılamaz. 100 GitHub issue ve 24 community örneği amaçlı taramadır; önceki önerilen 100 Reddit ve iki bağımsız kodlayıcılı çalışma gerçekleşmedi, bu sayı keyfi şekilde doldurulmayacak. Ayrıntılı kullanıcı etnografisi bağımsız test işi olarak kalır. İlk Deep Research tam metni erişilemediğinden birebir arşivlenmiş olduğu iddia edilmez.

| Kapanış kalemi | Masa başı teslim | Gerçek doğrulama için gereken |
|---|---|---|
| 28 WLED source/UX | stable web ve seçili Android/iOS audit, issue register | gerçek DOM ve tüm native görevler, pinned build |
| 29 Rakipler | 10 araç/ürün, docs ve task alt sınırları | aynı donanım sınıfında fiziksel görev ölçümü, sürüm kayıtları |
| 30 UI/IA | 32 ekran, ek flows, design tokens, 20 bileşen | wireframe prototip/AT ve gerçek kullanıcı |
| 31 Framework | eşdeğer fixture ve ölçüm yöntemi | npm/locked dependencies erişimi, izinli yerel browser |
| 32 Flash/CPU/RAM | analitik model, cross-gates | exact board/SDK, signed build, heap/CPU trace |
| 33 Preview | bounded queue, stage/format, model assertions | gerçek ESP32 + browser, mapping/optical calibration |
| 34 Studio | typed bounded design, limits and acceptance | prototype, renderer parity, task test |
| 35 Onboarding | safe flow, hardware capability ve fault policy | gerçek router/board, TLS pairing/rollback, electrical HIL |
| 36 PWA/accessibility | official standards, cache/permission, contrast checks | secure origin, browser/AT devices, user test |
| 37 Idea/QA | 200 candidate-specific rationales, 50 edge cases, 20 UX gates | independent review, empirical priority refinement |

**İlk gerekli dış girdi:** npm registry/locked dependency erişimi ve yerel HTTP/HTTPS test sunucularına izin veren geliştirici ortamı; kurum kısıtlarını atlatmadan. Bu erişim olmadan framework ölçümünün yapıldığı iddia edilemez. Sonraki fiziksel doğrulama için kesin ESP32 modül/board rev, flash/PSRAM, WS2812B lot/uzunluk, güvenli PSU/koruma ve çalışan firmware veya laboratuvar erişimi; gerçek görev/AT için katılımcı ve rakip cihaz/uygulama sürümleri; bağımsız uzman review. Kullanıcının yalnız araştırmayı arşivletmesi için başka işlem gerekmez. Tam deneysel doğrulama isteniyorsa bu girdiler gerekir. Kaynak araştırması açıkça sınırlanmış ve teslim edilebilir; fiziksel ve release gate'ler açık, hatasızlık garantisi verilmez. Bu dosya dışında araştırma/INDEX/nihai frontend değiştirilmedi.


---

# Altıncı tur — Son sürüm uyum denetimi ve doğrulama devri (2026-12-12)

Bu bölüm önceki Y kapanış sınıflandırmasını günceller; diğer araştırmalar değiştirilmez. Masa başı kapsam tasarım girdisi olarak tamamlanmıştır; üretim/deney doğrulaması dış ortam bağımlıdır. Yeni kanıt bulunmadan tekrar eden literatür taramasını yeni ölçüm gibi sunma.

## Z. Güncellenen disiplinler arası kararlar

Bu oturumda 08–17, 38–47, 48–57, 58–67 dosyaları tekrar getirildi ve güncellenen kapanış, test, güvenlik ve sürücü bölümleri incelendi. Okunan blob kimlikleri:

| Dosya | Blob | UI için yeni kabul koşulu |
|---|---|---|
| [08–17 firmware](08-17-firmware-architecture-performance.md) | 01ba850f451488235575b11586567ef8e969b0a3 | §19: LED lotuna özel timing profili, 1.30 µs nominal aday; kapasite hesabı backend authoritative, sabit 800 kbit/s UI varsayımı yok |
| [38–47 network](38-47-network-automation-integrations.md) | a7c1e42a159c5df303eb3574ac39f406e965f089 | §47.7–47.8: N23–N26, tek in-flight slider mutation, session revoke deny, OFF ayrı yüksek öncelik, WLED legacy WS sınırlamaları native v1'e taşınmaz |
| [48–57 hardware](48-57-hardware-electronics.md) | 55c9711ea9c9b9ed0998673907ecadcfefcc2ce2 | H17–H19: dal izolasyonu/backfeed, power-good/enable/fault latch, global+dal power admission |
| [58–67 security](58-67-security-reliability-quality.md) | 3f9a280d0e2f9c701f034000bf75c91a0dcbb95a | §29–32: OFF/PRECHECK/RUN/DERATED/FAULT_LATCHED; bağımsız donanım veto; OTA epoch ve mark-valid seçilen SDK davranışı; fiziksel doğrulama açık |
| [18–27 effects](18-27-effects-color-rendering.md) | 02b3c51da39a4926680510105df2ab41c2744d79 | önceki T snapshot'ından değişmediği dizin kaydıyla doğrulandı; renk/preview ayrımı korunur |

### Z.1. UI state / safety / timing önceliği

1. Normal OFF isteği, hardware fault shutdown, OE disable, rail disconnect ve optik olarak doğrulanmış karanlık **aynı olay değildir**. Ekran istenen state, applied state, hardware interlock ve doğrulanmış feedback'i ayrı göstermeli. Critical fault ile UI boot/restore/factory reset otomatik re-enable yapamaz; fiziksel arıza giderme ve yetkili reset gerekir. UI veya ağ işlemi gecikse bile donanım güvenliği veto eder. Fiziksel OFF isteğinin kuyruğu normal slider/stream trafiğiyle aç bırakılmaz (N26); tarayıcı kapatılmışsa fiziksel düğme bağımsız çalışmalıdır.
2. Sensor source, sample age, power-good, latch, heartbeat, branch fault, requested/effective brightness ayrı field. Basic sensorless profil ölçüm sunmaz. Advanced required sensor invalid ise inhibited. Safety fault sonrası eski lease/revision/queued frame ile yeniden ışık yakılmaz; rearm yeni generation ve açık yetkili işlem gerektirir. Sensor timeout örneği fiziksel trip SLA değildir.
3. Per-zone dal kapama, komşu dalın durumu ve feedback bilinmiyor ise açıkça gösterilir; UI "elektrik kesildi" sonucunu varsaymaz. H17–H18 gerçek ölçüm gerektirir; H19 software model gate'i H07 bağımsız korumanın yerine geçmez.
4. Pixel wire timing: dengeli eşzamanlı hatlar için teorik T_wire = 24 × bitPeriodUs × ceil(N/lanes) + resetUs. Asimetrik hatlarda max lane length, sequential çıkışta toplam süre kullanılır. Timing ve reset seçilen LED revizyon/lot datasheet ve driver tarafından onaylanır; 1.30 µs örneği bütün WS2812B'lere uygulanmaz. 350 µs reset varsayımıyla 1.25 µs ve 1.30 µs profillerinde tek hat 60 FPS teorik üst piksel sayısı sırasıyla 543 ve 522; 1000 piksel tek hat yaklaşık 32.95 ve 31.70 FPS; 4096 piksel sekiz dengeli eşzamanlı hat yaklaşık 63.65 ve 61.26 FPS. Render, DMA, interrupt, reset margin, driver channel availability ve zincir gecikmesi hariçtir. Sekiz eşzamanlı hat her SKU'da bulunmaz. UI bu sayıları "teorik tel sınırı" olarak etiketler, gerçek delivered FPS'yi ayrı ölçer. Ürün FPS garantisi yok.
5. Native slider: en fazla bir mutation in-flight; yerel draft ve authoritative revision ayrı. ACK accepted pending, applied commit; durable save ve TX completion ayrı. Yeni slider hedefi coalesce; final target yalnız geçerli epoch/revision ve yetkiyle gönderilir. Conflict/uncertain ack önce snapshot, kullanıcı etkileşimi bittiğinde eski offline hedef otomatik replay edilmez. Session revoke hem açık WS hem dedup cache path'te geçerlidir (N23–24).
6. OTA UI irreversible security epoch/anti-rollback değişimini sıradan firmware update ile aynı onay metninde saklamaz; eski slot eligible değilse rollback vaadi yok. SDK-specific mark-valid davranışı, signed image, boot health ve recovery önce doğrulanır.
7. WLED current documentation'da tek WS frame, heartbeat, coalescing, preview subscriber ve WSS sınırlamaları legacy uyumluluk problemidir. Native Luma TLS, bounded decoder ve multiple message/frame policy ile kendi contract'ını korur; uyumluluk modu üretim management güvenliğini zayıflatmaz.

### Z.2. Bu tur yeniden kontrol edilen web standartları

- [W3C WCAG 2.2](https://www.w3.org/TR/wcag/) ve [Dragging Movements](https://www.w3.org/WAI/WCAG22/Understanding/dragging-movements): klavye erişimi tek başına 2.5.7'nin single-pointer non-drag alternatifini sağlamaz. Zone, palette, timeline için numeric/text alanı ve tap-to-select/tap-to-place alternatifi; AT test planına ayrı satır.
- [Focus Not Obscured (Minimum)](https://www.w3.org/WAI/WCAG22/Understanding/focus-not-obscured-minimum): sticky header/bottom navigation, toast ve modal focus'u tamamen gizlememeli; focused control scroll into view ve farklı viewport/zoom.
- [Accessible Authentication (Minimum)](https://www.w3.org/WAI/WCAG22/Understanding/accessible-authentication-minimum.html): password manager ve paste destekle, bilişsel test dayatma, QR dışında erişilebilir eşleme alternatifi. Bu tasarım proof-of-possession ve trusted transport'u kaldırmaz.
- [MDN Writing WebSocket client applications](https://developer.mozilla.org/en-US/docs/Web/API/WebSockets_API/Writing_WebSocket_client_applications), [Monitoring bfcache blocking reasons](https://developer.mozilla.org/en-US/docs/Web/API/Performance_API/Monitoring_bfcache_blocking_reasons): pagehide sırasında connection/preview sonlandırma, pageshow ve persisted restore sonrası reconnect/snapshot; browser varyasyonu nedeniyle close event tek sinyal değil. visibilitychange ile preview yükü durdur; lifecycle event'lerine güvenerek kalıcı mutation veya fiziksel OFF teslim garantisi verme.
- [MDN Secure Contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [Using Service Workers](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API/Using_Service_Workers), [HTTP caching](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/Caching) ve [Cache API](https://developer.mozilla.org/en-US/docs/Web/API/Cache): localhost istisnası ESP32 private IP'ye otomatik uygulanmaz; worker cache güncellemesi explicit, auth/config/secret cache edilmez. Static immutable asset ve UI epoch/version politikası ayrı; PWA yoksa core local web çalışır.

### Z.3. Bu tur gerçekten çalıştırılan hesap ve soyut policy kontrolleri

Node v22.16.0. `node:assert/strict` kullanıldı. 8 boolean (power-good, fault, latched, requested, heartbeat, sensor-required, sensor-valid, old-lease) için 256 kombinasyon. Aşağıdaki örnek, truth-table expression ve ters unsafe predicate'i karşılaştırdı; cihaz kodu, concurrency, timing veya bağımsız safety circuit testi değildir. 256/256 beklenen sonucu verdi. Wire modelinde iki bitPeriod × dört lane count × altı pixel count = 48 örnek; finite positive FPS ve ceil lane alt sınırı kontrol edildi, ayrıca iki profilin 60FPS sınırındaki floor hesabı için dört eşik assertion geçti. Bunlar **308 model kontrol durumu**, 308 bağımsız ürün testi değildir. Q ve W'deki önceki 31 assertion ile birleştirip test coverage sayısı veya güvenilirlik oranı ilan edilmez.

Tekrarlanabilir minimal referans (üretim kodu değil; bu oturumda aynı ifadelerle çalıştırıldı):

```js
const assert = require("node:assert/strict");
for (let bits=0; bits<256; bits++) {
  const [pg,fault,latched,request,heartbeat,required,sensor,leaseOld] =
    Array.from({length:8},(_,i)=>!!(bits&(1<<i)));
  const permit=pg&&!fault&&!latched&&request&&heartbeat&&(!required||sensor)&&!leaseOld;
  const unsafe=!pg||fault||latched||!request||!heartbeat||(required&&!sensor)||leaseOld;
  assert.equal(permit,!unsafe);
}
for (const bitUs of [1.25,1.30]) {
  for (const lanes of [1,2,4,8]) {
    for (const n of [100,300,600,1000,2000,4096]) {
      const t=24*bitUs*Math.ceil(n/lanes)+350;
      assert.ok(Number.isFinite(1e6/t)&&1e6/t>0);
      assert.ok(t>=350+n/lanes*24*bitUs-1e-8);
    }
  }
  const cap=Math.floor((1e6/60-350)/(24*bitUs));
  assert.ok(24*bitUs*cap+350<=1e6/60);
  assert.ok(24*bitUs*(cap+1)+350>1e6/60);
}
```

### Z.4. Ortam denetimi ve somut teslim kapısı

Bu oturumda tekrar shell kontrolü: Node v22.16.0, npm 10.9.2, chromium PATH'te. npm cache listesi boş çıktı; `npm view preact version --fetch-retries=0 --fetch-timeout=5000` DNS EAI_AGAIN verdi. `idf.py`, `pio` PATH'te yok; /dev/ttyUSB* ve /dev/ttyACM* eşleşmesi yok. Önceki localhost erişim engeli bu tur tekrar denenmedi. Bu sınırlar gerçek framework build ve fiziksel benchmark sonucunun üretilemeyeceğini gösterir; GitHub belge erişimi test donanımı erişimi değildir.

**Somut dış girdi ve teslim koşulu:** kullanıcının yetkilendirdiği izole internet erişimli frontend build/test ortamı (npm paketleri veya doğrulanabilir pinned dependency cache, Node ve izinli local browser); sonraki aşamada kesin modül/board revizyonu, LED üretici part/lot ve maksimum lane/pixel hedefi, güvenli PSU/koruma ve çalışan prototip/HIL düzeneği. Gerçek karşılaştırmalı kullanıcı çalışması için test cihazları, uygulama sürümleri ve katılımcılar; bağımsız uzman denetimi için ayrı inceleyici. Bu girdiler olmadan gerçek build, DOM/AT, güç/latency/thermal, rakip görev süreleri veya sıfır hata iddiası yapılamaz.

Araştırma kapsamı: başlık 28–37'nin her biri tasarım önerisi, kaynak, risk ve test yöntemi içerir. 100 issue register, 24 community örneği ve 200 aday-özel gerekçe vardır. Tüm tarihsel kayıtlar, kapalı ticari uygulama internalleri, 100 Reddit örneklemi/ikinci kodlayıcı, ilk Deep Research tam metni ve tam bağımsız denetim yoktur; bunların eksikliği gizlenmez. Arşivleme aşaması tamamlanabilir, ancak deneysel çalışma ve release sign-off açıkça tamamlanmamıştır. Araştırma dosyasından başka dosya veya nihai frontend kodu değiştirilmemelidir. Kullanıcıdan yeni tasarım tercihi istemek yerine, tam deneysel kapanış talebinin ilk girdisi yetkili build/test ortamı erişimidir. Bu erişim yoksa çalışma durumu BLOCKED-ENV; sonraki somut adım yeni kanıtla ölçüm, tekrar belgeyi uzatmak değil.


---

# Nihai kapsam kararı — Kullanıcı kısıtlarıyla araştırmanın kapanışı
**Tarih:** 2026-12-12. **Araştırma durumu: COMPLETE-DESK-RESEARCH (tanımlanmış kapsamda tamamlandı).** Bu bölüm 0–37 ve A–Z arasındaki önceki araştırma kayıtlarını saklar; araştırma teslim durumu, frontend başlangıç tercihi, öncelik ve kullanıcıdan istenecek girdiler konusunda önceki kararların yerine geçer. Tarihsel ölçüm hedefleri sonuç olarak yorumlanamaz. Nihai frontend veya firmware yazılmadı.

## AA. Proje sahibinin açık kapsam kararı
Proje sahibi, npm paketlerine erişebilen ve yerel tarayıcı testlerine izin veren ek geliştirme ortamının, fiziksel ESP32/WS2812B ve çalışan prototipin, gerçek katılımcı/rakip cihaz erişiminin ve bağımsız uzman denetiminin bu araştırma için sağlanmayacağını bildirdi. Dolayısıyla bu dört koşul **araştırma teslim kriteri değildir**, araştırma engeli olarak tutulmaz ve kullanıcıdan tekrar istenmez. Önceki Y/Z.4'teki BLOCKED-ENV durumu bu araştırma için kapatılmıştır. Gerçek derleme/benchmark, DOM/AT doğrulaması, fiziksel ölçümler, katılımcı araştırması ve bağımsız review yapılmadı; bunlar geçmiş veya gelecek için yapılmış sayılmaz. Önceki Deep Research tam metni de erişilemedi; bağımsız oluşturulan bu rapor önceki metnin birebir arşivi değildir.

Bu karar yalnız **araştırma kapsamı** hakkındadır. Üretim yazılımının güvenli çalıştığı, elektriksel korumanın yeterli olduğu, WCAG 2.2 AA uyumluluğu, gerçek performans veya ticari ürünlerden üstünlük iddiası değildir. Fiziksel güvenlik interlock'ları, kimlik doğrulama, güvenli boot ve veri bütünlüğü gereksinimleri kaldırılmadı. Bu doğrulamaların hiç yapılmayacağı bir ürün profili için doğrulanmış üretim/release veya elektriksel güvenlik onayı verilemez. Araştırmanın kapanması ürünün onaylanması anlamına gelmez.

## AB. Nihai mimari tercih — Ek paket veya ölçüm ortamı gerektirmeyen başlangıç
| Karar | Seçilen yaklaşım | Gerekçe ve sınır |
|---|---|---|
| Frontend | Vanilla JavaScript (ES modules), semantik HTML, modern CSS, sistem fontu; bağımlılıksız kaynak | Preact/TS, Lit/TS ve Svelte/TS adayları bölüm 31'de korundu, ancak eşdeğer build karşılaştırması yapılamayacağı için npm tabanlı başlangıç zorunlu değil. Vanilla JS'nin en hızlı veya en küçük olduğu iddia edilmez. |
| Kod organizasyonu | state, transport, capabilities, views, components, i18n, preview ve persistence-adapter ayrı modüller | Global mutable state/innerHTML temelli monolit yerine tek state reducer ve dar modül sözleşmeleri; JSDoc tip belgeleri, runtime schema validation. TypeScript ve framework dönüşümü zorunlu değil. |
| Build | Önceden sıkıştırılmış, içerik hash'li statik asset; mevcut Python stdlib (gzip/hashlib/json) veya eşdeğer standart araçlarla deterministik manifest | Ek npm paketi, CDN, web font veya runtime compression yok. gzip mtime=0, sabit dosya sırası ve araç sürümü kaydı. Bu bir build yöntemi önerisi, üretim bundle ölçümü değil. |
| Flash | UI/recovery assets firmware slot ile sürümlü; kullanıcı sahnesi ve ayarları ayrılmış persistent storage | 80 KiB initial, 200 KiB P0, 15 KiB recovery, signed image ≤85% OTA slot hedefleri analitik bütçe; gerçek slot kapasitesi ilan edilmez. |
| Navigasyon | Kontrol / Efektler / Sahneler / Daha fazla; mobile-first; aktif cihaz/kapsam ve bağlantı görünür | 32 ekran şartnamesi esas; uzman ve admin ayarları ayrı, capability-gated. |
| Gerçek zamanlı durum | Native JSON API/WS, decimal-string uint64 revision+epoch, ayrı configRevision, bir in-flight slider mutation, bounded queue | Applied/durable/TX/optical anlamları ayrılır. Cihaz otoritesi; offline destructive replay yok. HTTP fallback yalnız izinli taşıma kanalında ve aktif görünümde. |
| Preview | Canvas 2D/1D; simülasyon ile dijital frame ve fiziksel uygulama ayrımı | 128 RGB×10 Hz +16 B header = 4000 B/s payload başlangıç modeli; 32×5 Hz degrade, queue=1, en çok 2 abone hipotezi. Capability gerçek sınırı belirler; optik eşleşme iddiası yok. |
| Onboarding | Fiziksel eşleme, cihaz başına secret, korumalı ağ, IP/QR fallback, trial config + rollback, güvenli çıkış profili | Browser-only güvenli pairing protokolü ve trusted management channel uygulama kararıdır. Plaintext admin üretim varsayılanı olmaz; donanım belirsizken otomatik pin/LED enable yok. |
| Erişilebilirlik | Native form controls, klavye, tek pointer non-drag alternatif, 44 CSS px ürün hedefi, metin+ikon, reduced motion | Tasarım kuralı, uygunluk sertifikası değil. Türkçe ve İngilizce; locale wire ID'den ayrı. |
| Offline / PWA | WAN yokken erişilebilir cihazla yerel web; cihaz erişilemiyorsa açık stale/draft durumu; service worker zorunlu değil | Secure origin olmayan IP'de SW/PWA garantisi yok. TLS güvenilirliği olmayan durumda hassas işlem engellenir; sertifika bypass yok. |
| Cihaz profili | Board/revision/capability descriptor zorunlu; Basic sensorless ve Advanced measured ayrımı | GPIO, lane, LED count, PSU, current cap, thermal limit uydurulmaz. Bilinmeyen profil riskli mutasyonları reddeder; 48–57/58–67 safety veto geçerli. |
| Studio/entegrasyon | P1 curated palette/playlist/advanced workflow; P2 bounded timeline, keyframes, mapping, multi-device, gateway/native shell | Kesin kapasite veya uyumluluk kanıtı olmayan özellikler çekirdek kullanıcı akışına zorunlu eklenmez. No arbitrary uploaded JS, no mandatory cloud/account/telemetry. |

Bu tercih kaynak ve proje kısıtı temelinde alınmış mühendislik kararıdır. Bölüm 31'deki Preact birincil POC/karşılaştırma şartı tarihsel olarak korunmuştur ama artık araştırma kapanışını veya başlangıç mimarisini bloke etmez. Gerçek build boyutu, gecikme, heap ve fiziksel FPS ölçülmemiştir. Ürün onayı veya performans karşılaştırması ancak gerçek kanıt oluşursa yapılabilir; bu araştırmanın yeniden açılmasının koşulu değildir.

## AC. Etkin fikir öncelikleri ve kapsam sadeleştirmesi
I001–I200 tarihsel satırları ve X'teki 200 tekil gerekçe korunmuştur. Aşağıdaki P1→P0 yükseltmeleri önceki R/C/HWUI kararlarını tek geçerli listeye dönüştürür. "P0 koşullu" bir özellik uygulanmışsa aynı sürümde zorunlu yatay gereksinim anlamındadır; örneğin stream veya restore yoksa olmayan özelliğin ayrı ekranı zorunlu değildir. P0 adayı bağımsız feature sayılmaz. I068'in hatalı safety regex skoru R'de düzeltilmiştir, P2 kalır. Diğer sınıflar G tablosundaki gibidir; bu son dağılım kullanıcı oylaması veya nicel ölçüm değildir.
| Aday | İşlev | Etkin sınıf | Gerekçe |
|---|---|---|---|
| I047 | çakışma uyarısı | P0 | Bölge çakışmasını reddet veya destekli davranışı açıkla. |
| I056 | scene diff | P0 | Sahne kapsamı ve değişiklik farkının görünür olması. |
| I075 | 1D mapping | P0 | Temel 1D çıktı eşleme ve kapsam gösterimi. |
| I098 | ilk/son piksel | P0 | İlk/son piksel düşük enerjili kontrollü eşleme testi. |
| I109 | yerel güvenilen HTTPS | P0 | Güvenli ürün yönetimi için güvenilen taşıma kanalı; HTTPS güveni veya eşdeğer doğrulanmış çözüm. |
| I118 | stream owner | P0 | Realtime giriş etkinse source ve lease sahibi görünür. |
| I129 | screen reader preview özeti | P0 | Önizleme sunuluyorsa görsel olmayan eşdeğer aynı sürümde. |
| I146 | backup | P0 | Kalıcı kullanıcı verisi varsa güvenli dışa aktarma/kurtarma. |
| I147 | restore diff | P0 | Geri yükleme sunuluyorsa kapsam, şema, kart ve değişiklik önizlemesi. |
| I167 | redacted export | P0 | Tanılama dışa aktarımı varsa veri maskeleme ve kullanıcı onayı. |
| I171 | manual IP | P0 | Yerel manuel IP/hostname erişimi, keşif başarısızlığına karşı. |
| I172 | stable device id | P0 | Cihaz kimliğinin IP ve görünen addan ayrılması. |
| I173 | mDNS host | P0 | Cihazın mDNS capability'si + manuel fallback; tarayıcı scan değil. |
| I181 | boot scene | P0 | Güvenli başlangıç sahnesi ve geçerli durum. |
| I182 | timer | P0 | Basit cihaz içi zamanlayıcı, geçerli saat koşuluyla. |

**Etkin aday sayısı:** 99 P0 (temel veya koşullu yatay gereksinim), 42 P1, 36 P2, 23 X; toplam 200. Tarihsel 84/57/36/23 sayıları geçersiz sayım değil, önceki revizyonun dağılımıdır. P0 kapsamı birleştirilerek şu ürün modüllerine ayrılır: güvenli bootstrap/recovery; bağlantı ve state store; temel kontrol; efekt kataloğu; zone/mapping; sahne ve kalıcı kayıt; basit cihaz içi timer; donanım güvenlik görünümü; tanılama; yatay erişilebilirlik/yerelleştirme/güvenlik/asset. P2 stüdyo ve eklentiler ilk sürüm zorunluluğu değildir. 23 X aday tekrar eklenmez.

## AD. Kanıt ve kabul: araştırma ile ürün doğrulaması ayrı
| Araştırma bölümü | Araştırma teslim sonucu | Ürün hakkında yapılamayan iddia |
|---|---|---|
| 28 WLED source/UX | stable web, seçili Android/iOS, issue ve source map | tüm dinamik davranışların denenmiş olduğu |
| 29 Rakipler | doküman temelli 10 araç/ürün, görev alt sınırı ve N/A | gerçek görev süresi, üstünlük veya kullanıcı tercihi |
| 30 Bilgi mimarisi | ekranlar, metin wireframe, bileşenler, kullanıcı senaryoları | gerçek kullanılabilirlik veya eksiksiz görsel uygulama |
| 31 Frontend | karşılaştırmalı nitel karar, Vanilla JS ES modules başlangıç | en küçük/en hızlı üretim bundle |
| 32 Kaynak bütçesi | flash/RAM/ağ modeli, asset ve cache sözleşmesi | gerçek hedef MCU'da ölçülmüş kaynak tüketimi |
| 33 Preview | üç mod, bounded sampling ve semantik sözleşme | optik doğruluk, gerçek FPS veya gecikme |
| 34 Studio | typed metadata, scene, bounded timeline tasarımı | çalışan timeline/renderer veya parity ölçümü |
| 35 Onboarding | kurulum ve hata akışları, güvenli profil/admission | fiziksel kartta çalışmış pairing veya elektrik güvenliği |
| 36 Offline/AT | web standartları, offline ayrımı, token kontrast hesapları | WCAG sertifikası veya tüm tarayıcılarda PWA desteği |
| 37 Fikir/QA | 200 özgül gerekçe, risk ve 20 UX hedefi | kullanıcı verisiyle doğrulanmış sıralama veya release onayı |

UX01–UX20, C01–C18, HWUI01–12 ve diğer disiplinlerdeki kabul kapıları tasarım hedefi olarak korunur; kullanıcı testi, HIL ve gerçek browser/build deneyleri araştırma kapsamında "NOT RUN / OUT OF SCOPE" olarak işaretlenir, "PASS" yapılmaz. SUS, task success ve p95/p99 gibi ölçümler sayı hedefi olarak kalır; yeni sahte sonuç üretilmez. 100 GitHub issue ve 24 ek community örneği amaçlı örneklemdir; bütün internet/kapalı kaynak ve temsili kullanıcı istatistiği iddiası yok. 100 Reddit hedefi, iki kodlayıcı ve bütün dinamik native/DOM akışları genişletmesi bu kapanışta zorunlu araştırma teslim koşulu olmaktan çıkarılmıştır. Bağımsız denetim yapılmadı; self-review bağımsız değildir.

## AE. Son belge bütünlüğü kontrolü ve kapanış
Bu güncelleme sırasında GitHub'dan mevcut rapor yeniden getirildi ve JavaScript ile başlık/ID eşleşmeleri kontrol edildi: 28–37'nin 10 benzersiz başlığı, G'de 200 benzersiz aday ve X'te birebir 200 gerekçe, S01–S32, E01–E50, UX01–UX20, HWUI01–HWUI12; 15 öncelik değişiminin tamamı mevcut P1 kayıtlarıyla eşleşti ve etkin sınıf toplamı 200. Bu **belge yapısı kontrolüdür**, gerçek ürün testi değildir.

**Son karar: Tanımlanmış, kaynak temelli araştırma kapsamı tamamlandı; kullanıcıdan beklenen araştırma girdisi veya onayı yoktur.** Önceki dört dış koşul araştırmayı tekrar açmak için talep edilmez. Hatasızlık mutlak olarak kanıtlanamaz; bilinen sınırlamalar burada açıkça sınıflandırılmıştır. Yeni araştırma isteği veya önemli yeni kanıt olmadıkça sırf sayfa/issue sayısını artırmak için rapor uzatılmaz. Yalnız bu araştırma dosyası güncellenir; diğer disiplinlerin belgeleri, INDEX ve nihai uygulama kodu değiştirilmez.
