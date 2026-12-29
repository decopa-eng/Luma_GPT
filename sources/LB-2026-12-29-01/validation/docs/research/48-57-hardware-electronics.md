> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/48-57-hardware-electronics.md).

# Luma — 48–57: Elektronik, donanım ve WS2812B araştırması

**Tarih:** 2026-12-12 | **Son kaynak ve tutarlılık denetimi:** 2026-12-12 | **Durum:** Masa başı tasarım araştırması; üretim onayı değil.  
**Kapsam:** 5 V adreslenebilir RGB LED, ESP32 ailesi, yerel kontrol; 10 araştırma başlığı. Önceki iki derin araştırma çıktısındaki doğrulanmamış/hatalı iddialar yerine bu bütünleşik metin kullanılmalıdır.  
**Bağlam:** [05 — WLED donanım](05-wled-hardware.md), [06 — Luma tasarım yönleri](06-luma-design-directions.md), [araştırma arşivi](INDEX.md). Bunlar WLED kaynak incelemesi olup fiziksel yeterlilik belgesi değildir. 05'teki S3 birincil / klasik ESP32 ikincil önerisi korunur. Bu çalışma yeni firmware veya PCB üretmez.

## 0. Yönetici özeti ve kanıt sınıfları

- **Doğrulanmış belge bilgisi:** Parça numarası, belge revizyonu ve koşulları ile birlikte verilen üretici özelliği. **Hesap:** açık varsayımlı matematik. **Öneri:** tasarım seçeneği, henüz kabul edilmemiş. **Test:** uygulanması gereken doğrulama; hiçbir fiziksel test bu çalışmada yapılmadı.
- P0: ESP32-S3 modülü (tercihen N16R8 geliştirme profili), klasik ESP32 uyumluluk profili, 5 V giriş, bağımsız dal sigortaları, TTL girişli 5 V buffer, güvenli boot, her çıkış için zamanlama profili ve tahmini akım sınırlaması. Basic 1 veri çıkışı; Advanced 4 veri çıkışı hedefi, gerçek eşzamanlılık testi şart.
- P1: INA226 ile ölçülen dal akımı ve gerilim, NTC, donanımsal yük kesici ve latched fault; gerçek akım ile tahminin çapraz denetimi. Yüksek akım tek kontrolcü PCB'sinden geçirilmek zorunda değildir; harici sigortalı dağıtım daha servis edilebilir.
- P2: diferansiyel veri uzatması, çevresel sensörler, optik kalibrasyon; ayrı opsiyonlar.
- Güvenlik: Yazılım parlaklık limiti, ölçüm IC'si, watchdog ve sıfır renk komutu bir sigorta veya bağımsız güç kesici değildir. LED son alınan kareyi tutabilir. Şebeke gerilimi devresi bu kapsam dışındadır; uygun onaylı izole DC PSU kullanılmalı, şebeke bağlantısı yetkin kişi tarafından yapılmalı.
- Açık donanım bilgileri: gerçek ESP kartı/modül sipariş kodu, LED parça ve lotu, güç kaynağı toleransı/kısa devre davranışı, kablo uzunluğu ve ortam sıcaklığı, muhafaza ve hedef akım. Bu eksikler kesin ürün limitleri koymaya engeldir; araştırmadaki örnek değerler kurulum talimatı veya güvenlik sertifikası değildir.

## 48. WS2812B revizyonları, protokol ve akım

24 bit/piksel, çoğu WS2812B GRB/MSB-first; renk sırası profilden ayarlanabilir. Veri hattı DIN→DOUT tek yönlü zincir, besleme bununla aynı topoloji olmak zorunda değil. Veri yenileme hızı ile LED iç PWM/scan frekansı ayrı büyüklüklerdir. 800 kbit/s nominal değer; eski WS2812/WS2811 hızları parça ve mod bazında ayrı değerlendirilmeli.

| Üretici belgesi | T0H (ns) | T0L (ns) | T1H (ns) | T1L (ns) | Reset düşük | VIH min / VIL max | PWM/scan | Akım bilgisi |
|---|---:|---:|---:|---:|---|---|---|---|
| Eski WS2812B [S1], s.1,3 | 400±150 | 850±150 | 800±150 | 450±150 | >50 µs | 0.7VDD / 0.3VDD | ≥400 Hz | evrensel 60 mA üst sınırı belgelenmemiş |
| WS2812B-V4 [S2], s.1,3–4 | 220–380 | 580–1000 | 580–1000 | 220–420 | >280 µs | 0.7VDD / 0.3VDD | 2 kHz (belge özelliği) | 12 mA/kanal optik test koşulu; 0.7 mA boşta |
| WS2812B-V5/W, dosya V6.1 [S3], s.1,3 | 220–380 | 580–1000 | 580–1000 | 580–1000* | >280 µs | 0.63VDD / 0.7 V | 2 kHz | 12 mA/kanal test koşulu; 0.6 mA boşta merkez |
| WS2812B-2020 (eski, V1.0 dosyası) [S30], s.1,3 | 220–380 | 580–1000 | 580–1000 | 220–420 | >280 µs | 0.7VDD / 0.3VDD | 2 kHz | 16 mA/kanal çalışma/optik koşulu |
| WS2812B-2020-V6, dosya V1.2 [S4], s.3–4 | 220–380 | 580–1000 | 580–1000 | 580–1000* | >280 µs | 0.55VDD / 0.7 V | 2 kHz (s.1) | 12 mA/kanal test koşulu; 36 mA beyaz optik koşulu, boşta ≤1 µA olarak basılmış |
| WS2812B-V6 5050, belge V1.5 [S26], s.1,3–4 | 220–380 | 580–1000 | 580–1000 | 580–1000* | >280 µs | 0.55VDD / 0.7 V | 2 kHz | 12 mA optik kanal koşulu, ≤1 µA boşta (veri yok, RGB kapalı) |
| WS2812B-V7 5050, belge V1.3 [S27], s.1,3–5 | 220–380 | 580–1000 | 580–1000 | 580–1000* | >280 µs | 0.55VDD / 0.7 V | 2 kHz | 16 mA optik kanal koşulu; ≤1 µA boşta (veri yok, RGB kapalı) |
| WS2812B-2020-V7, belge V1.2 [S29], s.1,3–5 | 220–380 | 580–1000 | 580–1000 | 580–1000* | >280 µs | 0.55VDD / 0.7 V | 2 kHz | 16 mA optik kanal koşulu; ≤1 µA boşta (veri yok, RGB kapalı) |

*Sayfa görüntüleriyle doğrulandı: V4 ve eski 2020 V1.0 T1L 220–420 ns; V5/W (LCSC aynası [S28]), 2020-V6, 5050 V6/V7 ve 2020-V7 T1L 580–1000 ns. İki aralığın matematiksel kesişimi boş; eski WS2812B 300–600 ns aralığı iki gruba ayrı ayrı kesişse de tek ortak profil yok. V6 ve V7 tabloları toplam bit süresini ≥1.25 µs verir. Bu bir metin çıkarma hatası değildir; farklı tabloların gerçek silikonla uyumluluğu üretici yazılı teyidi ve H01 ölçümü gerektirir. 30 Eylül 2025 tarihli üretici duyurusu [S5] protokolün geriye uyumlu kaldığını ve 0.6VDD seviyesini bildirir; bu genel beyan 0.55VDD parça tablosu veya farklı pulse limitlerinin yerine geçmez. V6 ve V7 5050 ürün sayfaları 3.3–5.5 V / 12 mA özetini verirken PDF mutlak besleme sınırı 3.3–5.3 V, V7 optik koşulu 16 mA'dır. 5.5 V çalışma izni çıkarılmaz; 16 mA optik koşulu da tam beyaz üst akım garantisi değildir. 2020-V7 üretici PDF'si ilk erişim hatasından sonra alternatif referans bağlantısıyla açıldı; V1.2 sayfaları 1, 3, 4 ve 5 görüntüyle doğrulandı. Sayfa 1'deki 7 V sürme sınırı ifadesi s.3 mutlak 5.3 V sınırıyla çelişir; 7 V'a izin verilmez. 5050 ve 2020 paketleri ayrı kimlik/footprint. Ek şema tutarsızlığı: 2020-V6 s.3 pin tablosu 1 DO, 2 GND, 3 DI, 4 VDD derken s.5 tipik devre çizimi bu numaraları 5050 düzeninde gösterir. Aynı çizim s.5'te 24 bit başlığında G2'yi de atlamıştır. 2020-V7 s.3 pin tablosu ve s.5 devre çizimi 2020 düzeninde tutarlıdır. V6 footprint doğrulamasında mekanik çizim, pin tablosu, lot ve üretici teyidi şart; s.5'ten körlemesine netlist çıkarılmaz. 2020-V6 s.1 harici kapasite gerekmiyor derken s.5 100 nF gösterir; Luma şerit üretim tasarımında 100 nF/LED footprint adayını ve rail transient testini korur. Eski WS2812B ve V4 veri sayfalarının mutlak sınır ve test koşulları arasında tutarsız görünen besleme değerleri vardır; bunlardan genel güvenli aralık türetilmez.

**Önerilen zamanlama deneyi:** eski/V4/eski 2020 V1.0 ortak pencere için 0: 0.35+0.90 µs; 1: 0.90+0.35 µs; reset 350 µs. V5/W, 2020-V6/V7, 5050 V6/V7 ayrı deney profili 0: 0.35+0.95, 1: 0.65+0.65 µs, reset 350 µs (1.30 µs nominal bit, toplam ≥1.25 µs şartına 50 ns nominal marj; 0 yüksek darbe için üst sınıra yalnız 30 ns marj). Bu profil için 20 MHz RMT tick sayıları 7/19 ve 13/13; eski/V4 için 7/18 ve 18/7. 1.25 µs nominal profilin yeni V6/V7 minimum toplam süresine sıfır marjı vardır; saat ve kablo köşeleri dahil deney zorunludur. Bunlar ölçülmemiş başlangıç adayları, garanti değil. RMT saat 20 MHz olursa 50 ns tick; çözünürlük, buffer underrun, kablo distorsiyonu, DIN eşikleri dahil doğrulanır. Profil tanımı: part/lot, color_order, bits_per_pixel, T0H/L, T1H/L, reset, VDD sınırları, datasheet URL/hash, güven düzeyi, ölçülmüş idle ve kanal akımları. Bilinmeyen şeritte düşük enerjiyle kurulum testi ve muhafazakâr limit; kimliği yazılımla otomatik tespit edildiği iddia edilmez.

60 mA/piksel eski yaygın planlama varsayımıdır, evrensel maksimum değil. 16 mA/kanal optik koşulundan türetilen 48 mA/piksel ek planlama örneği (garanti değil): 30/60/150/300/600 LED sırasıyla 1.44/2.88/7.2/14.4/28.8 A; 5 V'ta 7.2/14.4/36/72/144 W LED yükü. Boşta akım ölçümünde veri akışı tamamen durmuş ve sürekli siyah kare gönderilen durumları ayrı kaydet; V6/V7 ≤1 µA bilgisi veri yok/RGB kapalı koşuluna aittir. RGB kanal akımları, kontrol IC boşta yükü, PWM, gerilim ve sıcaklığa bağlıdır. R/G/B tam ve farklı duty seviyelerinde ayrı ölçüm yapılır; mümkünse her lot için ≥3 şerit numunesi. 2020 paketi 2×2 mm sınıfıdır, 5050 ile pad uyumluluğu yoktur.

## 49. Güç dağıtımı, kablo, enjeksiyon ve sigorta

### 49.1 Senaryolar
Toplam LED akımı I=N×i/1000. Aşağıdaki mA/piksel değerleri **toplam** piksel akımı senaryosudur; boşta akımı tekrar eklemeyin. Denetleyici/aksesuarlar için girişte örnek 0.5 A payı; 25% planlama rezervi (PSU sürekli çalışma kapasitesi ayrıca ortam/üretici derating ile sınırlanır). 5 V sabit varsayımı.

| LED | 20 mA A | 36 mA A | 60 mA A | 60 mA senaryosu LED W | PSU örnek A =1.25×(I60+0.5) | PSU örnek W |
|---:|---:|---:|---:|---:|---:|---:|
|30|0.60|1.08|1.80|9|2.875|14.375|
|60|1.20|2.16|3.60|18|5.125|25.625|
|150|3.00|5.40|9.00|45|11.875|59.375|
|300|6.00|10.80|18.00|90|23.125|115.625|
|600|12.00|21.60|36.00|180|45.625|228.125|

PSU kapasitesi akım limiti değildir; 45 A kaynak bir kısa devrede ciddi enerji sağlayabilir. Düşük akımlı prototipte akım sınırlı laboratuvar kaynağı, daha büyük kurulumda ayrı dağıtım barası, kapalı uygun DC PSU. MCU 3.3 V beslemesi regüle edilir; 5 V doğrudan 3.3 V pinine verilmez.

### 49.2 Düşüm ve ısı
Bakır için 20°C yaklaşık ρ=0.01724 Ω·mm²/m, Rloop=2Lρ/A; ΔV=I×Rloop, P=I²Rloop. Uzunluk tek yön; konnektör/şerit bakır kaybı dahil değil. Eşit kesit gidiş/dönüş; 60°C'de bakır direnci yaklaşık 1.157 kat. Bu örnekler ampacity veya güvenli kablo kesiti önerisi değildir.

| Tek yön L | Kesit | Akım | Rloop | ΔV | Kablo toplam kayıp |
|---:|---:|---:|---:|---:|---:|
|1 m|0.82 mm² (~18 AWG)|3 A|0.042 Ω|0.126 V|0.38 W|
|5 m|0.82 mm²|10 A|0.210 Ω|2.10 V|21.0 W|
|5 m|2.08 mm² (~14 AWG)|10 A|0.083 Ω|0.83 V|8.3 W|
|2 m|2.08 mm²|5 A|0.033 Ω|0.166 V|0.83 W|
|5 m|0.82 mm²|18 A|0.210 Ω|3.78 V|68.0 W|

Son satır sabit akım varsayımıdır, gerçek LED gerilim düştüğünde akım değişebilir; kabul edilemez düşüm/ısı tehlikesini gösterir. Kablo boyutu hem gerilim bütçesi hem izolasyon/sıcaklık, döşeme, demet ve konektör koşullarında akım kapasitesiyle seçilir. 5 A ve 0.25 V düşüm bütçesi için toplam loop ≤50 mΩ; 2 m tek yön bakır için teorik kesit ≥1.38 mm² (temas ve sıcaklık hariç). 0.25 V sadece örnek tasarım hedefi, LED alt sınırı değil. Konektörde 10 mΩ temas ve 10 A, 1 W lokal kayıp demektir; sıcak nokta olabilir. PCB genişliği sabit bir 3 mm kuralıyla belirlenmez; IPC-2152 temelli hesap, bakır kalınlığı, via, terminal pad, sıcaklık ve ölçüm gerekli.

### 49.3 Topoloji ve koruma
```text
Regüle izole 5 V PSU (+) -> giriş DC sigorta -> uygun ters polarite / OVP katı
                            -> dağıtım barası -> F1 -> bölge A +5V (enjeksiyon)
                                              -> F2 -> bölge B +5V (enjeksiyon)
                                              -> Fc -> 3.3V reg -> MCU
PSU (-) -> boyutlandırılmış dönüş barası -> A/B/MCU GND
MCU -> 5V buffer -> DIN A -> ... DOUT -> DIN B (referans GND korunur)
```
**Tam yol bütçesi örneği:** 3 A dalda 28.3 mΩ eFuse + 10 mΩ shunt ≈115 mV, 0.25 V kablo ile ≈365 mV toplam; 5.00 V girişte 4.635 V, 4.75 V girişte 4.385 V (fuse/connector/strip kayıpları hariç). Eski LED elektrik karakterizasyonu 4.5 V'tan başlıyorsa ikinci senaryo bu koşulun dışındadır. Şerit uzak ucu için rail ve DIN HIGH/LOW marjları birlikte hesaplanmalı. PSU ayarını LED'in mutlak sınırını aşacak şekilde yükseltme.

Aynı PSU'nun farklı enjeksiyon dalları pozitif şerit hattı üzerinden birbirini besleyebilir. Sigorta koruması ve geri besleme analizi için bölge pozitif raylarını ayırmak veya uygun tüm olası akım yollarını korumak gerekir. Ayrı PSU'ların +5 V uçlarını doğrudan paralelleme; üretici açıkça paralel paylaşım desteklemiyorsa her pozitif bölgeyi ayır. Ortak referans gerektiğinde PSU izolasyonu ve dönüş akımı yolu kontrol edilir; uzak farklı toprak potansiyellerinde izole diferansiyel bağlantı değerlendir. Kabloyu veri hattından dönüş güç kablosu yerine kullanma. Enjeksiyon aralığı sabit 2–5 m değil; strip bakır direnci, akım dağılımı, terminal ve uzak uç gerilim ölçümlerine göre.

Dal sigortası normal olarak pozitif iletkende, kaynağa yakın; ortak negatif dönüşü tek başına açma. DC gerilim sınıfı, olası kısa devre akımından yüksek DC kesme kapasitesi, ortam ve tutucu derating, zaman-akım/I²t eğrisi, inrush ve kablo/terminal/PCB hasar eğrileri ile koordine edilir [S6]. AC sınıfından DC güvenliği çıkarılmaz; PTC kalıcı izolasyon sağlamaz ve sızıntı/ısıl davranışı vardır. Her dal için en zayıf bileşen ve olası arıza akımını kaydet. Örnek 3 A sürekli dalda 4–5 A DC sigorta **aday** olabilir, ancak eğri/derating ve tüm iletken sınırları doğrulanmadan sipariş veya kullanım onayı verilmez. PSU foldback arıza akımını sigortayı açamayacak düzeye indirebilir; bu durum da test edilmeli.

Inrush: I=C×dV/dt; 1000 µF kapasiteyi 5 V'a 10 ms'de ideal şarj ortalaması 0.5 A, 1 ms'de 5 A (ESR ve yük hariç). eFuse slew-rate, giriş TVS/OVP, back-to-back FET ile ters besleme engeli, load-switch SOA/termal test. Elektronik sigorta kilitlenen varyant tercih edilir; mekanik sigortanın yerine geçmez. Hot-plug varsayılan desteklenmez. 5 V ray oturmadan buffer kapalı; güç keserken veri low/Hi-Z, giriş clamp üzerinden phantom-power engellenir; USB ve harici PSU birbirine geri akım vermemeli.

## 50. Seviye çevirme, uzun veri kablosu

Eski 0.7VDD eşikli LED 5 V'ta en az 3.5 V ister; ESP32 3.3 V çıkışı garantili değil. SN74AHCT125/74HCT125 (4.5–5.5 V, TTL uyumlu giriş) [S7]; 100 nF yerel bypass, kullanılmayan girişler sabit, OE açılışta pasif, buffer VCC ve ilk LED rayı ilişkisi kontrol edilir. 5 V pull-up'ı GPIO'ya doğrudan bağlamayın; OE için open-drain/transistör, donanım power-good ile gate. LED güç yokken veri sürülmez; seçilen parçanın power-off davranışı ayrıca doğrulanır. Advanced ortak AHCT125 VCC ile dört bağımsız /OE kullanılabilir: her /OE dalın PG ve bağımsız fault latch ile ayrı gate edilmeli, ortak enable tek başına yeterli değil. Üreticinin güç açma/kapama için VCC'ye /OE pull-up önerisi [S7] uygulanır; çıkış Hi-Z iken DIN'de düşük seviyeyi sağlayan uygun pull-down ve giriş clamp akımı testi gerekir. Dal kapanırken OE önce kapatılır; ani kısa devrede güç düşüşüyle OE'nin donanımca asenkron pasifleşmesi ve yük boşalma süresi ölçülür. Buffer beslemesi olmayan durumda Ioff garantisi varsayılmaz; doğrulanmış partial-power-down tamponu veya fiziksel izolasyon gerekebilir. Pozitif güç bölgeleri ayrılmış ama veri DOUT→DIN devam ediyorsa açık bölgede beslemesiz piksele veri enjeksiyonu ve sonraki bölgenin veri kaybı riski vardır; bağımsız kesilebilir dal için bağımsız data veya izolasyon sınırı tercih edilir. Direnç bölücü gerilim yükseltmez; otomatik yön algılayan I²C shifter push-pull uzun hat için varsayılan çözüm değildir. Seri direnç ilk denemede 33/68/100/220 Ω seçenekleri; konum sürücüye yakın, gerçek kablo yükünde ayarlanır. 05'teki 220–470 Ω önerisi ancak osiloskopla teyit edildiği koşulda.

Kısa kabloda data+GND bükümlü çift, güç ayrı. Uzun/EMI'li hatta point-to-point:
```text
GPIO -> RS-485 sürücü (DE sabit/denetimli) -> A/B bükümlü çift
      -> uzak RS-485 alıcı -> gerekiyorsa tersleme / 5 V AHCT -> kısa DIN
```
SN65HVD75 (20 Mbit/s, 3.3 V) aday TX/RX [S8]; standart UART/DMX paket dönüşümü değil, ham zamanlamalı dalga şekli. Sürücü/receiver çiftinin propagation delay ve pulse-width distortion bütçesi; kablo Z0'ına uygun sonlandırma (point-to-point tek yönlü bağlantıda uzak alıcı ucu, çok noktalı çift yönlü trunk'ta iki uç), kısa stub, fail-safe durumunun LED tarafında LOW olacak şekilde düzenlenmesi, ortak-mod sınırı ve toprak farkı denetimi [S9]. Fail-safe HIGH olan alıcı doğrudan güvenli idle sağlamaz. Kablo mesafesi garantisi yok. 1/3/5/10 m deney serisi önerisi; EMI, sıcaklık ve 5 V düşümü değişkenleriyle tekrarlanır. Verinin kaybolduğu sıradan WS2812B hattı geri bildirim vermez; ayrı sensör/uzak heartbeat yoksa kesinti kesin algılanamaz.

### 50.1 Beslemesi kesilen çıkışlar için alternatif tampon
TI SN74LV4T125PWR [S31], SCLS749C (Haziran 2022) s.5–6: 4.5–5.0 V VCC'de VIH min 2 V; 5 V VCC, -16 mA yükte VOH min 4.3 V; Ioff max 5 µA (VCC=0, VI veya VO 0–5.5 V), IOZ max ±2.5 µA (VCC=5.5 V, VO ray uçlarında). Böylece 3.3→5 V dönüşümü ve tamponun tamamen enerjisiz kaldığı durum için belgeli alternatif sağlar. 5 V nominal rayın toleransı için VIH tablosunun üst koşulu 5.0 V olduğundan 5.0 V üzeri çalışma eşiği ayrıca teyit edilmelidir; 5.5 V genel besleme izni bu tabloyu genişletmez. Örneğin VOH 4.3 V ile eski LED 0.7×5 V=3.5 V eşiği arasında nominal 0.8 V fark vardır, seri direnç düşümü, yük ve yerel toprak farkı bu marjı azaltır. Ioff tamponun kendi VCC=0 koşuludur; tampon açıkken kapalı LED rayına enerji kaçırmasını önlemez. Ortak VCC kullanan dört çıkışta ayrı OE interlock şartı sürer. Nexperia/TI veya farklı aile soneki otomatik eşdeğer kabul edilmez; alternatif P/N gerçek devreyle H17/H22'de doğrulanır. Bu opsiyon henüz BOM ana parçasını değiştirmez ve ayrı fiyatlandırılmalıdır.

İkinci ve 5 V ray toleransı açısından daha açık belgelenmiş aday: TI SN74LV125AT (SCES629B, Temmuz 2023 [S32], §5.3–5.6 s.5–6). VCC 4.5–5.5 V aralığının tamamında VIH min 2.0 V, VIL max 0.8 V; VCC=4.5 V ve IOH=-50 µA için VOH min 4.4 V, -16 mA için 3.8 V. VCC=0 ve VI/VO=0–5.5 V için Ioff max 5 µA, VCC=5.5 V ve VO=ray uçlarında IOZ max ±2.5 µA. 50 pF yükte -40…125°C tpd max 10.5 ns, OE disable max 10 ns; uzun kablo veya sistem interlock toplam tepki süresi değildir. Giriş geçiş eğimi en fazla 20 ns/V; RC ve yavaş OE sürüşü kontrol edilmeli. En ağır belgeli -16 mA yükte 3.8 V VOH ile 5.0 V eski LED VIH=3.5 V arasında yalnız 0.3 V örnek marj, hafif yükte 0.9 V; farklı rail toleransları, kablo ve yerel GND farkı dahil edilmeden güvenilirlik garantisi verilmez. TTL seviyeli girişlerin ek statik besleme akımı için §5.5'te VI=3.4 V koşulu altında giriş başına 1.5 mA max belirtilir; bu koşul 3.3 V için doğrudan garanti değildir. LV125AT, LV125A (CMOS eşikleri) ile karıştırılmamalı. Her iki alternatif için H17/H22 ve gerçek kablo osiloskop testi şart; ana BOM seçimi değişmedi.

## 51. Gerçek akım ve gerilim ölçümü

| Yöntem | Artısı | Sınırı |
|---|---|---|
| Son RGB byte'larından tahmin | Her kareye uygulanır, ek BOM yok | Gerçek şerit/boşta/arıza/gerilim farkı gözlenmez |
| INA219 [S10] | I²C, 26 V bus sınıfı, seçilebilir shunt range ±40/80/160/320 mV | Modül 0.1 Ω örneği teorik ±3.2 A; PCB/terminal/ısı daha düşük limit koyabilir |
| INA226 [S11] | 36 V bus sınıfı, 2.5 µV shunt LSB, ALERT, 16-bit | Shunt aralığı yaklaşık ±81.92 mV sabit; hızlı kısa devre kesici değil |
| Hall (ACS723 sınıfı) | uygun parçada düşük seri kayıp/izolasyon | offset, gürültü, sıcaklık; tam sipariş koduna göre aralık/izolasyon; DC ölçebilen ürün gerekir |

INA219 modül üzerindeki şöntü değiştirmek modülün PCB/terminalini otomatik olarak yüksek akıma uygun yapmaz. INA226 yüksek taraf Kelvin bağlantı; IN+ ve IN− doğrudan dört uçlu şönt sense pad'lerinden, yük akımı bu izlerden geçmez. VBUS yük tarafında; 3.3 V besleme ve I²C pull-up, adres kontrolü. Bus voltage uzak uç voltage değildir; ayrı uç ölçümü/uzak düğüm gerekir.

| Rshunt | INA226 yaklaşık tam skala | Örnek akım | ΔV | I²R |
|---:|---:|---:|---:|---:|
|100 mΩ|0.8192 A|0.8 A|80 mV|0.064 W|
|10 mΩ|8.192 A|5 A|50 mV|0.25 W|
|2 mΩ|40.96 A|40 A|80 mV|3.2 W|
|1 mΩ|81.92 A|40 A|40 mV|1.6 W|

2 mΩ ile 40 A skala sınırına çok yakın; tolerans ve transiyent nedeniyle 1 mΩ daha makul aday; 40 A doğrudan Luma PCB üzerinde taşınması önerilmez. 1 mΩ örneğinde 2.5 µV/1 mΩ = 2.5 mA nominal ADC adımı; bu doğruluk değildir. 1% şönt, 50 ppm/°C TCR ve 50°C artışta 0.25%, IC gain 0.1% ve örnek gain drift 0.25%, offset 10 µV + 5 µV drift = 15 mA; 40 A'da konservatif toplamsal örnek ≈1.64% (kablolama, referans, self-heating, quantization ve kalibrasyon eklenmeli); 0.1 A'da offset tek başına 15%. Bu bir tasarım bütçesidir. Güç sınıfı şönt üreticisinin pad/ambient/derating eğrisiyle; 1.6 W gerçek kayıpta 3–5 W sınıfı sadece başlangıç arama filtresi. 40 A seçimi zorunlu değil. Basic 3 A bölge, Advanced dört 3 A örnek dal; dal başına 10 mΩ alternatif, harici toplam 1 mΩ ölçüm opsiyonu.

INA226 dönüşüm örneği shunt+bus 1.1 ms + 1.1 ms, 4 averaging ≈8.8 ms nominal, Rev C s.5'te 1.21 ms üst değerinden ≈9.68 ms ADC bütçesi; I²C/RTOS gecikmesi dahil değil. Ölçüm bir zaman aralığının ortalamasıdır, mutlaka tek kareye ait değildir. PWM alias için farklı pencere/ortalama dene, eşiğe bağımsız donanım kesici. Shunt full-scale/overflow, cihaz kimliği, stale veri, I²C NACK kontrolü; normal sıfır akım ile kopuk sensörü aynı kabul etme.

### 51.1 Yazmaç düzeyinde uygulanabilir ölçüm sözleşmesi
TI SBOS547C (Ağustos 2026), §5.5, §6.3, §6.5 ve §7 [S11]. 01h işaretli 16 bit shunt kodu, 02h bus kodu, 04h işaretli akım ve 03h güç; 05h kalibrasyon yazılmadan akım/güç sıfır kalır. Kalibrasyonun sıfırlanması sahte düşük akım olarak değerlendirilmemeli. CAL=floor(0.00512/(Current_LSB×Rshunt)); Power_LSB=25×Current_LSB. Örnek nominal hesaplar:

| Şönt | Current_LSB | CAL | Power_LSB | +32767 kodunda akım |
|---|---:|---:|---:|---:|
| 10 mΩ | 0.25 mA | 2048 (0800h) | 6.25 mW | 8.19175 A |
| 1 mΩ | 2.5 mA | 2048 (0800h) | 62.5 mW | 81.9175 A |

Bunlar sayısal aralıklardır; kart veya şöntün termal akım kapasitesi değildir. §5.5 tablosunun -81.9175/+81.92 mV işaretli uçları, §7.1.2 ikiye tümleyen kodlamasının matematiksel -81.92/+81.9175 mV uçlarıyla yer değiştirmiş görünür; sürücü 0x8000=-32768, 0x7FFF=32767 kodlarını işaretli olarak çözmeli, her iki uçta saturation fault üretmeli. 02h 1.25 mV adımı ile yazmaç üst kodu yaklaşık 40.96 V olsa da elektriksel bus çalışma sınırı 36 V'tur. Kalibre edilmiş Rshunt gerçek değeri ile CAL yuvarlama etkisi hesaplanmalı veya I=raw_shunt×2.5 µV/Rshunt bağımsız çapraz kontrol olarak tutulmalı. 10 mΩ, 3 A, 30 mV -> raw 12000; kalibre akım 12000×0.25 mA=3 A. 5 V bus örnek kodu 4000; yaklaşık 15 W, 2400 power kodu (sabit I/V örneği). Zamanla değişen akım/gerilimde cihazın ortalama güç değeri ortalama akım×ortalama gerilime tam eşit olmak zorunda değildir; karşılaştırma toleransı ve örnek penceresi tanımlanmalıdır. Ters akımda işaretli shunt/current kullan, güç register'ını işaretli net güç olarak varsayma.

Dört INA226 için A1/A0 GND/GND, GND/VS, VS/GND, VS/VS -> 7-bit adresler 0x40, 0x41, 0x44, 0x45 (§6.5.5.1); mevcut çevresel I²C cihazları ile çakışma registry kontrolü şart. Sensörler ana kontrolcü rayından beslenir, dal kapatıldığında erişilebilir olmalı. ID/config/CAL read-back boot ve periyodik denetimde; üretici FEh=0x5449, FFh die ID 0x2260 veya 0x2261 (Rev C §7.1.9–10 ve register map); tam 16 bit kimliği sakla; Rev C Tablo 7-1 dipnot 3, 0x2260/0x2261 ayrımını die menşei ile ilişkilendirir, bunu tek başına firmware uyumluluğu veya farklı fonksiyon garantisi olarak yorumlama; bilinmeyen kimliği otomatik onaylama; CAL=0, yanlış mode, OVF, raw saturation ve beklenmedik ID fault. 06h CVRF bit 3 tamamlanmış dönüşümü gösterir; 06h okununca veya 00h config yazılınca (power-down seçimi hariç) temizlenir. 06h okuma işlemlerinin tek sahibi olmalıdır; başka bir telemetri görevi flag'i tüketmemeli; 04h okunması tek başına taze örnek kanıtı değildir. AFF bit 4, OVF bit 2 aynı 06h snapshot'tan korunur; ALERT tek limit fonksiyonu ile conversion-ready'yi birlikte gösterebilir, bağımsız kısa devre koruması değildir. Alarmın okuma ile temizlenmesi ayrı donanım latch'ini temizlememeli. Tek-shot ölçümde tetikleme, bekleme ve okuma zamanları kaydedilir; continuous modda birden çok register okuması arasında dönüşüm yenilenebileceği için tutarlı örnek grubu doğrulanır. Dört sensör için aynı anda tetiklenmiş ölçüm kesin eşzamanlı değildir; ölçüm pencere çakışması ve zaman sapması kaydedilir. I²C transaction hata/timeout sınırı her sensör için ayrı; sonsuz retry yok. Revizyon notu: Rev C s.5 ve s.15 görüntüsü doğrulandı; aynı değişken URL'nin bazı sayfa görüntüleri Rev B (Eylül 2024) döndürdü. Register tanımları Rev C metniyle karşılaştırıldı, üretim tasarımında tek revizyonlu yerel PDF arşivi şart.

## 52. Adaptif güç, termal, brownout, hata politikası

Akım modeli **gönderilecek** gamma/kalibrasyon sonrası RGB byte'lardan hesaplanır: Ipred=Iaux+Σ(Iidle+kr·r/255+kg·g/255+kb·b/255). Şerit kanalları için ölçülmüş katsayı ve güven üst sınırı. Ibudget=min(PSU derated, dağıtım, dal, termal ve kullanıcı sınırı) − guard. Aux ve idle ayrı; negatif bütçede yük kapat. Global ve dal ölçeği uygulanır, ton koruması için RGB ortak ölçek; son quantization sonrası tekrar tahmin edilir. Her fiziksel güç dalı için ayrı idle, dynamic, budget ve feedback_cap; ayrıca toplam PSU bütçesi. Bir data hattının birden fazla güç bölgesi varsa piksel→güç dalı eşlemesi zorunludur; tanımsız eşlemede Advanced devreye alınmaz. Toplam akım hesabında aux yalnız bir kez eklenir. Ölçüm yalnız LED dalını kapsıyorsa o dalın tahminiyle karşılaştırılır, toplam aux ile değil. User_scale öncesi model kullanılıyorsa min(user_scale,s_ff) geçerlidir; render zaten kullanıcı parlaklığını uyguladıysa user_scale=1 olmalı. Dither sonraki gerçek byte'lar dahil, her dal ve toplam için son bütçe kontrolü ve bounded azaltma gerekir. Kullanıcı parlaklığı fiziksel kısıtlar içinde uygulanır. Ölçüme göre kalibrasyon yavaş, sınırlı ve sadece kararlı karelerde; şüpheli düşük ölçüm otomatik olarak limiti yükseltmez.

```text
# Öneri: durum makinesi; sürücü ve register erişimi henüz uygulanmadı.
BOOT/OFF:
    hardware_EN_request=0; all_OE=disabled; clear_pending_frames()
    verify_config_and_profile(); verify_logic_supply()
    verify_required_sensor_ID_config_CAL_and_fresh_conversion()
    # Kapalı dalın VBUS=0 olması normaldir; ON gerilim eşiği OFF'ta aranmaz.
    if fault_or_invalid_config: LATCHED; return
    if explicit_on_request and physical_reset_policy_allows: STARTING
STARTING:
    prepare_black_frame(); assert_EN_request_under_hardware_interlock()
    wait_for_PG_and_rail_with_bounded_deadline()  # zaman aşımında OFF/LATCHED
    if fault_or_startup_timeout: safe_off_and_latch(); return
    enable_only_healthy_data_lane(); send_black_frame_and_wait_latch()
    if required_sensor_profile:
        wait_for_fresh_valid_post_power_measurements_with_deadline()
        if fault_or_invalid_sample: safe_off_and_latch(); return
    initialize_feedback_caps_to_conservative_value()
    RUN
RUN:
    if hardware_fault or critical_temp or unsafe_powered_rail:
        safe_off_and_latch(); return
    if required_sensor_invalid_or_stale_or_saturated:
        safe_off_and_latch(); return
    compute_branch_and_total_limits_minus_guard()
    if any_budget_below_idle_or_total_aux: safe_off(); return
    # Bütçeler ve tahminler aynı fiziksel ölçüm sınırında, aux sadece toplamda.
    for each powered_branch_and_total:
        s_ff = clamp((budget-base_current)/max(dynamic_current,eps),0,1)
        sample = fresh_measurement_with_time_window()
        if valid_and_comparable(sample):
            if measured > budget:
                feedback_cap *= clamp(budget/measured,0,1)
            elif measured < budget-hysteresis and stable_for(recovery_dwell):
                feedback_cap = min(1,feedback_cap+rise_rate*dt)
        elif required_sensor_profile:
            inhibit_increase(); if alignment_deadline_exceeded: safe_off_and_latch(); return
    s = min(user_scale, all_relevant_s_ff, all_relevant_feedback_caps)
    s = asymmetric_slew(previous_scale,s) # immediate reduce; bounded rise
    bytes = quantize(calibrated_frame*s)
    bytes = bounded_reduce_to_fit_all_budgets(bytes)
    if bytes_invalid_or_budget_exceeded: safe_off(); return
    if hardware_fault or output_generation_changed: safe_off(); return
    send_frame_or_report_driver_fault(bytes); record_actual_latch_time()
    if transmit_failed: safe_off_and_latch(); return
STOP/LATCHED:
    disable_OE_and_cancel_queued_transmissions(); deassert_EN_request()
    verify_power_decay_if_sensor_available(); record_fault_without_flash_storm()
    # LATCHED -> OFF only with independent fault cleared + deliberate reset.
    # Never auto-resume a hazardous fault; failed reset attempts remain OFF.
```
Feedback cap 0..1 clamp, integrator yok; PI eklenirse saturation durumunda integration freeze/back-calculation anti-windup. Histerezis, dwell, yükseliş sınırı öneri örneği 5% bütçe, 1 s, 0.1/s; testle tune edilir. STARTING aşamasında PG için ayrı sınırlı açılış süresi ve taze örnek deadline gerekir; OFF'ta sıfır VBUS fault değildir. Çalışma anında eski örnekleri yeni kareye zorla eşleme; ölçüm penceresi birkaç kare içeriyorsa zaman ağırlıklı tahmin kullan veya yükselişi dondur. Limiter dönüşümlü arızalarla sürekli yeniden enerji vermemeli. Donanımın asenkron fault kesmesi firmware sıra ve callback'lerinden bağımsızdır. Sensör timeout örnek 100 ms (8.8 ms nominal örneğine göre), fiziksel kısa devre tepki sınırı değil. Basic sensörsüz profil açıkça belirtilir, ölçümlü gibi davranmaz. Advanced zorunlu sensör kaybında kapatır. Donanım eFuse/comparator/latch + harici watchdog ve default-off OE/EN; MCU kapalıyken de koruma çalışır. Normal kullanıcı kontrolü fault latch'i bypass edemez. Uzaktan kullanıcı fiziksel arızayı görmeden otomatik tekrar deneme yok; yeniden açmadan önce yük ve sıcaklık kontrolü.

| Arıza | Algılama | Tepki | Yeniden başlatma |
|---|---|---|---|
| Kısa devre | bağımsız eFuse / sigorta; akım telemetrisi ek | güç kes, OE off, latch | fiziksel inceleme ve açık reset |
| Aşırı yük | model + ölçüm; donanım sınırı | anında dim; devam ederse kes | histerezis; trip ise manuel |
| Shunt/INA/NTC kopması/kısası | I²C timeout, saturation, plausibility, NTC ADC rail | Advanced off; sensör arızası | sensör kontrolü |
| Açık LED güç dalı | beklenen vs ölçülen akım farkı (kesin konum değil) | etkilenen dalı kapat/uyar | inceleme |
| Data kopması | çıplak WS2812B'de kesin tespit yok; opsiyonel uzak heartbeat | ilgili uzak düğümde timeout ile güç kes; yerelde şüphe uyarısı | yeniden link testi |
| Brownout / regülatör hatası | supervisor, ESP brownout detector, reset reason | default-off EN/OE; MCU reset | stabil besleme + geçerli config; tekrar eden reset latch |
| Aşırı sıcaklık | NTC ve bağımsız termal cutoff | derate; kritik eşikte kes | soğuma + manuel kritik reset |
| MCU kilitlenmesi | bağımsız watchdog heartbeat + iç WDT | donanım yük ve veri keser | sınırlı retry, tekrarında latch |
| Ters polarite / backfeed | donanım katı | akım engeli | bağlantı düzeltme |

Brownout algılama esp_restart() çağrısı ile eşdeğer değil. Reset nedeni log; flash yazma fırtınası önlenir. NTC sıcaklık eşiği en düşük komponent/izolasyon/enclosure sınırından termal model ile çıkarılır; LED junction sıcaklığına NTC yüzey ölçümünden garanti verilmez. MOSFET ohmik çalışma RDS(on) gerçek VGS ve Tj'de, SOA inrush/lineer çalışma, gate bias, package/PCB termal direnç ve transient ile hesaplanır. Crowbar ancak koordineli OVP tasarımı; rastgele zener aşırı akım koruması değildir.

## 53. Ticari kontrolcülerin model bazlı analizi

| Model / kaynak | Belgelenen mimari | Luma için çıkarım |
|---|---|---|
| QuinLED Dig-Uno DIY v3 [S12] | kompakt tek ana piksel kontrolü, revizyona özgü şema/spec | düşük maliyet, servis, pinout/revizyon sabitleme |
| QuinLED Dig-Quad preassembled v4 [S13] | 4 level-shifted data, 7 güç terminal çifti, 5 sigorta; 1+2 ve 3+4 paylaşımlı | veri ve güç çıkışı ayrı metadata; sigorta grubu UI; güç enjeksiyonu |
| Dig-Quad v4 satış parça listesi [S14] | 2×10 A + 3×5 A, SMD 2410 yedek sigorta bilgisi | cam/PTC varsayımı yanlış; kart başına doğru yedek |
| ESPixelStick V3 [S15] | ESP8266, tek piksel çıkışı; DMX512 RS-485, E1.31/DDP, üretici 680 WS2811 piksel/5–24 V giriş açıklıyor | LED'e yakın kontrolcü, ağ stream; 5–24 V karta izin verilmesi 5 V strip'e 24 V izin vermez |
| Athom LS8P [S16] | ESP32, PDM mic, level shifter, relay, güç koruması; model sayfası | entegre ses ve fiziksel kapatma, kompakt muhafaza |

Üretici beyanları bağımsız test değildir. Athom LS8P'nin tam şeması/PCB BOM'u bu araştırmada doğrulanmadı; MOSFET tipi, sigorta, koruma kapasitesi gibi iç detaylar çıkarılmadı. ESPixelStick diğer versiyonlara genellenmedi. QuinLED v4 şema ve sürüm farklarının tam bağımsız elektrik incelemesi yerine doğrulanmış üretici özellikleri kullanıldı; iddia edilmeyen iç ayrıntılar açık. Luma hedefi daha çok özellik değil, açıklanabilir güç bütçesi, güvenli pin sahipliği, dal telemetrisi, hatalı config'in önlenmesi, servis kolaylığı.

## 54. MCU, PCB ve iki donanım profili

| MCU | CPU / SRAM sınıfı | Radyo | LED periferi | ADC / DAC / USB | Karar |
|---|---|---|---|---|---|
| ESP32 klasik | çift LX6, 240 MHz / 520 KB | Wi-Fi 2.4 + BT/BLE | 8 esnek RMT kanal kaynağı, I²S paralel alternatif | ADC, 2 DAC, native USB yok | mevcut kart uyumluluk; ADC2 Wi-Fi kısıtı |
| ESP32-S3 | çift LX7, 240 MHz / 512 KB | Wi-Fi 2.4 + BLE | 4 TX + 4 RX RMT; TX DMA yalnız CH3, RX DMA CH7 [S17] | ADC, DAC yok, USB OTG/Serial-JTAG (PD değil) | Advanced birincil aday; PSRAM modül varyantı |
| ESP32-C3 | tek RISC-V 160 MHz / 400 KB | Wi-Fi 2.4 + BLE | 2 TX + 2 RX RMT [S18] | ADC, DAC yok, USB Serial/JTAG | düşük maliyetli 1 çıkış adayı; Wi-Fi stres testi |
| RP2040 | çift Cortex-M0+ 133 MHz / 264 KB | çıplak çipte yok, Pico W ayrı radyo | 8 PIO state machine | ADC 4 harici giriş sınıfı, DAC yok, USB | ayrı çıkış coprocessor seçeneği |
| RP2350 | çift M33 veya Hazard3 RISC-V 150 MHz / 520 KB | çıplak çipte yok, Pico 2 W ayrı radyo | 12 PIO state machine | ADC 4/8 varyanta göre, DAC yok, USB | yüksek I/O için PIO alternatif [S19] |
| STM32F4/G4, nRF52840 | model bazlı | STM32 model/ek radyo; nRF BLE | timer/SPI DMA veya PWM | model bazlı | özel endüstriyel/yardımcı tasarım gerekçesi olursa |

S3'te I3C ve native USB PD varmış gibi tasarım yapılmaz. ESP-IDF 5.x RMT API ve kullanılan sürüm pinlenmeli [S20]; DMA tek TX kanalı nedeniyle dört RMT DMA hattı varsayılmamalı. Çoklu RMT interrupt underflow riski Wi-Fi yükünde artabilir; S3 LCD paralel sürücü veya harici PIO seçenekleri ölçülsün. Classic I²S ses ve LED periferi tahsisi; S3 I²S audio + LCD/RMT kaynakları, DMA ve dahili heap test edilir. Render buffer PSRAM'de tutulabilir, DMA buffer yerleşimi seçilen driver/SDK kısıtlarına göre dahili DMA-capable RAM ve hizalama gerektirir; tüm PSRAM DMA'ya uygun varsayılmaz. Native USB 2.0 veri desteği güç anlaşması değildir.

### 54.0 RMT sürücü sözleşmesi ve çok kanallı hata önleme
ESP-IDF release-v5.3 ESP32-S3 RMT kılavuzu [S20] (Multiple Channels Simultaneous Transmission, Initiate TX Transaction, IRAM Safe, Thread Safety) ve Espressif RMT FAQ:
- S3 non-DMA RMT bellek tahsisi için **48 sembol/kanal** başlangıç ayarı kullanılır. [S20] Espressif FAQ açıkça 48 üstü ayarın komşu kanal belleğini tükettiğini ve dört kanal tahsisini engelleyebildiğini bildirir. FAQ'nun '48 bytes' birimi hatalı/yanıltıcıdır: SOC_RMT_MEM_WORDS_PER_CHANNEL=48, bir sembol/word 4 byte olduğundan 192 byte; dört TX bloğu toplam 768 byte. IDF v5.3 kılavuzunun iki kanal örneğindeki 64 sembolü dört kanala kopyalama. DMA etkinse mem_block_symbols farklı anlamda, DMA tampon boyutudur; karma üç non-DMA + bir DMA tahsisi ve sırası hedef SDK'da doğrulanır. 48 sembollük blokta yarım tampon 24 sembol; 1.25 µs bit başına yaklaşık 30 µs, 1.30 µs profilde 31.2 µs nominal doldurma aralığı. Bunlar ISR süre garantisi değil; flash/RF yükünde gerçek ölçüm gereklidir. Dört kanal non-DMA kapasitesi, CPU marjı veya paralel sürücünün yerini tutmaz. H25: 48/64/96 bellek ayarı, bir/dört TX ve varsa RX/DMA birlikte tahsis, hata kodu ve rollback; dört kanallı profil eksik tahsiste yükü enerjilememeli.
- Her çıkış tek output-task tarafından sahiplenilir. `rmt_transmit()` kuyruğa kabul edildiğini bildirir, şeride yazmanın tamamlandığını değil. Payload ve encoder state TX bitene kadar değişmez; immutable frame generation ve buffer sahipliği kullan. Kuyruk derinliği 1 başlangıç adayı; nonblocking enqueue/backpressure, drop sayacı ve finite timeout; eski kare kuyruğa yığılıp fault sonrası oynatılmamalı.
- LED encoder reset-low sembolünü açıkça üretir; 20 MHz çözünürlükte 350 µs=7000 tick, `eot_level=0` ile idle düşük tutulur. Yalnız EOT level reset süresini garanti etmez. RMT saat kaynağı/grup prescaler ve gerçek çözünürlük diğer TX/RX kanallarıyla uyumlu olmalı; APB power-management lock ve clock davranışı SDK'ya göre doğrulanır.
- Sync manager her üye kanala `rmt_transmit()` çağrısı gelene kadar iletimi başlatmaz. Dört üyeden biri disabled/fault/empty iken kalan üçüne körlemesine enqueue etmek deadlock benzeri bekleme yaratabilir. Sabit aktif set + generation ID, tüm TX tamamlandıktan sonra `rmt_sync_reset()`; üye değişince güvenli OE disable, bounded stop/drain, sync manager yeniden kurma veya bağımsız kanal modu. Kısmi enqueue hatasında güç/veri güvenlik interlock'u devrede kalır; TX kuyruğunun kendi kendine temizlendiği varsayılmaz. Sync yalnız başlangıç eşzamanlılığını sağlar, farklı uzunluklar farklı bitiş/latch zamanlarına yol açar; aynı latch hedefi için padding/yazılım politikası ayrı doğrulanır, fazladan piksel verisi gerçek strip mapping'i bozmamalı.
- Flash erase/write, OTA, Wi-Fi/BLE interrupt yükü ve non-DMA ping-pong encoder underrun riskleri için `CONFIG_RMT_ISR_IRAM_SAFE`, gerekli ISR kod/verisinin IRAM/DRAM yerleşimi, uygun interrupt core ve mem_block_symbols ayarı test edilir. IRAM seçeneği tüm custom encoder/payload'ın otomatik IRAM-safe olduğu anlamına gelmez. Flash işlemleri ile LED streaming birlikte güvenli değilse output güvenli duruma geçer. Dört kanal kapasitesi, DMA tahsisi başarısızlığı ve tek kanala fallback profili startup allocation testinde raporlanır; başarısız donanım profili sessizce kabul edilmez.
- Kaynak kılavuzda sürücü handle operasyonlarının çoğu thread-safe değildir; API callback'inde blocking network/flash erişimi yapılmaz. Driver error/timeout, frame generation, measured TX-done time, dropped frames ve min heap telemetriye eklenir. H23/H24'te cihaz testi gerekir. Bu sözleşme firmware uygulaması değildir.

### 54.1 Teorik çıkış hızı
800 kbit/s × 24 bit => 30 µs/piksel. Reset için 350 µs deney varsayımı. T=30µs×ceil(N/L)+350µs, FPS=1/T; tam eşzamanlı dengeli hat ve sıfır render/network overhead, gecikme ve driver kısıtları hariç.

| Toplam N | 1 hat FPS | 2 hat FPS | 4 hat FPS |
|---:|---:|---:|---:|
|30|800.0|1250.0|1694.9|
|60|465.1|800.0|1250.0|
|150|206.2|384.6|671.1|
|300|106.95|206.2|384.6|
|600|54.50|106.95|206.2|
|1200|27.51|54.50|106.95|

Bu yalnız seri tel sınırı; PWM/optik ve UI gerçek FPS değil. Dengesiz bus'ta en uzun hattı kullan; ardışık iletimde toplam süreler. 1.30 µs yeni deney profilinde 31.2 µs/piksel kullanılır: 600 LED 1/2/4 hat ≈52.44/102.99/198.81 FPS; 1200 LED ≈26.46/52.44/102.99 FPS. 60 FPS tek hat teorik üstü 522 piksel (350 µs reset varsayımı). Bunlar da tel sınırları, garantili cihaz FPS'si değil. 60 FPS hedefinde 1 hat yaklaşık 543 piksel teorik; render ve güvenlik payı ile daha az. RGB double buffer 6N byte; 600=3600 B, 1200=7200 B; RMT tüm kareyi genişletse 24×4×N=96N B, 600=57.6 kB, streaming encoder ile farklı; gerçek heap ölçümü gerekir.

### 54.2 Örnek GPIO profilleri (kart revizyonu doğrulanmadan etkinleştirme)

| İşlev | ESP32-DevKitC V4 / WROOM-32E [S21] | ESP32-S3-DevKitC-1 v1.1 / WROOM-1 N16R8 [S22] |
|---|---|---|
| Data 1/2/3/4 | 18/19/23/27 | 4/5/6/7 |
| I²C SDA/SCL | 21/22 | 8/9 |
| NTC ADC1 | 34 (input-only) | 1 (tek NTC; dört dal için harici ADC) |
| Button | 32 | 10 |
| Encoder A/B | 33/25 | 11/12 |
| I²S mic BCLK/WS/SD | 14/26/35 | 15/16/17 |
| Fault input | 36 (external pull) | 18 |
| Load enable request | 13 | 21 |
| Heartbeat watchdog | 4 | 13 |
| Buffer enable request | 16 (WROOM-32E only) | 14 |

ESP32 WROOM-32E örneği GPIO6–11 flash, 0/2/5/12/15 strap, 1/3 UART, GPIO34–39 input-only ve internal pull yok; WROVER veya başka modülde 16/17 PSRAM olabilir. S3 GPIO0/3/45/46 strap, 19/20 USB, 26–32 flash/PSRAM, 35–37 octal RAM rezervasyonu, 43/44 UART; onboard RGB (v1.1 GPIO38) ve JTAG 39–42 ayrılmış. GPIO matrix pin atamasına izin verse de gerçek header/schematic, input/output özelliği ve boot glitch kontrolü şart. 5 V input doğrudan GPIO'ya verilmez. Fault input open-drain 3.3 V pull; hardware AND/latch yazılımın load enable isteğinden üstün. S3 ADC1 NTC ile RF altında ölçüm testi; pin listesi örnek olup ürün seçimi değildir.

### 54.3 Basic / Advanced blok diyagram
```text
BASIC: 5V PSU -> Fmain -> reverse/OV protection -> fused LED branch -> strip
                       -> Fc -> 3.3V regulator -> ESP32/S3
ESP32 -> gated AHCT125 -> series R -> DIN (common reference)
supervisor -> default-off enable; branch load switch / fault input
button -> ESP32; optional NTC/INA footprint
```
Basic 1×3 A **örnek çalışma hedefi**, nihai sertifika değil; ölçümsüz konfigürasyonda yalnız tahmin + bağımsız sigorta ve donanım kesici. 60 mA örneğinde 50 tam beyaz LED; daha çok LED için limit veya daha fazla dal gerekir. Ürün etiketi limitleri testten sonra.
```text
ADVANCED: 5V PSU -> Fmain/reverse/OVP -> DC distribution
          |-> F1 -> latching eFuse -> Kelvin shunt -> zone1
          |-> F2 -> latching eFuse -> Kelvin shunt -> zone2
          |-> F3 -> latching eFuse -> Kelvin shunt -> zone3
          |-> F4 -> latching eFuse -> Kelvin shunt -> zone4
          +-> Fc -> 3.3V regulator -> ESP32-S3 N16R8
S3 -> gated 4xAHCT -> D1..D4 (or optional differential transmitter)
4x INA226 + optional 4-channel ADC -> I2C (unique addresses);
4x NTC -> ADC + independent critical thermal cutoff;
4x PG + comparator fault -> hardware latch (PGTH is analog, not FLT)
independent watchdog + comparator + power good -> eFuse EN and data OE
I2S mic / encoder / optional sensor -> S3; USB debug power isolated/ORed
```
Advanced örnek 4×3 A=12 A LED, 0.5 A kontrol, PSU plan 15.625 A (78.125 W). Ayrı yüksek akım dağıtım kartı/harici sertifikalı dağıtım; kontrolcü logic PCB'sinde 12 A taşımak zorunlu değil. eFuse sonrası shunt, INA226 VBUS yük tarafı; fault latch logic her MCU resetinde korunur (kritik fault politikası ve ayrı besleme). Donanım latch, comparator eşikleri, reset circuit ve termal cutoff tasarımı sonraki elektrik şeması incelemesi; bu çizimler bağlantı mimarisi, pin-pin üretim şeması değildir.

### 54.4 Adetli ön BOM ve maliyet
USD, 2026-12-12 **planlama varsayımı**; fiyat teklifi/mağaza verisi değil, 10 adetlik prototip sınıfı, vergiler, nakliye, PSU, LED, kablo, sertifikasyon ve işçilik hariç. Satın alma öncesi üretici P/N, stok ve 1/10/100 fiyatı teyit edilecek. Kalem fiyatı bütçe aralığı; 0 adet opsiyonel.

| Kalem / örnek parça veya seçim kriteri | Basic adet | Advanced adet | Tahmini birim USD |
|---|---:|---:|---:|
| ESP32-S3-WROOM-1 modül (Basic daha küçük flash seçebilir) |1|1|4–9|
| SN74AHCT125 |1|1|0.35–1|
| TPS259474LRPWR (ayarlanabilir OVLO, circuit breaker, latch-off), 5.5 A sınıfı [S23] |1|4|1.5–4|
| DC dal sigorta + tutucu, onaylı eğri |1|4|0.8–2|
| Giriş/logic sigorta + tutucu |2|2|0.8–2|
| Giriş ters polarite / OVP katı (seçilecek FET/controller, TVS koordinasyonu) |1|1|2–6|
| 5→3.3 V buck (1 A sınıfı başlangıç adayı, transient test) |1|1|1.5–4|
| INA226 |0|4|1.5–4|
| 4 uçlu 10 mΩ shunt, termal boyutlanmış |0|4|0.5–2|
| 10 kΩ NTC + bias |1|4|0.2–0.8|
| bağımsız watchdog/supervisor/latch/driver/comparator seti |1|1|2–6|
| güç terminal çifti (uygun DC/ısı sertifikası) |2|5|0.8–2.5|
| data/GND connector |1|4|0.25–1|
| decoupling/bulk/seri R/pull-up/ESD pasif seti |1|1|1.5–4|
| USB servis portu + CC/ESD, buton |1|1|1–3|
| logic PCB / dağıtım PCB maliyet payı |1|1|2–6 Basic, 5–15 Advanced|
| muhafaza |1|1|2–6 Basic, 5–12 Advanced|
| 4 kanal ADC (ADS1115 sınıfı; NTC telemetrisi, bağımsız cutoff değil) |0|1|2–5|
| I²S/PDM mikrofon opsiyon |0|1|1–4|
| encoder opsiyon |0|1|0.6–2|

Tablo adet×birim aralığı toplamı Basic 22.30–61.80 USD, Advanced 50.55–142.70 USD (opsiyonel mic ve encoder dahil, üretim maliyeti değil). TPS25947'nin 28.3 mΩ tipik yol direnci 3 A'da 0.255 W ve 84.9 mV nominal düşüm; worst case ve sıcaklık ayrıca. [S23] SLVSFC9C Mayıs 2026 s.4 ve §8.2.2 uyarınca TPS259474L, ayarlanabilir OVLO ve circuit-breaker latch-off varyantıdır; 470L aktif akım sınırlayıcı, 472L sabit clamp seçenekli olduğundan eşdeğer değildir. 474L pin 3 PG (open-drain), pin 4 PGTH analog girişidir; FLT pini yoktur. PG kaybı tek başına arıza sınıfını belirtmez; ON isteği, inrush süresi ve bağımsız comparator/thermal latch ile ilişkilendir. MCU'nun EN'i döndürerek iç latch'i silmesi donanım tarafından engellenmeli. Özellikle Rev C §7.3.9 Tablo 7-3 (s.38): kalıcı aşırı yük circuit-breaker fault'u iç latch'li, fakat çıkışın GND'ye kısa devresindeki hızlı kesme ardından akım sınırlama davranışı iç latch garantisi vermez; UVLO, ters polarite ve OVLO da otomatik toparlanabilen durumlardır. Bu nedenle bağımsız harici latch ve uygun akım/gerilim fault algılama tasarım gereksinimi, 474L soneki tek başına yeterli değildir. İç latch EN/UVLO'nun VSD altına çekilmesi veya besleme çevrimiyle temizlenebilir. PG beklenmedik kaybı RUN'da latch sebebi; STARTING ve OFF'ta aynı mantık kullanılmaz. Rev C s.11 tipik hızlı trip 500 ns ölçüm koşulu 3×ILIM, nominal ölçekli comparator eşiği 2×ILIM; tipik tepki süresinden garanti edilen maksimum arıza enerjisi çıkarılmaz. Nominal ILIM 3.5 A seçilirse ±10% örneğinde 3.15–3.85 A; blanking sırasında daha yüksek akım mümkün. Kablo/terminal ve PSU sınırları en kötü eşik, gecikme ve I²t üzerinden doğrulanmadan 3.5 A ayarı onaylanmaz. OVP sabit 5.7 V clamp, 5.3 V mutlak sınır veren LED'e yeterli koruma değildir. TI ürün sayfasında stok/fiyat gösterilmedi; BOM maliyetleri planlama tahmini kalır. 40 A ana giriş için tek bu parça kullanılamaz. Basic NTC fault/ADC mantığı profilin parçasıdır. Advanced dört NTC için ADS1115 sınıfı dört kanallı ADC tek uçlu girişleri 3.3 V referanslı bias ile kullanılabilir; seçilen örnekleme hızı ve kanal tarama gecikmesi kontrol edilir. Bağımsız termal kesme devresi harici ADC veya I²C'nin çalışmasına bağlı olmamalıdır. MP1584 MPS buck ürünüdür, USB PD controller değil. 3.3 V buck veya LDO seçimini verim ve transient üzerinden: 5→3.3 V 0.5 A LDO ideal kayıp 0.85 W, termal test zorunlu. USB-C 5 V sink tasarımında CC1 ve CC2 ayrı Rd (tipik 5.1 kΩ) ve kaynak tarafından ilan edilen akımın izlenmesi; daha yüksek PD gerilimleri için PD sink kontrolü ve uygun dönüştürme [S24]. USB üzerinden LED gücü varsayılan olarak yasak; USB/harici kaynağı backfeed'den koru.

PCB: 2 katmanlı logic prototip düşük maliyet, 4 katman GND plane ve EMC açısından Advanced aday. 1/2 oz seçimi yalnız termal/akım hesapları sonrası. RF anten keep-out, yüksek akım connector ve fuse erişimi, shunt Kelvin test pad, açıkça etiketlenmiş 5V/GND/DIN ve polarity, tamper-safe muhafaza, strain relief, tork spec, üretim fixture. FR-4 UL94 V-0 tek başına ürün yangın güvenliği kanıtı değildir; IP ve EMC sistem testi gerekir. Servis: ayrılabilir logic/dağıtım, sigorta etiketi ve model, fabrika test logu, firmware board profile ID. Değiştirilebilir yüksek akım sigortaları muhafaza açılmadan güvenli erişim hedefi; enerjisiz değişim.

## 55. Sensörler ve fiziksel kontroller

| Aday | Arayüz / plan | Kullanıcı değeri ve risk |
|---|---|---|
| INMP441 / ICS-43434 sınıfı | I²S standard 3.3 V, mic ayrı görev | ses efektleri; DMA/FFT CPU ve privacy, model lifecycle teyidi |
| PDM mic | S3 I²S PDM RX, clock/data | daha az pin, firmware/driver desteği test |
| BH1750 / VEML7700 | I²C, uzak sensör gerektiğinde optik izolasyon | ortam ışığı otomatik dim; LED kendi sensörüne vurursa feedback oscillation |
| NTC / TMP117 sınıfı | ADC1 veya I²C | termal derate; NTC open/short tespiti; bağımsız cutoff |
| DS18B20 | **1-Wire**, I²C değil [S25] | uzak sıcaklık; kablo, CRC, dönüşüm gecikmesi |
| PIR / mmWave | uygun 3.3 V GPIO/UART seviyesi | otomasyon; yanlış tetik ve privacy; opsiyon |
| Button/encoder | GPIO pull, debounce; encoder A/B | ağ yokken kontrol; uzun basışın fabrika reset ayrımı |
| OLED SSD1306 | I²C | IP/diagnostics; BOM, RAM, standby tüketimi; opsiyon |
| IR alıcı | GPIO/RMT RX | yerel kontrol; RMT tahsisini kontrol et |

HC-SR04 gibi 5 V echo çıkışı olan modüller doğrudan 3.3 V girişe bağlanmaz. I²C adres çakışması, pull-up toplamı, kablo kapasitansı, timeout ve stuck bus recovery. Sensör erişimi fault güvenliğini bloke etmemeli. UI: estimated/measured ayrımı, örnekleme yaşı, budget, limiter reason, dal başına fuse group, voltage düşümü, thermal ve fault göstergeleri; fiziksel düğme ağı aşsa da donanım güvenliğini aşamaz.

## 56. EMI/EMC, ESD, transiyent ve toprak

- Güç dönüşlerinin sensör ve RF referansından kontrollü ayrımı, geniş kesintisiz ground plane, sinyalin dönüş yolunu bölmeme. Yük akımı ve dijital toprağın birleştirilmesi gerçek akım döngülerine göre; rastgele star-ground her PCB için kural değil. Güç kablosu gidiş/dönüş yakın, data twisted pair, konektörde koruma, şase/PE tasarımı profesyonel değerlendirme.
- 100 nF IC yanında, bulk örnek 100–1000 µF ancak inrush ve PSU kontrol çevrimiyle koordine; şerit revizyonuna uygun decoupling. Ferrit DC bias/saturation/ısı, LC rezonans ve damping; yüksek akım hattına rastgele küçük ferrit takılmaz.
- TVS seçimi: VRWM en yüksek normal rail ve tolerans üstünde; gerçek darbe akımında clamp + parasitik Ldi/dt korunacak pin sınırları içinde; uygun pulse waveform, peak current ve sıcaklık derating. 6.5–7 V TVS'nin clamp'i 5 V LED'i mutlaka korur denemez; upstream OVP/series impedance ve sigorta koordinasyonu. Data TVS düşük C, ground dönüşü çok kısa, ESD akımı MCU ground yoluna taşınmamalı.
- HBM IC üretim hassasiyeti ile IEC 61000-4-2 sistem testi farklıdır. IEC 61000-4-4 EFT, -4-5 surge ve emisyon/immunity standardı hedef pazar/kuruluma göre yetkin test laboratuvarıyla belirlenir. Doğrudan yıldırımdan korunma veya EMC uygunluğu iddiası yok. Çıkışa TVS koymak tek başına compliance sağlamaz.
- Ground bounce: ilk DIN ölçümü yerel LED GND'sine göre diferansiyel probla; yüksek akım ground offset, overshoot, undershoot, yanlış renk, MCU reset ve kabloya yayılan gürültü birlikte izlenir. Topraklı osiloskop klipsini güç devresinde güvenli referans dışına bağlamayın.

## 57. Optik kalibrasyon, yaşlanma ve doğrulama

RGB emitter bin farkı [S4], farklı kanal akımı ve sıcaklık, optik/difüzör değişimi ile farklı renk oluşturabilir. Üretici paket bazlı uzun vadeli veri yoksa ömür veya renk kayması miktarı uydurulmaz. RGB karışım beyazı aydınlatma CRI/CCT garantisi vermez. 8-bit PWM low-end quantization ve PWM scan frekansı kamera flicker/efekt FPS'den farklı.

Ölçüm düzeni: karanlık kutu/kararlı geometri, aynı mesafe ve diffuser, kalibre tristimulus colorimeter veya spectrometer, referans beyaz, LED başlangıç/son uç voltage, sıcaklık ve akım kaydı. R/G/B 0–255 örnek grid (0,1,2,4,8,16,32,64,128,192,255), beyaz/gri ve ara renkler; her test termal denge sonrası. Işık sensörü tek başına renk kalibrasyonu yapmaz. Linear RGB→kanal gain veya ölçülen 3×3 matrix→gamut mapping→monotonic LUT/electro-optical calibration→dither (opsiyonel)→quantize→power estimate. Gamma/sRGB transfer iki kez uygulanmaz. Optik ışık/gamma eğrisi ve kullanıcı algısal eğri ayrı tutulur. Kısma sonrası chromaticity drift test; gains sınırlı, clipping ve akım modeline dahil. Kalibrasyon sürümü, lot, voltage/temp, timestamp; profili güncellemeden önce rollback. Yaşlanma çalışması aynı numunelerde 0/100/500/1000 saat örnek ölçüm noktaları; gerçek ömür hızlandırma modeli olmadan çıkarılmaz.

## Ortak kabul ve risk matrisi

Aşağıdaki eşikler **Luma tasarım hedefi örnekleridir**, standart veya tamamlanmış test sonucu değildir. Nihai değerler seçilen parça üretici sınırları ve uygulama risk analizinden türetilir. Fiziksel testler açık.

| ID | Koşul ve ekipman | Kabul hedefi / ölçüt |
|---|---|---|
| H01 | Osiloskop, ilk/son DIN, 0/1 desen, min/max VDD, sıcaklık | seçilen timing profilinin tüm üretici pencereleri + tasarım marjı; >280 µs profilde reset 350 µs aday |
| H02 | 30/60/150/300/600 LED veya yük emülatörü; white/R/G/B/off | model ve gerçek akım kaydedilir, profili tanımlı tolerans içinde; hedef kararlı >1 A bölgede ≤5% tahmin hatası |
| H03 | DMM/Kelvin, 0.1/0.5/1/3 A dal noktaları, temp | kalibre akım ölçümü hedef ±(2% okuma+20 mA), shunt termal sınırı içinde |
| H04 | tüm yük kombinasyonları, uzak LED ucunda DMM ve scope | nominalde örnek 0.25 V kablo düşüm bütçesi; her LED datasheet VDD sınırı içinde, transient overshoot yok |
| H05 | termokupl/termal kamera, max sürekli yük, en sıcak hedef ortam/muhafaza | connector/PCB/şönt/eFuse sıcaklıkları üretici derated limitlerinin altında; örnek 15°C tasarım marjı, belgelenecek |
| H06 | akım sınırlı test düzeneği, inrush, eFuse, fault injection | default-off, açılış kontrolü, ölçülen peak ve zaman üretici SOA/fuse koordinasyonu içinde |
| H07 | kısa/açık, ters polarite, iki PSU backfeed; korumalı tezgah/yetkin test | arıza enerjisi güvenli tasarım sınırında, hasar/yangın yok, fault latch; ölçülen trip eğrisi, yazılım kapalıyken de çalışır |
| H08 | USB/PSU farklı power sequencing, brownout ramp, 100 çevrim | bootta istenmeyen ışık/güç yok, rollback ve güvenli reset, USB backfeed yok |
| H09 | Wi-Fi trafik + audio + multi-output; logic analyzer, heap | 600 toplam, 2/4 dengeli hat 60 FPS hedefi; 1 hat için teorik limit kabulü; 1 saat 0 gözlenen bit/frame corruption, p99 ve drop logu |
| H10 | I²C NACK/stale/overflow, NTC open/short, MCU watchdog | Advanced örnek ≤100 ms sensör stale'de off; bağımsız donanım tepki süresi ayrı risk testinden; fault latch reset policy |
| H11 | Akım/termal limit step test, black→white→black | overshoot fiziksel güvenlik sınırını geçmez; settle ve hysteresis ölçülür; 1 s örnek stabil recovery |
| H12 | 1/3/5/10 m kablo, diferansiyel/single-ended, max yük | seçilmiş mesafede 1 saat 0 gözlenen veri hatası, eşik/timing marjı; uzak alıcı fail-safe LOW |
| H13 | IEC pre-compliance ve yetkin lab | pazar standardı ve test seviyeleri ürün risk analizinden seçilir, reset/yanlış ışık/hasar kriteri önceden belirlenir |
| H14 | colorimeter, lot/ısı/brightness ölçümleri | hedef sabit geometride ΔE00 ≤3 erişilebilir ortak gamut renklerinde, beyaz xy ve düşük duty stabilite raporu |
| H15 | 24–72 saat soak, 1000 aç-kapa, interrupted OTA/flash | latch bypass yok, reset/heap/frame kaydı, güvenli config recovery, test örneği sıfır beklenmeyen reset |
| H16 | üretim fixture ve servis | GPIO/fuse group/terminal etiketi, serial+board revision, 100% smoke test ve kalibrasyon kaydı |

Ek H17: tek dalı kapatırken komşu dal açık ve veri aktif; her iki rail, DIN ve GND referansını osiloskopla gözle; kapalı dalda LED besleme yükselmesi, phantom-power veya diğer dalda istenmeyen kare olmamalı. H18: PG geçişi, inrush blanking, MCU reseti ve donanım latch reset izni; gerçek scope/logic-analyzer ölçümleri, firmware EN toggling ile fault bypass edilememesi. H19: dal başına ve toplam bütçe için host unit/property test (0 piksel, full white, kullanıcı parlaklığı, dither, overflow, NaN/invalid ölçüm, stale sample, aux sayımı, 4 dal eşleme); hiçbir geçerli üretilen byte dizisi model limitini aşmamalı. H20: OFF->STARTING->RUN geçişleri, PG timeout, kapalı dal VBUS=0, CAL reset, CVRF stale ve OVF fault, başlangıçta siyah kare, gönderim iptali ve dondurulmuş ölçüm penceresi senaryoları. H21: eFuse GND kısa devre (kontrollü test düzeneği), UVLO/OVLO geri dönüşü ve EN VSD altına toggling; MCU talebinden bağımsız fault latch'in kullanıcı resetine kadar güç yeniden açılmasını önlemesi. H22: tampon VCC=0 ve LED VDD=0 durumlarını ayrı ayrı, MCU açık/kapalı, komşu dal açık/kapalı iken test et; IOZ/Ioff, DIN seviyeleri ve phantom-power ölç. H23: sync grubundan bir üye çıkarma, boş hat, kısmi enqueue, TX timeout, stop/restart, farklı uzunluklar; sonsuz bekleme veya eski frame replay olmamalı. H24: OTA/flash yazımı, Wi-Fi/BLE ve audio yükü altında TX jitter/underrun, immutable payload ve reset-low timing; scope ile H01 pencereleri ve H09 hedefleri. Bu firmware/elektrik testleri tasarlanmıştır, gerçek cihazda veya uygulama kodunda çalıştırılmadı.

H07/H13 büyük arıza enerjisi nedeniyle uygun laboratuvar/uzman ortamı dışında yapılmamalı. Üretim kabulü için ölçüm sonuçları, gerçek parça sipariş kodları ve test raporları gereklidir.

### Önceki rapor düzeltme denetimi
| Önceki sorun | Bu belgedeki düzeltme |
|---|---|
| Tüm WS2812B reset >50 µs | eski/V4/V5/W/V6 ayrımı; çelişkili T1L açık risk |
| 60 mA mutlak üst sınır | 20/36/60 mA senaryoları, gerçek lot ölçümü |
| INA226 ±320 mV ayarlı | sabit ≈±81.92 mV; INA219 PGA ayrı |
| 40 A 2 mΩ güvenli kabul | 80 mV/3.2 W, headroom ve 1 mΩ alternatif |
| S3 tek çekirdek/16 RMT/I3C/PD | çift çekirdek, 4 TX/4 RX, yalnız bir TX DMA, USB veri ≠ PD |
| C3 yalnız BLE, 400 kHz kısıtı | Wi-Fi/BLE ve iki TX; 800 kbit/s aday |
| RP2040/RP2350 aynı CPU, ADC yok | ayrı CPU/PIO/ADC özellikleri |
| GPIO21 çakışması, S3 flash/strap kullanımı | iki ayrı çakışmasız örnek profil |
| Dig-Quad cam/PTC, üçlü terminal grubu | v4 2410 SMD yedek; 1+2 ve 3+4 paylaşım |
| Athom/TP-Link karışıklığı | LS8P gerçek model, şemasız iç detay iddiası yok |
| İki iletkeni ayrı sigortalama önerisi | pozitif dal koruması, dönüş ve backfeed analizi |
| Rastgele MOV/TVS veya sabit kablo aralığı | koordinasyon, ölçüm ve derating |
| DS18B20 I²C | 1-Wire |
| WLED.update/alpha tek satır koruma | Luma feedforward + feedback + fault state machine; bağımsız kesici |
| Belirsiz fiyatlar / blok diyagram sonra | adetli varsayımsal BOM, iki diyagram, test matrisi |

### Karar ve yol haritası
P0: kart kimliği ve LED lotu belirle; düşük enerjili Basic prototip, power model, GPIO registry, doğru buffer; H01–H08. P1: Advanced dört dal, gerçek ölçüm ve latch; H09–H12. P2: EMC/ESD, optik kalibrasyon, 24–72 saat soak, servis fixture; H13–H16. Her aşamada test sonucu repo'ya ayrı mühendislik çalışması olarak girilir. Açık kalemler: V4–V7 T1L tabloları görüntüyle doğrulandı; farklı revizyonların gerçek ortak silikon toleransı için üretici yazılı teyidi, başka lot/paketler için kesin sheet, 2020-V6 pin çizimi ve 2020-V7 gerilim tutarsızlığının üretici teyidi, seçilmiş MCU/modül ve LED, kesin şönt/eFuse/fuse/terminal P/N ve sıcaklık/arıza sınırları, satın alma fiyat teklifi, gerçek şema/ERC/DRC ve PCB termal simülasyon/test, pazar sertifikasyonu. Kullanıcıdan şu an zorunlu bir işlem yok; ürün donanımı kesinleşmeden nihai güç kapasitesi ilan edilmeyecek.

## Kaynak kayıtları
Erişim/inceleme tarihi 2026-12-12; doğrudan üretici dokümanları veya üretici datasheet'inin dağıtıcı aynası. Değişken URL'ler üretim kararı öncesi yerel revizyon/hash ile arşivlenmeli; bu commit'e ham PDF eklenmedi. Son denetimde eski WS2812B, V4, V5/W (LCSC aynası), 2020-V6 ve 5050 V6/V7 PDF zamanlama tabloları sayfa görüntüsüyle doğrulandı. 2020-V7 ve eski 2020 V1.0 PDF'leri de son denetimde görüntüyle doğrulandı; 2020-V7 ilk erişim hatası alternatif referans üzerinden aynı üretici PDF'sine ulaşılarak giderildi. TI eFuse Rev C varyant tablosu da sayfa görüntüsüyle doğrulandı. Eski raporun kırık satır referansları kullanılmadı.

- S1 Worldsemi eski WS2812B, tarih/revizyon belirtilmeyen 5 sayfa, s.1–3: https://cdn-shop.adafruit.com/datasheets/WS2812B.pdf
- S2 Worldsemi WS2812B-V4, s.1–4, üretici dokümanı dağıtıcı aynası: https://www.mouser.com/pdfDocs/WS2812BEN1-2.pdf
- S3 Worldsemi WS2812B-V5/W, dosya V6.1, s.1–3: https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf
- S4 Worldsemi WS2812B-2020-V6, V1.2, s.3–4: https://www.tme.com/Document/f57342b0dc3e7d573aa1f8b6b5942fcf/WS2812B-2020-V6_V1.2_EN.pdf
- S5 Worldsemi yükseltme duyurusu (V6/V7, indekslenen üretici metni; tam sayfa erişimi kısıtlı): https://www.world-semi.com/web/index.php?classid=19&id=587&lanstr=en&topclassid=19
- S6 Littelfuse Fuseology, selection guide (DC rating, ambient, time-current): https://www.littelfuse.com/assetdocs/fuseology-selection-guide?assetguid=fa4aa360-f6c4-4eec-88a6-3d7ec3fe57d5
- S7 TI SN74AHCT125 ürün/datasheet: https://www.ti.com/product/SN74AHCT125
- S8 TI SN65HVD75 ürün/datasheet: https://www.ti.com/product/SN65HVD75
- S9 TI RS-485 Design Guide SLLA272D, Mayıs 2021, §6/7/11: https://www.ti.com/lit/an/slla272d/slla272d.pdf
- S10 TI INA219: https://www.ti.com/product/INA219 ; modül örneği https://learn.adafruit.com/adafruit-ina219-current-sensor-breakout/overview
- S11 TI INA226 SBOS547, Rev B Eylül 2024 s.5 görüntüsü; Rev C Ağustos 2026 s.5 ve 15 görüntüsü, §5.5, 6.3, 6.5, 7; bazı register sayfa görüntüleri Rev B önbelleğinden geldi, Rev C metni ile karşılaştırıldı: https://www.ti.com/lit/ds/symlink/ina226.pdf
- S12 QuinLED Dig-Uno DIY v3: https://quinled.info/quinled-dig-uno-diy-v3-specifications/
- S13 QuinLED Dig-Quad v4 specs: https://quinled.info/quinled-dig-quad-pre-assembled-v4-specifications/ ; pinout https://quinled.info/quinled-dig-quad-pinout-guide/
- S14 QuinLED v4 yedek sigorta listesi: https://quinled.shop/product/dig-quad/
- S15 Forkineye ESPixelStick V3: https://forkineye.com/product/espixelstick-v3/
- S16 Athom LS8P: https://de.athom.tech/blank-1/wled-esp32-music-addressable-led-strip-controller
- S17 Espressif ESP32-S3 TRM v1.8 RMT ch.37 s.1415–1419, datasheet RMT bölümü: https://documentation.espressif.com/esp32-s3_technical_reference_manual_en.pdf ; https://documentation.espressif.com/esp32_s3_datasheet_en.pdf
- S18 Espressif C3 TRM v1.4 RMT ch.33 s.843: https://documentation.espressif.com/esp32-c3_technical_reference_manual_en.pdf
- S19 Raspberry Pi MCU karşılaştırması: https://www.raspberrypi.com/documentation/microcontrollers/microcontroller-chips.html
- S20 Espressif IDF v5.3 RMT: https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32s3/api-reference/peripherals/rmt.html ; https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/rmt.html
- S21 ESP32 DevKitC V4 pinout: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html
- S22 S3 DevKitC-1 v1.1: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html ; schematic checklist https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html
- S23 TI TPS25947 product/Rev C datasheet: https://www.ti.com/product/TPS25947
- S24 TI USB Type-C guide SLYY228, sink/CC: https://www.ti.com/lit/eb/slyy228/slyy228.pdf
- S25 Analog Devices DS18B20 ürün dokümanı (1-Wire): https://www.analog.com/en/products/ds18b20.html
- S26 Worldsemi WS2812B-V6 5050, PDF iç revizyonu V1.5 (URL'de 1.0), s.1,3–4: https://www.world-semi.com/downloads/datasheets/en/ws2812b-v6-1.0.pdf ; ürün özeti https://www.world-semi.com/products/ws2812b-v6.html
- S27 Worldsemi WS2812B-V7 5050, PDF iç revizyonu V1.3 (URL'de 1.0), s.1,3–5: https://www.world-semi.com/downloads/datasheets/en/ws2812b-v7-1.0.pdf ; ürün özeti https://www.world-semi.com/products/ws2812b-v7.html
- S28 Worldsemi WS2812B-V5/W, LCSC PDF aynası, s.3/8 (üretici S3 URL'sine doğrudan erişim başarısız): https://datasheet.lcsc.com/datasheet/pdf/3795cfb9d54f7ec8ecc0b043ede3c05a.pdf?productCode=C2846931
- S29 Worldsemi WS2812B-2020-V7, PDF iç revizyonu V1.2, s.1,3–5: https://www.world-semi.com/downloads/datasheets/en/ws2812b-2020-v7-1.0.pdf ; ürün özeti https://www.world-semi.com/products/ws2812b-2020-v7.html
- S30 Worldsemi eski WS2812B-2020, V1.0 dosyası, s.1–3: https://www.mouser.com/pdfDocs/WS2812B-2020_V10_EN_181106150240761.pdf ; sonraki sayfalardaki WS2812C başlık karışıklığı nedeniyle yalnız B başlıklı sayfaların elektrik tablosu kullanıldı.
- S31 TI SN74LV4T125PWR, SCLS749C, Haziran 2022, §6.3/6.5 (s.5–6 sayfa görüntüsüyle doğrulandı): https://www.ti.com/lit/ds/symlink/sn74lv4t125.pdf ; https://www.ti.com/product/SN74LV4T125/part-details/SN74LV4T125PWR
- S32 TI SN74LV125AT, SCES629B, Temmuz 2023, §5.3–5.6, s.5–6 görüntüyle doğrulandı: https://www.ti.com/lit/ds/symlink/sn74lv125at.pdf ; https://www.ti.com/product/SN74LV125AT
- S20 ek RMT kaynak: https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/rmt.html (48 sembol/blok, SDK sürümüne göre kontrol); https://github.com/espressif/esp-idf/blob/master/components/soc/esp32s3/include/soc/soc_caps.h (hareketli master, 48 word/4 byte; IDF v5.3.3 sabit kaynak bağlantısına bu turda erişilemedi, v5.3 kılavuzu ve FAQ ile çapraz kontrol).
- S23 ek kesin parça ve PDF: https://www.ti.com/product/TPS25947/part-details/TPS259474LRPWR ; https://www.ti.com/lit/ds/symlink/tps25947.pdf (SLVSFC9C, Mayıs 2026, s.4–6, §8.2.2).
- İlgili WLED arşiv kanıtları: [05](05-wled-hardware.md) ve [06](06-luma-design-directions.md). IPC-2152 ve IEC standartlarının tam metin normatif denetimi yapılmadı; lisanslı standart ve pazar uygunluğu tasarım aşamasında teyit edilir.

**Sonuç:** Araştırma kapsamındaki bütün on başlık, önceki rapor hata denetimi, nicel örnekler, MCU/GPIO, donanım mimarisi, BOM, kontrol algoritması ve doğrulama planı bu belgede birleştirildi. Kaynak erişim sınırlamaları, açık mühendislik kararları ve yapılmamış fiziksel testler kapatılmış gibi gösterilmedi. Belge üretime hazır veya hatasızlık garantisi değildir.

### Son masa başı kabul kaydı (2026-12-12)
- Bu denetimde 39 aritmetik kontrol geçti: akım senaryosu aritmetiği (15), INA226 CAL/ölçek/dönüşüm (6), tablodaki seri FPS değerleri (18). İlk grup formülün iki ondalığa yuvarlanmasını kontrol eder; fiziksel ölçüm veya firmware unit testi değildir.
- Önceki rapora göre yeni düzeltmeler: sensör kalibrasyon sıfırlanması ve örnek tazeliği; gerçek register scaling ve bağımsız doğrulama; OFF/STARTING/RUN/LATCHED geçişleri; 474L'nin tüm fault tiplerinde iç latch sağlamadığı ve bağımsız kesici gerekliliği; H20–H21 testleri. Bunlar tasarım sözleşmeleridir, uygulanmış özellik değil.
- Masa başı kapsamı 48–57 başlıklarının tamamını kapsar; bilinen doküman çelişkileri, tedarikçi şema/standart erişim eksikleri ve fiziksel kanıt gereksinimi açık bırakılmıştır. Nihai ürün güvenliği veya kusursuzluk iddiası yapılamaz. Donanım seçimi ve gerçek ölçüm için sorumlu mühendis/üretici bilgisi gerekir; aynı rapora tekrar tekrar yeni doğrulanmamış sayılar eklemek kabul kriteri değildir.

### Ek son kabul denetimi (2026-12-12)
- Bu turda rapordaki mevcut tablo hücreleri doğrudan okunup formüllerden yeniden hesaplandı: 30 güç/PSU hücresi, 18 FPS hücresi, 4 BOM toplamı, 3 reset/60 FPS sınırı; 55/55 geçti. Önceki 39 kontrolün bir bölümündeki aynı formülün kendi yuvarlanmış çıktısıyla karşılaştırılması yerine gerçek belge değerleri kullanıldı. Bu aritmetik kontrol, güvenlik veya saha testi değildir.
- Yeni üretici kaynak denetimi: TI INA226 Rev C metnindeki ID ve CVRF clear davranışı, Rev B sayfa görüntüsündeki aynı flag semantiği; TI SN74LV4T125 Rev C s.5–6 sayfa görüntüleri; Espressif IDF v5.3 RMT sync, payload, IRAM ve thread safety bölümleri. S31 alternatif parça yalnız koşullu öneridir, seçilmiş ürün değil. H22–H24 ek test gereksinimleri oluşturuldu.
- Kapanış sınırı: masa başı rapor revizyonu arşivlendi. Kalan üretici teyidi, seçilmiş parçaların fiziksel özellikleri ve ölçüm sonuçları mevcut kaynaklarla türetilemez. Fiziksel test erişimi olmadan H01–H24 tamamlanmış veya üretim onaylı sayılamaz. Raporun diğer bölümlerindeki önceki kaynak incelemeleri bu turda bütünüyle baştan tekrar edilmedi.

### Kapanış ek denetimi (2026-12-12)
- Bu turda TI SN74LV125AT veri sayfasının s.5–6 görüntüleri, INA226 Rev C s.22 görüntüsü, ESP-IDF v5.3 RMT kılavuzu ve Espressif FAQ yeniden incelendi. S32 alternatifinin koşulları, INA226 kimlik dipnotu ve dört TX için gerçek bellek tahsis sınırı düzeltildi. H25 cihaz testi eklendi. Fiziksel ölçüm veya firmware çalıştırılması yapılmadı.
- Kapsam kapanışı: kalan doküman çelişkilerinin üretici teyidi ve gerçek ürün konfigürasyonunun seçilmesi/ölçülmesi dış kanıta bağlıdır. H01–H25 plan, sonuç değil. Yeni kaynak veya gerçek donanım verisi olmadan tüm raporun tekrar tekrar genişletilmesi mutlak hatasızlık kanıtı değildir.
