> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/68-75-product-strategy-innovation.md).

# 68–75 — Luma ürün stratejisi, inovasyon ve özellik seçimi
Tarih: 2026-12-12. Araştırma girdisi: Luma main `f27c464527f3f4c56a26d5874e6b258290cf3aef`. Durum: kaynak temelli tasarım/karar önerisi; üretim onayı veya uygulanmış firmware değildir.

## Yöntem ve kapsam
Önceki 14 araştırma dosyası (01–07, altı 08–67 grup, 78–92) GitHub'dan sabit HEAD üzerinden alındı; başlıklar, karar/kapanış ve ilgili teknik sözleşmeler incelendi. Önceki tüm ham kaynakları veya her satırı bağımsız doğruladığımız anlamına gelmez. Bu çalışma eski sohbet raporunun birebir kurtarılması değil, eksik ürün araştırmasının yeni yürütülmesidir. Bağımsız kullanıcı görüşmesi ve rakip donanım ölçümü yapılmadı; kullanıcı profilleri hipotez. Hedef: mevcut ESP32+WS2812B+INMP441, yerel ve güvenli çalışma, gereksiz karmaşıklık yok. [76 denetim](76-independent-technical-audit.md), [77 blueprint](77-LUMA-MASTER-BLUEPRINT.md), [kararlar](FEATURE_DECISIONS.md).

## 68. Güvenli WLED'den geçiş
WLED resmi [settings](https://kno.wled.ge/features/settings/), [presets](https://kno.wled.ge/features/presets/) ve [JSON API](https://kno.wled.ge/interfaces/json-api/) sayfaları JSON backup/preset, command ve sürüme bağlı palette ID davranışını gösterir. WLED zaten iyi bir preset/backup sistemi sunar. Luma'nın farkı güvenli preview ve sürüm bilinçli, sınırları açık import olabilir.
| Girdi | Yaklaşım | Neden / sınır |
|---|---|---|
| on, bri, RGB col | statik, strict tip ve 0..255 | renk uzayı/gamma farklılığı optik eşleşme değildir |
| start/stop, id | half-open aralık, target capability, stable new ID | WLED sayısal slot Luma kimliği değil |
| fx=0 | bilinen v16 Solid için aday | farklı fork/sürüm fixture şart |
| fx, pal (diğerleri) | sürüm+build effect/palette kataloğu ve semantik eşleme | dinamik ID ve özel palette; isim benzerliği tek başına yeterli değil |
| sx/ix, c1..3, transitions | parametre birimi/semantik eşleşme varsa explicit dönüşüm | sayı aynı olsa da davranış farklı |
| playlist/preset refs | iki geçişli kimlik eşleme, dangling/cycle kontrolü, dry run | hiçbir command çalıştırılmaz |
| win/http macros, random fx, per-pixel i | review/reject başlangıçta | imperative/dynamic command, otomatik ağ erişimi yok |
| cfg hardware/LED/pin/power | yalnız okunur öneri; yeniden donanım admission | eski pin ve güç limiti yeni kartta güvenli değil |
| wsec, password, MQTT/OTA secrets | import dışında | yeniden provisioning, log/export redaction |

UX: kullanıcı orijinal WLED backup'ını cihaz dışında saklar, firmware'i değiştirmeden export eder. Luma import dosyasını yerel tarayıcıda sınırlı parse eder, cihaz da independently validate eder. Upload max başlangıç 64 KiB, max 8 segment/64 preset aday (capability daha düşük olabilir); daha büyük dosya otomatik kesilmez. Duplicate key, UTF-8, depth, unknown key, integer range, malformed JSON kontrolü. ID eşleme tablosu ve missing effects listesi. Preview kategorileri EXACT SEMANTIC / APPROXIMATE / UNSUPPORTED / UNSAFE; kullanıcı seçmeden hiçbir değişiklik olmaz; staging, validate, explicit confirm, transactional commit, previous generation restore. Güvenli önizleme cihazı enerjilemez. Orijinal backup değiştirilmez; Luma state undo, WLED firmware'e geri dönme garantisi değil. Başka cihaza otomatik HTTP istekleri, pin aktivasyonu, parola taşıma yok. Migration compatibility matrix WLED v16.0.1 fixture ile başlamalı, 0.15.x, WLED-MM ve custom effects ayrı.

### Bu tur gerçekten çalıştırılan sınırlı örnek doğrulama
JavaScript referans predicate 22 fixture / 22 beklenen sınıf eşleşmesi: strict subset on,bri,seg,n; segment id/start/stop/fx/col; max 300 piksel, max 8 segment, fx=0, tek RGB triplet. Geçerli 3 aday (temel, power off, boş seg), 5 manuel review (numeric/non-numeric fx, win macro, playlist, rev), 14 reject (null/array, brightness bounds/fraction, string bool, range overflow/negative/empty, RGBW/negative/random color, duplicate segment id, invalid seg, long name). Model yalnız parse edilmiş nesnede sınıflandırma yapar; duplicate JSON key, byte length, UTF-8, real mapper, transactional storage ve actual WLED fixtures henüz test edilmedi. Boş segment kabulü yalnız no-op staging adayı; mevcut segment silmez. `candidate` fiziksel apply izni değildir. Reproduction: baseline {on:true,bri:128,seg:[{id:0,start:0,stop:300,fx:0,col:[[255,20,0]]}]}; vary each above, unknown top/segment key => review, invalid type/range => reject, known solid valid => candidate. A18 gerçek doğrulama kapısı.

## 69. Fikir üretimi ve eleme
Problem eksenleri: kurulum, günlük kontrol, görsel kalite, ses, otomasyon, recovery, geçiş, uzman düzenleme, güç, gizlilik. SCAMPER/TRIZ esintili işlemler: birleştir (audio snapshot+parametric), çıkar (cloud, per-frame flash), sadeleştir (one owner), yer değiştir (palette bake browser/build), sınırla (admission), geri al (generation). 10 problem x 6 işlem x 5 kaynak profili teorik 300 kombinasyon; bunların tümünün ayrı değerlendirildiği iddia edilmez. Gerçek tekil değerlendirme bu tur [50 aday](FEATURE_DECISIONS.md); önceki UI 200 aday, ses 15 algoritma, renk ve network katalogları ayrı kaynak; toplama yapıp mükerrer fikir sayısı uydurulmadı.
Puan hipotezi 3*değer+2*uygunluk−maliyet−2*risk, her eksen 1..5; değer ve uygunluk yüksek iyi, maliyet/risk yüksek kötü. Bu ölçülmüş pazar metriği değil. Zorunlu güvenlik/gizlilik ve INMP441 şartları puanın üstünde; güvenlik veto, bağımlılık ve acceptance her zaman gerekli. Sensitivity: value ağırlığı 2..4, risk 1..3 olursa ranking değişebilir; bu nedenle MVP yalnız puana göre seçilmedi. Benzer fikirler birleştirildi; F01–F50 kararları ve test izleri ayrı dosyada. No-code graph vs curated mapping: önce metadata ve 1..4 bağlantı, graph ölçüm sonrası. Otomatik BPM vs hızlı envelope: basit P0, tempo deneysel P2. Daha az ama güvenilir özelliğin kullanıcı değeri varsayımı A/B doğrulama ister.

## 70. Kullanıcı ve rakip ihtiyaçları
| Profil (hipotez) | Job-to-be-done | Başarı ölçütü (hedef) | Risk |
|---|---|---|---|
| İlk kurulum | kartı güvenle bağla, renk seç | setup ≤5 dk ölçüm hedefi; profil hatasında output yok | donanım bilgisi eksik |
| Günlük ambient | bir dokunuşta sahne, parlaklık | ≤2 etkileşim; WAN yokken kullanım | yanlış kapsam |
| Müzik | mikrofonu aç, duyarlı ama konforlu ışık | calibrate ≤3 adım; p95 audio-to-light ≤100 ms referans | clipping/gürültü |
| HA kullanıcısı | otomasyon/availability, bir ışık | tutarlı on/off/brightness, duplicate komut safe | broker yok |
| WLED geçişi | preset/segment değerini kaybetme | import dry-run tüm unsupported alanları raporlar | sayısal fx/pal |
| Uzman | düzenleme, diagnostik, export | stable ID, no blocking control, redacted bundle | UI karmaşası |
| Kurulumcu | güç ve hata teşhisi | bilinmeyen profil output yok, fault reason | tahmini akımı gerçek sanma |

Rakip kanıtları: [WLED web UI](https://kno.wled.ge/basics/web-ui/) preset, playlist, status ve tahmini akımı zaten sunar; [boot-loop recovery](https://kno.wled.ge/advanced/bootloop-recovery/) backup restore zaten mevcut; [Pixelblaze patterns](https://patterns.electromage.com/) programlanabilir pattern ve sensör tepkileri; [sensor board](https://electromage.com/docs/sensor-expansion-board) ses/ışık/hareket; [LedFx DDP](https://docs.ledfx.app/en/v2.0.58/configuring.html) PC tabanlı ses/stream; [HA MQTT light](https://www.home-assistant.io/integrations/light.mqtt/) color_mode/discovery. 28–37 UX raporundaki issue örneklemi ve ticari Hue/Govee/Nanoleaf değerlendirmeleri kullanım hipotezi sağlar, temsili araştırma değil. WLED 16 segment blend, preset, audio, recovery içerir; bunlar özgün yenilik diye pazarlanmaz. Önerilen farklılaşma: sağlam onboarding, visible applied/durable state, açık hata nedeni, safe import, privacy-first INMP441, kaynak admission ve güvenli downgrade. A/B karşılaştırma aynı kart/strip/scene/firmware build, eşit güç ve ağ, ölçüm + kullanıcı görevleri; veri yoksa 'WLED'den daha iyi' iddiası yok.

## 71. Kaynak/maliyet modeli
CPU: per-frame render O(N*katman), mapping O(N), wire süre N*24*Tbit; DSP FFT O(Nfft log Nfft), ortak analyzer; TLS/network parse bounded. RAM: linear RGB16 composite 6P + iki RGB8 TX 6P, segment buffer/transition ek; 300 px 3600B, 1000 px 12000B bu iki sınıf toplamı, gerçek heap değil. Audio default ek plan 31752B (78–92 D10); RMT örnek 4096B symbol buffer; 1000px toplam bu üç kalem 47848B, stack/TLS/FS/driver ve katmanlar hariç, audio içinde kendi stack dahil. Internal/PSRAM/DMA capability ayrı; 40KiB free post-peak rezerv hedef. Flash 16MiB örnek bütçe; 2x5MiB OTA slot ve 4MiB user data leaves 2MiB diğer overhead/reserve, sadece taslak; actual offsets/image/signature ölçülmeli. UI gzip ≤200KiB hedef, başlangıç 80KiB; no CDN. Feature cost estimate qualitative, zorunlu güvenlik düşük puan alsa da çıkarılmaz. Bir özellik başka opsiyonel özelliği sığdırmıyorsa admission reject; core degrade veya user-visible profile seçimi, silent truncation yok.

## 72. Bağlama duyarlı aydınlatma
Yerel valid-clock timer, quiet hours, explicit microphone enable/quiet calibration, sahne seçimi ve manuel override. State arbitration: hardware fault veto > user OFF/mute > authorized manual scene > explicit lease > scheduled rule > default. Manual override TTL ve clock invalid olduğunda davranış UI'da görünür; missed timers default skip, catch-up yalnız explicit. Event engine bounded rule count, edge triggers+debounce+hysteresis, cooldown, loop guard ve idempotency; örneğin ses seviyesi 5s boyunca yüksekse kullanıcının etkinleştirdiği ambient scene değişir; ham ses veya semantic surveillance yok. Ritim tahmini yüksek belirsizlikte geçerli gösterilmez. P1 local contextual rules; hareket/ışık sensor yoksa özellik unknown, uydurma değer yok.

## 73. Enerji ve uyarlanabilir çalışma
P=V*I; enerji Wh = integral(P dt)/3600 (W*s). Örnek 5V, 300x55mA worst-case varsayım 82.5W LED, 8 saat 660Wh; 30% elektriksel duty varsayımı 198Wh sadece doğrusal yük bileşeni, idle+PSU kaybı ve kod/akım nonlinearity ayrı. 300px 60fps hedef; 600px 1.30us bit +350us reset tek hat teorik 52.44fps; 1000px 31.70fps. Düşük FPS/preview abonesi sınırı CPU/radio yükünü azaltabilir, LED son karede güç çekmeye devam eder; FPS düşürmek LED enerjisini otomatik düşürmez. Power clamp post-calibration ve sonrası dither bound; sensorless model estimate, actual INA226 P1 ve independent fusing. Manual brightness cap, quiet schedule, audio disabled stops capture, bounded rendering idle wake; adaptif profil UI'da açıklanır, güvenlik limitini asla yükseltmez.

## 74. Yerel üretken efekt
P1 deterministic seed, time-based palette/noise, bounded particle pool, scene parametrization, shared audio bands -> speed/color/energy mapping; node DAG P2 yalnız acyclic graph, typed edges, node count/memory/op budget, no network/file access or arbitrary code. Kullanıcı template seçer, seed kaydedilir; aynı build/seed/time profile ile mantıksal reproducibility hedefi, fiziksel optik eşitlik değil. No ML inference requirement. Tempo, semantic recognition ve gerçek stereo tek mono mic ile garanti değil; reject speech recognition, cloud generation. Safety output clamp and flash comfort policy independent.

## 75. SDK ve sürdürülebilirlik
Stable semantic effect key, schemaVersion, param units/ranges, feature requirements, maximum memory/operations, migration notes, license provenance, reproducible seed; compile-time curated registry initially. Native plugin ABI dışarı açılmaz, sandbox iddiası yok. Later typed declarative manifest signed/distribution review; unknown/missing effects fallback explicit and non-destructive. Test fixture, changelog, deprecation policy, docs, CI lock/SDK/component hash, SBOM, issue templates and support window per released profile. Compatibility adapters separate, no fork copying without license review. New contributors need effect contract and host reference vectors, no flash writes/FFT/network inside effect. EUPL upstream and per-file third party license obligations separately checked before copying. Native Luma license decision explicit owner decision, no code license inferred.

## Kapanış
68–75 tanımlı masa başı araştırma çıktıları tamamlandı; 50 aday tekil karara bağlandı (P0 20, P1 12, P2 8, X 8, P3 2). Kullanıcı/rakip testi ve real hardware, full migration parser, production source/benchmark yok. Diğer araştırma verileriyle çelişkiler 76'da; uygulama kapıları 77 ve acceptance dosyasında. Ürün başarısı/üstünlüğü doğrulanmadı. Durum: COMPLETE WITH VALIDATION REQUIREMENTS (bounded desk scope).
---

# İkinci ürün stratejisi araştırması — bağımsız masa başı genişletmesi (2026-12-12)

**Durum: kısmi kaynak incelemesiyle genişletilmiş tasarım araştırması; üretim kararı veya tam bağımsız denetim değil.** Önceki 68–75 metni tarihsel araştırma kaydı olarak korunmuştur. Bu ekin yeni sayıları önceki 50 F-kararına veya UI araştırmasındaki 200 adaya eklenerek benzersiz özellik sayısı olarak sunulamaz. F01–F50 ve A01–A27 ortak dosyalarında değişiklik yoktur. Bu ekdeki yeni öneriler koşullu ürün hipotezleri, ortak kararlar yerine geçen onaylar değildir.

## 0. Girdi kapsamı ve çapraz doğrulama

Sabit depo başlangıcı: [b3630ee6dd997d5d75806b2cf3ddc2da657835ff](https://github.com/decopa-eng/Luma/tree/b3630ee6dd997d5d75806b2cf3ddc2da657835ff/docs/research). Hedef dosyanın başlangıç blob SHA'sı: `8e0674aecffb4717b804ea13e32f66f53ab4e5ba`. Dizin envanterinde 01–67'nin 13 dosyası, 68–77, 78–92 ve beş ortak kayıt mevcuttur; belirtilen zorunlu uzman raporu dosya düzeyinde eksik değildir. Bu tur 01–07 ve yedi uzman grubunun dosya içerikleri araçtan alındı; araç çıktı sınırları nedeniyle seçili bölümler, karar özetleri, başlıklar ve nicel sözleşmeler model tarafından incelendi. Özellikle UI, DSP ve diğer büyük dosyaların her satırını ayrıntılı okuduğumuzu iddia etmiyoruz. Eski raporun tam metni incelendi ve korundu. 76/77 ve iki ortak karar/kabul kaydının seçili bölümleri okundu; INDEX, ROADMAP ve RISK_REGISTER bu tur yalnız envanter düzeyinde doğrulandı. Deep Research kullanılmadı; eski araştırma oturumunun kayıp tam metni geri kazanılmış değildir.

| Girdi | Bu tur incelenen alan / stratejik sonuç | Durum |
|---|---|---|
| [01](01-wled-overview.md) | WLED zaten güçlü preset, segment, ağ ve ses ekosistemi sunuyor; özellik eşitliği doğru KPI değil | seçili metin |
| [02](02-wled-source-architecture.md) | registry, segment semantics, render/realtime, config ve kaynak sahipliği; import adaptörü core'dan ayrılmalı | seçili metin, L39–51 |
| [03](03-wled-security-reliability.md) | checked persistence, session ayrımı, fuzz ve rollback; teyitsiz CVE iddiasını tekrarlama | seçili metin |
| [04](04-wled-effects-usermods.md) | build'e bağlı effect ID, metadata, shared audio, callback resource policy | seçili metin, L100–125 |
| [05](05-wled-hardware.md) | MCU bütçesi kapasite garantisi değil, pin/lot/güç admission | seçili metin, L70–90 |
| [06](06-luma-design-directions.md) | tek output, native state, yerel UI; audio P2 tarihsel öneri | metin |
| [07](07-wled-related-projects.md) | LedFx, MoonModules, mobil/desktop ekosistem; eski lisans/aktivite sayıları yeniden doğrulanmadı | seçili metin, L55–90 |
| [08–17](08-17-firmware-architecture-performance.md) | L7, L213–257, L472–542 ve §21: RMT kaynak sınırı, ölçüm, modern lot timing, tek owner | hedefli |
| [18–27](18-27-effects-color-rendering.md) | §27 L327–374 ve Ek A/C/H: deterministic primitives, clamp, temporal dither deneysel | hedefli |
| [28–37](28-37-ui-ux-web-application.md) | §32, UX13/14, AA–AE: vanilla başlangıç, 80/200 KiB, preview, kullanıcı testi kapsam dışı | hedefli |
| [38–47](38-47-network-automation-integrations.md) | §0, §38–40: native control, DDP kira/coverage/timeout ve scoped adapter | hedefli |
| [48–57](48-57-hardware-electronics.md) | L1–28: qualified board/lot, 5 V dağıtım ve bağımsız koruma; ölçüm ve tahmin ayrımı | hedefli |
| [58–67](58-67-security-reliability-quality.md) | G07/G08, §26/33/34: 40 KiB reserve, 24 KiB contiguous, no insecure fallback; actual deployment gate | hedefli |
| [78–92](78-92-inmp441-i2s-dsp-audio-reactive.md) | D01–D09, §19.6/21/22: shared 24 kHz STFT, mute, stale, no BPM guarantee | hedefli |
| [76](76-independent-technical-audit.md), [77](77-LUMA-MASTER-BLUEPRINT.md), [F](FEATURE_DECISIONS.md), [A](ACCEPTANCE_CRITERIA.md) | çelişki kayıtları ve ortak release kapıları | hedefli |

Açık kalan literatür doğrulaması: tüm önceki harici alıntıların bağımsız tekrarı, bütün büyük raporların satır satır incelemesi ve WLED sürüm/build bazında gerçek export örnekleri. Kullanıcı daha önce fiziksel prototip, ek test ortamı, gerçek katılımcılar ve bağımsız denetim sağlamayacağını belirtmiştir (28–37 AA; 58–67 §33). Bunlar masa başı teslim için tekrar istenmez; üretim güvenlik, performans ve kullanıcı üstünlüğü kanıtı olarak da kullanılamaz.

## 68. Ürün tezi ve geçiş stratejisi

**Konumlandırma önerisi:** Luma bir efekt koleksiyonu değil; kurulumu denetlenebilir, görsel davranışı tekrarlanabilir, kişisel veriyi cihazda tutan ve yanlış durumda güvenli davranan yerel aydınlatma kontrol sistemi. Ana vaatler doğrulanana kadar pazarlama iddiası değil. Önce mevcut donanımı koruyan WLED kullanıcıları ve günlük ev kullanıcıları, ikinci olarak müzik/HA; profesyonel gösteri ve devasa matrisler ilk hedef değil. Ticari fiyat, pazar büyüklüğü, gelir ve edinim oranı verisi yok; bunları uydurmak yerine hedef kitle hipotezleri kullan.

### Geçiş yolculuğu ve protokol

1. **Keşif:** dokümantasyonda desteklenen board/LED/firmware kombinasyonu, olmayanlar açık. Bağlantı veya donanım kimliği bilinmiyorsa deneme sadece sanal/offline önizleme. Kullanıcıya otomatik firmware yazma yok. WLED ayarlarının yedeği cihaz dışında tutulur; flash imajının geri yüklenebilirliği ayrı donanım süreci.
2. **Dışa aktarma:** kaynak firmware sürümü, build ID ve effect/palette katalogları kullanıcıdan alınan dosyalarla eşleştirilir. Export dosyası hash'i isteğe bağlı yerel doğrulama; orijinal değişmez. Kimlik bilgileri ayrı; import sadece allowlist verisi.
3. **Ön inceleme:** tarayıcıda güvenilmeyen metin olarak bounded parse, duplicate keys tespiti, dış kaynak/HTML/URL çalıştırma yok. Cihaz ayrıca bağımsız schema, yetki, revision ve kaynak kontrolü yapar. Başlangıç 64 KiB ham dosya, max depth 12, max 8 segment/64 preset birer aday bütçedir; gerçek kapasite daha dar olabilir. Sıkıştırılmış arşiv ilk sürümde yok.
4. **Normalize:** sayıların string/float/bool ile karışması, renk formatı, geometry, mapping, WLED build kataloğu; segment/preset referansları iki aşamalı. Eksik alan eski değeri koruma mı yeni varsayılan mı açıkça belirtilir. WLED fx=0 dışındaki ID'ler yalnız sürüm/build fixture eşleştirmesiyle; paletler de aynı. Unknown alanlar sessizce düşürülmez; kullanıcı açısından exact/approximate/unsupported/unsafe.
5. **Dry run:** hangi hedef nesne, hangi alan, eski/yeni değer, sebep, kaynak tahmini. Output, Wi-Fi, mikrofon, power cap, GPIO, OTA, remote macro ve ağ isteği hiçbir şekilde kendiliğinden etkinleşmez. Import planı digest + kaynak ve hedef revision ile bağlanır; stale plan reddedilir. Özellikle eksik brightness alanı mevcut parlaklığı değiştirmez.
6. **Uygula:** kontrol/admin yetkisi, hedef revision, disk kapasitesi, safety veto ve memory admission; staging/validate/commit, tek owner. LED değişikliği ayrı açık kullanıcı eylemi. Save fail UI'da failed, applied ≠ durable. Undo önceki uyumlu Luma generation; güvenlik nedeniyle düşürülemeyen firmware'e geri dönüş vaadi yok.
7. **Geri kazanım:** report (secrets olmadan) indirilebilir, kaybolan effect isimleri ve manual replacements gösterilir; kaynak dosyaya dokunulmaz. Native export/import önce; WLED statik alt kümesi F19/A18 P1. Legacy JSON adapter F20/A19 ayrı, varsayılan kapalı; HA native WLED entegrasyonunun Luma'yı otomatik tanıyacağı iddia edilmez.

Örnek dönüşüm: WLED {on:true,bri:128,seg:[{id:0,start:0,stop:100,fx:0,col:[[255,80,0]]}]} + doğrulanmış katalog → Luma scene with RGB, stable new segment key and interval [0,100); ancak optik eşitlik yok. fx custom=200 bilinmiyorsa manuel eşleme; makro/URL reddi; donanım/pin yalnız not. Playlist aynı preset'i referans verdiğinde iki aşamalı resolve ve cycle guard; P1 statik altküme başlatılır, playlist sonradan. Önceki 22 soyut predicate fixture'a ilaveten gerçek export corpus için v0.15.x, v16.x, fork, RGBW, invalid ranges, unknown IDs, partial presets, duplicate IDs/keys, cross-version references, stale revision, full storage ve power loss senaryoları zorunlu; henüz gerçekleştirilmedi.

**Edinim ve aktivasyon (telemetrisiz):** doküman/screenshot → özellik uyumluluk kontrolü → kurulum sihirbazı → ilk renk → sahne → opsiyonel yerel ses → export/recovery. Yerel cihazda göstergeler (kullanıcı silinebilir) ve açık rıza ile anonimleştirilmiş test sonuçları; analytics beacon, hesap, cihaz fingerprint veya WAN zorunluluğu yok. Dönüşüm ölçümleri ancak gönüllü cohort ile: uygun cihazların ilk geçerli sahneyi kaydetme oranı, dry-run sonrası doğrulanmış import oranı, 7 günlük gönüllü devam oranı, 100 deneme başına support vakası. Sıfır katılımcıyla bu oranların hiçbiri hesaplanamaz. Go/no-go: öncelikle safety/recovery ve günlük görev tamamlanmalı, ardından göç edinimi.

## 70. Kullanıcı sorunları — yeni dış kanıt ve karşılaştırma

2026-12-12 web kaynak taraması; aşağıdaki hata bildirimleri tekil raporlardır, prevalans veya güncel tüm sürümlerde çözümsüzlük kanıtı değildir. Issue fix/close ve tüm ilgili PR zinciri bu tur bağımsız denetlenmedi.

| Kanıt | Gözlem | Luma hipotezi / karşıt argüman | Test |
|---|---|---|---|
| [WLED #3762](https://github.com/wled/WLED/issues/3762) | preset silme sonrası kaydetme/yükleme sorunu bildirildi | generation ve checked commit; WLED düzeltmiş olabilir, bu bir regresyon fixture | A09/A18: son preset silme + dolu flash + reset |
| [WLED #5832](https://github.com/wled/WLED/issues/5832) | v16.0.1 ve INMP441'de çok hassas tepki iddiası | quiet calibration, clip/noise/stale durumları; fiziksel mic/EMI de sebep olabilir | A04–06: quiet/noise/music, optik latency |
| [WLED #5840](https://github.com/wled/WLED/issues/5840) | geliştirme sürümünde mobil preset dropdown boş bildirimi | semantik HTML, schema/capability loading/error; beta sorunu stable'a genellenmez | A11/A12: Android/iOS/desktop, reconnect |
| [WLED #5945](https://github.com/wled/WLED/issues/5945) | C5 band değişiminde reconnect crash bildirimi | output ağdan bağımsız, bounded recovery; C5 Luma MVP değil | A08/A11: destekli S3/ESP32 ağ kesintisi |
| [WLED #5562](https://github.com/wled/WLED/issues/5562) | factory reset sonrası override kalması bildirimi | reset kapsamını önceden açıkla, generation ve defaults | A09: full reset vs network-only restore |
| [WLED #4280, #4401, #4390](https://github.com/wled/WLED/releases) | release notlarında ayar UI/pixel OFF/preset problemleri | upstream bu sorunları ele alıyor; rakibe haksız negatif etiket değil | A01–03: OFF, save/reboot ve stale state |
| [Resmi FAQ](https://github.com/wled/WLED-Docs/blob/main/docs/basics/faq.md) | kaybolan segmentler, bağlantı ve flicker için destek açıklamaları | kaynak nedeni ve adım bazlı tanı; yazılımla hatalı kablo tamir edilmez | A13/A14: doğru sebep/unknown ayrımı |
| [Resmi presets](https://github.com/wled/WLED-Docs/blob/main/docs/features/presets.md) | yedek, farklı save scope, büyük preset dosyasında düzenleme maliyeti | diff/transaction, no hidden mutation; WLED backup zaten mevcut | A18 ve flash wear/workload |
| [HA WLED integration](https://www.home-assistant.io/integrations/wled/) | WebSocket push ve JSON API, preset yoluyla çok renk | Luma scoped native MQTT/adapter; iki ekosistem aynı değil | A19/A20, gerçek HA ile |
| [WLED audio docs](https://github.com/wled/WLED-Docs/blob/main/docs/advanced/audio-reactive.md) | mic/line/network/PC ses seçenekleri | Luma local mic şartı yeni kategori değil; actual mute/validity ve calibrated UX hedefi | A04–06 |

Rakiplerin işlevi var diye Luma'nın çözümden vazgeçmesi gerekmez; üstünlük ölçümleri yok diye varmış gibi de davranılmaz. Önerilen farklılaşma tek özellik değil, uçtan uca hata önleme + geri dönüş + açıklanabilir kontrol birleşimidir.

| Referans | Güçlü tarafı / mevcut yetenek | Luma hangi boşluğu hedefleyebilir? | Vazgeçme gerekçesi |
|---|---|---|---|
| WLED | geniş efekt/cihaz/protokol topluluğu, preset/playlist, audio, recovery, native HA | dry-run import, visible applied/durable, resource admission ve privacy state | full parity pahalı ve zaten iyi çözülmüş |
| [Pixelblaze language](https://electromage.com/docs/language-reference/) / [sensor board](https://electromage.com/docs/sensor-expansion-board/) | pattern editörü, değişkenler, sound/light/motion sensörleri | kodsuz sınırlı scene grammar ve mevcut ESP32+mic | unrestricted interpreter yok; uzman esnekliği daha az |
| [LedFx DDP](https://docs.ledfx.app/en/v2.0.58/configuring.html) | harici ses/stream ve WLED çıkışı | local mic WAN/PC olmadan temel ambience, P1 DDP ile beraber çalışma | PC seviyesinde FFT/animasyon kapasitesi iddia edilmez |
| [ESPHome Light](https://developers.esphome.io/architecture/components/light/) | yapılandırılabilir ışık/renk/effect abstraction ve otomasyon ekosistemi | günlük kullanıcının cihaz üzerindeki düzenleme akışı | HA/YAML platformunu yeniden inşa etme |
| HA | ev çapında otomasyon | cihaz içi fail-safe kural, broker yokken devam | global otomasyonun sahibi HA; çifte rule engine çakışması |
| Hue/Govee/Nanoleaf | önceki 28–37 rakip incelemesi; bu tur yeni cihaz/özellik doğrulaması yok | UX benchmark adayı; ticari ekosistemle doğrudan üstünlük iddiası yok | donanım/servis maliyeti ve test yok |

### Segmentler ve öğrenme

| Segment / senaryo | Ana iş | İlerleme / başarı hipotezi | Öncelik ve alternatif |
|---|---|---|---|
| DIY ilk kurulum | ilk güvenli renk | 5 dk hedef, 3 ana adım, hatalı profile output yok | P0; doküman tek başına yeterli değil |
| WLED geçiş | sahneleri kaybetmeden dene | destekli statik fixtures %100 sınıflandırılır; unsupported görünür | P1; native preset'i önce elle kurabilir |
| Günlük ev / aile | aç/kapa, parlaklık, favori | iki etkileşim; erişilebilir basic ekran | P0; gelişmiş kontroller ayrı |
| Gece / hassas ışık | rahatsız etmeden ambience | quiet cap ve manuel OFF her durumda korunur | P0/P1; no medical safety claim |
| Müzik | mono mic ile ritme uygun tepki | calibration ≤3 adım, no raw PCM; p95 ≤100ms hedef | P0 envelope/bands, BPM değil |
| HA kullanıcı | ışığı otomasyonla kontrol | broker yokken local çalışır; duplicate komut safe | P1; standart MQTT |
| Kurulumcu | sorun kaynağını ayır | bounded test planı, export secrets-free | P0; ölçülmemiş elektriksel değer gösterilmez |
| Maker/developer | yeni effect/reproducible scene | versioned metadata, test vector, resource manifest | P1; compile-time registry |
| Gösteri uzmanı | zaman/senkronize büyük sistem | gerçek sender, network, clock, port stress | P2; harici LedFx/xLights kullan |

Araştırma yöntemi: görev analizi ve karşıt senaryo; yedi hipotez eski raporda, burada genişletilmiş dokuz segment (örtüşebilir). Gönüllü test mümkün olursa 5–8 formative katılımcı/ana segment başlangıç tasarımı (istatistiksel temsili örneklem değil); cihaz eş koşulları, görev sırası karşı dengeli, başarısızlık oranı, süre, yanlış komut, destek ihtiyacı, SEQ 1–7 ölçeği. Önceden başarı kuralı yazılır; zorunlu safety testleri kullanıcı tercihiyle geçilmiş sayılmaz. Kullanıcı testleri bu tur yok.

## 69. Sistematik inovasyon — çalıştırılmış kombinatoryal ön eleme

Bu tur ayrı bir JavaScript yürütmesinde gerçekten beş eksenli Kartezyen ürün dolaşıldı. Bunlar doğal dilde 23 bin ayrı icat değil; yapılandırılmış aday demetleri. Tekil mühendislik incelemesi sayısı aşağıdaki 36 kavramdır. Önceki F50 ve UI200 ile örtüşme olabilir; küresel benzersiz sayıya ulaşılmadı.

Eksenler (indeksler sıfırdan):
- P problem (12): kurulum, geçiş, günlük kontrol, görsel kalite, ses, otomasyon, enerji, recovery, entegrasyon, tanılama, uzman düzenleme, katkı.
- M mekanizma (10): rehber, preview, transaction, bounded rules, adaptive, seeded, diagnostics, adapter, manifest, recovery.
- C bağlam (8): ilk kullanıcı, WLED göçmeni, günlük ev, müzik, HA, uzman, kurulumcu, geliştirici.
- T tetik (6): manual, clock, audio, fault, network, build.
- R kaynak profili (4): core, audio, integration, sensor. Bunlar fiyat/ürün SKU değil, özellik bağımlılık etiketleridir.

**Gerçek sonuç:** 12×10×8×6×4=23.040 demet üretildi ve her birine sıralı ilk-red-kuralı uygulandı.

| Sıralı adım | Bu adımda elenen | Kalan |
|---|---:|---:|
| Kartezyen başlangıç | 0 | 23040 |
| Problem-mekanizma eşleşmesi | 13632 | 9408 |
| Problem ve mekanizma tetik uygunluğu | 5344 | 4064 |
| Kullanım bağlamı uygunluğu | 2492 | 1572 |
| Audio/ağ profil uyumsuzluğu | 342 | 1230 |
| Sensör/build kapsamı | 163 | 1067 |
| P,M,T anahtarıyla varyant birleştirme | 940 bağlam/profil varyantı | 127 grup |

Toplam kontrolü: 13.632+5.344+2.492+342+163+1.067=23.040. Bir grup tek özgün ürün fikri demek değildir. 1.067 demet bütün güvenlik/CPU/ürün değerini geçmiş değildir. 127 grup tümü ayrıntılı değerlendirilmiş değildir. Uzman tablosu 36 konsolide fikir üzerinde manuel değerlendirmedir; otomatik grupların bire bir çıktısı değil, mevcut uzman raporlarıyla birleştirilmiş temsilci tasarımlar. Eleme kuralları yargısal hipotez; potansiyel yanlış negatifler nedeniyle ret listesi kesin pazar sonucu değildir.

| P | kalan demet | P,M,T grup |
|---|---:|---:|
| kurulum |96|8|
| geçiş |126|14|
| günlük kontrol |81|9|
| görsel kalite |63|9|
| ses |33|11|
| otomasyon |138|16|
| enerji |120|10|
| recovery |108|12|
| entegrasyon |44|11|
| tanılama |132|9|
| uzman düzenleme |78|10|
| katkı |48|8|
| toplam |1067|127|

Yeniden üretim: indeks dizileri ve kurallar aşağıdaki araştırma algoritmasıdır (üretim kodu değildir). Her döngü P→M→C→T→R sırasıyla her demeti sayar; ilk başarısız kuralda o sayaç artar ve devam edilir; kalan için key=(p,m,t). Dış araç veya rasgelelik gerekmez.

```text
allowed = [[0,1,6,8],[0,1,2,7,9],[0,1,2,3],[1,4,5,8],[0,1,4,6],[2,3,4,6],[3,4,6,8],[0,2,6,9],[2,6,7,8],[0,1,6,9],[1,2,5,8],[1,6,8,9]]
triggers = [[0,3],[0,3,5],[0,1,3],[0,1,2],[0,2,3],[0,1,2,3,4],[0,1,3],[0,3,5],[0,4,5],[0,3,4],[0,2,5],[0,5]]
contexts = [[0,1,6],[1,5,6],[0,2,4],[2,3,5],[2,3,5],[2,4,5],[2,4,6],[0,1,6],[1,4,5,7],[0,3,6,7],[3,5,7],[5,7]]
mechanismTriggers = [[0,3,5],[0,2,3,5],[0,3,4,5],[0,1,2,3,4],[0,1,2,3],[0,1,2,5],[0,2,3,4,5],[0,4,5],[0,3,5],[0,3,5]]
reject 1 if m not in allowed[p]
reject 2 if t not in triggers[p] or t not in mechanismTriggers[m]
reject 3 if c not in contexts[p]
reject 4 if (t==2 and r!=1) or (p==4 and r!=1) or (t==4 and r!=2) or (p==8 and r!=2)
reject 5 if (r==3 and p not in [0,5,6,9]) or (t==5 and p not in [7,8,10,11,1])
else survivor; group by p,m,t
```

### TRIZ, SCAMPER, ters düşünme ve alternatifler

| Yöntem / çelişki | Fikir dönüşümü | Daha basit karşı seçenek |
|---|---|---|
| TRIZ önceden eylem | import dry-run / kaynak planı vs riskli canlı deneme | manual copy tek scene |
| TRIZ bölme | render, audio, network tek owner ayrı | küçük cooperative loop ancak latency ölçülürse |
| TRIZ feedback | gerçek applied/durable/TX ayrımı | yalnız ACK kolay ama yanıltıcı |
| TRIZ dinamiklik | quality governor, brightness cap sabit | statik profil daha öngörülebilir |
| TRIZ başka boyut | pahalı palet hesaplarını browser/build'e taşı | hazır palet |
| SCAMPER substitute | global PIN yerine scoped per-client auth | fiziksel admin-only setup, yine trust gerekir |
| SCAMPER combine | sahne+seed+audio features | tek bass envelope |
| SCAMPER adapt | preset yedeklerinden recovery generation | native backup |
| SCAMPER modify | speed/intensity yerine semantik param units | az sayıda curated slider |
| SCAMPER put another use | fault counters ile guided diagnostics | okunur hata kodu |
| SCAMPER eliminate | zorunlu bulut, per-frame flash, raw mic kayıt | yerel state ve explicit save |
| SCAMPER reverse | önce limit/capability, sonra output | normal kurulum sonra uyarı riskli |
| Ters düşünme | WAN koptuğunda ışık kalmalı; yanlış clock'ta automation durmalı | offline core |
| Ters düşünme | özelliği kaldırmak kaliteyi artırabilir (BPM, graph, matrix) | curated patterns |
| Senaryo | çocuk/gece/ev misafiri yanlışlıkla strobe veya admin | comfort preset, control/admin scope; sağlık garantisi yok |
| Senaryo | şerit kopuk veya güç düşüyor; software UI “success” diyebilir | applied ≠ optik, unknown açıklaması, fiziksel koruma |

## 71. Karar değerlendirme modeli ve 36 kavramın ürün portföyü

Aynı F-kaydıyla ilişkilendir; yeni X kimlikleri yalnız bu ek içindir. Karar sırası: (1) privacy/safety/license ve kaynak veto (2) kullanıcı işi ve alternatif (3) feasibility ve bağımlılık (4) maliyet/maintainability (5) karşıt senaryo ve acceptance. Değer/uygulanabilirlik/maliyet/risk 1–5 puan, önceki formül 3V+2F−C−2R; zorunlu güvenlik/INMP441 puan üstü. Puanlar öznel tasarım tahmini; ağırlık değişince sıralama değişebilir. Kabul edilen P0/P1 uygulama onayı değil, koşullu plan.

Maliyet kodları: CPU C0 olayda O(1) veya düşük frekanslı bounded iş, C1 O(N)/frame ek geçiş veya sınırlı parse, C2 DSP/stream/çok katman gibi zaman-kritik ölçülmesi gereken, C3 bilinmeyen/unbounded. RAM R0 ≤2 KiB, R1 2–8 KiB, R2 8–32 KiB, R3 >32 KiB/bağlantı veya profile bağlı; flash F0 ≤8 KiB, F1 8–32 KiB, F2 32–128 KiB, F3 >128 KiB/unknown. Bunlar **ek özellik için kaba tasarım tahmin sınıfları**, derleme/ölçüm değil; TLS, UI ve audio ortak havuzları iki kez toplanmaz, bazı maliyetler cihaz yerine browser'a taşınır. D/B geliştirme ve bakım düşük/orta/yüksek (D=low/med/high, B aynı); kişi-gün ölçülmedi. Güç U=etkinlik değişimi küçük/belirsiz, L=LED duty/cap azaltabilir, A=aktif radyo/CPU/mic artırabilir. UI 0=sade/arka plan, 1=advanced, 2=karmaşık. Her satırda rakip farkı hipotez veya alternatif; kanıtlanmış üstünlük değil.

| ID / aday | Sınıf / F bağı | V/F/C/R | Kaynak CPU/RAM/flash; güç; D/B; UI | Fayda, risk/karşıt görüş ve basit alternatif | Bağımlılık ve ölçülebilir geçiş kapısı |
|---|---|---|---|---|---|
| X01 board capability wizard | MVP F01/02 |5/5/3/2| C0/R0/F1; U; M/M;0 | yanlış pin/lot önleme; kullanıcı yanlış profil seçebilir; sabit verified profile | A01/02; her bilinmeyen/çakışan profile enable deny, correct known pass |
| X02 güvenli ilk renk ve color-order test | MVP F03/15 |5/5/2/2| C1/R0/F0; L; L/L;0 | kurulumu anlaşılır, güç riski; manuel statik düşük cap | A01/03/14; output yalnız qualified, per-channel correct, OFF veto |
| X03 favori / günlük ekran | MVP F03/12/13 |5/5/1/1| C0/R0/F1; U; L/L;0 | WLED de preset sunar, fark iki etkileşim hedefi; favori listesi | A03/12; ≤2 etkileşim ve keyboard, persisted state |
| X04 applied/durable/TX durumu | MVP F08/09 |5/5/2/2| C0/R0/F1; U; M/M;0 | sahte başarı önlenir; ek status kafa karıştırabilir; kısa label | A08/09; forced write fail hiçbir durable success değil; no false optical |
| X05 native export ve undo | MVP F48 |5/4/3/2| C0/R1/F1; U; M/M;1 | geri kazanım; flash wear; explicit export/save | A09/13; cut tests old/new, secrets absent, undo scope |
| X06 WLED import dry-run | Sonraki F19 |5/4/3/3| C1/R1–R2/F2; U; H/M;1 | kaybı önleme, firmware fork farkı; native manual import | A18; %100 fixture classification, stale/unsafe reject, no mutation |
| X07 effect/palette mapping raporu | Sonraki F19 |4/4/2/2| C0/R1/F1; U; M/H;1 | sayısal ID risk; katalog bakımı; static color only | A18; unknown build/ID never exact, every field reason |
| X08 sınırlı legacy JSON adapter | Sonraki F20 |4/3/4/4| C1/R1–R3/F2; A; H/H;1 | göç client'ı; auth bypass riski; native API/MQTT | A07/19; disabled default, no admin bypass, version fixtures |
| X09 local web + IP fallback | MVP F11 |5/5/2/2| C1/R3/F2; A; M/M;0 | offline control; TLS memory/trust; physical setup fallback | A07/11/25; WAN absent, reconnect no replay, initial/total asset goals |
| X10 bounded live preview | MVP F16 |4/4/2/2| C1/R0–R1/F1; A; M/M;0 | kullanıcı preview; optical değil; static palette swatch | A15; ≤2 subscribers, 10Hz target latest-only, no control stall |
| X11 quiet calibration + mic state | MVP F04/06/23 |5/4/3/3| C2/R2–R3/F2; A; H/M;0 | oversensitivity/invalid state; yanlış acoustic assumption; manual sensitivity | A04–06; explicit enable, mute veto, ≤3 steps, no raw network/log |
| X12 shared bass/RMS/bands | MVP F05 |5/4/3/2| C2/R2–R3/F2; A; H/M;0 | ambience real-time; common DSP not per effect; envelope-only fallback | A05/25; p99 DSP≤3ms, p95 audio-to-light≤100ms target; stale decays |
| X13 calm/dynamic comfort profile | MVP F03/15/05 kapsamı |4/5/2/2| C1/R0/F0; L; L/M;0 | brightness/rate limits; does not ensure medical safety; manual cap | A03/14/21; output codes always within configured cap, no forced flashing |
| X14 actual power estimate breakdown | MVP F15/14 |5/4/2/3| C1/R0/F1; L; M/M;0 | kullanıcı hangi clamp'i görür; estimator ≠ measured; simple cap | A14; label estimate, all output pathways cap; no implied fuse |
| X15 bounded recovery diagnostics | MVP F09/14 |5/5/2/2| C0/R1/F1; U; M/M;1 | reset cause/heap/wire reason; log secrets; status-only | A09/13; bounded log, fault unknown when unavailable, no credentials |
| X16 scoped auth/secure provisioning | MVP F07 |5/4/4/4| C2/R3/F3; A; H/H;1 | LAN risk; local TLS bootstrap unresolved; physical control while unavailable | A07/25; no unauthorized admin, separate sessions, verified channel |
| X17 signed A/B + health confirmation | MVP F10/49 |5/4/4/4| C2/R3/F3; A; H/H;1 | recoverable update; rollback eligibility/key lifecycle; no OTA until qualified | A10/26; bad signature reject, power cut eligible old/recovery |
| X18 local timer invalid-clock guard | MVP F17 |4/5/2/2| C0/R0/F1; L; M/M;0 | routine without WAN; DST/backward time; manual scenes | A16; invalid clock no fire, missed default skip, OFF wins |
| X19 contextual opt-in rule | Sonraki F44 |4/4/3/3| C0/R1/F1; L; M/M;1 | time/audio triggers, ambiguity; simple timer first | A16/06; ≤8 rules initial, hysteresis/cooldown, manual override, no raw sound |
| X20 quality governor | Sonraki F34 |4/4/3/2| C0/R0/F1; U; M/M;1 | fewer dropped frames, changes visible; oscillation; static profiles first | A25; 3 over/15 under windows, cooldown, safety invariants |
| X21 HA MQTT local | Sonraki F21 |4/4/3/3| C1/R3/F2; A; M/H;1 | interoperable; broker/TLS/replay; manual native UI | A20; broker outage local core, QoS duplicate safe, separate creds |
| X22 opt-in DDP | Sonraki F18 |3/4/3/3| C2/R2–R3/F2; A; H/M;1 | LedFx interoperability; no built-in auth; isolated lease | A17/25; malformed/drop/timeout and power veto, default off |
| X23 seed-based ambient scenes | Sonraki F26/35 |4/4/2/2| C1/R1/F1; U; M/M;0 | reproducible variety; not unique category; curated static patterns | A21; same version/seed/time vector, bounded ops/memory |
| X24 perceptual palette bake & bounded crossfade | Sonraki F22 |4/4/3/2| C1/R2/F1; U; M/M;0 | pleasing transitions hypothesis; extra frame; immediate color change | A21/25; gamut endpoints/power cap/no alloc churn |
| X25 manifest and host SDK | Sonraki F46 |4/4/2/2| C0/R1/F1; U; M/M;1 | maintainable contribution; versioning burden; curated registry | A26; stable key, fixture/resource/license required, no arbitrary binary |
| X26 optional measured current/temperature | Sonraki F24 |4/3/3/4| C0/R0/F1; A; H/M;1 | real telemetry; sensor fault and BOM; conservative estimated cap | A14; calibrated sensor, unknown/stale, independent electrical protection |
| X27 tempo confidence + manual tap | Deneysel F29 |3/2/4/4| C2/R2/F2; A; H/H;1 | rhythm appeal; half/double ambiguity; manual pulse/bass | A23; licensed annotated corpus, false confidence threshold preset before test |
| X28 typed bounded graph | Deneysel F27 |4/3/4/4| C2/R2/F2; U; H/H;2 | creativity; UI complexity and resource abuse; 1–4 curated mappings | A22; cycle/units/cost bounds, time/pool and task tests |
| X29 temporal dithering | Deneysel F32 |3/3/3/4| C1/R1–R2/F1; U; H/M;1 | low brightness quality; visible flicker/instant current; higher precision internal + static quantize | A21; instantaneous clamp and optical/flicker tests |
| X30 multi-device audio sync | Ertelenmiş F30/31 |3/2/4/4| C2/R3/F2; A; H/H;2 | room sync; epoch/skew/auth; individual scenes | A24; verified session lifecycle & bounded clock before reopen |
| X31 2D/large fluid/GIF engine | Ertelenmiş F28/40 |2/2/5/3| C3/R3/F3; A; H/H;2 | special installations; cost on 1D target; reduced external renderer | A22; demonstrated demand and separate resource profile |
| X32 Matter/Thread or all protocols | Ertelenmiş F41/42 |2/2/5/4| C3/R3/F3; A; H/H;2 | interoperability; certification/radio and maintenance; MQTT/DDP | A17/26; owner-approved SKU/real client need |
| X33 automatic voice/speaker recognition / raw PCM cloud | Reddedilmiş F38/45 |1/1/5/5| C3/R3/F3; A; H/H;2 | no justified demand, privacy; explicit local controls | A06 veto; not planned |
| X34 unrestricted native/JS plugin | Reddedilmiş F37/47 |2/1/5/5| C3/R3/F3; A; H/H;2 | arbitrary resource access; curated manifest alternative | A26 veto; no sandbox claim |
| X35 full legacy WLED clone + executable imported macro | Reddedilmiş F36/43 |2/1/5/5| C3/R3/F3; A; H/H;2 | security/maintenance; scoped adapter & data only | A18/19 veto |
| X36 auto-detect strip lot and power from one-wire data | Reddedilmiş F50 |2/1/3/4| C3/R3/F3; U; H/H;1 | no reliable feedback; verified board/lot profile | A01/02/14 veto |

Sayılar: X01–X05, X09–X18 =15 MVP; X06–X08 ve X19–X26=11 sonraki; X27–X29=3 deneysel; X30–X32=3 ertelenmiş; X33–X36=4 reddedilmiş. 15+11+3+3+4=36. Koşullu 26 tasarım paketi önceki F kararlarından farklı granülaritede; 26 yeni özellik demek değil. X13 comfort policy existing safety/scene requirements altındadır, yeni doğrulanmış tıbbi güvenlik işlevi değildir.

**Karşıt değerlendirme ve karar hassasiyeti:** X16 ve X17 düşük kolaylık/çok maliyet nedeniyle formula ile geriye düşebilir, ancak güvenlik release veto. X12 ile X27 karşılaştırması: ikisi audio faydası vaat eder, envelope için mevcut shared snapshot yeterli; tempo labelled corpus ve daha karmaşık confidence ister. X06 dry-run vs X08 tam adapter: ilkinde user value ve hata riski kontrol edilebilir, ikincisinde geriye dönük uyumluluk vergi; adapter sadece gerçek client fixture ile. X23 deterministic vs X28 graph: X23 no-code studio'dan daha az özgür fakat daha düşük kaynak ve UI; aynı görevi yapabiliyorsa graph ertelenir. X20 adaptive vs statik profile: statik seçim daha öngörülebilir; governor ölçülmüş overrun yoksa varsayılan kapalı ve gereksiz. X26 sensör vs model: sensör doğruluk iddiası kalibrasyon gerektirir; bağımsız fuse hiçbir zaman çıkarılmaz. X22 vs X30: paket ownership/timeout kolaylık sağlar ancak clock sync ek hata ve maliyet. Puanda V ağırlığı 2–4 ve R 1–3 değişebilir; **safety hard gate değişmez**.

## 71b. Teknik, ekonomik ve kaynak kararları

Referans: S3 N16R8 bir aday, klasik ESP32 ikincil; gerçek kart, lot ve profile verified değil. Native ESP-IDF ADR seçimi; exact SDK sürüm/advisory release sırasında sabitlenir. Bir native S3 RMT DMA TX bilgisi önceki 08–17 §20'ye bağlı; çoklu RMT kanalı eşzamanlı DMA sayısı değildir. 300 pixel tek çıkış ilk workload. Planlama hedefleri A02/A25 otoritesinde. 08–17'nin 32 KiB warning değeri ile 58–67 40 KiB worst-case release rezervi farklıdır; stricter A25: internal ≥40KiB, general largest ≥24KiB, DMA largest ≥1.25× sonraki tahsis, stack ≥25% ve ≥512B.

Hesap modeli (H, ölçüm değil):
- T_wire(ms) = N_lane×24×1.30/1000+0.35. N=100,300,600,1000,2000 tek hat için sırasıyla 3.47,9.71,19.07,31.55,62.75ms; üst teorik FPS 288.18,102.99,52.44,31.70,15.94. Revizyona özgü candidate timing; fiziksel transfer dışında iş yükü yoktur. N=600'de tek hat 60 FPS hedefi fiziksel olarak mümkün değil; gerçek performans daha düşük olabilir. 2/4 lane yalnız supported and verified concurrent output; total N yerine longest lane.
- Render budget: eğer seri (non-overlap), 300 pixel 60Hz frame 16.67ms−9.71=6.96ms diğer işler için teorik. Asenkron pipeline max(compute,wire) ancak buffer ownership/cache/scheduling doğrulanırsa; iki süreyi otomatik paralel varsayma. 1000px @30Hz seri margin 1.78ms. Uygulama p99 render ve output time ayrı kaydedilmeli.
- RGB16 composite 6N B, iki RGB8 TX 6N B, birlikte 12N B. 300=3600 B, 1000=12000 B, 2000=24000 B. İki RGB16 composite gerekirse +6N B; transitions/effect memory, queue/stack/padding separately. D10 audio plan 31,752 B, RMT 4096 B symbol example: 300 toplam 39,448 B, 1000=47,848 B, 2000=59,848 B; paylaşılan DSP state yalnız bir kez. DMA/IRAM/PSRAM capability ayrı; bu toplam boş heap veya cihaz kapasitesi değildir. Gerçek peak TLS, preview, parsing, OTA, task stack ve FS eklenmelidir. Birden çok TLS socket için 25–60 KiB/connection önceki security plan tahmini; aritmetik sum değil ölçülmüş concurrency peak ile admission.
- Preview 128×3+16=400 B, 10Hz/2 clients=8,000 B/s payload. Native render ve real-time queue ayrı. Full 1000 RGB@30Hz 90,000 B/s/client; UI sample ile aynı kalite değil. DDP 1000 RGB@30Hz 720 kbit/s raw payload, packet overhead hariç.
- UI gzip initial≤80 KiB, total≤200 KiB hedef; 16 MiB örnek flash 2×5 MiB OTA, 4 MiB data, kalan 2 MiB bootloader/NVS/partition/reserve. OTA her slotta signed image+assets+alignment+headroom; actual offset ile ölç; 4MiB cihazda aynı varsayım geçersiz. Wear: slider hareketinde flash yazma yok, explicit save/coalescing, günlük write workload and actual endurance gate.
- Per-feature incremental size ve CPU profili idf.py size-components/heap_caps/monotonic trace ile; A25 worst-case TLS+render+audio+OTA, 24h soak. Bileşenler RMT/I2S aynı GPIO/interrupt/DMA pool çakışmamalı. Başarısız admission'da opsiyonel preview/graph/stream düşürülebilir, core safety ve mic privacy değil.

Ekonomi: geliştirme ve bakım bütçesi kişi-gün tahmini değil, T-shirt sizing (L/M/H) yukarıda; lisans/SBOM, documentation, tests, support burden ilk maliyet kadar önemli. Yeni backend/protocol×MCU×UI×version kombinasyonu test matrisini büyütür. Örnek 2 MCU×3 LED lot×3 network conditions×2 client classes×2 firmware versions=72 basit konfigürasyon (test edilmedi); her ekstra protocol ile anlamlı kombinasyonlar ayrıca seçilir. Gerçek hardware/BOM fiyatı, ekip ücreti, üretim adedi, enerji tarifesi yok; ekonomik ROI veya rakip fiyat üstünlüğü uydurulmaz. Olası kazanım: support süresi = vaka adedi×ortalama çözüm süresi; azaltım ancak ölçülen vaka ve saatle. Özelliğe bir owner, tests, docs ve deprecation planı atanmadan release yok.

## 72. Yerel bağlam ve otomasyon sözleşmesi

Öncelik: hardware fault veto ve power cap her zaman > user OFF / mic mute > yetkili manual override > explicit stream lease (phase P1) > opted-in local rule > default. Mic mute ışığın kapanması değil, audio source publication veto. Rule motoru render callback'te çalışmaz; immutable inputs ve typed intents single owner. Bir kural aynı revision'da en fazla bir state update; TTL monotonic, wall clock scheduler için valid state. Output UI status actual reason, owner/lease remaining, next timer and invalid clock. Manuel OFF kaldığı sürece rule ON yapamaz, kullanıcı clear/reset ister. Güç/ağ recovery sonrası eski otomasyon komutları otomatik replay edilmez. No WAN, no inferred occupancy, no speech classification.

Başlangıç rule grammar: condition explicit schedule/time range (valid clock), audio feature envelope if opted-in and valid, network availability for fallback only (no forced ON), optional sensor present and qualified; action choose scene, cap brightness lower, stop scene. Max 8 rules, 4 predicates/rule, max 1 event per rule/sec, bounded queue 16, debounce/hysteresis/cooldown. Bunlar implementation öncesi proposed limits, mevcut A16 ile uyumlu. Durum unknown ise skip; missing sensor guessed value yok. DST local repeated hour için event-id(date, rule, local schedule occurrence policy), default once; spring skipped interval no catch-up, backward NTP no duplicate. Rule priority equal conflict deterministic ordering, cycle prevention by source-event ID and revision; no arbitrary loops. Yeni sensör varsayılan yok.

Senaryo: kullanıcı 22:00–07:00 quiet ambience 15% cap seçer, 22:05 manual OFF → quiet rule tekrar ON yapmaz; clock invalid → yeni zaman eylemi yok; manual control continues. Müzikte INMP441 enabled, quiet calibration valid ise mapping effect speed/color; mic mute → stale publication veto, no audio-derived rule, ambient fallback. Güç fault varsa rule/stream/manual hepsi clamp/disable; software OFF LED supply de-energized iddiası değildir. A16 testleri: clock invalid→valid, forward/backward jump, DST repeat/skip, duplicate event, rapid rule flap, manual OFF vs timer, expired lease vs scene, sensor absent, mute in-flight, full queue, reboot no old intent. Bunlar önerilen testler, henüz koşulmadı.

## 73. Enerji, performans ve şeffaf kaynak yönetimi

Model P=VI, E_Wh=∫Pdt/3600. 300×55mA×5V =82.5W LED worst-case örnek; 8h full-load 660Wh. %30 linear duty örneği 24.75W×8=198Wh, PSU ve idle hariç; gerçek kod-akım doğrusal olmak zorunda değil. 30fps vs 60fps aynı statik görüntüde LED akımı düşmeyebilir. CPU/radio/mic duty ve LED brightness birbirinden ayrılır. 300px, 55mA varsayımları donanım seçimi veya güvenli current rating değildir. Qualified PSU, branch protection, wiring ve thermal validation 48–57/A14'ten gelir.

Kullanıcı arayüzü: requested vs effective brightness, estimated LED current, cap reason, measured current yalnız kalibre sensor sağlıklıysa, supply voltage/temperature unknown when absent. Ölçülen current varsa profile estimator karşılaştırılır; calibration fault'ta ölçümü valid gösterme. Yazılım clamp, reset veya data OE sigorta yerine geçmez; LED son frame tutabilir. Kullanıcı cap'ini kalite governor yükseltemez; clamp final code/dither instantaneous peak dikkate alınarak uygulanır. Dither experimental.

Quality tiers: statik core (off/solid no needless rerender), standard 1D, optional enhanced effect; 1s window telemetry; 3 ardışık over-budget window → bir tier aşağı, 15 ardışık <60% budget → bir tier yukarı, 10s cooldown; threshold tuning ölçüm sonrası. Degrade önce preview Hz/secondary octave/particle count, sonra layer count/FPS; monotonic effect phase korunur. Hardware safety fault anında uygulanır; governor hysteresis safety delay değildir. Profile change reason UI'da, user lock ancak safe limits içinde; insufficient headroom reject. Mic OFF capture gerçekten durduğunda radyo/CPU güç tahmini düşebilir, privacy status false OFF gösterilmez.

Kabul: 24h stress'te unexplained reset/leak yok, A25 reserve, p99 render, drop ve deadline counters; 1h constant scene A/B wall plug energy + DC current + device duty at same optical output; LED vs controller/PSU ayrı. Optik eşleştirme olmadan enerji üstünlüğü iddiası yok. Henüz fiziksel ölçüm yok.

## 74. Tamamen yerel üretken efekt ve akıllı kontrol

Generative ≠ yapay zekâ zorunluluğu. İlk ürün için deterministik seed ve bounded math. Parametre modeli {effectKey,version,seed,paletteKey,scale,speed,energy,comfortCap,optionalAudioMapping}; local UI seed regenerate yalnız explicit action. Aynı build/seed/time profile için logical frame reference; gerçek LED optiği, farklı platform float ve clock drift ayrı. PRNG per-instance, phase accumulation ∫f(t)dt, stable normalized coordinate, per-frame allocations yok. Palette bake build/browser, bounded LUT; color correction/gamma/power output layer single owner.

Katalog: seeded slow color drift (O(N) palette index), flowing noise (bounded octaves 1–3), particle spark (fixed pool e.g. ≤32 per supported profile), audio VU/bass envelope (shared feature; silence ambient fallback), asymmetric pulse (phase/slew cap), time-of-day palette switch (wall clock valid rule, monotonic animation). Her efekt ops/memory declaration, render fallback solid, no external call; aynı F26/35 altındaki varyantlar. İlk P0 curated static/rainbow/bass/VU; P1 bounded generative. P2 graph yalnız typed DAG with e.g. ≤16 nodes/32 edges (candidate), acyclic, known node type, units/range/overflow, max cost and memory statically checked, bounded execution, no arbitrary file/net/heap/system calls. Failure rejects graph before effect; renderer never blocks. No local LLM, no arbitrary shader or native plugin. External tools may later produce a safe declarative file; import is data, not code.

Ses architecture D01–D09: INMP441 mono 24-bit signed I2S, 64BCLK/frame @24kHz 1.536MHz, 512 FFT/H256 Hann shared snapshot 93.75 feature/s; 16k low profile candidate. 24-bit transport not actual ENOB. Clip before gain, low-band fast envelope, DC removal, valid/stale and mute state. INMP441 NRND/lot qualification from audio report; don't promise alternative chip without owner. Automatic BPM/onset only experimental after real corpus/confidence, ambiguity not solved by mono mic. P0 audio capability mandatory while capture opt-in. No raw PCM to disk/network/diagnostic; privacy tests independent. Test: logical repeatability vectors, extreme parameters, long uptime/phase wrap, stale feature zero, 1px and admitted max, palette endpoints, max particles, over-budget fallback, instantaneous code cap. A21/25 and A04–06. Real render and optical comparison not run.

## 75. SDK, topluluk ve sürdürülebilir ürün

Layer contract: stable semantic IDs (not ordinal), typed schema version, parameters with units/bounds/defaults, capabilities, max persistent/scratch bytes, time/operation budget, input/output ownership, init/reset/tick lifecycle, deterministic reference fixture, license provenance/SPDX, maintainer and deprecation. No effect may directly touch GPIO/RMT/I2S/network/filesystem, allocate in hot path or change global brightness safety. Compile-time curated registry and host-side testing first, no runtime native ABI. Manifest external distribution P2 only after trust signing and resource enforcement; unsupported version rejected without corrupting stored scene. Public plugin ecosystem not a goal until maintainers and stable contract exist.

Contribution funnel: issue template with task/problem and minimal repro, design RFC with alternative & cost/acceptance, reviewer with relevant subsystem, test vector, documentation/translation/accessibility and security check, merge after CI/review. Rejected feature reason and reopening trigger published; dependency upgrade cadence quarterly candidate, security fixes risk-priority. No guaranteed SLA or maintainer count. Release branches supported only explicit policy; design proposal stable latest and one prior minor security support if capacity, otherwise honestly single support line. Maintain compatibility fixtures and migration test; semver core API and effect schema separately, breaking changes versioned, no hidden compatibility drift. Firmware assets bind same signed image; dependency pin/SBOM/reproducibility evidence not asserted until actual build.

Luma independent implementation ADR01; use protocol behavior, public docs and independently authored code. WLED's EUPL and all upstream/third-party per-file licenses must be reviewed before reuse. Existing old license claims in 07 not enough; choose Luma license explicitly by owner, no implicit license grant. Community presets need origin/license, no raw executable macros; offline local sharing, sanitized export. No mandatory account/cloud, external telemetry off. Sustainable development measured by time to reproduce support issue, fixture pass, size drift, rollback recovery, change failure; no data yet.

## 76a. Product roadmap interface, cross-report conflicts and proof gates

This subsection numbering is local to this file; does not alter separate 76 report.

| Conflict | Adopted in this research | Rationale / gate |
|---|---|---|
| 06/18–27 audio P2 vs original INMP441 requirement | F04/05/06 P0 capture/feature/privacy, explicit enable | advanced onset/tempo/sync later, 78–92 D08 |
| 38–47 DDP P0 vs minimal native core | F18 P1 optional after secure native core | external stream scope and resource admission A17 |
| 32 vs 40 KiB internal reserve | 32 warning only; A25 40 release + largest24 + DMA margin | no forced allocation |
| old generic 800k vs modern timing | profile-specific candidate 1.30us+350us, no universal guarantee | A02 HIL |
| 05 many outputs vs S3 native DMA constraint | 1 output P0, mixed multi-output conditional | exact driver/resource test |
| preview digital vs physical | logical/sampled frame only, not emitted-light proof | A15 |
| applied/ack vs durable/TX | distinct states with revision and epoch | A08/09, explicit UI |
| TLS vs ease of setup | trust bootstrap unresolved; never bypass | A07 release gate |
| security antirollback vs recovery | eligible previous image or verified recovery only | A10 no forced downgrade/eFuse actions |
| optical quality vs energy | measure equal optical output, cap after calibration | A14/21 |

Recommended phases: (a) independent core and qualified single output, security/recovery before release, basic local UI (b) shared INMP441 and privacy/comfort integrated into MVP (c) P1 safe migration/HA/DDP/adaptive/generative/SDK, gated by actual need and resource evidence (d) P2 experiments one at a time, no commitment (e) defer non-core. MVP must not be marketed or flashed to unqualified hardware solely because research is complete. Existing shared roadmap and acceptance authority unchanged.

### Quality metrics / evidence boundary

A01–A27 remain release test contracts. New product targets: setup ≤5 min and ≤3 major steps, daily≤2 actions, import known fixture classification=100%, 0 unexpected state mutations in negative fixtures, no user secrets in export, no invalid clock/duplicate command replay, p95 local browser feedback≤100ms, p95 control→applied≤50ms under defined LAN/300px, p95 audio→light≤100ms initial, p99 DSP≤3ms, 24h reference stress without unexplained reset/leak. Distinguish browser feedback, applied, latch, optical and durability; none of these measured on real hardware this turn. Comparability only same board/strip/power/scene/network/version, independent optical and power test, tasks and latency distributions p50/p95/p99 with failure counts. Unmeasured target is not performance result. WLED better on ecosystem breadth and proven community use; Luma advantage remains hypothesis until measured.

### Research delivery audit

- All requested 8 topic categories covered here and original text preserved.
- No missing mandatory report files in directory; full line-by-line review **not completed** for long documents, some small documents only excerpts. Current work cannot be called 100% exhaustive or error-free. Source citations are links to actual documents or issue/release pages encountered; no complete upstream fix status verification or new primary user research.
- Executed: 23,040 structural combinations and automated first-failure accounting, 1,067 survivors, 127 grouping keys; 36 individually discussed designs (15/11/3/3/4). Not executed: hardware/firmware tests, real migration corpus, participant interviews, competitor device measurements, whole security audit, actual builds. No simulated result marketed as firmware result.
- Decisions not explicitly approved individually by owner: product segment focus, candidate cost buckets, 8-rule grammar, proposed thresholds, phase refinements and portfolio; marked recommendations, subject to existing shared gates. Existing F/A files not rewritten. No production source added.
- Next desk-only improvement: read remaining source ranges and full reports with source trace, validate issue closure/fix context and compare version-specific WLED export fixtures; this is not a promise of background work.

---

# Üçüncü araştırma turu — 127 grup izlenebilirliği, dış kanıt ve karar denetimi (2026-12-12)

Girdi commit: [8586335250df8afb3e65bf5c999dafc841d16caf](https://github.com/decopa-eng/Luma/tree/8586335250df8afb3e65bf5c999dafc841d16caf/docs/research). Başlangıç hedef blob `7ed670921ee641220aae48fa71b73f5dce33709f`. Önceki iki araştırma metni korunmuştur. Bu tur 01–07 dosyalarının tam metinleri ayrı iki grupta okunmuş; INDEX, DEVELOPMENT_ROADMAP, RISK_REGISTER ve 77 blueprint tam metinleri incelenmiştir. Yedi büyük uzman dosyası tekrar getirilmiş, bölüm envanteri ve karar/ölçüm/çelişki sözleşmeleri üzerinden taranmıştır; **tüm satırları model tarafından tek tek ayrıntılı inceleme tamamlanmış değildir.** Bu kayıt otomatik bölüm taraması ile ayrıntılı insan/model okumasını ayırır. Girdi blob SHA'ları ikinci turdan değişmemiştir. 76/F/A önceki hedefli inceleme geçerlidir. Üretim kodu ve ortak dosyalar değişmez.

## T3.1 Kaynak düzeyi çapraz bulgular ve düzeltmeler

| İz | Kanıt ve çıkarım | Ürün kararı / düzeltme |
|---|---|---|
| 01–07 tam metin | 02: stateUpdated sonrası ACK fiziksel latch değil; 04: dinamik effect ID ve eski delay signature uyumsuz; 05: WLED compile-time bus budget donanım garantisi değil; 07: archived sözcüğü ile GitHub archive flag aynı değil | A08, A18, A02, A26; rakip license/status iddiası eski metadata ile değil gerçek LICENSE/ref ile |
| 08–17 §21, L552–581 | native default RMT 0=1200ns, 1=1500ns; bit pattern süreyi değiştirir. 1000 RGB all-zero 29.08ms ve all-one 36.28ms; örnek modern eşit-bit profil 1.30us+350us ayrı. SPI default blocking portMAX_DELAY | deadline admission için worst-case bits, gerçek timing profile, reset ve finite wait; 31.55ms yalnız eşit-bit model; universal 30fps yok |
| 18–27 §18–27, Ek C/H | RGB16 iç alan, premultiplied alpha, LUT, time-based simulation; LED anlık 8bit; dither ekstra instantaneous resolution yaratmaz | A21, X24/29; no per-frame float OKLab, no unqualified dither |
| 28–37 AA–AE L1324–1384 | etkin 200 UX aday: 99 P0 koşullu/yatay dahil, 42 P1, 36 P2, 23 X; 15 öncelik yükseltmesi. 80/200/15KiB gzip, signed slot≤85%; preview 128×3+16, shared max2; no offline destructive replay | bu turdaki 127 grup ve 36 X paketleri UX200'e eklenmez; aynı P0 yatay gereksinimleri birleştir. X09/X10. Admin trust çözülmeden release yok |
| 38–47 §44 L180–187 | 32 rule/8 action/4 nested conditions önerisi vs ikinci tur 8 rule/4 predicates/queue16 | 8 başlangıç profili daha dar tasarım adayı; 32 üst sınıf destek garantisi değil. Timer monotonic ve wall ayrımı; DST overlap once, gap skip; N18 hop≤8, runtime loop guard |
| 38–47 §45 | grup prepare/commit partition altında atomik fiziksel sonuç garanti etmez | X30 deferred; no coordinator required; partial READY/APPLIED/MISSING |
| 48–57 §54.4 L293–322 | Basic BOM mic optional, Advanced mic included; tahmini Basic 22.30–61.80, Advanced 50.55–142.70 USD. 78–92 D01/77 ADR03 güncel INMP441 P0 | **Basic+mandatory mic tahmini 23.30–65.80 USD**, eski 0 adet mic yerine 1 adet 1–4 USD. Advanced 50.55–142.70 (mic ve encoder dahil). Fiyatlar gerçek teklif değil; MCU, PCB, PSU/LED, nakliye/vergiler/işçilik/sertifikasyon sınırları 48–57 ile aynı. Kesin board/BOM yok. Mic kapalı varsayılan olsa bile donanım gereksinimi değişmez |
| 48–57 §52/54 | fault latched, no auto rearm; PG loss tek başına class değil; UVLO/OVLO ve kısa devre davranışı ayrıca; software clamp independent fuse değil | R02/R03/R24/A14. UI'da sadece gerçek capability ile cut-off göster; hiçbir feature safety veto clear etmez |
| 58–67 §26/34 | post-peak internal ≥40 KiB, separate DMA/stack constraints; generation recovery; no arbitrary production release | A25/A09/A10. Earlier 32KiB not release threshold; do not force eFuse downgrade |
| 78–92 §22.2 L1326–1336 | low/default/detail 25,608/31,752/44,040 B incremental plan; formula 19456+24N+8; DSP-only FFT cycles not whole DSP; stop generation veto then disable/delete ACK; source silence unknown | X11/12; default=31,752, low=25,608, detail experimental. shared 2 subscriptions, never raw PCM. Audio report historical INCOMPLETE header superseded only by final bounded desk scope |
| INDEX/RISK/ROADMAP/77 | 92 topic numbers represented, 24 risks all OPEN, G1+ not started in roadmap, release gate separate | no production authorization, no risk closure by doc update; diagnostic firmware in another workstream not inspected |

BOM arithmetic independently recomputed in JavaScript using source 20 table rows split into 22 count/price terms (PCB and enclosure variant split); Basic 22.30/61.80, Advanced 50.55/142.70, Basic+mic 23.30/65.80. This confirms arithmetic only, not current retail cost. Price scope does not include power supply, LEDs, cables, certification, labor, tax and shipping. No new actual hardware specification chosen.

## T3.2 WLED issue status verification

GitHub REST issues endpoints and public docs rechecked on 2026-12-12. All 8 IDs returned actual issues (not PRs). This is a snapshot of issue status; open does not mean reproduced by Luma or unresolved in every build; closed reason completed does not prove every configuration fixed. Previous summary broadened the specific #5840 issue to mobile presets generally; correct scope is time-controlled preset/macros dropdown on some devices, dev build, reporter C3.

| ID (link) | Created UTC | State | Observed scope / regression |
|---|---|---|---|
| [3762](https://github.com/wled/WLED/issues/3762) |2024-02-16|open| Delete last preset then save/load fails. A09/A18. |
| [5832](https://github.com/wled/WLED/issues/5832) |2026-09-04|open| ESP32-WROOM-32+INMP441 excessive sensitivity; reporter contrasts legacy driver; not independently reproduced. A04–06. |
| [5840](https://github.com/wled/WLED/issues/5840) |2026-09-08|open| time-controlled preset/macros dropdown empty on phone; dev V5/ESP32-C3. A11/A12/A16. |
| [5945](https://github.com/wled/WLED/issues/5945) |2026-11-01|open| ESP32-C5 2.4/5 GHz reconnect crash; C5 not MVP. A11. |
| [5562](https://github.com/wled/WLED/issues/5562) |2026-05-04|open| power button preset override survives factory reset (v16.0.0). A09. |
| [4280](https://github.com/wled/WLED/issues/4280) |2024-11-14|closed completed 2025-01-05| LED settings port type/GPIO/length/mA loss; historical regression only. A01/A09. |
| [4401](https://github.com/wled/WLED/issues/4401) |2024-12-16|closed completed 2025-01-16| Dissolve effect some LEDs remain on ESP8266; reporter could not reproduce on ESP32. A03. |
| [4390](https://github.com/wled/WLED/issues/4390) |2024-12-13|closed completed 2024-12-14| internal temperature mod causes preset not found; historical isolation regression. A13. |

Public source verification [preset docs](https://kno.wled.ge/features/presets/), [JSON API](https://kno.wled.ge/interfaces/json-api/), [macros](https://github.com/wled/WLED-Docs/blob/main/docs/features/macros.md) confirms export and command presets, numeric resource IDs, and preset cycling syntax. Therefore raw preset records are not universally scene data. Do not execute range expressions, API commands or imported scripts, and do not assume preset slot equals effect ID. The historical docs indicate single-segment vs full-state save semantics; migration must preserve scope instead of flattening. No actual device exports in this turn; use synthetic fixtures only as model checks and keep real corpus A18 open. Full PR/fix ancestry has not been audited.

## T3.3 127/127 group-level decision ledger

Re-ran the exact previous five-axis filter and obtained 127 unique P,M,T keys and 1,067 survivor tuples. Each group below receives one individually authored representative design and decision, counterargument/alternative and specific acceptance/condition. Stable G001–G127 assigned lexicographic numeric loop order P→M→T. Counts are group membership before manual assessment, not new unique product features. **Group decisions merge into existing X01–X36 portfolios**, whose preceding table defines CPU/RAM/flash/power/dev-maintenance/UI, dependencies and A acceptance IDs. Inherited estimates are ceilings/class hypotheses for the package, not additive RAM/flash allocations per row; e.g. X11 calibration and X12 DSP share one audio pipeline. G-level criteria refine, not replace, A gates. M=MVP prerequisite/part of accepted design; N=next version; E=experimental; D=deferred; R=rejected. This pass focuses surviving keys; rejected full-clone, arbitrary plugin, PCM/cloud and unsafe auto-detect remain in X33–36 even when not represented by the filtered key space. Additional deferred and experimental X candidates remain unchanged. A group marked M/N is a design suggestion, not separate screen/feature commitment. The 36 parent packages are not claimed to be exhaustive all possible products.

| Group | P-M-T key | Tuples | Phase | Parent X | Representative design | Value, counterpoint, alternative / specific gate |
|---|---|---:|---|---|---|---|
| G001 | 0-0-0 | 12 | M | X01 | Profil seçme rehberi | Bilinmeyen kartı fiziksel olarak sürmek yerine doğrulanmış liste; yanlış seçim veto; bilinmeyen profil testinde sıfır enable. |
| G002 | 0-0-3 | 12 | M | X01 | Kurulum hata rehberi | Pin çakışmasında çözüm yönü; otomatik pin seçimi yok; tüm reserved pin fixtures reddedilir. |
| G003 | 0-1-0 | 12 | M | X02 | İlk renk sanal önizlemesi | Output öncesi renk sırasını açıkla; optik iddia yok; preview fiziksel state değiştirmez. |
| G004 | 0-1-3 | 12 | M | X02 | Hata halinde yalnız sanal önizleme | Arızada canlı test yerine simülasyon; fault veto altında sıfır fiziksel aktivasyon. |
| G005 | 0-6-0 | 12 | M | X15 | Kurulum kontrol listesi ve tanı | Kart/driver/heap açıklaması; kullanıcıdan elle bilgi, otomatik algılama iddiası yok; A13 redaction. |
| G006 | 0-6-3 | 12 | M | X15 | Kurulum fault reason | Kısa actionable reason; sensörsüz belirsizlik UNKNOWN; hata injection'da doğru sınıf. |
| G007 | 0-8-0 | 12 | M | X01 | Capability manifest görüntüsü | Board ID ve destek sınırı; UI değil cihaz otorite; invalid profile reject. |
| G008 | 0-8-3 | 12 | M | X01 | Manifest uyuşmazlığı engeli | Manifest hatası fail closed; elle override yerine qualified profile; no enable. |
| G009 | 1-0-0 | 9 | N | X06 | WLED geçiş rehberi | Export, sürüm ve dry-run; native sahneyi elle kurma alternatif; hiçbir eski secret taşınmaz. |
| G010 | 1-0-3 | 9 | N | X06 | Geçiş hata rehberi | Unsupported alanlar nedenli; keserek import yok; unknown fixture sınıfı görünür. |
| G011 | 1-0-5 | 9 | N | X07 | Build bazlı eşleme yardımcısı | Effect kataloğu değişebilir; statik renk alternatifi; tanımsız build exact değil. |
| G012 | 1-1-0 | 9 | N | X06 | Import değişiklik önizlemesi | İşlem başlamadan diff; optik eşitlik iddiası yok; sıfır mutation. |
| G013 | 1-1-3 | 9 | N | X06 | Hatalı import önizleme raporu | Bozuk dosya güvenli red; partial staging commit yok; malformed corpus. |
| G014 | 1-1-5 | 9 | N | X07 | Build uyumluluk farkı | Eski fx/pal listesi yeni build ile kıyas; isim eşitliği yeterli değil; mismatch explicit. |
| G015 | 1-2-0 | 9 | N | X06 | Onaylı statik import | Revision+digest; maliyetli tam legacy yerine bounded subset; stale plan reject. |
| G016 | 1-2-3 | 9 | N | X06 | Import sırasında kesinti | Eski uyumlu generation korunur; otomatik retry yok; power-cut test. |
| G017 | 1-2-5 | 9 | N | X07 | Sürüm migration fixture | Schema downgrade/upgrade için iki yön; güvenlik downgrade yok; compatible old/new. |
| G018 | 1-7-0 | 9 | N | X08 | Kullanıcının açtığı legacy adapter | Varsayılan kapalı, native API tercih; auth bypass yok. |
| G019 | 1-7-5 | 9 | N | X08 | Version-specific adapter sözleşmesi | Sınırlı JSON/WS contract; gerçek istemci fixture yoksa parity iddiası yok. |
| G020 | 1-9-0 | 9 | M | X05 | Native backup ile geri dönme | Eski WLED flash garanti değil; Luma data undo; secret yok. |
| G021 | 1-9-3 | 9 | N | X06 | Başarısız göçü geri al | F19 uygulanırsa aynı sürümde zorunlu; native transaction reuse; previous config survives. |
| G022 | 1-9-5 | 9 | N | X07 | Build sonrası göç raporu | Mapping rev kaydı; unsupported değişiklik görünür; release fixture checks. |
| G023 | 2-0-0 | 9 | M | X03 | Favori ve hızlı kontrol | İki eylem hedefi; WLED de favori/preset sunar; tek ana ekran. |
| G024 | 2-0-3 | 9 | M | X15 | Günlük hata açıklaması | Stale/owner/fault durumunu göster; jargon yerine neden; applied başarı uydurma. |
| G025 | 2-1-0 | 9 | M | X10 | Seçili sahne önizleme | Sampled digital vs optical ayrımı; iki abone max; static swatch alternatif. |
| G026 | 2-1-3 | 9 | M | X10 | Kesilmiş preview durumu | Son kareyi live diye gösterme; stale badge; no renderer stall. |
| G027 | 2-2-0 | 9 | M | X04 | Sahne kaydetme ve uygulama ayrımı | Applied/durable ayrımı; slider per-frame flash yok; write fail test. |
| G028 | 2-2-3 | 9 | M | X04 | Save hata geri bildirimi | Başarısız commit durable değil; tekrar explicit; eski sahne korunur. |
| G029 | 2-3-0 | 9 | M | X03 | Manuel hızlı preset ve OFF | Rule motoruna zorunlu bağlama yok; emergency OFF reserve; veto fixture. |
| G030 | 2-3-1 | 9 | M | X18 | Basit günlük timer | Valid clock, missed skip; internet yokken monotonic timer; DST test. |
| G031 | 2-3-3 | 9 | M | X18 | Fault halinde timer veto | Timer fault'u temizleyemez; manual OFF wins; invalid clock skip. |
| G032 | 3-1-0 | 9 | M | X10 | Palette ve 1D preview | Simülasyon ayrı; statik swatch daha hafif; no physical mutation. |
| G033 | 3-1-2 | 3 | M | X12 | Audio görsel preview | Shared features, PCM yok; preview/feature toplam iki abone; stale label. |
| G034 | 3-4-0 | 9 | N | X20 | Manuel kalite profili | Kullanıcı seçimi, ölçülen kapasite; statik profil fallback; reserve invariant. |
| G035 | 3-4-1 | 9 | N | X20 | Zaman pencereli kalite governor | Monotonic ölçüm, hysteresis; wall saat değil; 3/15 pencereleri test. |
| G036 | 3-4-2 | 3 | N | X23 | Audio enerjisine sınırlı renk/hız | Tek shared feature ve slew; arbitrary auto brightness yok; cap independent. |
| G037 | 3-5-0 | 9 | N | X23 | Seed ile yeniden üretilebilir sahne | Aynı build/seed/time logical frame; optik eşitlik değil; fixed vectors. |
| G038 | 3-5-1 | 9 | N | X23 | Zamanla gelişen palette | Monotonic phase, bounded palette bake; NTP sıçraması yok; fixed reference. |
| G039 | 3-5-2 | 3 | N | X23 | Audio ile seeded ambience | Determinism depends on input trace; kayıtlı feature fixture, no PCM; fallback ambient. |
| G040 | 3-8-0 | 9 | N | X25 | Efekt metadata | Stable ID, range/unit/version; unrestricted code yok; manifest fixture. |
| G041 | 4-0-0 | 3 | M | X11 | Mikrofon kurulum/consent | Quiet calibration, manual gain; gerçek mute durumu; 3 adım hedefi. |
| G042 | 4-0-3 | 3 | M | X11 | Mic fault yardımcısı | Clip/gap/unknown ayrımı; gerçek sessizlikten kablo kopukluğu çıkarma; fault injection. |
| G043 | 4-1-0 | 3 | M | X12 | Gain öncesi/sonrası seviye göstergesi | Tek ortak feature; per-effect FFT yok; clipping öncesi sayılır. |
| G044 | 4-1-2 | 3 | M | X12 | Band/VU canlı gösterge | 10Hz bounded sample, no PCM; subscriber limit; mute publication veto. |
| G045 | 4-1-3 | 3 | M | X11 | Audio geçersiz preview | Unknown veya stale, donanım sessizlik varsayımı yok; no false OFF. |
| G046 | 4-4-0 | 3 | M | X11 | Manuel sensitivity ve quiet calibration | 2–5s consent; nonstationary abort; raw kayıt yok. |
| G047 | 4-4-2 | 3 | E | X27 | Otomatik rhythm/tempo adaptation | Mono metric ambiguity; envelope yeterli; gerçek corpus olmadan experimental. |
| G048 | 4-4-3 | 3 | M | X12 | Mic gap ve mute fallback | Önce publication veto, history reset, stale decay; no raw samples to UI. |
| G049 | 4-6-0 | 3 | M | X15 | Audio profile diagnostics | Gerçek clock/clip/heap reason; telemetry no PCM; counters bounded. |
| G050 | 4-6-2 | 3 | M | X12 | Audio kalite telemetrisi | Derived RMS/clip/band only; stale validity; no semantic inference. |
| G051 | 4-6-3 | 3 | M | X11 | Audio driver lifecycle hata durumu | Stop/delete ACK yoksa UNKNOWN/FAULT; quarantine; GPIO release only ACK. |
| G052 | 5-2-0 | 12 | N | X19 | Rule kaydetme transaction | Bounded typed schema; basit timer yeterliyse yeni rule UI yok; atomic commit. |
| G053 | 5-2-3 | 12 | N | X19 | Rule save fault | Config rollback; stale revision reject; eski kural korunur. |
| G054 | 5-2-4 | 3 | N | X21 | Network origin automation command | Scoped authenticated idempotency; broker outage core unaffected. |
| G055 | 5-3-0 | 12 | N | X19 | Manuel rule enable/disable | Opt-in ve explanation; OFF override; hiçbir rule kendini enable etmez. |
| G056 | 5-3-1 | 12 | M | X18 | Zaman tabanlı timer | Valid wall ve monotonic timer ayrımı; DST skip/once; no catch-up default. |
| G057 | 5-3-2 | 3 | N | X19 | Audio level rule | Feature threshold debounce; speech/occupancy inference yok; mute cancels. |
| G058 | 5-3-3 | 12 | N | X19 | Fault durumunda rules skip | Safety veto'yu rule yönetmez; fault clear yalnız yetkili qualified path. |
| G059 | 5-3-4 | 3 | N | X19 | Network availability fallback | No forced ON, no stale replay; explicit rule; broker bağımsız. |
| G060 | 5-4-0 | 12 | N | X20 | Kullanıcı quality policy | Statik profile alternatif; user lock safety'yi geçemez; A25 reserve. |
| G061 | 5-4-1 | 12 | N | X19 | Quiet hours schedule | Kullanıcı cap'ini yalnız azalt; clock invalid skip; OFF cannot be rearmed. |
| G062 | 5-4-2 | 3 | N | X19 | Audio context adaptation | Bounded mapping ve consent; gain/power cap ayrı; invalid source skip. |
| G063 | 5-4-3 | 12 | N | X20 | Overload automation adaptation | Preview önce, core safety değil; no oscillation; worst peak reserve. |
| G064 | 5-6-0 | 12 | N | X19 | Neden otomasyon çalıştı? | Bounded reason history; global timeline yok; no sensitive data. |
| G065 | 5-6-2 | 3 | N | X19 | Audio rule trigger tanısı | Tetik threshold ve valid reason; raw PCM yok; mute reason. |
| G066 | 5-6-3 | 12 | N | X19 | Rule fault event | Skip reason, no fault clear by rule; bounded ring; injection. |
| G067 | 5-6-4 | 3 | N | X21 | Broker/automation tanısı | Availability ve scoped errors; credential redact; reconnect safe. |
| G068 | 6-3-0 | 12 | M | X14 | Manuel brightness/current cap | Tahmin etiketi; bağımsız fuse; all paths clamp. |
| G069 | 6-3-1 | 12 | N | X19 | Zamanlı enerji cap'i | Gece cap opt-in; clock invalid no new action; manuel OFF. |
| G070 | 6-3-3 | 12 | M | X14 | Fault clamp ve OFF | Firmware tek koruma değil; bağımsız hardware veto; fault cannot auto rearm. |
| G071 | 6-4-0 | 12 | N | X20 | Manuel low-resource profile | LED enerji ve CPU ayrımı; no unmeasured savings claim. |
| G072 | 6-4-1 | 12 | N | X20 | Idle/adaptive rendering | Solid scene unnecessary render azaltma; son frame LED akımı devam; eş optik ölçüm. |
| G073 | 6-4-3 | 12 | N | X20 | Kaynak aşımında quality degrade | Safety reserve asla azaltılmaz; measured p99/drop ve hysteresis. |
| G074 | 6-6-0 | 12 | M | X14 | Akım tahmini açıklaması | Effective vs requested; measured değil; profile-specific estimate. |
| G075 | 6-6-3 | 12 | N | X26 | Ölçülen fault akım/ısı tanısı | Qualified sensor gerekir; stale unknown; independent protection. |
| G076 | 6-8-0 | 12 | M | X01 | Güç capability manifest | Board/lot ve limit kaynağı; evrensel 55mA iddiası yok. |
| G077 | 6-8-3 | 12 | M | X14 | Power profile validation | Bilinmeyen limitte output disabled; no automatic strip inference. |
| G078 | 7-0-0 | 9 | M | X05 | Kurtarma rehberi | Veri geri dönüş ve firmware rollback ayrımı; native recovery only. |
| G079 | 7-0-3 | 9 | M | X15 | Boot fault yardımcısı | Reset reason vs electrical cutoff; safe recovery; no autoformat. |
| G080 | 7-0-5 | 9 | M | X17 | Firmware sürüm recovery yönergesi | Eligibility ve verified image; antirollback bypass yok. |
| G081 | 7-2-0 | 9 | M | X05 | Manuel config snapshot/restore | Scope diff ve explicit commit; secrets excluded; generation. |
| G082 | 7-2-3 | 9 | M | X05 | Power-cut transactional recovery | Old/new compatible generation; no silent fallback; fail injection. |
| G083 | 7-2-5 | 9 | M | X17 | Build migration ve rollback | App data generation uyumu; no eligible slot -> verified recovery. |
| G084 | 7-6-0 | 9 | M | X15 | Recovery diagnostics export | Local redacted bounded report; raw memory dump yok. |
| G085 | 7-6-3 | 9 | M | X15 | Bootloop / reset fault counters | Unknown explicit; flash write storm yok; safe retry. |
| G086 | 7-6-5 | 9 | M | X17 | Build provenance tanısı | SDK/image hash, target and signature metadata; no key material. |
| G087 | 7-9-0 | 9 | M | X05 | Native data undo | Explicit restore only; credentials yeniden provision; immutable previous. |
| G088 | 7-9-3 | 9 | M | X05 | Recovery after torn writes | No autoformat; select compatible committed record; corruption tests. |
| G089 | 7-9-5 | 9 | M | X17 | Verified eligible firmware recovery | No forced downgrade, irreversible eFuse separately authorized. |
| G090 | 8-2-0 | 4 | N | X21 | Yetkili integration config transaction | Scoped credential validation; rollback and no secret exposure. |
| G091 | 8-2-4 | 4 | N | X21 | Reconnect/repeat idempotency | QoS repeat and revision; no duplicate mutation; no network core dependency. |
| G092 | 8-2-5 | 4 | N | X08 | Integration schema build migration | Version-specific fixtures; unsupported clients visible; no full clone. |
| G093 | 8-6-0 | 4 | N | X21 | Integration local status | Scoped availability and last error; native UI still works; no cloud. |
| G094 | 8-6-4 | 4 | N | X22 | Stream packet counters | Lease/coverage/drop; no external network trace uploads; timeout restores. |
| G095 | 8-6-5 | 4 | N | X08 | Client compatibility diagnostic | Known version/endpoint; no broad parity; fixture required. |
| G096 | 8-7-0 | 4 | N | X08 | Manual legacy adapter enable | Explicit opt-in and admin auth; native simpler; no plaintext admin. |
| G097 | 8-7-4 | 4 | N | X22 | DDP/HA data-path adapter | Keep protocols separate; no UDP cryptographic claim; bounded lease/reconnect. |
| G098 | 8-7-5 | 4 | N | X08 | Versioned client adapter | Pin supported contract; maintain test corpus; no dynamic arbitrary code. |
| G099 | 8-8-0 | 4 | N | X25 | Integration capability list | Discoverable supported endpoints; role-scoped; no secret in manifest. |
| G100 | 8-8-5 | 4 | N | X25 | Build integration compatibility manifest | Release contract and tests; incompatible version explicit; no unsupported claims. |
| G101 | 9-0-0 | 16 | M | X15 | Guided diagnostic checklist | Explain power vs network vs audio; no unqualified live test; read-only. |
| G102 | 9-0-3 | 16 | M | X15 | Fault help from counters | Cause vs correlation separated; unknown when no evidence; bounded ring. |
| G103 | 9-1-0 | 16 | M | X10 | Read-only diagnostic preview | Digital frame sample vs optics; browser static alternative; no output change. |
| G104 | 9-1-3 | 16 | M | X10 | Fault-preview state | Stale/no sample visible; avoid false live image; bounded subscriber. |
| G105 | 9-6-0 | 16 | M | X15 | Local diagnostics export | Redact keys, Wi-Fi/PCM; user explicit action; size bound. |
| G106 | 9-6-3 | 16 | M | X15 | Structured fault counters | Latched fault reason, reset cause and actual validity; no invented measurement. |
| G107 | 9-6-4 | 4 | N | X21 | Network-specific diagnostics | Link/broker availability; no packet capture by default; credential redact. |
| G108 | 9-9-0 | 16 | M | X05 | Guided reset/restore | Explain reset scope and preserve user data where requested; explicit confirmation. |
| G109 | 9-9-3 | 16 | M | X05 | Safe recovery on fault | No software-only safety claim; old/new valid, no autoformat. |
| G110 | 10-1-0 | 9 | M | X10 | Basic parameter preview | User edits without output; typed range; expert controls progressive. |
| G111 | 10-1-2 | 3 | N | X23 | Audio mapping preview | Feature snapshot and test trace; no raw PCM; cap applied if explicitly live. |
| G112 | 10-1-5 | 9 | N | X25 | Build effect reference preview | Host vectors plus same seed; actual MCU performance not inferred. |
| G113 | 10-2-0 | 9 | M | X04 | Scene diff and explicit save | One writer, compare revision; no per-frame writes; native scene. |
| G114 | 10-2-5 | 9 | N | X25 | Schema migration for scene editor | Unknown version non-destructive; compatible data rollback. |
| G115 | 10-5-0 | 9 | N | X23 | Seeded custom scene | Curated grammar; no unrestricted JS; cost admission. |
| G116 | 10-5-2 | 3 | N | X23 | Seeded audio-reactive mapping | Replay feature fixture not raw sound; valid/unknown behavior; cap. |
| G117 | 10-5-5 | 9 | E | X28 | Build-time graph authoring | Typed DAG bounds/cycle checks; curated 1–4 mappings alternative; experimental only. |
| G118 | 10-8-0 | 9 | N | X25 | Parameter metadata for expert editor | Units, ranges, locale independent IDs; bounded schema. |
| G119 | 10-8-5 | 9 | N | X25 | Effect manifest build validation | License/resource vectors and version; reject invalid manifest; no runtime native plugin. |
| G120 | 11-1-0 | 6 | N | X25 | Contribution visual reference | Host reference frames; no hardware equivalence; reviewer tests. |
| G121 | 11-1-5 | 6 | N | X25 | CI generated reference preview | Same seed/version; deterministic vectors; no browser/HIL pass inference. |
| G122 | 11-6-0 | 6 | N | X25 | Minimal reproduction template | Structured test fixtures; no secrets; easier maintenance. |
| G123 | 11-6-5 | 6 | N | X25 | Build diagnostics/SBOM evidence | Resolved dependency hashes and CI; actual build gate not presumed. |
| G124 | 11-8-0 | 6 | N | X25 | Contribution manifest and license | Explicit owner review; EUPL provenance; no copying unreviewed. |
| G125 | 11-8-5 | 6 | N | X25 | Build manifest check | Stable key uniqueness and version; reject missing license/cost/test. |
| G126 | 11-9-0 | 6 | N | X25 | Deprecation and migration guide | Versioned schema; curated registry alternative; owner/support window explicit. |
| G127 | 11-9-5 | 6 | N | X25 | Release rollback and regression policy | Version compatibility and fixture; signed eligible recovery shared; no downgrade bypass |

**Executed integrity check before write:** generated keys=127, group row count=127, sum=1067, all X references exist in prior 36 rows. Group phase counts: M=58, N=67, E=2. Classification counts differ from X15/11/3/3/4 because this table is a finer-grained mapping; no attempt to force proportional phases. More than one group may map to same parent; decisions are not independent demand signals. The original 23,040 tuples were automatically filtered, not individually manually reviewed. The 127 groups have individually authored, concise desk decisions; full technical feasibility of each remains governed by parent/gates. No group-level score derived mechanically from accepted phase.

## T3.4 Counter-review and prioritization

1. **Market perspective:** safe migration is a clear acquisition wedge hypothesis, but WLED has a strong and growing ecosystem and effective backup/preset tools. If migration support costs dominate or users rarely need it, ship native manual scene workflow first and retain statics-only import. Acquisition performance unmeasured.
2. **Embedded perspective:** P0 resource/driver/audio/TLS demands can conflict; default 31,752 B audio plan includes stack, no counting twice. Reduce optional preview/feature density, not security reserve or mic privacy. Safe hardware qualification before output. No mandatory 60fps for every LED count.
3. **User perspective:** most G rows are small interactions/edge cases, not distinct menus. Collapse into Control/Effects/Scenes/More, status reason adjacent to actual state; only advanced diagnostics reveal detail. A12 no drag-only, keyboard and no color-only status. No feature creep by counting 127 groups as 127 features.
4. **Security/reliability perspective:** no imported dynamic commands, no automatic rearm, no stale replay, no misleading OFF/optical state, no arbitrary native plugin. User consent and roles separate. TLS browser bootstrap remains open critical R07. Incomplete auth is not solved by convenience.
5. **Maintenance perspective:** reuse one typed state engine, one fixture registry, one persistence generation protocol, one resource admission. HA MQTT, DDP, WLED migration/adapter all P1 after native core. Avoid multiple parallel UI/network implementations. No support window promise before owner capacity.

Remaining genuine work: detailed line-level reading of the 7 large reports and full external citation/PR chain audit, plus actual version-specific preset corpus if publicly obtainable (no private user data requested). P0/P1 release tests and real comparison measurements remain NOT RUN/outside previously stated desk-only scope. No complete independent human audit. No arbitrary demand for new hardware or toolchain just to close research. This update narrows the prior open group-evaluation task to zero unclassified group keys, but does not assert full report-by-report exhaustive review or universal correctness.

---

# Dördüncü araştırma turu — gerçek preset örnekleri, sürümler arası semantik ve karşı örnekler (2026-12-12)

Girdi: [Luma 5d23ebd7576775ae37d37fd350971a322139c130](https://github.com/decopa-eng/Luma/tree/5d23ebd7576775ae37d37fd350971a322139c130/docs/research), hedef önceki blob `e5bd06a96b1185072801b5735682a71988080280`. İlk üç tur korunur. Bu ek F19/A18 ve X06/X07 ile ilişkili olarak 68 numaralı araştırmayı genişletir; ortak F/A/R kayıtları, INDEX ve kod değiştirilmez. P1 migration önceliği değişmez. Yeni sonuçlar masa başı kaynak incelemesi ve izole model deneyleri; üretim importer, gerçek cihaz veya flash testi değildir.

## T4.1 Kaynak kodu: iki kararlı sürümün somut farkları

WLED v0.15.4 ve v16.0.1 etiketleri üzerinden aşağıdaki sekiz dosya getirildi; ilgili serialize/deserialize, registry ve playlist bölümleri incelendi. Blob SHA'ları içerik kimlikleridir, tag commit SHA değildir. Bunlar iki referans sürüm; bütün fork'lar ve bütün build konfigürasyonları değildir.

| Dosya | v0.15.4 blob | v16.0.1 blob |
|---|---|---|
| [presets.cpp](https://github.com/wled/WLED/blob/v0.15.4/wled00/presets.cpp) / [16](https://github.com/wled/WLED/blob/v16.0.1/wled00/presets.cpp) | 1abcb52b93f4db942b4dfe93ed06d5ba95ff1a47 | 9023baf3444d28d3eae788f677d25bdef8d3bbf2 |
| [playlist.cpp](https://github.com/wled/WLED/blob/v0.15.4/wled00/playlist.cpp) / [16](https://github.com/wled/WLED/blob/v16.0.1/wled00/playlist.cpp) | 36235ab9ea7e2ee8cb9aa028ab67a464ee835885 | c5acecdaf183d6ef754c59a436466598f603aae3 |
| [json.cpp](https://github.com/wled/WLED/blob/v0.15.4/wled00/json.cpp) / [16](https://github.com/wled/WLED/blob/v16.0.1/wled00/json.cpp) | 2126de361d59eafa65da0b46fc1b43dc3cce06a3 | 19c40a38118b90cf8e8fbc8659252f00107f68a4 |
| [FX.h](https://github.com/wled/WLED/blob/v0.15.4/wled00/FX.h) / [16](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h) | e9d447e6ffa8d3b6e9bd55d4a8c4635479d3ca30 | a8f6e1cd76fb348347b00f6354f2e14c903c9496 |

| Konu | Doğrudan kaynak bulgusu | Luma tasarım kararı |
|---|---|---|
| Reserved preset 0 | v16 presets.cpp L102–116, ilk dosya içeriği 0 anahtarında boş nesne | 0 yalnız boş sentinel kabulü; normal sahne ID'si değil, dolu 0 unsupported/reject; normal 1–250 canonical kaynak ID |
| Save scope | v0.15.4 presets.cpp L245–247 ve v16 L246–248: ib, sb, sc ile brightness, bounds, selected only | Eksik alan varsayılan atama/silme değil; scope eksikse açık hedef bağlama gerekir |
| Command preset | presets.cpp L186–198 / L187–199: win ile HTTP komutu veya JSON state apply | Hiçbir win/ps/psave/pdel/rastgele aralık, realtime/network/pin komutu çalıştırılmaz; statik altküme dışı inceleme |
| Silme işaretçisi | json.cpp v0.15.4 L503–625, v16 L574–699: tam bounds ile pasif segmentler yalnız stop=0 kaydı olarak serileştirilebilir | 32 ham kayıt 32 aktif segment demek değildir; sentinel sessizce Luma silme işlemine çevrilmez |
| Renk | aynı serializer üç renk slotu ve RGB ya da RGBW değerleri üretebilir | Tek RGB statik subset ile üç renk/RGBW semantiği ayrı; beyaz kanal 0 olsa dahi otomatik renk uzayı eşdeğerliği iddiası yok |
| Yeni alanlar | v16 segment serializer lc ve bm, root bs ekler; v0.15.4 seçili serializer bu alanları yazmıyor | lc capability metadata olarak incelenebilir; bm/bs blend davranışı, yok sayarak exact deme |
| Effect registry | FX.h static 0, rainbow 8, rainbow cycle 9, Tetrix 44, Blends 115 iki referansta aynı; MODE_COUNT 187 ve 220 | Bazı sayısal kimliklerin korunması tüm katalog/semantik eşleşmesi değildir; 44'ün eski anlam değişikliği yorumda bile mevcut; fx=0 doğrulanmış build için dar aday |
| Playlist time | v0.15.4 playlist.cpp L75–100: dizi dur<=1 ise 100 (10s), scalar farklı; internal dur uint16 tenths. v16 L83–112: dur clamp ve ms dönüşümü, internal uint32 ms; L178 dur=0 infinite | 0, 1, negatif, çok büyük süre, eksik/boş ve kısa array ayrı fixture; format birimi dışarıda 100ms, v16 içeri ms; iki sürüm aynı kabul edilmez |
| Playlist nesting | v16 playlist.cpp L58–65, L132–145, parent playlist state ve tek nested katman guard; v0.15.4 L56–57 doğrudan unload | P1'de playlist import yok; sonraki deneyde version-specific grammar, cycle/dangling/recursive/end=255 policy; sınırsız replay yok |
| Playlist repeat/end | iki sürüm repeat=0 infinite, negative shuffle/infinite, end=255 restore original koşulu | Bunlar kullanıcıya açık semantik; asla düz sayısal preset ID'ye normalize etme, sonsuz olay üretme yok |

Önceki 64 KiB/8 segment/64 preset sınırı ham export için tek kriter olarak kullanılamaz. **Yeni öneri:** ham giriş max 64 KiB (ilk küçük profil), raw segment token sayısı ≤64/record, active segments ≤8 veya daha düşük hedef capability, candidate presets ≤64; dış WLED kaynağında 250 preset olabileceğini kabul et. Bu bir tasarım bütçesidir, gerçek kapasite ölçümü değildir. Üst limiti aşan dosyayı otomatik truncate etme; tarayıcıda ayrı offline seçim/raporlama aracı değerlendirilebilir, fakat seçilen altkümenin bağımlılıkları ve kayıp alanları kullanıcıya açık gösterilmeden cihaza gönderilmez. API küçük komut 4096 B ile özel import staging cap 64 KiB ayrı endpoint/scope sözleşmeleri; aynı request buffer zorunlu değil. Aktif segment kapasitesi ile ham dosya token kapasitesi bağımsız kontrol edilmelidir.

## T4.2 Kamuya açık gerçek veri örnekleri ve gözlemsel tarama

Aşağıdaki kaynaklar kamuya açık; gerçek Luma kullanıcısının özel backup'ı değildir. Sürüm kapsamı sınırlıdır, rastgele/temsili örneklem değildir. İçerik yeni repo dosyası olarak kopyalanmadı; sadece türetilmiş sayımlar, blob kimliği ve linkler kaydedildi. Ana kaynaklar:

- [Snipercaine/WLED-Presets Favorite_Presets.json](https://github.com/Snipercaine/WLED-Presets/blob/main/Favorite_Presets.json), blob 66d960b586da486d533778c6e9edaf7baa7d93f6: 6.284 karakter, 165 satır. Dosya uzantısı JSON olsa da tüm dosya geçerli tek JSON değil: // başlıkları ve ayrı state nesneleri var. Araştırma için boş/yorum satırları atlanıp kalan her satır ayrı JSON.parse ile okundu; 55 nesne, parse hatası 0. Bu yöntem üretim importer'ın yorum silmesi gerektiği anlamına gelmez. Sürüm/build kesin bilinmiyor.
- [WLED issue 2507](https://github.com/wled/WLED/issues/2507): 2022-01-24, kapalı; bildirilen 0.13.0-b6 build 2112080, SK6812. Kamuya açık presets.json örneği, 0 sentinel + 1,2,3 static/effect records + 4 playlist record. Üç sahne kaydında her birinde 32 raw segment, 1 aktif ve 31 stop=0 sentinel; RGBW. Playlist ps=[3], end=1.
- [WLED issue 3139](https://github.com/wled/WLED/issues/3139): 2023-03-19, kapalı; bildirilen 0.14.0-1b. Geçerli, biçimlendirilmiş backup örneğinde 0 sentinel, 1 effect record, 32 raw segment, 1 aktif ve 31 stop=0. Ayrıca sonradan bozulduğu bildirilen ayrı örnek geçersiz JSON; standart parser reddetti. Formatlı JSON'u reddetmek çözüm değil; Luma'nın kendi checked-write/transaction semantiği gerekli.
- [WLED JSON API](https://kno.wled.ge/interfaces/json-api/), [presets](https://kno.wled.ge/features/presets/), [segments](https://kno.wled.ge/features/segments/), [HTTP API](https://kno.wled.ge/interfaces/http-api/), [MoonModules JSON API](https://mm.kno.wled.ge/interfaces/json-api/): komut, preset ID, scope, toggle/cycle/random, segment deletion ve custom kataloglar. Dokümantasyon hareketli; kesin davranış için kaynak build gerekir. MoonModules fork uyumluluğu otomatik varsayılmaz.

Gerçek yürütme: 55 topluluk state örneği + 4 ve 1 backup record = 60 kayıt, reserved 0 anahtarları kayıt sayısına dahil edilmedi. Topluluk dosyasında 54 seg object ve 1 seg array, 55/55 bounds eksik, 55/55 fx nonzero; toplam 165 renk slotundan 162 RGB, 3 RGBW. 55 örnek bir cihazdan export edilmiş tek backup değildir. Basit risk işaretleyici aşağıdaki nedenleri saydı; bir kayıt birden çok nedene sahip olabilir.

| Gözlenen alan / inceleme nedeni | Kayıt |
|---|---:|
| Segment scope açık değil |55|
| Statik 0 dışı effect mapping gerekli |58|
| Nonzero palette mapping gerekli |31|
| RGBW değerleri |4|
| stop=0 sentinel/delete semantiği |4|
| Playlist |1|
| İnceleme gerektiren toplam |60/60|
| Dar statik candidate (bu örneklemde) |0/60|

Sınıflandırıcı yalnızca komut/playlist alanı, seg object veya array, exact stop=0-only sentinel, eksik bounds, nonzero/unknown fx, RGBW ve nonzero pal işaretlerine baktı. Bu bir tam parser, gerçek sahne dönüştürücü veya uyumluluk yüzdesi değildir. Kayıtların %100 review çıkması öncelikle bu seçili corpus'un efekt odaklı ve eski sürümlü olmasının sonucudur. WLED'den geçiş imkansız demek değildir. Tam tersine statik subset tek başına kullanıcı ediniminde yetersiz kalabilir; manuel hedef/renk eşleme ve anlaşılır unsupported raporu F19 P1 değer önerisinin kritik parçasıdır. Üretim MVP'ye migration zorunlu eklenmez.

## T4.3 İzole negatif ve sınır vaka deneyi — gerçekten çalıştırıldı

Python 3 stdlib ile raw UTF-8 byte girişi, duplicate key tespiti (object_pairs_hook), non-finite constant reddi, 64 KiB sınırı, JSON parse sonrası max depth=12, strict int/bool, segment shape, ham count≤64, aktif≤8, id 0..63 tekil, geometry 0≤start<stop≤300, fx=0 ve tek RGB slotlu minimal aday, unknown fields review, catalog/revision boolean önkoşulu olan saf sınıflandırıcı çalıştırıldı. Bu **araştırma modeli** gerçek device parser değildir. Tek preset record üzerinde çalışır; root backup mapping/canonical numeric key validation, actual WLED effect catalogue ve endpoint/credential doğrulaması kapsam dışıdır. Revision ve catalogue eşleşmesi input boolean, gerçek digest/auth kontrolü değil. Raw parser depth kontrolü parse sonrasıdır, firmware bounded/streaming parser için yeterli güvenlik garantisi değildir. Nesne içi Unicode/escaped duplicate kontrolünün bazı örnekleri çalıştı, tüm Unicode eşdeğerlikleri değil. Output sadece CANDIDATE/REVIEW/REJECT/NOOP sınıfı, fiziksel veya kalıcı state değişikliği yok.

| Beklenen sınıf | Test sayısı | Çalışan modelde sonuç |
|---|---:|---|
| CANDIDATE |3|3|
| NOOP |3|3|
| REJECT |24|24|
| REVIEW |12|12|
| Toplam |42|42 eşleşme, 0 farklı|

Tekrar üretim baseline (UTF-8 JSON): `{"on":true,"bri":128,"seg":[{"id":0,"start":0,"stop":300,"fx":0,"col":[[255,80,0]]}]}`. Aşağıdaki kayıt beklenen ve görülen sınıfları birlikte gösterir; baseline dışındaki örnekler bağımsız değişikliklerdir.

| Fixture grubu | Tekil örnekler (beklenen = görülen) |
|---|---|
| Aday 3 | baseline; on=false; bri=0 |
| No-op 3 | boş object; seg=[]; yalnız n metadata |
| Parse/bounds reject 10 | duplicate root bri; duplicate nested id; escaped duplicate br\\u0069; malformed JSON; NaN; invalid UTF-8; 65.537 byte; depth>12; null; array root |
| Type/range reject 4 | bri=true; bri=1.0; bri=256; on=1 |
| Segment reject 7 | 65 raw sentinel; 9 aktif segment; duplicate id; stop=0 with active fields; stop=301; start=-1; RGB component=256 |
| Diğer reject 3 | RGB bool; stale revision; 129-byte name |
| Review 12 | on="t"; win macro; playlist; unknown root key; single stop=0 sentinel; 1 active+31 sentinel; missing scope/seg object; nonzero fx; random fx; RGBW; three color slots; unknown catalogue |

Önemli: CANDIDATE burada sözdizimsel ve dar model uygunluğu; exact semantic veya apply izni değildir. Örneğin bri=0 ile on=false etkilerinin WLED ve Luma'da birlikte nasıl tutulacağı özellikle test edilecek, son parlaklık kaybı önlenmeli. NOOP kayıt yeni sahne oluşturmaz; boş seg array fiziksel silme veya scene reset anlamına gelmez. stop=0 ile aktif alanlar bir arada bulunuyorsa model reject; gerçek WLED deletion semantiğinin güvenli yorumlanacağı daha geniş adapter ileride ayrı fixture ister. Python parser'ın ondalık bilimsel gösterimi float sayması ve strict int yaklaşımı kasıtlı dar subset; cihazın kabul etmemesi gereken coerce davranışları. Her sentetik vaka özel üretim import işleminin PASS sonucu değildir. Önceki 22-case predicate farklı model olduğundan 42 ile toplayıp 64 bağımsız production test diye sunulmaz.

## T4.4 Kabul sözleşmesi ve ürün kararı düzeltmesi

İki aşamalı migration pipeline önerisi:
1. Offline document analyzer: max byte/token/depth, canonical key ve duplicate, root map vs single record vs commented collection, explicit source type; no regex-based sanitization that changes meaning. Source version and build known/unknown. Unknown kaynak "exact" değil. Orijinal dosya unchanged.
2. Record graph: reserved zero sentinel ayrı; record IDs stable external key, no insertion/order assumptions; active/tombstone classification, preserve scope. Playlist edges ve special end conditions ayrı immutable graph, no recursion execution.
3. Capability-aware mapping: semantic effect/palette version+parameter units; partial scenes bind explicit target; RGBW/geometry/layer/calibration mismatches review. Unsupported per-record reasons, byte/active limits and no silent truncation.
4. Plan: keep existing vs replace vs import-as-new, explicit revision and source digest, exact/approximate/unsupported/unsafe report, user resolves all actionable ambiguity. Plan never enables output, mic, network, GPIO, OTA or writes to source. No credential transfer.
5. Device staging: separately authorized endpoint, independently validated schema/digest/revision and bounded allocation, duplicate request protection, write/check/commit, previous compatible generation preserved. User confirms selection, LED activation separate. State applied/durable/TX/optical separate.

New A18 sub-gates (proposed, not passed on actual firmware): (a) raw canonical root sentinel and duplicate detection, (b) >8 raw with ≤8 active legitimate report, >8 active deny, (c) stop=0 tombstones never auto-delete existing Luma scene, (d) missing scope never assume all LEDs, (e) v0.15.4/v16 playlist timing and nested behavior classified version-specifically, (f) malformed document no writes, (g) unknown/custom catalog no exact claims, (h) user resolve approximate/color/brightness state, (i) stale revision/replayed plan deny without mutation, (j) partial save/power cut previous compatible generation. Public examples now available for historical corpus, but source-build-specific v0.15.4/v16 real-device exports with verified catalogs still not collected; no real target migration run. Maintain small fixture descriptions, hash provenance, source URL and expected classifications; avoid republishing user-specific backups or secrets.

**Priority remains P1**: safe import can differentiate but full parity is expensive and source-dependent. Existing WLED supports export, presets and sophisticated state; don't advertise novelty or measured superiority solely from parser tests. First native scene and recovery, then statics-only importer and manual mappings; richer playlist/command interpretation stays deferred. No public API command execution support proposed. This correction covers one substantive earlier gap (real sample access and source semantics); all 127 group dispositions and 36 package decisions remain traceable and unchanged.

## T4.5 Research closure status, unresolved work

This round executed public corpus observation (60 records, 1 malformed separate example), source comparison (8 files, selected relevant code), 42 synthetic isolated classification cases. No report files missing. The 7 large specialist reports were previously fetched and section-level reviewed; this round does not convert that into complete line-level reading. Full external source/PR fix ancestry audit, verified v0.15.4/v16 source-build export corpus, user/device comparative tests and production implementation remain uncompleted. Physical/independent external validation is outside prior desk-only constraints, not a fabricated PASS. This is a material advance, not an endless repetition of counts; do not mark 100% exhaustive/hatasız. Only this product research file is revised. New limits and stage policies are proposed engineering choices, not owner-approved board/firmware release decisions.

---

# Beşinci araştırma turu — bütün kararların izlenebilirliği, güvenli yerel erişim ve model karşı denetimi (2026-12-12)

Girdi: [6beb30ab2e30d66019a2e039904b9ae35f34d6e3](https://github.com/decopa-eng/Luma/tree/6beb30ab2e30d66019a2e039904b9ae35f34d6e3/docs/research), başlangıç hedef blob `b04880f665105e71dc4b815cc8f2b8439b970253`. Önceki dört tur korunur. Bu turda [FEATURE_DECISIONS](FEATURE_DECISIONS.md) blob 129662886031f4491e7a2e135d2b006cab8b604e, [ACCEPTANCE_CRITERIA](ACCEPTANCE_CRITERIA.md) blob ce7bbfdaae9a69e39cbd679e5feab071d1b6d051 ve [76](76-independent-technical-audit.md) blob cf35a79238b615910ca624c55c25614f93ddaa3b tam metin okundu. 58–67 L68–100, 38–47 L163–189, 18–27 L166–215, 08–17 L161–182 ayrıca ayrıntılı okundu. Bu kapsam önceki incelemeleri genişletir, yedi büyük raporun tüm satırlarının eksiksiz okunması anlamına gelmez. Üretim firmware yazılmadı; bu belge dışındaki araştırma ve ortak kayıtlar değiştirilmez.

## T5.1 Karar tablosu bütünlüğü ve ağırlık duyarlılığı

JavaScript ile ortak F01–F50 satırları, A01–A27 kimlikleri ve önceki X01–X36/G001–G127 satırları tekrar sayıldı. F dağılımı P0=20, P1=12, P2=8, P3=2, X=8; toplam 50. Tüm 50 kayıt için 3V+2F−C−2R tekrar hesaplandı; 0 aritmetik fark, 0 mevcut olmayan A referansı. Bu yalnız belge bütünlüğüdür. X tablosundaki F01/02 gibi kısaltılmış referanslar açıkça ayrıştırıldı; 47 farklı F kimliği doğrudan kapsanıyor. F25/F33/F39 doğrudan eksik. Aşağıdaki üç ek karar eksik bağlantıları tamamlar; 36 paketi 39 bağımsız ürün özelliği gibi saymaz, ortak 50 kararın önceliğini değiştirmez.

| Ek iz | Ortak karar | Ürün değeri ve alternatif/itiraz | Kaynak ve bağımlılık tahmini | Ölçülebilir kabul / risk |
|---|---|---|---|---|
| T5-F25 | F25 P1 koşullu, dört mixed RMT çıkış | Aynı kurulumda daha kısa hat ve bölgesel bağlantı; tek uzun şerit veya ayrı kontrolcü daha basit. Çoklu çıkış her zaman hızlanma değildir. | CPU C2, RAM R2–R3, flash F1–F2, güç A/U, geliştirme H/bakım H, UI1; board/per-lane timing, tek native DMA TX, doğrulanmış non-DMA backend, pin sahipliği ve bağımsız branch protection | A01/A02/A14/A25. Her lane ve kombinasyon finite admission; IN_FLIGHT buffer overwrite=0, 1h referans stress corrupt frame=0, actual peak reserves; desteklenmeyen profile 4 kanal vaadi yok. En güçlü risk ISR contention ve EMI. |
| T5-F33 | F33 P2 ertelenmiş, timeline/keyframes | Profesyonel sahne geçişleri; basit playlist ve scene timer aynı günlük işi daha düşük öğrenme maliyetiyle çözer. | CPU C0/C1 cursor/interpolation, RAM R1–R2, flash F1–F2, güç U, D/B H/H, UI2. Typed params, monotonic clock, deterministic easing, bounded keyframes ve scene schema. | A16/A21/A22. Yeniden açma: gösterilmiş görev ihtiyacı, timeline monotonic seek/loop, bounded keys, invalid/cycle reject, keyframe UI non-drag alternatifi. No auto replay after reboot. |
| T5-F39 | F39 X reddedilmiş, her piksel her kare OKLab | Perceptual interpolation değeri olabilir ama aynı palette bake ile büyük ölçüde elde edilebilir; ayrı per-pixel floating transform hot path'i gerekçesiz. | CPU C2, RAM R0–R1 scratch veya profile bağlı, flash F1, güç A, D/B M/M, UI0. Float benchmark yok; bağımsız doğrulanmış color model gerekli. | A21/A25. Mevcut ret korunur. Sadece ölçülmüş görsel gereksinim + LUT/bake alternatifinin yetersizliği + matched peak/latency/power kanıtıyla yeniden açılır. X24 pre-bake alternatifidir. |

Böylece X tablosu 47 F referansı + bu 3 ek iz = 50/50 belgesel karar kapsaması. X13 comfort, X11/12 shared audio gibi paketlerin örtüşmesi sürer. Bu eşleme her F için bağımsız benchmark, güvenlik onayı veya kullanıcı ihtiyacı kanıtı değildir.

Ağırlık duyarlılığı gerçekten yürütüldü: 50 F satırı × 9 kombinasyon = 450 puan hesabı. Değer ağırlığı w=2,3,4; risk cezası q=1,2,3; score=wV+2F−C−qR. Diğer girdiler aynı öznel uzman varsayımlarıdır. Her senaryonun toplam aralığı ve her fazda tüm dokuz senaryoda pozitif olan kayıt sayısı:

| Faz | Kayıt | Her senaryoda pozitif | En düşük–yüksek score |
|---|---:|---:|---|
| P0 |20|20|4…28|
| P1 |12|9|−2…20|
| P2 |8|0|−6…14|
| P3 |2|0|−9…4|
| X |8|0|−16…5|

Sıfır/eşik işareti değişen 15 kayıt: F20, F24, F25, F27, F28, F29, F30, F31, F32, F33, F39, F40, F41, F42, F50. Bu nedenle P1 adapter/ölçüm sensörü/multi-output özellikle kaynak ve gerçek talep kanıtına bağlı. Pozitif puan tek başına kabul değildir (F39/F50 örneği); safety, privacy, feasibility ve hard gate veto her zaman önce. P0'ın bu testte pozitif olması gerçek kullanıcı sıralamasını doğrulamaz; girdiler ve ilk portföy aynı araştırma sürecinden geliyor.

## T5.2 A07/R07 — yerel güven zinciri, internet bağımsızlığı ve tarayıcı ergonomisi

Birincil kaynaklar (2026-12-12 erişimi):
- [ESP-IDF v5.5 provisioning](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/provisioning/wifi_provisioning.html) ve [Unified provisioning](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/provisioning/provisioning.html): Security 2 SRP6a + AES-GCM; protocomm setup ve sonraki genel HTTP yönetim kanalı ayrı protokollerdir. Pinned S3 SDK ve client desteği G1/G2.
- [ESP-IDF v5.5.6 S3 HTTPS server](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32s3/api-reference/protocols/esp_https_server.html): HTTPS server desteği var; server sertifika sunabiliyor diye istemci sertifikaya güvenmez, gerçek handshake heap ayrıca.
- [CA/Browser Forum TLS Baseline Requirements](https://cabforum.org/working-groups/server/baseline-requirements/requirements/) kamuya güvenilen CA'ların internal names ve reserved IP adresleri için sertifika düzenlememesini şart koşar. Genel IP sertifikaları var diye RFC1918 IP veya .local için public trust çözülmüş değildir. [RFC 9525](https://datatracker.ietf.org/doc/html/rfc9525) sunucu kimliği eşleşmesini tanımlar; mDNS adı/IP değişimi sertifikanın doğruladığı identity'yi değiştirebilir.
- [MDN secure contexts](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Secure_Contexts), [Service Worker](https://developer.mozilla.org/en-US/docs/Web/API/Service_Worker_API), [Local network access](https://developer.mozilla.org/en-US/docs/Web/Security/Defenses/Local_network_access): localhost istisnası uzak özel IP için genel güven istisnası değildir; tarayıcı izinleri ve mixed-content istisnaları TLS peer authentication yerine geçmez. LNA/PNA davranışı sürüm/platforma göre test edilmelidir.

**Çelişki:** İlk kullanım 5 dakika, zorunlu app/cloud yok, rastgele ev ağı, browser-only güvenli pairing ve browser tarafından güvenilen HTTPS aynı anda kolay sağlanamayabilir. Bu ürünün en önemli çözülmemiş edinim risklerinden biridir. QR'da fingerprint göstermek, standart browser JS'nin TLS doğrulamasından önce gelen sertifika hatasını güvenli şekilde otomatik aşacağı anlamına gelmez. Korumalı SoftAP ve protocomm Security 2 yalnız setup doğrulamasına hizmet eder; management session için trust lifecycle ayrı tasarım ister.

| Seçenek | Kullanıcı değeri | Maliyet / itiraz | Karar |
|---|---|---|---|
| Plain HTTP + güçlü parola | En kolay kurulum | LAN snooping, credential/session exposure, client spoof, secure-context eksik | Production yönetim reddedildi; yalnız secrets-free help/discovery veya önceden belirlenmiş fiziksel lab scope |
| Self-signed + warning bypass | Offline, küçük server | Kullanıcıya MITM uyarısını atlatmayı öğretir; browser fingerprint otomasyonu değil | Reddedildi |
| Yerel güvenilir CA / doğrulanmış device certificate | WAN bağımsız, native browser UI | CA trust installation/revocation OS ve browser farkları, name/SAN lifecycle; CA private key risk; setup friction | Deney/profil adayı; trust anchor out-of-band doğrulanmalı; kullanıcıya global root kurmayı varsayılan dayatma yok |
| Native helper / pinned client ve Security 2 setup | Fiziksel PoP ile güçlü başlangıç ve doğrulanmış kimlik adayı | Ek platform uygulaması ve dağıtım/bakım; browser-only hedefiyle gerilim; pin rotation/recovery | G1 karşılaştırmalı tasarım adayı, zorunlu client kararı henüz yok |
| Güvenilir local gateway + secure device link | HA/kurulumcu ekosistemiyle uyum | Gateway sertifika güveni ve authenticated device leg ayrı; yeni dependency | İsteğe bağlı advanced profile; P0 zorunlu gateway yok |
| Public domain + publicly trusted cert, local DNS | Bilinen browser trust | domain/renewal/DNS/TLS yaşam döngüsü, secret provisioning, offline expiry | Opsiyonel kullanıcı yönetimli advanced; WAN zorunluluğu yok |

Minimum kabul: physically authorized time-limited setup; setup secret unique, no shared factory key; device identity confirmation independent of untrusted transport; issue/store per-device key without exposing private key in export; correct SAN/identity; wrong peer/expired/revoked/wrong name reject; authorized certificate renewal and rotation; DHCP/IP change tested; physical recovery revokes old admin sessions and pairing as configured, never silently disables auth; no auto-open AP; broker/gateway optional. If no verified trust path, management capability disabled, local physical/core offline behavior preserved as qualified. No claim that A07 resolved. Network setup 10min and security setup 5min differ: propose default physically opened 5min, extension explicit within bounded 10min maximum, owner/G1 selection; not automatically reopen. No new permanent CA installation or hardware action authorized.

Resource and maintenance: TLS handshake concurrency one initial per supported profile until measurement; active session and subscriber caps separate. KDF login worker outside render with rate-limit and bounded admission, no denial by persistent global lock. Old security report 16KiB generic HTTP body/depth16 versus final 77 native command 4096B/depth8; smallest endpoint-specific limit governs command path. T4 import staged 64KiB/depth12 separate, no broad global body limit increase. OTA streaming signed image path distinct. Admin bootstrap and key management are P0 release-critical X16, not additional feature count.

## T5.3 Gerçek çalıştırılmış bağımsız model tekrarları

Bu tur Python 3 stdlib ile önceki T4.3 sınıflandırma politikasının yeni bir referans modeli gerçekten çalıştırıldı. Sonuç: 42/42 beklenen sınıf, CANDIDATE=3, NOOP=3, REJECT=24, REVIEW=12, fark=0. Bu önceki modelin kaynak kodunun birebir bağımsız audit'i değil; aynı vaka sözleşmesinin yeniden gerçekleştirilmesi. Toplam 84 bağımsız ürün testi diye birleştirilmez. Kullanılan model duplicate object keys (escaped keys dahil), UTF-8 decoding, size/depth, strict int/bool, segment cap/geometry/id/color, unknown fields, sentinel, catalogue/revision önkoşulu kontrol eder. Review dalı bazı başka invalid alanlardan önce dönüyor olabilir; REVIEW uygulanabilir anlamına gelmediği için cihazın bağımsız validation gereksinimi sürer. Parse sonrası depth check gerçek streaming/parser dayanıklılık kanıtı değildir.

Ek standart kaynak denetimi: [RFC 8259](https://datatracker.ietf.org/doc/html/rfc8259) duplicate isimleri interoperability sorunu olarak tanımlar; [RFC 7493](https://datatracker.ietf.org/doc/html/rfc7493) I-JSON'da duplicate member name ve unpaired surrogate yasaklar; [RFC 8785](https://datatracker.ietf.org/doc/html/rfc8785) canonical serialization için I-JSON ve deterministic property order gerektirir. `JSON.parse` tek başına duplicate rejection sağlamaz. T4 modelinde tüm string değerleri için unpaired surrogate/noncharacter ve exponent overflow kontrolü eksiksiz değildir; 42 eşleşme bu açıkları kapatmaz. Yeni öneri: raw byte SHA-256 ile source file kimliği; plan canonicalization için sürümlü açık schema, validated types ve gerekiyorsa doğrulanmış JCS implementation, unicode normalization'ı sessizce uygulama; uint64 epoch/revision wire decimal string, safe integer sınırı ve digit limit; raw digest ile canonical plan digest farklı. Canonical hash yetkilendirme/imza değildir; server-side principal/epoch/revision/TTL ve explicit approval bağlanır. Prototypal keys `__proto__`, `constructor`, `prototype` generic merge'e verilmez; object allowlist/typed fields zorunlu. Yeni negative fixtures gerektirir, henüz üretim testinde koşulmadı.

### 256 durumlu otomasyon öncelik kontrolü

Ayrı Python exhaustive Boolean model çalıştı; 8 giriş: hardware fault, explicit OFF, mic mute, manual takeover, admitted stream lease, rule request, valid clock, rule audio-derived. Çalıştırılan mantık (araştırma modeli, üretim scheduler değil):

```python
from itertools import product
from collections import Counter
counts = Counter()
violations = []
for fault,off,mute,manual,lease,rule,clock,rule_audio in product([False,True],repeat=8):
    if fault or off: result='OFF'
    elif manual: result='MANUAL'
    elif lease: result='LEASE'
    elif rule and (not rule_audio and clock or rule_audio and not mute):
        result='RULE'
    else: result='BASE'
    counts[result]+=1
    if ((fault or off) and result!='OFF'
        or (mute and rule_audio and result=='RULE')
        or (not clock and not rule_audio and result=='RULE')):
        violations.append(result)
assert not violations
```

| Çıktı | Durum sayısı |
|---|---:|
| OFF |192|
| MANUAL |32|
| LEASE |16|
| RULE |4|
| BASE |12|
| Toplam |256|

Üç invariant için 0 ihlal: fault/OFF en üst, mute audio-derived rule'u veto, invalid clock wall schedule'u veto. Bu model rule türünü yalnız wall/audio olarak ayırır; monotonic timer, stale audio validity, sensor/clock uncertainty, session revocation, queue ordering, reboot/persistence/latched hardware fault, race ve lease expiry gerçek sistem davranışları dahil değil. Özellikle mute bütün ışığı kapatmaz ve manual/lease sonucunun audio-derived efekt bileşeni ayrıca render AudioFeatures generation veto ile engellenir. 'OFF' soyut komut sınıfı; LED'in fiziksel güç kesildiğini ispatlamaz. 256 sayısı üretim test sonucu veya 256 farklı kullanıcı senaryosu değil. Tam A06/A08/A16/A17/A24/A25 HIL ve stateful testleri açık.

### Deadline kaynak karşı örnekleri

Python ile 100,300,600,1000,2000 piksel modern eşit-bit 1.30us+350us wire modeli yeniden hesaplandı; 55fps ve 29fps hedefleri için seri yürütmede teorik kalan zaman (render+diğer overhead henüz yok):

| N | Wire ms | 55fps kalan ms | 29fps kalan ms |
|---:|---:|---:|---:|
|100|3.47|14.712|31.013|
|300|9.71|8.472|24.773|
|600|19.07|−0.888|15.413|
|1000|31.55|−13.368|2.933|
|2000|62.75|−44.568|−28.267|

Negatif seri margin, wire süresinin period'u geçtiği bu örneklerde ideal overlap ile de hedef FPS'ye erişilemez. Pozitif margin ise scheduler/ISR/alloc/transition/DSP/TLS yükleriyle uygunluk kanıtı değildir. 08–17 §8 eski task priorities 8/5/3 ile 77 audio18/render12/state10/network5–8/persist3 farklı; nihai öncelikler ölçüm sonucu seçilir. Hiçbir core daima boş varsayılmaz. 08–17 §8 FREE/READY/IN_FLIGHT/QUARANTINED buffer semantiği özellikle X20/X24/T5-F25 için ortak sözleşme. Timeout'ta buffer geri alma, completion/drain kesinleşmeden yapılmaz. 18–27 §21–22 crossfade snapshot ek 6N B; group isolation RGBA16 ek 8V B; 300px örnekleri 1800B ve 2400B. Bunları her render için zorunlu allocation yapma. Frame-level current limit geçiş/dither/stream dahil son drive codes üzerinde; kullanıcı comfort ve güç cap governor tarafından aşılamaz.

## T5.4 Ürün kalitesi ve kapsam kararı

Bu tur 50/50 ortak karar izlenebilirliği (47+3), 450 puan duyarlılık hesabı, 42 ayrı model tekrar sonucu, 256-state Boolean policy testi, 5 wire budget senaryosu ve A07 resmi kaynak karşılaştırması ekledi. 36 paket ve 127 grup sayısı değişmedi; önceki 23,040/1,067 sayıları korunur. Yeni araştırma odağı gerçek karar boşluğu ve güvenli kullanım, fikir adedi artırmak değil. Tam bağımsız güvenlik incelemesi, browser/device trust deneyi, real-world test, actual SDK build yok.

Masa başı teslim kapsamındaki tüm 8 başlık, 127 grup ve ortak 50 karar belgelenmiş; fakat kullanıcının ilk talebindeki büyük raporların tüm satırlarını ayrıntılı okuma ve tüm dış kaynak/fix zincirini inceleme henüz tamamlanmış değildir. Bu tur 76/F/A tam okuma ve dört büyük raporun ek hedefli bölümleri ile ilerledi. 60 public preset örneği tarihi/unknown build corpus; v0.15.4/v16.0.1 verified device-export corpus yok. Mutlak eksiksizlik/hatasızlık iddiası yok. Yeni tasarım seçenekleri, eşikler, phase önerileri owner onayı veya üretim yetkisi değildir. Gerçek donanım, bağımsız kullanıcı ve dış test kaynaklarının önceki kısıtları desk-research teslimi için tekrar talep edilmez; A kritik release kapıları kapalı. Önceki kaynak/hesap/karar kayıtları korunur; başka dosya düzenlenmez.

---

# Altıncı araştırma turu — ağ ve donanım raporlarının tam metin denetimi, akım bütçesi ve protokol karşı örnekleri (2026-12-12)

Girdi: [98bbffca1ce97a41db7977b75747958c27cfcd59](https://github.com/decopa-eng/Luma/tree/98bbffca1ce97a41db7977b75747958c27cfcd59/docs/research), başlangıç hedef blob `78135746f4400f75a373cc5ff19cab57b4162673`. Önceki beş tur korunmuştur. Bu turda iki uzman raporu **tam satır aralıklarıyla modele getirildi ve baştan sona incelendi**: 38–47 (L1–90, L91–162, L163–253, L254–373, blob a7c1e42a159c5df303eb3574ac39f406e965f089) ve 48–57 (L1–100, L101–200, L201–322, L323–456, blob 42d487c1faa374f858717a4e7c1ed8c65a1806c7). Toplam 829 satır; harici referansların tamamı veya PDF'ler baştan bağımsız incelenmiş değildir. 01–07, INDEX, ROADMAP, RISK_REGISTER, 76, 77, F/A önceki turlardaki tam metin incelemeleriyle birlikte korunur. Kalan uzun dosyalar 08–17, 18–27, 28–37, 58–67 ve ek 78–92 hâlen hedefli/bölüm düzeyi kapsamındadır, tüm satırları okunmuş değildir. Bu belge dışına yazılmaz.

## T6.1 Ağ/entegrasyon raporu — her konu için ürün etkisi

| Kaynak bölümü | İncelenen sözleşme / kullanıcı problemi | Öncelik ve kanıt |
|---|---|---|
| §0, §38 | HTTP/WS vs SSE/UDP/codec; 4KiB/depth8/32 op; exact decimal uint64; dedup cache principal+epoch+ID, bounded TTL 64/60s; one writer, preview backpressure | F07/08/11/16 P0; dedup guarantee bounded, offline destructive replay yok. CBOR yalnız ölçülmüş faydayla. A07/08/11/15. |
| §39 | monotonic/wall ayrımı, four-timestamp offset/asymmetry, scheduled latch, uncertainty, partial commit | F17 timer P0; distributed sync F30/31 P2 deferred. No clock validity -> wall rules skip; no optical sync claim from ACK. A16/24. |
| §40/40.1/40.2/40.3 | DDP/Art-Net/sACN/TPM2 variants, packet size, coverage vs frame identity, owner/lease, MTU | Ortak F18 P1, F41 P2; eski DDP P0 ve E1.31 P1 önerileri tarihsel. TPM2.NET ilk ürün kapsam dışı/opsiyon adayı. A17/25. |
| §41 | HA MQTT state and availability, separate credential, retain/live difference, broker independent | F21 P1; no stale command, no optimistic state. A20. |
| §42 | radio families, Matter/Thread/Zigbee, BLE/ESP-NOW, coexistence and certification | F42 P3; setup transport candidate separate from general support. No RF/SKU or certification promise. |
| §43 | reconnect/backoff, physical pairing, protected recovery, IP fallback, browser trust | F07/09/11 P0; network-only reset preserves scenes; TLS trust R07 unresolved. A07/09/11. |
| §44 | typed local rules, DST, cooldown, bounded hops, precedence | F17 P0 simple timer; F44 P1 contextual rules; 8-rule small initial profile hypothesis, no arbitrary code. A16. |
| §45 | peer/group topology, fixed leader, partial semantics, membership identity | F30/31 P2, despite earlier P1 group proposal; no atomic physical result during partition. A24. |
| §46 | WLED compatibility adapter, schema/version, no fake identity, plain legacy security limits | F19/20 P1 separated import vs live adapter; F36 rejected clone. A18/19. |
| §47.1–47.3 | xLights, LedFx, Hyperion, OpenRGB, SignalRGB, HA, Node-RED, FPP, QLC+ compatibility hypotheses, benchmark protocol | Actual client versions/pcap not run; external apps optional, no all-protocol support marketing. A17/19/20/27. |
| §47.4–47.6 | OpenRGB historical datatype regression, SignalRGB closed driver, DDP original unavailable, standards scope | P1 strict DDP first, explicit legacy only real need + fixture; no claim every driver works. |
| §47.7–47.8, source register | N01–N26, corrected IPv6 MTU, decimal revisions, TLS, retain/replay, OFF under pressure | shared A gates unchanged; all N physical tests NOT RUN. |

Clarification of T5 provisioning window: initial physically authorized pairing (example 5 min) and protected network recovery (example 10 min) are **separate purposes/scopes** per §47.7; not automatically one common extension window. Exact timeouts G1 decision, explicit bounded authorization, no default auto-open recovery AP. 60s connect/confirm UX target and 120s candidate rollback deadline not guaranteed SLA. Device-side physical controls work only within admitted safety profile.

New direct primary web checks on 2026-12-12:
- [MQTT 3.1.1 §3.3.1.3](https://docs.oasis-open.org/mqtt/mqtt/v3.1.1/os/mqtt-v3.1.1-os.html) retained delivery on new subscription vs live delivery to established subscriber; [MQTT 5](https://docs.oasis-open.org/mqtt/mqtt/v5.0/os/mqtt-v5.0-os.html) retain handling and retain-as-published subscription options.
- [HA MQTT Light](https://www.home-assistant.io/integrations/light.mqtt/), [HA MQTT](https://www.home-assistant.io/integrations/mqtt/): supported JSON state/discovery/availability, command retain controls and message expiry option. No actual HA broker/device connection was made.
- [WLED DDP](https://kno.wled.ge/interfaces/ddp/), [WLED WS](https://kno.wled.ge/interfaces/websocket/): documented DDP port and WS encapsulation support, not evidence of exact compatibility with Luma.
- GitHub REST rechecked [#5532](https://github.com/wled/WLED/issues/5532), closed 2026-04-30, reporter's v16 nightly/OpenRGB regression; [PR #5547](https://github.com/wled/WLED/pull/5547) merged 2026-05-13, merge commit 0f30c54ca6d621feed1cb2ccedd06d527d36f5d4, wider header acceptance and length checks; [#5380](https://github.com/wled/WLED/issues/5380) closed 2026-03-29, invalid/status packet report. These three are historical regression evidence, not current vulnerabilities or independently reproduced bugs. Direct OpenRGB source, SignalRGB native driver, original DDP normative spec and full ANSI E1.31-2025 not revalidated.

## T6.2 Two fundamental protocol counterexamples

**DDP coverage is necessary, not sufficient for coherent sender frame.** Python tuple equality model executed: observations from same authorized source, seq=0 allowed, offset0 RGB red (PUSH false), offset3 RGB green (PUSH true). Hypothesis H1 both packets originated same sender frame; H2 offset0 from earlier frame, offset3 from later, other packets lost. Receiver observes identical packet fields/payload, complete coverage in both. Without explicit frame ID, no algorithm observing only those fields can distinguish H1/H2 universally. This is an indistinguishability counterexample, not packet capture or full DDP parser test. Even with seq 1–15, wrap and inter-frame loss may produce ambiguity; additional assumptions need fixture evidence. Therefore never promise perfect coherent multi-packet frame reconstruction. Strict profile rejects observed missing coverage/conflicting duplicate/invalid flags; stage only bounded allowed sender, deadline and epoch; N22/A17 test cross-frame mixing and report residual ambiguity. Single-packet 300 RGB example avoids inter-packet frame assembly, but still no authenticated source identity or guarantee of freshness. If user needs stronger integrity, native protocol with authenticated session/generation/frame ID and bounded coverage required, not weakening legacy parser. F18 remains P1.

**MQTT retained flag cannot identify every retained publication in v3.1.1.** 4-state truth table executed in Python, abstract broker semantics from standard §3.3.1.3:

| Publisher retain | Newly subscribing after publication | Delivered | Receiver RETAIN |
|---|---|---|---|
|0|no (live established)|yes|0|
|0|yes (no queued message in this model)|no|—|
|1|no (live established)|yes|0|
|1|yes|yes|1|

The two established-subscription observations can be identical. Receiver reject(RETAIN=1) prevents replay on subscription, not all publishers marking live command retain. Broker enforcement or vetted publisher configuration, retained topic cleanup and non-durable command sessions; MQTT5 options if negotiated and verified. MQTT5 retain-as-published can preserve flag on live forwarding, retain handling can suppress replay on subscription; neither alone proves freshness/authorization. HA native light commands are absolute values and generally lack custom requestId/epoch; do not expose toggle, require current authorized integration generation, no automatic offline command queue. Explicit physical/user OFF policy vetoes even a valid late command until rearm; ordinary absolute ON under normal control policy separately allowed. Duplicate absolute command no-op only within defined state semantics; two identical commands separated by other state changes aren't generally exactly-once. Native authenticated endpoint can provide bounded requestId cache; no false HA exactly-once claim. A20/N25 gates still open.

Aritmetik independently run for IPv4 DDP 30fps, MTU1500 without options, 1440 RGB bytes per packet, 38B IP/UDP/DDP overhead, independent drop p=.01:

| Pixels | Packets/frame | IP bit/s | theoretical complete probability |
|---:|---:|---:|---:|
|100|1|81120|0.990000|
|300|1|225120|0.990000|
|600|2|450240|0.980100|
|1000|3|747360|0.970299|
|2000|5|1485600|0.950990|

2000 pixels@30fps is **network arithmetic only**, single lane wire timing does not support it. Actual correlated loss, Wi-Fi MAC contention, overhead, and display timing omitted. No implication measured throughput. P1 interoperability can be marketed only after named client/profile fixtures pass; core local operation never waits for optional broker, sender or proprietary desktop service.

## T6.3 Hardware report — all topics and product implications

| Source | Inspected contract | Product consequence / A gate |
|---|---|---|
| §0/48 | revision/pulse ranges, explicit lot, PWM vs update FPS, idle current varies; manufacturer table discrepancies | F01/02 P0. Do not advertise universal 60mA/800kHz; no unqualified output in production; lab low-energy test only within explicit verified profile. A01/02. |
| §49 | PSU reserve not current limit, conductor/return/connector heating, backfeed, fuse DC/I²t and inrush | F15: separate installation envelope; app cannot certify cable or fuse. No arbitrary default current. A14. |
| §50/50.1 | TTL-compatible buffer, OE interlocks, Ioff vs powered buffer/LED-off distinction, long-data transmission | qualified hardware profile, no phantom-power or automatic length guarantee; differential extension optional. A01/14. |
| §51/51.1 | INA226 range and CAL, CVRF ownership, sample validity, signed raw, averaging windows | F24 P1; label measured only when valid; no low reading from reset CAL=0, no exact per-frame claim. A13/14. |
| §52 | branch+total current model, aux once, quantized code check, independently latched hardware fault, no software-only rearm | F15 P0, F24/F34 P1; current clamp after all render/stream paths. Advanced sensor invalid/stale -> off/latch, not automatic sensorless fallback. A14/21/25. |
| §53 | commercial model references: QuinLED, ESPixelStick, Athom; vendor claims not independently tested | competitor differentiation through safe UX/diagnostics, not claim more outputs or first integrated mic. A27. |
| §54/54.0 | S3 native one DMA TX; 48 symbols/block non-DMA; active sync set and finite drain, no assume 4 DMA | F25 P1 conditional; no partial sync-group hang. A02/25. |
| §54.1/54.2 | max lane wire model; GPIO candidate and module-specific reservations | board admission, no infer N16R8 or exact GPIO from software name. A01/02. |
| §54.3/54.4 | Basic/Advanced architecture, 3A per branch example, BOM, cutoff and independent latch | T3 mic BOM correction retained; no fixed capacity/price claim. F04 mic P0 hardware; capture opt-in. A04/14. |
| §55 | sensors/control types, ambient feedback oscillation and presence false triggers | no mandatory environmental/occupancy sensor, optional future context if qualified. F44. |
| §56 | ESD/EMC and surge/ground, target test standard and safe measurement | product compliance external qualification; no software claims. A14. |
| §57, H01–H25, closure/source notes | optical calibration, aging, physical and arithmetic evidence distinctions, manufacturer inconsistencies | F22/32/39; no unmeasured optical/energy superiority, no inferred lifetime; A21/27. |

Critical new product distinction: **number of addressable pixels != safe electrical capacity.** Example prior 300 RGB reference is performance workload. Hardware Basic 1×3A illustrative branch is a different constraint. Under simplified example of 55mA total full-white/pixel and 0.7mA idle included, 300px full-white=16.5A, idle=0.21A; with 3A LED-only cap and no extra guard, max common dynamic scale=(3−.21)/(16.5−.21)≈0.1713 (17.13%). This is not a safe installation rating, actual brightness/optical percentage, or recommended PSU setting. Current model depends on real lot, guard, rail and coefficients. 3A example and 300px benchmark must not be conflated; if base idle+aux already exceeds admitted budget, inhibit output/qualified cutoff rather than dim to zero and assume safe. UI capability descriptor should separately show logical maxPixels, admitted rendering workload, physical power-domain/branch mapping and estimated/actual current class. Do not duplicate a power branch solely because UI has another logical segment. No exposed universal high-current setting.

### T6.4 Actually executed arithmetic model for final-code current budget (not firmware)

Python stdlib Fraction and deterministic random.Random(68). Model uses integer artificial current units, positive coefficient per channel and nonnegative code, branch idle, aux once in total. It deliberately omits electrical measurement, transfer curve, driver, feedback slew, dither time variation and fault races; test invariant pertains to arithmetic model only. For each fixture with valid shape, reject if any branch cap below its idle or total cap below sum idle+aux. Otherwise set common ratio min(1, per-branch available/dynamic for nonzero denominators, total available/sum dynamic). Quantize each byte with exact integer floor; re-evaluate each branch and total. This is a conservative example, not the only acceptable implementation; floor can sacrifice optical quality, alternative bounded rounding + final reduction allowed if checked.

Reproduction core:
```python
from fractions import Fraction
from random import Random
from collections import Counter
def admit(branches,budgets,total,aux):
    base=sum(idle for idle,_ in branches)
    if total<aux+base or any(b<idle for (idle,_),b in zip(branches,budgets)):
        return None
    dynamic=[sum(c*k for c,k in items) for _,items in branches]
    ratios=[Fraction(1)]
    ratios.extend(Fraction(b-idle,d) for (idle,_),b,d in zip(branches,budgets,dynamic) if d)
    if sum(dynamic):
        ratios.append(Fraction(total-aux-base,sum(dynamic)))
    s=min(ratios)
    assert 0<=s<=1
    out=[[c*s.numerator//s.denominator for c,k in items] for _,items in branches]
    load=[idle+sum(x*k for x,(_,k) in zip(values,items))
          for (idle,items),values in zip(branches,out)]
    assert all(l<=b for l,b in zip(load,budgets)) and sum(load)+aux<=total
    assert all(0<=v<=c for (_,items),values in zip(branches,out)
               for v,(c,_) in zip(values,items))
    return out,load
r=Random(68)
count=Counter()
for _ in range(1000):
    branches=[(r.randrange(0,1000),
        [(r.randrange(256),r.randrange(1,20)) for _ in range(r.randrange(0,25))])
        for j in range(r.randrange(1,5))]
    budgets=[r.randrange(0,50000) for _ in branches]
    total=r.randrange(0,70000); aux=r.randrange(0,2000)
    out=admit(branches,budgets,total,aux)
    count['admitted' if out else 'denied']+=1
    expect=(total>=aux+sum(x[0] for x in branches)
            and all(b>=x[0] for x,b in zip(branches,budgets)))
    assert (out is not None)==expect
```

Observed: 1000 synthetic scenarios, admitted 939, denied 61, no assertion failures. Three additional explicit cases passed: (1) two channels code1 coefficient1, cap1; half-up rounding at scale1/2 would produce 1+1=2 > cap; floor produces 0+0. (2) two idle-only branches idle4/5, caps4/5, aux2, total11 admitted (aux counted once). (3) same with total10 denied. These are **1003 modeled cases**, not actual amperes or H19 firmware completion; production integer overflow, invalid NaN coefficients, actual DMA frames, input provenance, thermal limits, dither and feedback separate. Exact rational arithmetic is a host oracle; target fixed-point needs checked width and verified conservative error bound. Additional safety requirement: validate coefficient ranges and units before enabling profile, don't use corrupt sensor sample to raise cap. No electrical protection replacement.

## T6.5 Earlier test claims independently re-executed in this turn

A separate Python 3 stdlib implementation of T4/T5 42 named classification cases was constructed and run (not byte-for-byte prior script, which is not preserved as a standalone repository file). Actual observed CANDIDATE=3, NOOP=3, REJECT=24, REVIEW=12, mismatches=0. Tests use explicit strict int/bool, duplicate object keys including escaped duplicate, max raw bytes/depth after JSON decode, max raw64/active8, segment ID and geometry, color component bounds, nonzero effect/unknown catalog/mixed scope review, stale revision as boolean. No actual digest, target parser, code execution, auth, flash or hardware. Same expected case contract, not 42 new independent feature tests. Residual limitations T5.3 persist.

The exact T5 8-Boolean automation policy loop also independently re-run: OFF192, MANUAL32, LEASE16, RULE4, BASE12; 256/256 enumeration, zero violations for three specified assertions. T5 limited rule model does not include valid audio snapshot generation, monotonic timer, physical latch or simultaneous queues; therefore cannot replace A06/A08/A16/A17 test suite. No broadening to actual device performance.

## T6.6 Closure and next bounded review

This turn materially reduces incomplete line-level specialist review from seven to five large files (four originally requested expert reports plus extra audio): network 373 and hardware 456 lines fully read; all previous source identities maintained. It adds 1003 genuinely executed arithmetic fixtures and two protocol counterexample models, 42 and 256 prior-case re-executions, five DDP bandwidth calculations, and three verified historical upstream issue/PR records. Counts have distinct meanings and are not summed into a global pass percentage. Product feature decisions and phase counts remain unchanged; only new clarification of capabilities, power and interoperability limits. No user input is required for remaining document-level review. Real target build, independent external experts/users, vendor clarification, full standard text and hardware/optical tests remain external validation, not promised, not passed. All five remaining large files' contents and source references were previously acquired at least at section-level; no claim of line-by-line completion of those files. No absolute error-free guarantee, no new production approval. No source code or other report changed.

---

# Yedinci araştırma turu — firmware ve görsel motor tam metin incelemesi; tampon, renk ve zaman değişmezleri (2026-12-12)

Girdi: [4a21067e2ce3108064ba8cda83475531c29e32c2](https://github.com/decopa-eng/Luma/tree/4a21067e2ce3108064ba8cda83475531c29e32c2/docs/research); başlangıç hedef blob `686361b70d3504262a26f07e43fad023b31de991`. Önceki altı tur korunur. Bu tur 08–17 firmware uzman raporu (blob 665679f8f69dcb776b5de80a315037c160a5e733, L1–50, 51–140, 141–227, 228–328, 329–454, 455–592) ve 18–27 görsel efekt/renk uzman raporu (blob 02b3c51da39a4926680510105df2ab41c2744d79, L1–123, 124–243, 244–377, 378–499, 500–649) tam metin olarak alınıp incelendi. Toplam 1241 satır; her dış atfın kaynak kodu, fiziksel ölçümü veya PDF'si bu turda yeniden denetlenmiş değildir. Raporların kendi içindeki tarihsel kararlar, güncel ortak F/A/77 sözleşmesiyle karşılaştırıldı. Üretim kodu değiştirilmez.

## T7.1 Firmware raporu — bölüm bazında ürün kararları

| 08–17 kaynak bölümü | Ürün etkisi ve sınır | Ortak karar |
|---|---|---|
| §1–2 | Bağımsız ESP-IDF, tek native RMT çıkışı, nominal SRAM ve gerçek heap ayrımı; driver DMA, expanded/raw format, SDK ve async completion ayrımı | F01/02/08; A01/02/25 |
| §3–4 | WLED sabit stable ve development kaynakları, flicker/allocator/heap/geometry hata raporları; rakip kategorileri farklı, SDK/CPU karşılaştırması ölçülmemiş | A27; historical regression corpus, no general competitor defect assertion |
| §5–6 | S3 4 TX+4 RX aday ve yalnız 1 native RMT DMA TX; classic no RMT DMA. LED backends differ in memory/ownership/timeout; wrapper easy API ≠ safe deadline | F02/25; explicit HAL allocation, one-lane P0 |
| §7 | SDK patch/toolchain/manifest/size/SBOM, dual OTA slots, signed image <=85% slot goal | F10/49; A10/26; no unsafe feature squeeze |
| §8 | Immutable frame, one output owner, READY replacement, IN_FLIGHT/QUARANTINED fence; separate applied/TX/latch | F08/09/14; A08/09/25 |
| §9 | Wire time depends on bit count/profile, raw, composite, staging and DMA memory separate | F02/15/25/34; actual capability and power independently qualified |
| §10–12 | Latency/deadline/heap/stress measurements and source boundaries; initial 32 KiB low water | A25 final >=40 KiB internal post-peak, >=24 KiB largest general, independent DMA and stack gates; older value warning only |
| §13 | WLEDpixelBus development pipeline, DMA chunk cap, partial lane barrier, EOF distinct from wire finish | T5-F25; no upstream copying; explicit frame ownership |
| §14–15 | ESPHome/Tasmota/ESPixelStick/WLED-MM and library source comparisons, component manifest and support lifecycle | F46/49; stable semantic SDK, independent implementation; license and target build gates |
| §16–17 | LED profile-specific pulse bounds, theoretical timing, real lot and bench unknown | A01/02/14; no universal timing or capacity guarantee |
| §18 | Candidate SDK 5.5.6/6.1.1 and selected security advisories; source snapshot not production lock | A26; recheck exact reachable dependencies at freeze; no blanket "secure SDK" |
| §19 | Historical issue/PR search scope, selected patch ancestry, new LED profile 1.30us/350us | A02/26; source fixes in ancestry ≠ all bugs fixed |
| §20 | DMA last TX candidate, actual symbol allocation, library raw payload capability and license constraints | F02/25; reserve channel, check return; no four DMA lanes |
| §21 | Variable T0/T1 bit period, nominal 10/20/40MHz tolerance grid, finite waits, explicit reset low | F02/25; per-lot worst-case deadlines, no automatic generic library timing |

Historical priorities in §11 (audio P3, DDP P2, OTA before distribution) are not current product phases: F04–06/P0 local INMP441 with explicit capture consent, F10/P0 signed A/B prerequisite for release, F18/P1 DDP, F25/P1 conditional mixed RMT, F46/P1 metadata SDK. Basic single-channel native scenes/timer remain P0. Task split, core affinity, exact priorities and PSRAM allocations remain measurement-dependent. No extra code/backend solely for benchmark headline.

### Independent current source check: RMT ownership

Official [ESP-IDF v6.1 ESP32-S3 RMT guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html) and [release-v5.3 guide](https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32s3/api-reference/peripherals/rmt.html) search evidence rechecked: transaction queue admission need not start transmission immediately, queue_nonblocking controls queue-full behavior, payload must remain valid and immutable until completion, wait API accepts timeout. These documents support ownership design, not the entire native HAL implementation or exact selected patch. Upstream driver callbacks may not carry an application transaction ID; **do not assume token transport is natively supported**. Driver integration must bind completion to an immutable submitted context and prove callback/queue drain or quarantine before any handle/context reuse. If no safe identity mapping, single outstanding + strict verified stop/drain + context lifetime barrier, otherwise retain resources and controlled recovery. No invented hardware completion signal.

## T7.2 Visual engine — all sections and product decisions

| 18–27 source section | Product interpretation | Phase / proof |
|---|---|---|
| §0/18 | Linear sRGB D65 internal, calibrated physical LED output and sRGB preview distinct. HSV/HSL not perceptual luminance; optional OKLab/OKLCH palette bake | F03 P0 color; F22 P1 palette; F39 reject per-pixel OKLab. A03/21 |
| §19 | Coordinate/time/seed primitives, noise/warp costs and bounded spatial-frequency choices | F26/35 P1; curated first, no duplicate effect solely palette change |
| §20 | Fixed-step stateful effects, particle pool, bounded catch-up, full-fluid cost | F26 P1 bounded particles/heat; F40 P3 full fluid deferred |
| §21 | Monotonic clock, interrupted transition and snapshot cost, fixed-step versus pure time | F22 P1; F33 P2 deferred, A21/22 |
| §22 | Premultiplied source-over, explicit layer ordering and masks; group isolation separate buffer | MVP simple segments, advanced compositing conditional; no accidental double alpha |
| §23 | Typed DAG and costs, no arbitrary execution, node/edge/feedback limits | F27 P2 deferred; F37/47 reject. A22/26 |
| §24 | One shared FFT/features, bin/window/latency distinctions; privacy and stale states | F04–06 P0, F29 BPM experimental; 78–92 audio contract takes precedence |
| §25 | Unique physical mapping, deliberate overlap, fan-out, geometry validation, holes black | F12 P0 basic 1D; F28 P2 2D; F25 conditional output. A03/14/22 |
| §26 | Temporal/spatial dither, 8-bit physical levels, hold/drop and instantaneous modeled limit | F32 P2, disabled by default; no flicker-free assertion |
| §27 | Seeded local generation, modulators and adaptive governor, comfort | F34/35/44 P1; F38/45 rejected; no LLM requirement |
| Ek A | 12N minimal render bytes, 29N example advanced bytes, logical and DMA separately, estimated CPU | A25 40 KiB floor overrides historical 32; measured admission |
| Ek B/F | WLED/FastLED/Pixelblaze/LedFx/xLights/Hyperion/OpenRGB evidence and license boundaries | A26/27, no code copy or proven superiority |
| Ek C/D/E | C/E/M/audio/D/P/U/S test families, module contracts and source references | Local IDs are specialist-scoped, not shared A01–27. Actual firmware tests NOT RUN |
| Ek G/H | Refined color/gamut/quantization, numerical references, original literature, unavailable plugin internals | A21/22/25; bounded experiments not physical tests |

Historical §0/Ek D optional mic or P2 audio is superseded by F04–06/77: microphone hardware/capture capability P0, capture explicit opt-in; no raw PCM disclosure and unknown stop state not OFF. Early preview 10–20fps changed to shared max two 10Hz subscriptions; 32 samples/5Hz optional degraded profile. Resource estimates are not additive across documents without proving distinct ownership. Example 12N (RGB16 composite + two RGB8 TX) and 29N (additional scratch/snapshot/residual) are alternative render footprints, not 41N. For 300 pixels, 3600 B vs 8700 B; delta 5100 B. Audio plan 31,752 B and native RMT 4096 B example separate if allocations disjoint. If scene switching requires both active and prepared instances, budget simultaneous lifetimes and delayed old-buffer release. No per-frame malloc to escape budget.

## T7.3 Actually executed bounded buffer lifecycle model

Python 3 stdlib breadth-first state exploration to depth 12; start two FREE buffers, generation=1, nextToken=1, output not blocked. Each buffer stores status FREE/WRITING/READY/IN_FLIGHT/QUARANTINED, generation, abstract transaction token. One output transaction maximum; one READY maximum. No actual concurrency or DMA is represented.

Transition definitions used:
- begin(i): FREE and not blocked -> WRITING(current generation).
- publish(i): WRITING -> READY only if current generation, not blocked and no other READY; otherwise FREE after worker has acknowledged completion.
- drop(i): READY -> FREE. submit(i): READY current generation, not blocked, no IN_FLIGHT or QUARANTINED -> IN_FLIGHT with next token; increment token.
- complete_match(i): IN_FLIGHT -> FREE (matching completion abstracted); timeout(i): IN_FLIGHT -> QUARANTINED.
- verified_drain(i): QUARANTINED -> FREE. late_match(i) for QUARANTINED and stale_callback(i) for any state -> unchanged; conservative policy.
- revoke: if unblocked, generation++, blocked=true, READY -> FREE, IN_FLIGHT -> QUARANTINED, WRITING stays until publish/discard acknowledgement; already quarantined remains.
- explicit_rearm: blocked and both FREE -> unblocked; no implicit rearm.
- BFS deduplicates whole state (buffers, generation, next token, blocked); count transitions including self-loops for each reached state of depth <12, expand each state once. This specifies the executed model, not a firmware patch.

| Metric | Observed |
|---|---:|
| Distinct reachable abstract states |259|
| Explored labeled transitions (incl self-loops) |1119|
| Depth 12 frontier states |41|
| Stale callback no-op edges |436|
| Late matching quarantined callback no-op edges |56|
| Invariant violations |0|

Checked: max one IN_FLIGHT/QUARANTINED transaction combined; max one READY; no submit while blocked; no READY from stale generation; IN_FLIGHT/QUARANTINED -> FREE only through modeled matching completion or verified drain; stale/late notification no mutation. Remaining transitions by label: begin96, publish132, drop56, submit36, complete_match42, timeout42, verified_drain56, revoke155, explicit_rearm12 (with stale/late edges sum1119). This state machine models the **desired policy by construction**, not evidence of actual ISR safety or real callback identity. Depth 12 is bounded, not unbounded proof. No liveness/fairness, hardware power, exact ISR queue, memory ordering, driver bugs, clock wrap, token reuse, allocation failure or concurrent instruction interleaving. Need target fault injection for real guarantees. A07/A08/A14/A25 stay unpassed.

Counterexample for unsafe simpler implementation: submit buffer0 token1; complete; reuse same buffer0 token2; delayed duplicate callback token1 arrives. A callback that only frees by slot index releases live token2. Require generation/transaction identity or proven queue/context barrier. Similar hazard: timeout is not successful completion. Never discard immutable payload merely because user OFF requested, while hardware may still read it. Safety OFF independent hardware path, not waiting on resource release. UI status separate from optical/power confirmation.

## T7.4 Actually executed color/transition/dither reference checks

Python stdlib Fraction exact rational reference; 10-value grid [0,1,257,16384,32767,32768,49151,65278,65534,65535] for a,b,w, full Cartesian triple grid (1000 cases). UNORM16 denominator M=65535 (often called Q0.16 informally; strict binary Q0.16 uses denominator 65536, so define encoding explicitly). Convex interpolation:
`numerator=(M-w)*a+w*b; out=(numerator+M//2)//M`.
Checked output between endpoints and error <=0.5 integer LSB relative to exact Fraction. Maximum observed error 0.49999237048905165 LSB, largest rounded numerator 4,294,868,992, uint32 max 4,294,967,295. All 1000 cases met specified invariants. Mathematical bound: convex weights sum M, numerator<=M²; adding M//2 still fits uint32. This does **not** justify arbitrary sum of two full products (2M²=8,589,672,450, overflow uint32). Wide intermediate or proven staged bounds for additive/other blends. Cast before multiplication on target; signed overflow and SIMD implementation untested. This is a host oracle only.

Two exact counterexamples, also executed:
- Interrupted crossfade: pre-master source composite =4/5, unchanged master brightness=1/2. Correct restart at same pre-master source yields displayed modeled code-domain value 2/5. If post-master snapshot 2/5 is treated as pre-master and scaled again, result 1/5, an unintended brightness jump of 50% relative to previous value. Keep pre-master/pre-power snapshot and profile/mapping/scene revision of last completed frame estimate; apply master and final budget once. If brightness, cap or profile changes, continuity of actual output is not promised; safety/off wins immediately. If old snapshot unavailable, bounded explicit fallback, no guessed inverse of clipping. Never use queued-not-completed frame as displayed proof.
- Temporal dither: repeated output codes [0,1,0,1], displayed intervals [10,30,10,30] ms. Frame-count mean=.5; time-weighted mean=.75. Even exact equal-frame accumulated residual does not guarantee time-weighted brightness under stalls/holds; also low-frequency modulation may be visible. Dither remains F32 P2, default off, require constant displayed intervals, transactional residual update and reset/disable on uncertain completion. No optical or safety claim.

Further product contract: publish capability and actual runtime profile separately; if optional quality tier refused, report actual cause, do not silently enable lower safety margin. User may reduce brightness and quality; governor cannot raise a user limit. Seed determinism requires execution class (pure timestamp function, stateful ordered simulation, immutable snapshot draw), algorithm/version, mapping/profile and input trace for audio; frame drops can change stateful step sequence. No promise of identical physical appearance across LED lots or unlike fixed/floating implementations. F35 can start with pure deterministic ambient primitives (P1); arbitrary graph/feedback and physics backlog experiments remain later.

## T7.5 Research status and bounded remaining work

Full-document reading now complete for 01–07, 08–17, 18–27, 38–47, 48–57, 76, 77 and the shared index/roadmap/risk/feature/acceptance records per previous and current logs. Remaining large reports not yet fully read: 28–37 UI/UX, 58–67 security/reliability, 78–92 additional INMP441 DSP. They were previously reviewed at section level; no claim of full reading. No required file missing. 127 group decisions, 50 F traces and original 36 packages unchanged. New tested scope is 259 abstract reachable states, 1119 transitions, 1000 rational interpolation cases and two arithmetic counterexamples; distinct counts, not a combined quality percentage. Prior reports' claims of executed experiments are source observations, not automatically re-executed this turn. Actual target build, electrical and optical tests, user studies, complete independent source/license audit and production approval remain unverified. No extra inputs requested for remaining documentary reading. New guard and snapshot policies are design proposals constrained by shared A gates; no production code, hardware activation or other document modified.

---

# Sekizinci araştırma turu — güvenilirlik raporunun tam metin incelemesi, işlem bütünlüğü ve yetki yaşam döngüsü (2026-12-12)

Girdi [0645b59061d328b21d5990de2a662e94c2aa5c29](https://github.com/decopa-eng/Luma/tree/0645b59061d328b21d5990de2a662e94c2aa5c29/docs/research), hedef blob `24c624e63b56bf2cc56c82cff074563c19be870e`. Önceki yedi tur korunur. 58–67 uzman raporu blob 88762fa518ae644ee03e831c508c8d23556efd99, L1–134, 135–250, 251–345, 346–485, 486–659 aralıkları tam metin olarak alınıp incelendi (659 satır). F/A/R ortak kayıtları da tam metin yeniden okundu; SHA'ları önceki turlarla aynı. R58–67'nin nihai §33–36 kapsam kararı geçerli: sahibin sağlayamayacağını belirttiği donanım/derleme/araç/advisory kaynakları masa başı teslimin önkoşulu değildir; üretim kapıları yine açık. Tüm dış kaynakların baştan denetlendiği iddiası yok.

## T8.1 Bölüm bazında ürün sentezi

| 58–67 bölümü | Ürün gereksinimi / sınır | Ortak iz |
|---|---|---|
| §0–1 | Kaynak/advisory/model/gerçek cihaz ayrımı; WLED stable kodunda global PIN, config metadata, write-return adayları; tüm build'lerde aynı durum veya exploit iddiası yok | F07/09/14/49; A07/09/13/26/27 |
| §2 | Tek yetkili state owner, bounded admission, bağımsız fiziksel arıza veto; LOW/OE/LED OFF aynı şey değil | F01/08/15; A01/08/14/25 |
| §3 | Signed A/B, local health, compatible generation, eligible old slot; irreversible epoch ayrı izin ve recovery kapısı | F10/48; A09/10; R12/R23 |
| §4 | NVS/LittleFS application transaction değildir, checked-write ve durable ACK ayrımı, otomatik format yok | F09/48; A09/R11 |
| §5 | Bootloop, watchdog progress, reset cause vs root cause; brownout sonrası write storm yok | F01/09/14; A01/09/13/14 |
| §6 | LAN trust yok, roles/scopes/session, expiry/revoke, TLS, legacy ayrımı; R07 unresolved | F07/11/18/20/21; A07/17/19/20 |
| §7 | SoC/revision ve manufacturing security ayrı, key lifecycle, 40 KiB heap ve 24 KiB largest general | F01/07/10/49; A01/07/10/25/26 |
| §8–10 | Host/fuzz/target/HIL ayrımı, RAM ring, support bundle redaction; G01–16 gerçek sonuç değil | F14/49; A06/13/25/26/27 |
| §11–14 | Supply chain lifecycle, 20 STRIDE ve 22 FMEA; S5 veto; puan tek başına release değil | A26 ve tüm ilgili A; R01–24 OPEN |
| §15–17 | Duyurular ve fixed source; WLED 29 env manifest, binary imza durumu tüm profillerde bilinmiyor | A26/27; no blanket competitor security claim |
| §18–19 | Allocator bookkeeping minimal C++ model; show null guard karşıt kanıtı; gerçek olaylardan offline/recovery dersleri | F08/09/11/14; A08/09/11/13/25 |
| §20–21 | Ortak endpoint limitleri ve reserve; G17–20 ek testler, sertifika/array/SBOM/provisioning | A07/09/10/25/26 |
| §22–24 | Stable/main farklı, 67 lock package, 3 advisory version match; optional usermod değil core Luma | F37/46/49; A26; no runtime exploit claim |
| §25–27 | 2-case isolated C++ arithmetic, 18,000 B example for two RGB16 + two RGB8 buffers (1000px); actual build unavailable | A25/26; old blockers updated below |
| §28–29 | 60/60 usermod manifests (22 nonempty +38 none/empty), hardware cross-review completed in later snapshot | F37/46/49, F15/24; A14/26 |
| §30–32 | antirollback mark-valid coupling; 71 isolated policy controls, remaining artifacts not produced | A09/10/14/26; no automatic eFuse change |
| §33–36 | Final desk-scope closure, capability manifest, eligible recovery, 179 model cases, 20 release gates not passed | F01/07/09/10/14/15/48/49; A01/06/07/09/10/13/14/25/26 |

Local specialist FMEA F01–22, G01–20, T01–20 IDs are **not** common FEATURE_DECISIONS F01–50 or product group G001–127. Do not cross-link by identical prefix alone. Older report §27 says 52 manifests unread; §28 supersedes. Older HW report absent; §29 and T6 supersede. Prior explicit scope exclusions retained, no renewed request to owner. Full manifest inventory is not transitive SBOM or vulnerability scan. Historical upstream CVE and issue claims kept in specialist source with evidence level; no new affected-range/severity claims. No original GHSA recovered in this turn.

## T8.2 Transactional authorization and durable state

Primary documentation rechecked through public search results on 2026-12-12:
- [ESP-IDF release-v5.5 S3 OTA](https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/system/ota.html) and [stable S3 OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html): rollback config must be enabled; previous partition needs valid status, bootability and eligible security version; check rollback availability. [Stable ESP32 OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html) explicitly associates mark-valid and security version update when antirollback active. Actual selected SDK configuration and eFuse behavior not tested.
- [ESP-IDF v5.5 NVS](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/storage/nvs_flash.html) and [stable NVS](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/storage/nvs_flash.html): power loss may affect key being written; page exhaustion possible. This is not cross-key atomicity. Do not automatically erase NVS on NO_FREE_PAGES.
- [OWASP WebSocket Security](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html) and [Session Management](https://cheatsheetseries.owasp.org/cheatsheets/Session_Management_Cheat_Sheet.html): per-action authorization, session expiration/logout, lifecycle logging without secrets. These are guidance, not certification.

**Queued authorization counterexample:** valid admin submits a config write, request waits in queue, admin session revoked before StateOwner applies it. Checking only HTTP/WS ingress permits mutation after revoke. Proposed ordering: validate/authorize admission; carry immutable principal, session/auth generation, operation scope, command ID, expected state revision and bounded lifetime; at serialized state-owner apply boundary revalidate current authorization and revision. If revocation is ordered before apply, reject without mutation. If already applied before revoke, do not falsify history or pretend rollback occurred. Close revoked WS and discard stale queued requests; no raw credentials stored in command log. Persistent worker stages only authorized state generations and must not publish an uncommitted canceled transaction. For long-lived OTA/import operations define cancellation before irrevocable commit and explicit state after commit, no silent abort that corrupts inactive slot. Atomic ordering and race tests needed, simple ingress boolean not enough. Bounded idempotency cache keyed by principal/auth epoch/request ID plus request digest; mismatched digest conflict. Duplicate replay returns only authorized redacted outcome; never restores authority. Safety OFF is independently reserved physical/safety control, not a general unauthenticated network bypass.

**Durability counterexample:** schema1 slot rollback cannot read schema2 committed generation just because it is newest. Choose highest *compatible* committed valid record, independently verify header metadata, bounds, payload integrity, commit state and profile. Equal generation and different payload identities = recovery-required ambiguity, not arbitrary slot preference. Identical validated records may be deduplicated by a defined canonical identity; raw hash alone not authorization. No wrap-around ordering unless specified and tested; use bounded non-reused generation epoch and checked integer exhaustion policy. Torn selector pointer must not invalidate the previous compatible record. CRC for accidental corruption; authenticated data integrity where threat requires it. Preserve previous compatible generation during pending firmware trial; record actual lifecycle for RAM applied/durable state and avoid false ACK. Network reset and scene reset scopes separate.

**OTA stages must not be collapsed.** Unauthorized/wrong signature/target/size/epoch request is denied at admission or staging with no boot selection mutation; it cannot cause a healthy running device to enter recovery just by submitting a bad request. The separate boot recovery decision arises only after actual boot/health failure. Validate inactive-slot written bytes and image signature, selected app/asset/schema compatibility, boot health and eligible recovery before confirmation. No automatic security downgrade; signed but lower security epoch may be ineligible. Verified recovery refers to an actually supported eligible path, not assumed factory partition. Health check independent of WAN/broker. Exact SDK configuration and irreversible provisioning remain unapproved. No credential or raw PCM backup/export; crash dumps may contain mic samples and secrets, so redacted metadata-only support is default and any sensitive dump path must be disabled or explicitly qualified to satisfy A06, not excused by encryption alone.

## T8.3 Executed independent finite reference models

Python 3 stdlib itertools.product and Counter executed this turn. Counts below are abstract finite decisions, not firmware tests. Reproduction definitions and exact counts:

1. Record selection: each slot has four booleans (compatible, committed, integrity, header/metadata valid), two generations (1,2) independently and shared/different content identity flag. Enumerate 16×16×2×2×2=2048. A slot is eligible iff all four flags true. Select maximum eligible generation unless both equal generation and different identity; otherwise RECOVERY. Identical equal generation may select equivalent value. Assert every selected record eligible and maximal; RECOVERY only if no valid record or conflict.
2. OTA request: five booleans authorization/signature/target/size/epoch, 32 combinations. STAGE only all true, else REJECT_NO_MUTATION (model abstracts full preflight; actual signature may require staging data before acceptance). Separate boot decision: four booleans verified new candidate, local health, old eligible, recovery verified, 16 combinations. NEW iff first two true; else OLD iff eligible; else VERIFIED_RECOVERY iff verified; else RECOVERY_REQUIRED. Assert no selected path without its required conditions.
3. State-owner policy: five roles (anonymous {}, viewer {read}, controller {read,control}, admin {read,control,config,ota,reboot}, integration {control}) × five operations × four boolean flags (alive session, epoch matches, expected revision matches, explicit scope matches) =400. Allow iff role includes operation, alive, epoch and scope; mutations require revision, read does not. Assert no invalid session/epoch/scope or role mismatch allows, no stale mutation allows.

| Model | Enumerated | Observed outcomes |
|---|---:|---|
| Two-slot record selection |2048|SELECT 246; RECOVERY 1802|
| OTA request preflight |32|STAGE 1; REJECT_NO_MUTATION 31|
| OTA boot/recovery |16|NEW 4; OLD 6; VERIFIED_RECOVERY 3; RECOVERY_REQUIRED 3|
| Apply-boundary role policy |400|ALLOW 12; DENY 388|

All defined assertions satisfied. The large RECOVERY count derives from exhaustive Boolean combinations, **not probability of device failure**. These models are policy-by-construction checks, do not independently validate real storage atomics, CRC correctness, cryptography, driver, session concurrency, physical permission, bootloader or authorization implementation. OTA model excludes reflash retries, boot status transitions, cancellation races and eFuse write failures. Record model excludes flash torn-sector behavior, generation wrap, maliciously constructed header and actual digest. Auth model excludes timeouts, real CSRF/Origin/TLS and operation-specific schema. All production A07/A08/A09/A10/A13/A26 gates unpassed. No live targets attacked.

## T8.4 Evidence precision and lifecycle

Exact one-sided 95% binomial upper bound for zero observed failures, independently calculated in Python: p=1−0.05^(1/n).
| Independent trials n | Upper failure probability |
|---:|---:|
|100|2.95130496%|
|500|0.59735515%|
|100000|0.00299569%|

Rule of three is an approximation; independence and identical probability are assumptions not guaranteed by consecutive LED frames or randomized power cuts. Do not turn modeled enumeration or zero-failure bench samples into universal reliability claims. Shared A25 24h soak is a baseline; specialist G06 72h/168h pre-release extended qualification and >=3 boards are separate stricter gate proposals. A02 1h integrity target and firmware 100k frames different scenarios, both definitions documented, no silent replacement. Support lifecycle targets (critical triage 24h, mitigations 72h, patch 7d, high 30d, suggested 5 years post-sale) are planning hypotheses, not promised service; final owner/cost/maintenance capacity required. C3/S3/classic profiles and SDK update support must be checked at release; no mandatory feature imports merely to match WLED usermods.

Flash wear nuance: debounce/max-dirty values 2s/30s do not by themselves enforce daily write budget. User sliding should remain ephemeral; explicit scene/save transaction and coalescing of allowed durable changes with bounded honest dirty status. If estimated write budget exhausted or storage unavailable, return durable failure/read-only recovery, never claim auto-save succeeded. User experience distinguishes requested/applied/durable and pending, old-generation preservation. Wear budget depends on actual erase distribution, media endurance and write amplification, not an assumed device lifespan.

## T8.5 Current status

Complete document-level reading now includes 01–07, 08–17, 18–27, 38–47, 48–57, 58–67, 76, 77 and shared index/roadmap/risk/F/A records. Two large specialist reports remain only section-level reviewed: 28–37 UI/UX and 78–92 INMP441/DSP. No report missing. The 127 group decisions, 50 common feature traces and 36 design packages remain unchanged; all 24 common risks still OPEN. New 2048+32+16+400 abstract decisions have distinct model boundaries; no aggregation with past production results. No hardware, actual SDK build, full external citation/fix-chain audit, independent expert/user study or new primary GHSA text obtained. Prior owner scope exclusions accepted; no new input required to complete document review. This turn adds design proposals for transaction/revocation/boot boundary, not implemented features or release approval. Only this research file updated.

---

# Dokuzuncu araştırma turu — UI/UX tam metin denetimi, öncelik izlenebilirliği ve istemci durum sözleşmesi (2026-12-12)

Girdi [808b8d7a33bee5ca207c0b57c8649e8ed69e7d99](https://github.com/decopa-eng/Luma/tree/808b8d7a33bee5ca207c0b57c8649e8ed69e7d99/docs/research), hedef başlangıç blob `397061207ff5311cc15e445a6465f255d8b7b841`. Önceki sekiz tur korunur. 28–37 UI/UX raporu blob a3ee941bd683dd4610d2b911d0766ad217795ca4, L1–120, 121–235, 236–355, 356–493, 494–699, 700–841, 842–1015, 1016–1118, 1119–1241, 1242–1384 aralıkları tam metin getirildi ve incelendi. Bir aralık ilk çağrıda başarısız oldu, tekrar çağrıda başarılı. Toplam 1384 satır. Son AA–AE kapsam ve mimari kararları tarihsel Preact POC/HTTP/PWA ve ortam engeli önerilerinin yerine geçer. Dış referansların tüm sayfalarını yeniden okuma, DOM/AT, npm build veya gerçek kullanıcı deneyleri bu turda yapılmadı.

## T9.1 Bölüm bazında ürün etkisi

| 28–37 bölümü | Sentez, ürün etkisi ve sınır | Ortak iz |
|---|---|---|
| §0/28, A/B/K/L/O | WLED stable statik UI/API, cache, dinamik metadata, preset ve zone yönetimi; olumlu işlevler korunur. Issue ve topluluk kayıtları hata hipotezi, prevalans değil. | F03/08/11/12/19; A03/08/11/18/27 |
| §29/C/P/U | 10 ürün/araç (WLED dahil), docs görev alt sınırları, seçili Android/iOS native WLED kaynakları; native discovery/OS permissions web ile aynı değil. | F11/20/21; A11/19/20/27 |
| §30/D/E | 4 ana görev sekmesi, 32 ekran kataloğu, 20 bileşen sözleşmesi; progressive disclosure, aktif cihaz/kapsam, erişilebilir kontrol. | F03/11/12/13; A03/11/12 |
| §31/H/AB | Vanilla JS ES modules, semantik HTML, modern CSS, sistem fontu, bağımlılıksız başlangıç. Preact/Lit/Svelte ölçülmedi. | F11/13/49; A11/12/26 |
| §32 | 80/200 KiB UI, 15 KiB recovery, signed image <=85% slot; build-time gzip, versioned immutable public asset, private state no-store. 24 KiB UI delta TLS hariç, 40/24 KiB whole-system floor ayrı. | F09/10/11/49; A09/10/11/25/26 |
| §33 | Simülasyon, cihaz dijital frame, fiziksel uygula üç ayrı mod. 128 RGB/10Hz +16 B başlık, ortak iki abonelik, latest-only. | F16; A15, A06/25 |
| §34/O.1 | Typed metadata, stable IDs, scope diff, palette, native scene; timeline/graph bounded future. Arbitrary JS/URL execution yok. | F12/19/22/27/33/35/37/43/46; A03/18/21/22/26 |
| §35/T | Güvenli pairing, trial network config, identity ve rollback, pin/lot/power capability, kontrollü ilk renk, fault semantiği. | F01/02/07/09/11/14/15; A01/02/07/09/11/13/14 |
| §36/V/Z | WAN yok vs cihaz offline ayrı; bfcache/cache restore, no replay, trusted transport, PWA opsiyonel. WCAG AA tasarım hedefi, uygunluk kanıtı değil. | F07/08/11/13/16; A07/08/11/12/15 |
| §37/G/X/AC | 200 aday ve özgül gerekçeleri, 15 yükseltme, 23 ret; UI gereksinimi bağımsız ürün özelliği değildir. | F01–50 portföyüyle birleştirme; A01–27 |
| F/Q/W/Z.3 | 50 hata senaryosu, izole örnekler ve aritmetik testler; üretim browser/MCU testleri değil. | A06/07/08/09/11/12/14/15/16/25 |
| I/J/M/N/R/S/Y/Z/AA–AE | Tarihsel öncelik/limit farkları çözüldü; ortam ve fiziksel testler research closure gereksinimi değil. | R01–24 OPEN; production gates unchanged |

## T9.2 200 aday ve 50 ortak özellik kararı — yeni çapraz denetim

Bu tur JavaScript ile G'deki 8 sütunlu aday tablosu, X'teki 3 sütunlu tekil gerekçe tablosu ve AC'deki P0 yükseltme listesi ayrıştırıldı. Gerçek sonuç: 200/200 benzersiz başlangıç ID, 200/200 gerekçe ID, eksik gerekçe=0, 15/15 yükseltme eski P1 satırına karşılık geliyor; 200 aritmetik tarihsel skor yeniden hesaplandı (3V+2F+E−2C), hata=0. Bu skor ürün F kararlarının farklı 3V+2F−C−2R formülü ile karıştırılmaz ve aday değerinin bağımsız ölçümü değildir. A/L tablolarındaki issue ID'leri ayrı sayıldı: 71+29=100 benzersiz kayıt. Dış issue gövdeleri bu tur yeniden tek tek sorgulanmadı; belge envanteri doğrulandı, güncel issue status/prevalence değil.

| UI sınıfı | Tarihsel G | Etkin AC |
|---|---:|---:|
| P0 |84|99|
| P1 |57|42|
| P2 |36|36|
| X |23|23|
| Toplam |200|200|

Aşağıdaki 20 grup I001–I200'ün tamamını kapsayan **grup düzeyinde** ürün izidir, her I için ayrı yeni F kararı/benchmark değildir. Bir UI grubu birden çok F ve yatay gate'e bağlanabilir. Koşullu P0 yalnız sunulan yetenek için zorunlu; P0 stream owner UI var diye P1 DDP P0'a yükselmez. Ortak F/A/77 otoritesi korunur; özellikle I186/187'nin tarihsel P2 UI etiketi F21 P1'i otomatik P2 yapmaz, entegrasyon UI'si özelliğin sunulduğu sürümde gerekli olduğu kadar birlikte gelir.

| Aday aralığı | Ana iş ve ürün karar izi | Kapsam/karşıt görüş |
|---|---|---|
| I001–010 | F03/12/13/15 | Günlük kontrol ve favori; animasyonlu dashboard yok. |
| I011–020 | F11/13 | Dört görev sekmesi, erişilebilir geri/navigasyon; her özellik için sekme yok. |
| I021–030 | F02/03/22/13 | RGB/hex, güvenli kanal testi; ileri renk editörü koşullu. |
| I031–040 | F12/35/46 | Stable metadata, arama ve curated efekt; AI zorunlu değil. Runtime SDK P1 olsa da temel descriptor P0 bağımlılığı. |
| I041–050 | F01/12/28 | 1D geometri/overlap; 2D ve ileri layer editor ertelenmiş. |
| I051–060 | F09/12/48 | Açık scope, native kayıt, recovery; cloud gallery reddi. |
| I061–070 | F17/22/33 | Temel timer P0, bounded basit playlist P1 adayı, timeline P2. No frame-by-frame polling. |
| I071–080 | F16/28 | Dijital preview ve text equivalent; 2D/kamera şartı yok. |
| I081–090 | F01/07/11/13 | Kurulum, kimlik, rollback; QR kolaylık, güvenli alternatif zorunlu. |
| I091–100 | F01/02/15/24/25/50 | Capability ve güç doğrulaması; tahmini pin/lot yok. |
| I101–110 | F07/49 | Session isolation/trusted transport; global unlock reddi. |
| I111–120 | F08/11/18/20/21 | Authoritative state, lease, revoke ve resync; no offline replay. |
| I121–130 | F13/16 | Semantik kontrol, non-drag, reduced motion; WCAG ölçümü yok. |
| I131–140 | F13/46 | TR/EN, locale-independent wire IDs, katkı sonrası çeviri; cloud zorunlu değil. |
| I141–150 | F09/10/19/48 | Native save/export/restore P0; WLED migration P1, flash spam yok. |
| I151–160 | F11/16/34/49 | Build-time asset, coalesce, bounded queue; runtime compression yok. |
| I161–170 | F06/14/49 | Redacted diagnostics, valid/unknown data; telemetry zorunlu değil. |
| I171–180 | F11/30/31 | Tek cihaz kimliği/IP P0, multi-device P2, browser UDP scan yok. |
| I181–190 | F17/21/44 | Basit timer P0; HA/kurallar P1; opt-in ve OFF veto. |
| I191–200 | F22/26/27/33/35/37/46/47 | Advanced editor koşullu, seed ve typed bounded grammar, arbitrary JS/GPU ve marketplace yok. |

I129 screen reader summary, I118 stream owner, I167 redaction, I147 restore diff gibi conditional P0 öğeleri güvenlik/erişilebilirlik gereksinimi olarak aynı özellik tesliminde zorunludur; bağımsız feature veya yeni ekran değildir. Gerçek frame/düşük örnek sayısı/age (I074/076/077) tarihsel UI P1 kalabilse de ortak F16 P0 dijital preview sunulduğunda A15/N09 doğruluk ve kapasite sınırı bağlayıcıdır. Aynı biçimde I007/008/006 önceliği günlük favorite/comfort araştırma tasarımıyla farklı granülerdir; temel favori erişimi mümkünse F03/12 altında, history ve gelişmiş quiet scheduler ayrı. Bu sentez 200 UI adayını 127 G grubu ve 50 F kararına toplayıp 377 benzersiz ürün özelliği olarak sunmaz.

## T9.3 İstemci olay sırası ve kullanıcı niyeti: yeni çalıştırılmış referans modelleri

JavaScript izole yürütme, actual browser/firmware değil. Canonical uint64 revs: type string, regex ^(0|[1-9][0-9]{0,19})$, BigInt <=2^64−1. Test dizisi: ["0","1","2","9007199254740992","9007199254740993","18446744073709551614","18446744073709551615","18446744073709551616","01","1e3",1,"-1","",null]. İlk 7 değer valid. Her valid current ×14 prev×14 next×2 sameEpoch =2744. Policy: malformed prev/next -> REJECT; new epoch -> RESYNC; next<=current -> IGNORE; prev mismatch veya next != current+1 -> RESYNC; else APPLY. Check APPLY only same epoch, exact prev, exact increment. Epoch authentication and identity are upstream assumptions; malformed event of different epoch rejected first, authenticated transport still required. Batch delta requires separate contract. At uint64 max do not wrap to 0 within same epoch; controlled new epoch and snapshot after qualified state-owner decision. BigInt wire parse only; JSON number is rejected rather than rounded.

Second model 8 Boolean flags (connected, verified identity, epoch matches, auth valid, revision valid, active gesture, OFF, already in flight) all 256 states:
- OFF -> CANCEL_PENDING; else if connection/identity/epoch/auth/revision invalid -> RESYNC_OR_DENY; else inactive gesture -> DISCARD; else already in flight -> COALESCE; otherwise SEND.
- Assertion: SEND requires connected, verified identity, same epoch, valid auth, valid revision, active gesture, no OFF, no other in-flight.
- This models deferred intermediate slider intents only. Final user-confirmed pointerup command needs separate bounded final intent, sent once while continuous trusted session remains valid, after authoritative ACK if necessary. Pointercancel or disconnect/epoch/auth/conflict invalidates final intent; never auto-replay after reconnect. CANCEL_PENDING means local queued drafts invalidated, **not** guarantee an already in-flight network command was canceled. StateOwner orders OFF/revocation and invalidates old stream/slider generation; any actual prior apply is reported honestly.

| Model | States | Observed |
|---|---:|---|
| Revision event |2744|REJECT 2058, RESYNC 486, IGNORE 196, APPLY 4|
| Slider policy |256|CANCEL_PENDING 128, RESYNC_OR_DENY 124, DISCARD 2, COALESCE 1, SEND 1|

No violations of the specified assertions. 3000 finite cases, **not 3000 independent usability or security tests**. Models check desired policy by construction; no WebSocket concurrency, real event ordering, async callback, transport delivery, auth implementation, hardware power, or real browser run. A07/08/11/12/15/16/25 remain NOT RUN.

Counterexamples:
- Device IP reused by another device: valid-looking revision and a cached local page insufficient. Verify identity and current authorization before writes; QR or display name not proof of TLS peer.
- Old tab restored from bfcache: DOM could contain old power state and in-memory pending request; require fresh identity/epoch/snapshot even if browser doesn't revalidate cached index. Never persist credentials or replay old destructive commands from browser cache.
- Coalescing slider from multiple clients: one in-flight per client is not one writer globally. StateOwner checks exact revision; conflict prompts explicit new user intent after resync, not blind force-overwrite.
- Preview freeze or hidden tab: pause preview only, not physical LEDs; browser close events not guaranteed to deliver OFF. Physical safety and timers remain independent.
- Local UI can mark requested OFF pending immediately, but applied OFF, data OE disabled, rail power cut and optical darkness are different evidence states. Distinct wording in diagnostics.
- UI health freshness based on device monotonic timestamps plus browser receipt age and epoch; not subtracting unrelated clocks as if synchronized. Unknown time, unavailable sensor, zero current and stale reading separate.

## T9.4 Accessibility and workload check

Recomputed all 12 static sRGB contrast pairs from UI §E using JavaScript relative luminance function (linearize 8-bit sRGB, weights .2126/.7152/.0722, ratio with .05 offset). Values rounded to 3 decimals in same order: 17.008,7.989,7.920,7.617,11.634,16.421,6.036,6.656,7.541,6.656,9.011,2.065. Matches prior rounded values; 11 selected pairs exceed 4.5, white on light blue fails normal text and 3:1 large text. This is contrast arithmetic, no CSS/layout/computed opacity, actual component states, WCAG compliance or physical LED safety test. Use dark text on light accent. Recheck W3C WCAG 2.2 as implementation reference ([normative standard](https://www.w3.org/TR/WCAG22/), [dragging movements](https://www.w3.org/WAI/WCAG22/Understanding/dragging-movements), [accessible authentication](https://www.w3.org/WAI/WCAG22/Understanding/accessible-authentication-minimum.html)); links from specialist, not a newly completed independent standards audit. 44px product target not universal AA minimum. Keyboard and single-pointer non-drag alternatives both needed. Don't announce every audio/preview frame via live region; summarize meaningful state changes and provide explicit control.

Workload: 128×3+16=400B, 10Hz two clients=8000B/s payload; degraded 32×3+16=112B×5×2=1120B/s; reduction 86% payload in this example, not measured Wi-Fi/power savings. Browser drawing, device sampling, audio feature telemetry and socket buffers measured separately; common max two preview/audio subscribers, not two plus two. No raw PCM. Use static preview/no subscription when not visible. Initial gzip 80 KiB/P0 total 200 KiB/recovery 15 KiB separate upper-bound assumption; if recovery included in actual total count once. At 1.5MiB slot and 85% target, with 215 KiB assets, floor(1536*.85−215)=1090 KiB remaining for signed app/overhead; 3MiB gives 2396 KiB. Not exact partition guarantee. Vanilla JS is selected by documented constraints, not measured speed superiority. Shared 40 KiB internal/24 KiB general largest and DMA/stack criteria not waived. UI 24 KiB delta excludes TLS and cannot be mistaken for actual total available heap.

## T9.5 Product acceptance refinements and scope

Retain four tabs Control/Effects/Scenes/More; keep setup/recovery independent of advanced editor. First-light 3 min specialist median goal and A12 setup <=5min hypothesis refer to potentially different completion points: record first safe light and full setup including explicit confirmation separately, no reducing security for time. Daily power/brightness <=2 interactions; existing-view Save 3 interactions candidate, scope diff may need explicit review, do not hide material scope to hit count. Local setup failure offers diagnostic/help or safe rollback rather than untrusted HTTP fallback. Pairing 5min and protected recovery AP policy separate T6. Native backup/restore P0 distinct from WLED import P1; scene import format compatibility not arbitrary filesystem upload. Recovery UI and normal UI need authenticated channel as applicable. User request for no physical test/participant/independent expert/extra build environment respected; actual source state cannot be replaced with invented scores or performance.

Full-document reading now complete for 01–07, 08–17, 18–27, 28–37, 38–47, 48–57, 58–67, 76, 77 and shared index/roadmap/risk/F/A documents. Remaining full-document reading: additional 78–92 INMP441/I2S/DSP (previously section-level reviewed; all lines not yet reviewed). No missing specialist report files. All 127 innovation group decisions and 50 common feature traces preserved; 200 UI candidate checks are separate, all 24 common risks still OPEN. This pass executes document structure/score checks, 3000 finite state cases, 12 color contrast calculations. No actual target, browser/AT, real user, full external source/PR/license audit. New group mapping and UI intent policy are research recommendations, not owner-approved implementation or release. No other research file, shared index or production code changed. No new user input needed for remaining document review.

---

# Onuncu araştırma turu — INMP441/DSP tam metin denetimi ve nihai ürün stratejisi (2026-12-12)

**Kapanış: COMPLETE-DESK-RESEARCH — tanımlanmış kaynak temelli ürün stratejisi ve sistematik inovasyon kapsamı.** Üretim onayı, bağımsız doğrulama veya mutlak hatasızlık iddiası değildir. Bu kapanış önceki T3–T9'da belirtilen eksik tam metin okuma durumunu günceller; geçmiş testler, retler, belirsizlikler ve dış doğrulama kapıları aynen korunur.

Girdi commit [4d2142e7837179bbf911836908a305aaffe0991b](https://github.com/decopa-eng/Luma/tree/4d2142e7837179bbf911836908a305aaffe0991b/docs/research), hedef başlangıç blob `77f805097159eedef0fa4547f8ae03ccea1b9e31`. 78–92 INMP441/I2S/DSP raporu blob f9cd50e974c45c23df543681cbf0832c85f434ae tam metin getirildi ve incelendi: L1–110,111–253,254–376,377–495,496–626,627–832,833–1039,1040–1199,1200–1362,1363–1489. Toplam 1489 satır. §22'nin D01–20 ve V01–18 nihai konsolidasyonu önceki INCOMPLETE durumları ile çelişen eski örnekleri geçersiz kılar. Bu tur FEATURE_DECISIONS, ACCEPTANCE_CRITERIA, RISK_REGISTER, 77 ve hedef X/G tabloları yeniden çapraz kontrol edildi; kaynak blob kimlikleri önceki turlarla aynı. Diğer raporlar ve INDEX salt okunur. 01–07, altı 08–67 uzman dosyası, 76–77 ve 78–92 tam metin okuma önceki ve bu turun kayıtlarına göre tamamlandı (16 numaralı kaynak dosyası, hedef hariç), ortak beş yönetim belgesi de incelendi. Eksik araştırma dosyası yok. Dizin 22 Markdown dosyası içeriyor (16 kaynak + hedef + 5 ortak). Tüm harici URL/PR/build/license zincirinin bağımsız satır düzeyi denetimi değil.

## T10.1 Ses raporundan ürün stratejisine

| 78–92 kaynak bölümü | Nihai karar / karşıt kanıt | Ürün izi |
|---|---|---|
| §1–3/D01–04 | INMP441 fiziksel gereksinim, mono signed24 Philips I2S; 32-bit stereo slots, bir kanal seçimi; gerçek alignment ve board lot doğrulaması gerekir. Eski pin örnekleri LED/button/encoder ile çakıştığından geçersiz. | F04/A01/A04; R16 |
| §4/16/17/19/22.3 | WLED stable/main, MoonModules, LedFx, FastLED ve xLights kaynak kanıtı; daha fazla detector veya cache otomatik üstünlük değildir. Lisans/provenance ve gerçek build gerekir. | F46/49; A26/27 |
| §5–6/16.3/19.5/22.2/22.5 | Bir FFT, RMS/bass envelope, bounded feature gain, periodic Hann; 42 profil hesabı ve 126 float32 host referans deneyi kaynak raporda kayıtlı. Tüm DSP veya ESP-DSP hedef benchmarkı değildir. | F05/23/A05/A25 |
| §7/17–21 | Metronom başarısı gerçek müzik BPM garantisi değil; 60/120/180 gibi alternatif metrik seviyeler, mekanik gürültü ve kaçan vuruşlar. Zayıf ses girişlerinde başarısız B0/B3/B4; B1/B2 ve G1/G2 olumsuz karşı örnekleri. | F29 P2, X27, A23 |
| §8/21.3 | VU, spectrum, bass envelope, mono simetrik wave, ambient ve bounded mapping. Calm/Dynamic estetik rate limit, fiziksel flash güvenliği kanıtı değil. Onset/particles/beat orbit yalnız doğrulanırsa. | F03/05/15/26/35; A05/21/23 |
| §9/21.4/22.2 | Tek AudioOwner, queue by value, shared immutable snapshot, no PCM renderer. Gap→invalidate/reset history, disable/delete ACK before lease release, quarantine on failure. | F04–06; A04–06/25 |
| §10–11/22.1 | Açık izin, quiet calibration 2–5s, manuel sensitivity, sınırlı gain. Silence/zero/unknown/stale ayrı; ses seviyesini SPL diye sunma. | F06/13/23; A05/06/12/15 |
| §12/20/21/22.4 | Native audio sync V1 reddedildi; V2 araştırma modeli koşullu, güvenli session renewal, gerçek clock bound ve standart transport doğrulanmalı. WLED legacy ayrı adapter. | F30/31 P2; A24/R21 |
| §13–15/22.6–8 | Yerel PCM, no logs/dumps/storage/network, explicit opt-in; V01–18 ve A1–11 handoff. Mandatory hardware capability != always-on recording. | F06; A06/25/26; R05/06/16 |
 
Yeni doğrudan kaynak kontrolü: [TDK INMP441 ürün sayfası](https://product.tdk.com/en/search/sw_piezo/mic/mems-mic/info?part_no=INMP441) erişilen arama kaydında Production (NRND); yeni tasarım için önerilmeme, anında üretimin durduğu veya parça stokta olduğu anlamına gelmez. Üretici/distributor teyidi ve lot izlenebilirliği olmadan tedarik garantisi yok. Kullanıcının INMP441 gereksinimi korunur, sessizce başka mikrofona geçilmez. [ESP-IDF v5.5 S3 I2S](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/i2s.html) blocking read ve reconfigure öncesi disable sözleşmesi tekrar kontrol edildi. 78–92 §20–22 pinned kaynakta timeout ve disable ownership ayrıntıları daha dardır; genel doküman ifadesiyle tüm-call/stop süresi garanti edilmez. Exact production SDK henüz pinlenmiş/derlenmiş değildir. 

### T10.2 Çelişkileri çözme

- D02 ve 77 aday pin profilleri aynı: classic BCLK14/WS26/SD35, S3 BCLK15/WS16/SD17. §3 eski örnekleri entegrasyon için kullanılmaz. Bunlar üretim pinout veya enerjilendirme izni değil. Bilinmeyen kartta capture/output yok; pasif tanı ve güvenli simülasyon ayrı.
- D08/11/18 ile F29/A23/77: temel ses tepkisi P0, **onset accent zorunlu değil**. T3 G gruplarındaki audio trigger ve T5 Boolean automation rule soyut koşulları temel RMS/feature threshold olarak yorumlanır; gerçek müzikal beat/BPM, weak onset veya accent çıkarımı P2/deneysel. P1 calibrated transient araştırması ayrı, onaylı release özelliği değil. 78–92 B3 800 güçlü sentetik pulse matched, 160 weak/quiet missed; B3 deneysel kalır. Reddetme/abstention yanlış kesinlikten daha iyi. Manual tap ayrı kaynaktır.
- X11/G audio quiet calibration ve mic UI: explicit opt-in, warmup, manual fallback; mic kapalıyken stale feature veya yeni session ile kendiliğinden etkinleşmez. Fiziksel durum UNKNOWN ile software publication veto ayrı. Stop/delete başarısızlığı resource quarantine ve bounded recovery; gerçek power-off doğrulaması ayrıca. No automatic retry into capture without authorized consent policy. Veri sızıntısı riskinin feature telemetry için de geçerli olduğu kabul edilir.
- X12 shared DSP default 24k/N512/H256; low16k/N256/H128, detail24k/N1024/H512 experimental. 35,848B eski tempo dahil bütçe yerine 31,752B P0 estimate; bu 40KiB post-peak free reserve içine sayılamaz. General/DMA largest ayrı. T7 render 12N core bytes ile audio ve RMT symbol reserve ayrı lifetime ve allocator kontrolü; ölçülmüş heap değil. 
- X23 deterministik yerel generative scenes P1; audio-derived frame depends on exact feature trace + generation + algorithm/time, sadece seed yeterli değil. X13 comfort yalnız çıkış estetiği ve güç sınırı, güvenlik sertifikası değil. Feature-only gain dijital/akustik clipping geri getiremez.
- X30/F30/31 P2 ve F20 P1 adapter: native audio sync yeni bir P0 dependency değildir. V2/HMAC example confidentiality sağlamaz; proven fresh authenticated session, key lifecycle, actual clock uncertainty and bounded admission şart. WLED live adapter desteklense dahi otomatik raw audio stream veya authenticated native sync iddiası yok. 
- A05 p99 DSP<=3ms (stretch2), p95 audio-to-light<=100ms (stretch50) at reference300px/60Hz; conditional fps floor55 at admitted profile. V11 24h soak ve shared extended engineering/release gates farklı. Mic startup ~170.67ms @24k first enable, normal steady latency ayrı. A04 actual module/slot/clock/signed capture; A06 privacy/stop; A23 optional real dataset/metrics. None passed on device. 
- Local V01–18, D01–20 ve audio A1–A11 closure ledger ortak A01–27 ile aynı ID namespace değil. 78–92 §22 A10'da eski snapshot'ta 68–77 yok ifadesi artık tarihsel; bu tur tüm bu dosyalar mevcut ve okunmuştur. Bağımsız uzman/onay ve gerçek doğrulama hâlâ açık. 76 dosyasının adı bağımsız teknik denetim olsa da model self-review, ayrı insan denetimi yapılmış anlamına gelmez.

## T10.3 Bu tur gerçekten yürütülen yeni hesap ve referans modelleri

JavaScript izole model. 7 signed24 değeri [0,1,-1,8388607,-8388608,4194304,-4194304] × 256 low-byte varyasyonu. Left-aligned unsigned32 word model: w=((signed & 0xffffff)*256+low)>>>0; u=(w>>>8)&0xffffff; decoded=u>=0x800000?u-0x1000000:u. 1792/1792 exact match, 0 mismatch. Lower pad ignored; actual wire/slot/byte ordering not tested. 24-bit signed carrier not real ENOB. Actual decode must use measured packing and correct slot. This test is not all 2^24 input values nor hardware capture validation.

Publication predicate: 9 Boolean inputs consent, generation matches, driver confirmed, contiguous history, required window filled, finite features, fresh timestamp, fault, muted. Enumerated 512 combinations. Ordered classification fault→FAULT, muted or no consent→SUPPRESS, unconfirmed driver or wrong generation→UNKNOWN, noncontiguous/unfilled→WARMUP, nonfinite/stale→INVALID, else PUBLISH. Assertions: PUBLISH only all positive prerequisites and not fault/muted. Results:

| Status | Count |
|---|---:|
| FAULT |256|
| SUPPRESS |192|
| UNKNOWN |48|
| WARMUP |12|
| INVALID |3|
| PUBLISH |1|
| Total |512|

Zero defined predicate violations. These are eligibility combinations, not probability of usable audio. WARMUP also covers needing reset after gap, not inference of fault duration. Mute veto checked at each actual consumer/StateOwner/feature delivery boundary; old queued snapshot must not be delivered merely because earlier check passed. This predicate doesn't model races, memory fences, driver stop/clear, snapshot readers, event delivery, hardware mute or fail-safe electrical output. All physical/implementation tests open.

New arithmetic cross-check (full count of nominal audio bytes =19456+24N+8; DMA coverage 768/Fs; 64 clocks per frame; passband feature upper min(10000,.423Fs,15000)):

| Profile Fs/N/H | BCLK MHz | Window/hop ms | Nominal DMA ms | Feature top Hz | Audio bytes | FFT history blocks128 |
|---|---:|---|---:|---:|---:|---:|
|16000/256/128|1.024|16/8|48|6768|25608|2|
|24000/512/256|1.536|21.333/10.667|32|10000|31752|4|
|24000/1024/512|1.536|42.667/21.333|32|10000|44040|8|

For illustrative independent core RGB arrays 12P + RMT 4096B + above audio (audio stack included):
| Pixels | Low | Default | Detail |
|---:|---:|---:|---:|
|300|33304 B|39448 B|51736 B|
|1000|41704 B|47848 B|60136 B|

All results arithmetic only, actual same-time lifetimes, overhead, allocation caps, buffer fences, TLS/network/storage/OTA/layer and stack reserve not included. 1000px/60fps not promised. Initial DMA startup zeros and valid-history fill are distinct; 4096/24k≈170.67ms plus 512/24k≈21.33ms for fully fresh FFT history in conservative discard-first sequence (not universal startup deadline). Gap history reset and fresh data after warmup before spectrum valid; fast RMS may become valid earlier if separately represented, not pretend all features valid. Feature and event validity per type/profile. No retuning of onset threshold without relevant real data.

## T10.4 Final product strategy — eight original research questions

| Original area | Final decision, evidence and boundary |
|---|---|
|68 Migration/acquisition|Native scenes/recovery P0, P1 import data-only dry-run with scope, version/build catalogue and explicit approximate/unsupported classification. 60 public records studied (historical/unknown builds, all need review), 42-case model. No verified two-release real-device export corpus, exact compatibility or acquisition rate.|
|69 User problems/competition|Documented regressions and workflow signals, WLED strengths retained. Prioritize safe setup, recoverability, intelligible state/errors, predictable local control, calibrated sound. Purposeful sample of issues/communities, not representative survey, no competitor inferiority claim.|
|70 Segments/learning|Novice daily control, enthusiasts/tinkerers and installers as distinct hypotheses; same four tabs, progressive capability-gated controls, optional expert tools. Task/action/first-light goals, no measured task success or SUS.|
|71 Cost/feasibility|Resource and lifetime budgets, hardware/power/thermal constraints, backend ownership, measured gate definitions. 50 F decision traces, score sensitivity, cost classes per package. No exact physical BOM or measured CPU/RAM/flash/energy and maintenance schedule.|
|72 Contextual automation|Simple timer P0; typed opt-in local rules P1, clock/validity, owner/revision, manual OFF and fault veto, no inference of presence/speech from mono audio. Context and automation reason visible; explicit safe fallback.|
|73 Energy/resource management|Power-domain vs logical pixel distinction, final quantized output cap, independent hardware protection, degrade optional preview/quality before safety reserve. No unmeasured savings or electrical safety claim.|
|74 Local generative effects/control|Deterministic seed/time primitives and bounded audio feature mapping P1; simple shared audio/render P0. No runtime arbitrary code, mandatory cloud, LLM or autonomous BPM. Reproducibility scoped to algorithm, profile, seed, time and input trace.|
|75 SDK/ecosystem|Stable typed metadata, compile-time curated contributions P1, tests/fixtures/license and provenance. No arbitrary native runtime plugin/marketplace, no commitment to copy WLED or proprietary internals; sustainable owner-defined support lifecycle.|

These areas retain detailed prior analysis and test requirements, not replacement by a short summary. Product positioning: **predictability, honest state, local privacy and recoverability first; visual quality and customization admitted within verified resource and safety profile.** Acquisition through safe migration and transparent compatibility is P1 hypothesis; no feature-count arms race. Counter-review: if trusted browser pairing cannot be achieved within setup target, choose qualified secure path (possibly optional helper) and measure friction rather than weaken trust. If real audio usefulness not confirmed, retain required hardware and core continuous features, defer unreliable classification. If WLED compatibility is costly, native workflows and a limited transparent importer have lower maintenance risk. If exact optical appearance across lots is not possible, explain and calibrate rather than promise equality. If optional quality consumes reserves, reduce features, not security or safety.

### Portfolio and dependency order

Common F decision distribution retained: P0=20, P1=12, P2=8, P3=2, X=8. Research X packages 36 (15 MVP/11 next/3 experimental/3 deferred/4 rejected per earlier register); some conditional/deferred experiments overlap F P2, no numerical equivalence implied. 23,040 generated structural tuples ->1,067 filter survivors ->127 manually described group dispositions (58 M,67 N,2 E); all 127 IDs unique and memberships sum1067 on this turn recheck. This is not 23,040 individual human expert assessments. UI specialist 200 candidates, effective 99/42/36/23, not additional independent features. 50 F links are document-level coverage. No new scope count.

Dependency order (not implementation authorization or schedule): G0 desk research and traceability; G1 exact board/profile, SDK and license lock, safety and trusted management ADR, state/output/audio ownership; G2 native local controls, persistence/recovery and safe calibration/diagnostic flows; G3 signed update, stress, fault, actual safety/privacy/accessibility qualification; P1 features only after corresponding core gates; P2 experiment gates before adoption. If excluded real-world validation never becomes available, do not advance to verified production or authorize energization from this report. No production code started.

## T10.5 Research closure ledger and evidence boundary

| Item | Desk status | Residual limitations |
|---|---|---|
| Initial 01–07 and six specialist 08–67 reports | Full text read | no independent re-validation of every external claim |
| Extra 76/77/78–92 and common 5 docs | Full text read | shared risks/gates open; source snapshot fixed |
| 8 requested topics | Reported, consolidated | hypotheses not empirical claims |
| Combination generation/filter and 127 group review | completed within enumerated design space | not all conceivable products or 23,040 manual reviews |
| Cost/benefit/risks/alternative/criteria | documented per X package and group refinements | class estimates, not per-feature actual target costs |
| F/A/UX consistency | checked in prior turns, audio decisions rechecked | no alteration of common decisions, no formal guarantee of coherence |
| Public preset/source/issues | sampled, direct sources and versions recorded | exhaustive source/PR ancestry, every external link and verified source-build exports not completed |
| Model/arithmetic tests | executed as explicitly noted per round | policy-by-construction, finite samples, no actual device/production pass |
| Actual build/hardware/UX/independent expert | NOT RUN / OUT OF SCOPE for bounded desk delivery | product validation and release remain blocked |
| Risks R01–24 | OPEN | no closure through documentation alone |

Original user constraints exclude added network-enabled build/browser lab, physical prototype testing, actual participant/rival device testing and separate expert review as research delivery prerequisites. They are not requested again; the decision to close desk scope is based on covered topics and documented evidence, not removal of product release safety gates. Exact board, power/LED/mic lot, real source-build exports, trusted local management solution, supplier lifecycle confirmation, actual pinned build/SBOM, performance and usability data remain unresolved. No whole-web exhaustiveness, all conceivable ideas, universal accuracy, "100% error-free", measured superiority, product compliance or release-ready claim. Previously unread report gap closed. No missing source report at pinned snapshot. The remaining external verification is distinct from this research delivery, and optional source/dependency deep audits should be pursued if adopting those dependencies or making corresponding compatibility claims. Repeated speculative additions without meaningful evidence are not necessary for this bounded product-strategy deliverable. A new request or materially new evidence may reopen specific decisions; this document alone cannot authorize implementation.

Final state: **COMPLETE-DESK-RESEARCH / PRODUCT VALIDATION NOT RUN.** All eight topics, 127 group dispositions and accepted/rejected package criteria documented; all requested source reports read. Prior ten rounds and negative evidence preserved. Only this target file is written; other research, common index and production code unchanged. Caller verifies commit and readback.

