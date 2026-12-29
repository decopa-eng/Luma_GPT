> **V5 entegrasyon notu:** Bu kullanıcı onaylı efekt vizyonu korunmuştur. Genel çift hedef uyarlaması artık [V5 baseline](DUAL_PLATFORM_BASELINE.md), [92 konu denetimi](DUAL_RESEARCH_AUDIT.md), [kaynak bütçeleri](DUAL_RESOURCE_BUDGET.md) ve [test planı](DUAL_PLATFORM_TEST_PLAN.md) ile kayıtlıdır. Aşağıdaki "ayrı iş akışı" ve HW394 referansları tarihsel bağlamdır; aktif kaynak/pin/flash/CPU sözleşmesi V5'tir. İki örnek wire modeli cihaz ölçümü değildir; V5 ihtiyatlı kabul modelini kullan. [Orijinal efekt kaydı](https://github.com/decopa-eng/Luma/blob/2f99b1c98350f741a6380e9639aa103c07bedf05/docs/research/LUMA_EFFECT_ENGINE_VISION.md).

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

# Luma — Efekt motoru ve Effect Studio ürün vizyonu

Tarih: 2026-12-13. Durum: **kullanıcı tarafından onaylanan ürün yönü; teknik uygulama ve eşikler koşullu tasarım önerisi.** Üretim kodu, cihaz testi ve benchmark: NOT RUN. Kaynak: 13 Aralık WLED/Luma sohbetindeki efekt mimarisi önerisi ve kullanıcının GitHub'a işleme onayı; önceki iki eşit donanım hedefi kararı. Bu kayıt yeni bağımsız araştırma veya yenilik/patent iddiası değildir.

## 1. Kapsam ve karar önceliği

Tek ürün, ortak efekt kütüphanesi ve kaynak kodu, tek ESP-IDF `esp32` hedefi ve iki ayrı fiziksel kart profili: ESP32-D0WD-V3 DEV-01 rev3.1 ve DEV-02 rev3.0 (ADR0080). Her ikisi 4 MiB flash, nominal 520 KiB SRAM, PSRAM zorunlu değil; FPU/ikinci çekirdek ortak algoritma şartı değil. Saat/çekirdek/SRAM gerçek kullanılabilir bellek ya da benchmark değildir. Her iki kartın PCB/pin haritası henüz doğrulanmadı. 1D WS2812B şerit ve INMP441 yerel opt-in capture; 2D/3D/matrix/HUB75 kapsam dışı. Full/Lite ayrımı yok. Aynı efekt ID'leri, parametre semantiği, görsel karakter, preset formatı, web deneyimi ve kalite hedefleri; gerçek LED/FPS/katman kapasitesi ölçüme göre değişebilir. İki kartın ortak güvenli minimumu esas alınır, donanıma özel optimizasyon aynı işlevin uygulamasıdır.

WLED'nin iki kartta sorunsuz çalıştığı kullanıcı gözlemidir; sürüm, ayar ve test koşulları kayıtlı değildir. Luma için karşılaştırma tabanı, sayısal ölçüm değil. WLED'de zaten bulunan blend, metadata ve audio palette özellikleri özgünlük iddiası olarak pazarlanmaz. Başarı: estetik, kişiselleştirme, akıcılık, kaynak verimliliği, güvenilirlik ve aynı koşullarda WLED düzeyinde veya daha iyi ölçülebilir davranış; kanıtsız üstünlük yok.

Bu belge [18–27 araştırmasının](18-27-effects-color-rendering.md) ürün sentezidir; tarihsel araştırma korunur. Efekt kapsamı bakımından tek hedefli HW-394 varsayımı ve S3/2D önerileri geçersiz; [HW394_BASELINE](HW394_BASELINE.md) içindeki güvenlik, maintenance barrier, kaynak admission ve klasik ESP32'ye özgü teknik bilgiler korunur. Eski C3 araştırması tarihsel taşınabilirlik kaydıdır. Aynı SoC olsa da RMT kaynakları, pinler, heap ve kart güvenliği otomatik olarak doğrulanmış sayılmaz. Projenin 01–92 çapraz donanım revizyonu ayrı iş akışıdır.

## 2. Ürün bileşenleri

| Bileşen | Rol | Sıra |
|---|---|---|
| Luma Effect Engine | Monotonic zaman, prosedürel 1D algoritmalar, segment başına durum, kayıt | P0 temel; P1 genişleme |
| Luma Color Engine | Linear RGB, palet, interpolasyon, kalibrasyon, parlaklık, güç | P0; algısal palette bake P1 |
| Luma Audio Engine | INMP441 ortak feature snapshot ve modülasyon | P0 yerel temel; ileri tempo P2 |
| Luma Composer | Katman, maske, opacity, blend, geçiş | P1 koşullu |
| Luma Signature | Kendine ait görsel karakter ve iyi varsayılanlar | P1 katalog genişleme |
| Luma Effect Studio | Tarayıcıda no-code düzenleme, önizleme, sınırlı çalıştırma formatı | P2, F27/A22 kapısına bağlı |

P0/P1/P2 sırası mevcut [özellik kararları](FEATURE_DECISIONS.md) ve [yol haritası](DEVELOPMENT_ROADMAP.md) ile uyumlu tutulur. İleri işlevler iki hedefte birlikte kabul edilir; P2 fikirleri henüz MVP teslim taahhüdü değildir.

## 3. Katalog ve görsel dil

Kalite sayının önünde. İlk kararlı sürüm için **100 aday** (zorunlu sürüm koşulu değil); ilk 10–15 temsilî efektle motoru ölç, sonrasında katalog büyüt. Sadece renk değiştiren kopyaları ayrı algoritma sayma. Her efekt belirgin hareket/estetik amaca, açıklanabilir parametrelere ve sakin/güvenli varsayılana sahip olmalı.

| Kategori | Aday adet | Karakter ve örnekler |
|---|---:|---|
| Klasik/temel | 20 | solid, gradient, chase, wipe, breathing |
| Atmosferik | 15 | Aurora, Nebula, Ocean, Mist, Moonlight |
| Sinematik | 10 | Event Horizon, Solar Flare, Eclipse, Gravity |
| Organik/fizik | 15 | Ember, Liquid Fire, Lightning, Bioluminescence |
| Fütüristik | 10 | Cyber Pulse, Quantum, Warp Drive, Plasma |
| Parçacık | 10 | Fireflies, Stardust, Meteor Shower, Sparks |
| Müzik reaktif | 15 | Bass Impact, Spectrum Flow, Rhythm, Harmonic |
| Minimalist | 5 | Silk, Velvet, Soft Breath, Warm Glow |

Dinamik geometrik 1D dalga/girişim (Interference, Oscillation, Wave Fusion) ayrıca filtre/etiket olabilir; toplamı şişirmez. 2D uzamsal simülasyon yok. Lightning ve hızlı darbeler düşük yoğunlukta/opt-in; konfor sınırı, reduced-motion alternatifleri ve karanlık/kapalı durum öncelikli. Efekt ölçeği normalize konum ve kullanıcı ölçek parametresiyle farklı şerit uzunluklarında anlamlı kalır.

### 3.1 Signature adayları

| ID (taslak) | İsim | Görsel davranış / algoritma çekirdeği |
|---|---|---|
| aurora-borealis | Aurora Borealis | Yumuşak noise/dalga alanı, birden fazla hareketli renk lobu |
| living-ember | Living Ember | 1D ısı difüzyonu ve seed'li köz doğumu/sönümü |
| liquid-silk | Liquid Silk | Düşük frekanslı akış ve algısal palet |
| gravity-field | Gravity Field | Sınırlandırılmış 1D çekim/itme parçacıkları |
| quantum-entanglement | Quantum Entanglement | Faz ilişkili ışık kümeleri; fizik iddiası değil |
| event-horizon | Event Horizon | Merkeze çekilen sıklaşan hareket |
| ocean-dynamics | Ocean Dynamics | Birkaç yavaş dalganın süperpozisyonu |
| bioluminescence | Bioluminescence | Yumuşak, seed'li organik darbeler |
| solar-storm | Solar Storm | Birikim, salınım ve güvenli envelope patlamaları |
| harmonic-flow | Harmonic Flow | Ses bantlarıyla modüle akış |
| bass-gravity | Bass Gravity | Bass olaylarıyla hız/ivme modülasyonu |
| cosmic-dust | Cosmic Dust | Bounded yıldız tozu parçacıkları |
| photon-trails | Photon Trails | Zamana bağlı iz sönümü ve hareket |
| chromatic-interference | Chromatic Interference | Renkli 1D dalga girişimi |
| adaptive-atmosphere | Adaptive Atmosphere | Opt-in ses enerjisine göre sakin/dinamik sahne |

Önerilen ilk 15 temsilci: solid, gradient, breathing, chase, Aurora Borealis, Living Ember, Liquid Silk, Gravity Field, Ocean Dynamics, Bioluminescence, Cosmic Dust, Photon Trails, Chromatic Interference, Harmonic Flow, Bass Gravity. Bu liste prototip sıralaması önerisi; implement edilmiş efekt değildir. Katalog ID'leri kesinleşmeden sürüm sözleşmesi ve isim çakışması denetimi yapılır.

## 4. Paylaşılan animasyon çekirdeği

Tekrarlanan algoritma yerine sinüs/osilatör, seed'li PRNG ve noise, bounded parçacık havuzu, 1D fizik (hız/sürtünme/çekim), 1D ısı yayılımı, gradient, envelope/easing, feedback/trail, girişim, spatial mapping ve audio mapping. Karmaşık etkiler ancak maliyeti ölçüldükten sonra. Parçacık ve state üst sınırı; tüm çiftler arası O(P²) işlem yerine bounded komşuluk veya alan yaklaşımı. Çözünürlük ve oktav/adım sayısı admission ile sınırlı. Doğruluk referansı float; hedefte Q16/LUT/saturating arithmetic yalnız hata, görsel fark ve performans karşılaştırmasıyla kabul. Ortak algoritma FPU/SIMD veya ikinci çekirdeğe bağımlı olmasın; backend optimizasyonu ölçümle kabul edilir.

Render akışı:
1. State owner: immutable scene snapshot + monotonic timestamp + ortak audio snapshot.
2. Animasyon: frame-uniform hesaplar, bounded state update; saf efektler absolute time, fizik fixed-step + capped catch-up, atılan adım telemetrisi.
3. Efekt: segment kapsamındaki normalize koordinat, seed, parametreler; tek başına GPIO/RMT/I2S/Wi-Fi/flash çağrısı yok.
4. Composer: sabit sırada, explicit coverage/overlap/mask/opacity, linear RGB.
5. Renk: palette/working space, crossfade, physical mapping, kalibre dönüşüm; master brightness/güç sınırı ve güvenli quantization.
6. HAL: immutable TX buffer, finite queue/latest-wins, completion ack, ayrı driver backends. RMT transferi bitmeden buffer reuse yok.

Kapalı/güç/koruma durumları tüm efekt ve geçişleri ezer. Frame başına malloc/free, bloklayan bekleme, log fırtınası, NVS yazımı ve ağ erişimi yok. Render yetişmezse yarım kare gönderme; son güvenli kare veya tanımlı safe-off policy, bounded backlog. Adaptif kalite sessiz özellik kaybı değildir; görünür telemetri, kararlı histerezis, aynı preset semantiği.

### 4.1 Efekt metadata/ABI

Kalıcı string ID, şema/algoritma sürümü, ad/kategori/etiketler, parametre type/unit/default/min/max/step, palette, seed, minimum LED, audio bindings, deterministik flag, state/scratch bütçesi, O(N)/O(P) maliyet ve geçiş semantiği. Compile-time kayıt ve CI'da benzersiz ID; iki hedefte eşdeğer katalog. Init/prepare(state allocation) → reset → update/render → release. Scene mutation sadece frame sınırında; validation/admission başarısızsa önceki güvenli sahne korunur. Preset migration sürümlü, bilinmeyen ID/parametre/NaN/Inf/overflow atomik reddedilir veya belgeli güvenli fallback; import kod çalıştırmaz.

## 5. Composer ve renk motoru

Örnek sahne: Aurora taban (normal) + Stardust (screen) + Bass Pulse (additive). Normal source-over/alpha, add light, screen, multiply, maximum, masking; hepsi semantik, saturation, alpha ve sıraya duyarlı. Başlangıçta tek composite tampon, katmanları sırayla sample/tile işle; her katmana tam RGB framebuffer ayırma. P1 için 2–3 katman örnek, maksimum sayı ancak her iki hedefte ölçüm/admission; grup izolasyonu ve history buffer ayrıca maliyet. Mask opacity bir kez uygulanır, transparent black ile opaque black ayrıdır. Crossfade interruption son tamamlanmış frame tahmininden; pre-brightness/pre-power domain. Çıkış akımı physical fan-out dahil hesaplanır, gerçek elektrik koruması yerine geçmez.

RGB/HSV kullanıcı girişleri, açık linear RGB çalışma alanı, palette interpolation, gamma/transfer bir kez ve doğru yönde. OKLab/OKLCH palet üretimi/editleme tarayıcıda veya hazırlıkta, gamut map ve LUT bake; per-pixel per-frame OKLab yok (F39). Nominal sRGB önizleme gerçek LED gamutu/optik ölçüm değildir. RGB16 adayı ve RGB8 TX, kesin format profil ölçümüne bağlı. Dithering yalnız P2, düşük parlaklık flicker/akım doğrulaması; FPS düşükken otomatik kalite varsayımı yok. Sayısal referans ve blend denklemleri 18–27 §18/22/26 ve Ek G/H.

## 6. Merkezi ses modülasyonu

INMP441 → I2S RX DMA → tek DSP motoru → timestamp/validity/epoch içeren immutable feature snapshot → bütün efektlerin ortak modülasyon girdileri. Her efekt için ayrı FFT yok; PCM yerel kalır, kullanıcı açık onayı olmadan capture yok. Sessizlik/mute/gap/stale veri için yumuşak decay ve güvenli normal animasyon; kapalı mikrofona sahte ses uydurma yok.

| Feature | Örnek hedef parametre |
|---|---|
| Bass/fast envelope | Parlaklık, genişlik, hız/ivme darbesi |
| Mid | Hareket hızı |
| Treble | Kıvılcım yoğunluğu |
| RMS | Genel enerji |
| Beat/BPM | Olay tetikleme/faz (P2, confidence ve yanlış algı testleri) |
| Spectral centroid | Renk sıcaklığı/palet konumu |
| Spectral flux | Olay/efekt değişimi |
| Sessizlik | Yumuşak bekleme |

Mapping: kaynak feature + gain + clamp + attack/release + invert/curve + hedef parametre, finite numeric limits; kullanıcı düzenlenebilir. F04/05/23/A04–06 P0; F29/A23 tempo P2. DSP ayrıntıları [78–92](78-92-inmp441-i2s-dsp-audio-reactive.md). FFT boyutu, hop, band ve Q-format iki kart için benchmark; float ve fixed point karşılaştır, donanım desteği yok diye özellik kaldırma.

## 7. Effect Studio ve web deneyimi

Metadata driven kontroller: Speed, Energy, Scale, Smoothness, Brightness, Palette, audio enable/sensitivity; efekte özel birim/semantik. Örnek Aurora başlangıç preset (taslak yüzde değerleri): speed 45, energy 70, scale 40, smoothness 85, brightness 80, aurora palette, audio off, sensitivity 60. Palet örnekleri (sRGB kod hex): aurora #10265B/#19AF8C/#5F41D2, ember #260203/#D22103/#FFB423, ocean #030F41/#0F64E6/#37E6C8, cyber #14043A/#C314D2/#00D7FF, silk #321511/#B97050/#FFDCAD. Kullanıcının sohbet önizlemesindeki etkileşimler ürün varsayılanı değildir. Önizleme simüle edilir; gerçek ses veya ESP32 performansı ölçülmüş sayılmaz.

P0/P1: yerel tarayıcıda 1D önizleme, preset JSON, undo/reset, açıklanabilir parametreler, offline, erişilebilir ve mobil tasarım. Device telemetry preview A15 sınırları korunur (32 örnek × 5 Hz başlangıç), tarayıcıdaki simülasyon daha yüksek FPS olabilir; önizleme gerçek optik çıktı değil. P2: kullanıcı kod yazmadan katman/renk/particle/audio mapping düzenler, kaydeder, paylaşır. Typed 1D DAG/finite instruction sequence; cihaz authoritative validation, finite nodes/edges/depth/ops/layers/state/payload, no arbitrary loops/recursion/eval/native plugin/network/file access, no JIT. Feedback yalnız explicit bounded delay state, same-frame cycle reddedilir. Graph unknown version, invalid types, overflow, NaN/Inf, malicious import, resource oversubscription reddedilir. Graph limits iki hedefte ölçüm sonrası; eski S3 örnek tavanı kopyalanmaz. F27/F33/A22/F37 bağlayıcı. Cloud/AI zorunluluğu veya arbitrary script runtime yok.

## 8. Kaynak ve zaman bütçesi

Analitik WS2812B model (800 kbit/s nominal, RGB24, örnek 300 µs reset; gerçek lot/timing farklı olabilir; HW394 baseline 350 µs ihtiyatlı örneği ayrıca korunur): T_wire(ms) = 0.03 × N + 0.30; FPS_wire = 1000 / T_wire. Seri toplam = T_render + T_wire + diğer yük; örtüşmeli pipeline ancak immutable buffer ve ölçülen worst-case ile. RGB8 çift TX = 6N bayt; RGB16 composite = 6N ek; history/transition, state, DMA, RMT, SDK, network ayrı. Aşağıdaki değerler hesap, cihaz testi değil.

| N | Wire ms | Wire-only FPS | TX 2× RGB8 B | + RGB16 composite B (toplam) |
|---:|---:|---:|---:|---:|
| 100 | 3.30 | 303.03 | 600 | 1200 |
| 300 | 9.30 | 107.53 | 1800 | 3600 |
| 500 | 15.30 | 65.36 | 3000 | 6000 |
| 1000 | 30.30 | 33.00 | 6000 | 12000 |
| 1500 | 45.30 | 22.08 | 9000 | 18000 |

300 LED @60 FPS seri modelinde 3 ms render varsayımıyla 4.37 ms kalan süre, Wi-Fi/I2S/ISR/driver overhead hariç. 1000 LED @30 FPS'de yalnız wire sonrası 3.03 ms. Gerçek hedef FPS, p95/p99/max render+jitter, driver waveform, missed deadlines, heap/DMA largest block ve stack ölçümüne bağlı. 100/150/300 başlangıç test ölçekleri; 1000 isteğe bağlı; tüm uzunluklar için garanti yok. 40 KiB internal reserve, 24 KiB largest block ve A25 ölçütleri ilk planlama kapıları; Her iki kart üzerinde ayrı bütçe ve kanıt gereklidir. 4 MiB signed A/B slot tavanı hedef bazında partition generator/build ile doğrulanır; efekt registry ve compressed web assets map/size raporunda ayrı takip edilir. Katalog büyütme flash/heap/CPU kapısını aşamaz. RMT non-DMA kaynak ve Wi-Fi/I2S eşzamanlı ISR riski iki hedefte ayrı ölçülür; FPS azaltmak bozuk bit zamanlamasını otomatik düzeltmez.

## 9. Kalite ve teslim kapıları

| ID | Kontrol | Durum |
|---|---|---|
| E01 | Her iki target build; effect registry/ID, schema ve preset round trip parity | NOT RUN |
| E02 | Seed + time golden frames; Q16/float oracle, wrap, saturation, min LED, normalizasyon | NOT RUN |
| E03 | Frame-rate independent phase/physics, bounded catch-up, transition interruption | NOT RUN |
| E04 | Blend/mask/alpha/linear/gamut/power doğruluğu, master-off override | NOT RUN |
| E05 | Render p50/p95/p99/max, frame pacing/jitter, 100/150/300 LED; aynı preset iki hedef | NOT RUN |
| E06 | RMT waveform, sıfır gözlemlenen corrupt frame; INMP441 + Wi-Fi + render stres, A02/A04/A25 | NOT RUN |
| E07 | Audio stale/mute/gap, FFT doğruluk/gecikme, feature modulation, privacy A05/06 | NOT RUN |
| E08 | Heap/largest DMA/stack/flash map, no frame alloc, 24h soak; güvenli maintenance barrier | NOT RUN |
| E09 | Preset/graph fuzz; bounds/cycles/invalid data, atomic reject, no native code | NOT RUN |
| E10 | Web preview parity (belgeli tolerans), erişilebilirlik, kullanıcı renk/konfor gözlemi | NOT RUN |
| E11 | WLED karşılaştırması: aynı MCU/LED/mic lot, sürüm/build, power, efekt/ses/Wi-Fi koşulları; 1h stress ve 24h soak | NOT RUN |

A02, A03, A04–06, A14–15, A21–23, A25–27 ve 18–27 Ek C ayrıntıları korunur. Toleranslar ve minimum ortak kapasite ölçüm öncesinde açık test protokolünde sabitlenir; sonuca göre eşik gevşetme yok. WLED karşılaştırmasında ortalama FPS tek ölçüt değildir; görsel benzerlik için eşdeğer iş yükleri seç, ölçüm/ham artifact hash, SDK/firmware commit ve donanım/lot, seed, senaryo, ortam, PASS/FAIL/NOT RUN/NA gerekçesi kaydet. Sıfır gözlemlenen reset, leak, istenmeyen flicker hedefleri tanımlı test süreleri için; mutlak garanti değil.

## 10. Uygulama sırası ve açık kararlar

1. G1/G2a: effect ABI, linear color reference, scheduler ve resource admission, iki hedef derleme matrisi; SDK pin ve board profilleri tamamla.
2. G2b/G2c: donanım tanılama, güvenli HAL, baseline solid/gradient ve local DSP. P0 kabul koşulları iki kartta aynı. Her kart için pin ve güç doğrulanmadan otomatik çıkış yok.
3. G3: 10–15 temsilî efekt ile ortak motorun kalite/performans sınırlarını ölç; P0 release gates korunur; ileri prototipler ayrı.
4. G4: Signature katalog, curated palettes, bounded Composer, audio mappings ve metadata/SDK; katalog artışı her iki hedefte gate geçtikçe.
5. G5: Effect Studio typed graph, keyframe/tempo/dithering yalnız ölçüm, güvenlik ve UX kanıtıyla; iki platformda eşit özellik, farklı ölçülmüş fiziksel limitler açık.
6. 100 efekt önerisini gerçek katalog kabulüyle yeniden değerlendir; sayıyı tutturmak için kaliteyi düşürme.

Açık: bağımsız fiziksel pin/board doğrulaması, her iki kartın gerçek heap, WS2812B lot ve güç, INMP441 lot, SDK/partition/build, RMT/FFT performansı, gerçek UX/optik ölçüm, güvenlik ve lisans kapıları. Önceki sohbetin tarayıcı mockup'ı firmware değildir; burada tasarım ve parametre sözleşmesi kaydedilir, uygulama kodu yazılmaz. Kullanıcı cihazına flash/eFuse işlemi yapılmaz; ham yedek/cihaz kimlikleri depoya konmaz.

## 11. İlgili kaynaklar ve izlenebilirlik

- [18–27 görsel efekt araştırması](18-27-effects-color-rendering.md), özellikle §18–27 ve Ek A/C/G/H: algoritmalar, formüller, referans kaynak/testler (tarihsel kapsam ayrı).
- [04 WLED efekt ve usermod](04-wled-effects-usermods.md), [78–92 DSP](78-92-inmp441-i2s-dsp-audio-reactive.md), [28–37 UX](28-37-ui-ux-web-application.md), [özellik kararları](FEATURE_DECISIONS.md), [kabul](ACCEPTANCE_CRITERIA.md), [risk](RISK_REGISTER.md), [yol haritası](DEVELOPMENT_ROADMAP.md).
- [WLED v16.0.1 kaynak ağacı](https://github.com/wled/WLED/tree/v16.0.1), [Espressif ESP32 RMT](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/rmt.html), [ESP32-C3 RMT](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/rmt.html), [OKLab](https://bottosson.github.io/posts/oklab/), [W3C Compositing](https://www.w3.org/TR/compositing-1/). Bu turda dış kaynaklar yeniden denetlenmedi; mevcut raporların referansları ve sonraki doğrulama giriş noktalarıdır. Kod/algoritma lisans ve SBOM incelemesi uygulama öncesi.

LMA registry/contract: [module catalog](../architecture/MODULE_CATALOG.md), [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md). Shared firmware/web/HA effect catalog; canonical wire names, stable IDs, localized UI separate. Composer P1 and Studio P2 unchanged; HA P0 light/preset.

Cross-audit: basic bounded noise belongs to P0 F03/A21; advanced particles/noise P1 F26. Color/geometry/power safety remains P0, composer-specific and graph-specific E04/E09 only as applicable to shipped P1/P2 scope. E11/A27 matched WLED required for final owner quality qualification on both; positive superiority additionally needs measured positive evidence. Normal reference 300/60 <0.1% misses; ≥55 only explicit degraded floor. [Decision authority](../architecture/DECISION_AUTHORITY.md).
