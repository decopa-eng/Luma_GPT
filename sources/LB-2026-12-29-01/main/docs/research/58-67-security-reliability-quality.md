> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/58-67-security-reliability-quality.md).

# Luma — 58–67: Güvenlik, güvenilirlik ve yazılım kalitesi

**Tarih:** 2026-12-12 • **Durum:** Donanımdan bağımsız masa başı araştırması tamamlandı; gerçek firmware/donanım yeterlilik doğrulaması kapsam dışıdır. Nihai kapsam ve kanıt sınırları için bölüm 33–36 geçerlidir.
**Kapsam:** Yerel çalışan ESP32 + WS2812B kontrol cihazı. Bu doküman önceki Deep Research taslağının düzeltilmiş ve genişletilmiş halidir. Üretim kodu veya başka araştırma dosyaları değiştirilmez.

## 0. Yönetici özeti ve kanıt yöntemi

Luma'nın güvenliği ve kararlılığı aynı mimari ilkeye dayanır: güvenilmeyen girdiler önce sınırlandırılır, yetki ve şema doğrulamasından geçer; donanıma yalnızca tek sahip üzerinden ulaşır; kalıcı değişiklikler işlem bütünlüğüyle kaydedilir; cihaz her zaman ölçülebilir ve sınırlı kurtarma yollarına sahiptir. İnternet veya bulut zorunlu değildir. LAN güven sınırı değildir.

- **P0:** ilk kullanılabilir güvenli firmware için zorunlu: yetki kontrolü, sınırlı bellek/kuyruk, güvenli açılış, A/B OTA + doğrulama, atomik veri, watchdog, hata raporlama, host testleri.
- **P1:** üretim öncesi zorunlu: güvenilir üretici imzası, ürün profilinde Secure Boot + flash/NVS encryption, güvenli provisioning, güç kesintisi/HIL, tehdit ve bağımlılık denetimi, destek politikası. İmzalı OTA ilk dış dağıtımdan önce zorunlu.
- **P2:** ihtiyaca göre: ileri sertifika altyapısı, fleet yönetimi, delta/resume OTA, çok kullanıcılı karmaşık RBAC, uzaktan telemetri, ikinci kurtarma MCU'su. Varsayılan kapalı. Ürün elektriksel risk analizi donanımsal çıkış kesme gerektirirse P0 olur.
- Kanıt sınıfları: **S** sabit kaynak kodunda gözlendi; **A** resmi advisory/CVE kaydı; **D** üretici/standart belgesi; **H** hipotez veya tasarım önerisi; **T** fiziksel/çalıştırılan test. İlk turda T yoktu; sonraki turlardaki çalıştırılmış soyut modeller T-model olarak ayrılır, gerçek cihaz testleri değildir. Bir statik bulgu istismar edilebilirlik kanıtı değildir.
- Luma önceki araştırma tabanı: commit `db7dfda733e93bdc907fd755703e40bd1020b334`; [03 güvenlik denetimi](https://github.com/decopa-eng/Luma/blob/db7dfda733e93bdc907fd755703e40bd1020b334/docs/research/03-wled-security-reliability.md) blob `9c7fbd387971ee77fdf73993336609e89da1f192`. 01–07 mevcut araştırma seti önceki aşamada referans alındı; güncel dizinde ayrıca 28–37 UI/UX raporu bulundu, bu yeni dosyanın tam içerik çapraz denetimi yapılmadı. Eşzamanlı araştırmaların tamamlandığı varsayılmaz.
- WLED karşılaştırma sürümü v16.0.1, çözülmüş commit `29b389df1c1aaec6ff53aea742d17063b985906c`. Bu sürümün en yeni sürüm olduğu ileri sürülmez. Aşağıdaki sabit linkler bu commit'e aittir. Blob kimlikleri GitHub dosya API'sinden alındı. Canlı cihazlara istek/istismar yapılmadı.

## 1. Önceki WLED bulgularının bağımsız kontrolü

| ID | Kanıt ve koşul | Etki / sınır | Luma kuralı ve regresyon |
|---|---|---|---|
| SEC-01 S+A | [wled.h 575–587](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled.h#L575-L587), [util.cpp 481–487](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/util.cpp#L481-L487), [wled.cpp 168–169](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled.cpp#L168-L169), [const.h 702–703](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/const.h#L702-L703): global correctPIN; 3 s deneme bekleme ve 15 dk timeout | Bir istemcinin açtığı yetki başka istemciye taşabilir. CVE metnindeki yalnız reboot'a kadar ifadesi bu sürümde eksiktir; zaman aşımı da vardır | Oturum başına yetki; iki bağımsız istemciyle izolasyon ve timeout testi |
| SEC-02 S+A | [json.cpp 1310–1370](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/json.cpp#L1310-L1370), [server 405–464](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L405-L464), [cfg.cpp 865–875](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/cfg.cpp#L865-L875): config GET ayrı yetki kontrolü olmadan serializeConfig çağırıyor; SSID, BSSID, parola uzunluğu gibi metadata; config yazma global PIN koşullu | Yetkisiz okuma ile yazma ayrı riskler; bütün Wi-Fi parolalarının GET ile düz metin sızdığı kanıtlanmadı | Read ve write için merkezi yetki; DTO redaction; endpoint matrisi |
| SEC-03 S | [server 405–464](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L405-L464), [ws.cpp 23–75](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/ws.cpp#L23-L75): state kontrolünde bu handler'larda oturum kontrolü yok | LAN erişimi ve ilgili özellik derlemesi koşullu kontrol; tasarım seçimi, ayrı CVE iddia edilmez | HTTP/WS aynı policy; kontrol token'ı; entegrasyon izinleri |
| SEC-04 S | [server 339–344](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L339-L344): wildcard CORS | Tarayıcı ve ağ koşullarına bağlı çapraz origin riskleri; CORS tek başına CSRF/credential erişimini kanıtlamaz | Same-origin varsayılan, Origin/Host/CSRF ve WS handshake testleri |
| SEC-05 S | [server 396–399](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L396-L399): GET reset handler doReboot | Durum değiştiren GET ve hizmet kesintisi; erişilebilirlik koşullu | GET yan etkisiz, reboot POST + admin + CSRF |
| SEC-06 S | [cfg.cpp 1326–1368](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/cfg.cpp#L1326-L1368): wsec.json içine PSK/PIN/OTA parolası serileştiriliyor | Uygulama katmanında düz metin; flash donanım şifrelemesi veya uzaktan erişim ayrı konu | NVS encryption, redaction, fiziksel çıkarma ve export testi |
| SEC-07 S/H | [ota_update.cpp 65–85, 180–250](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/ota_update.cpp#L65-L85): metadata uyumu; [420–429](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/ota_update.cpp#L420-L429) OTA valid çağrısı; 548–582 bootloader SHA256 | Uyumluluk/hash yayıncı imzasının kanıtı değildir; bütün build profillerinde imza yokluğu bağımsız kanıtlanmadı. OTA geri dönüş desteği yok denemez | İmza zorunlu, güven zinciri ve yanlış imza testleri |
| BUG-01 S | [server 196–226](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L196-L226): open/write sonucu kontrol edilmeden success/reboot | Depolama hatasında yanlış başarı, kısmi veri; runtime doğrulanmadı | Geçici dosya, tam yazma, sync/close kontrolü, atomik publish; ENOSPC enjeksiyonu |
| BUG-02 S | [cfg.cpp 822–840](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/cfg.cpp#L822-L840): serialize/open sonucu kontrol edilmeden dirty false | Başarısız kaydın unutulması; backup var ama işlem garantisi değil | Dirty yalnız kalıcı doğrulama sonrası temizlenir; reboot sonrası kontrol |
| BUG-03 S | [FX.cpp 144–151](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX.cpp#L144-L151), [FX_fcn.cpp 1899–1902](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L1899-L1902): geçersiz/kendi segmentinde fade sonrası return yok, getSegment ana segmente düşüyor | Hatalı efekt davranışı; doğrudan OOB kanıtı değil | Geçersiz referans reject, cycle/self test |
| BUG-04 S/H | [FX_fcn.cpp 149–195](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L149-L195): eski buffer serbest; başarısız alloc sonrası _dataLen eski kalabilir | Bellek muhasebesi/invariant bozulması adayı; yürütme testi gerekli | Tahsis başarısızlığında eski durumu koru veya pointer/length/accounting birlikte sıfırla |
| BUG-05 S/H | [FX_fcn.cpp 1309–1316](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L1309-L1316), [FX.h 899–959](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX.h#L899-L959): _pixels tahsisi başarısız olabilir; bazı accessor'larda null kontrolü yok | İlgili çağrı yoluna ulaşırsa null dereference adayı, uzaktan tetiklenme kanıtlanmadı | Buffer invariant, fail injection, render devre dışı bırakma |

Blob kontrol kaydı: wled.h 7f264a2974bf8f1df4b80ac15c95a8c883938ede; util.cpp 20c934b0f1c1df295a99c3f48de89a4227f0cb64; wled.cpp 308c9395fe1eb7593c7eef2565cab4bbf4aaafe1; const.h 04ff8ded6141f32e5e07d62a1c8033db54683665; json.cpp 19c40a38118b90cf8e8fbc8659252f00107f68a4; wled_server.cpp 0b4d0fb54678986384d65421e64f776c7439c1f8; ws.cpp 6e9038c10160b7a6e0f287ae0b4f45e419645b2b; cfg.cpp 2e458e7da952dd30b84283836892cac25521cbe4; FX.cpp 99ded1b928ecdbf4ae1419bc206feb7c68175bc6; FX_fcn.cpp 31c23f84dcd1daaad6f14f98147c353408ec146e; FX.h a8f6e1cd76fb348347b00f6354f2e14c903c9496; ota_update.cpp b078dd89d945fea121852359cd9ecf67a00bad89.

**CVE doğrulaması:** [NVD CVE-2026-71264](https://nvd.nist.gov/vuln/detail/CVE-2026-71264), yayımlanma 5 Ağustos 2026, CNA TuranSec CVSS 3.1 8.2, CWE-862. NVD'nin kendi puanı değildir. Kayıt config disclosure ve global PIN durumunu içerir. Yukarıdaki sabit kaynaklar bunu destekler, ancak süre ve tüm endpoint etkileri sürüm/derleme bağımlıdır. Önceki taslaktaki GHSA-rrjq kısmi kimliği ve AR2024-008'in WLED'e doğrudan etkisi bu turda doğrulanamadı; kanıt olarak kullanılmaz. Ürün CVE'si ile Luma tasarım riski ayrıdır. WLED'in JSON lock, timeout, backup, OTA valid çağrısı ve allocation limit gibi pozitif uygulamaları korunacak derslerdir.

## 2. R58 — Fault containment ve güvenli durum

Mimari: transport -> bounded decoder -> schema/range validator -> authorization -> command arbiter -> immutable state snapshot -> renderer -> driver. Storage ve OTA ayrı worker; render yolunda flash, ağ bekleme, kontrolsüz allocation yok. Tek donanım sahibi, sınırlı kuyruklar, sabit maksimum pixel/segment/JSON depth/istek boyutu. Komutlar idempotent request ID ve revision ile uygulanır; kuyruk dolunca açık 429/503, stream verisinde latest-wins. Ağ kesintisi yerel efekti durdurmaz; geçici renderer yükünde FPS düşür, pahalı efektleri bırak, statik güvenli renge geç, ardından OFF. Histerezis ve geri dönüş limiti; yeniden başlatma fırtınası yok.

**Önemli WS2812B fiziksel gerçeği:** data pinini LOW yapmak, MCU resetlemek veya level shifter'ı kapatmak LED'lerin son latch edilmiş rengini söndürme garantisi değildir. Sağlam sürücü ile sıfır frame gönder; çıkış doğrulanamıyorsa ürünün elektriksel riskine göre donanımsal power cut-off, uygun akım koruması ve fail-safe enable ekle. Yazılımsal tahmini akım limiti sigorta değildir. Bilinmeyen/bozuk konfigürasyonla yüksek parlaklık açılmaz. Kullanıcı açıkça seçmişse normal boot'ta sınırlı restore; fault boot'ta OFF veya doğrulanmış düşük güç.

## 3. R59 — OTA ve geri dönüş

[D1–D3] ESP-IDF native OTA API'si, iki eş boyutlu app slotu + otadata. Normal OTA bootloader/partition table yazmaz. Signed manifest (target, board rev, image size/hash, version, security epoch, schema compatibility) ve üretici imzalı image; upload ve download aynı doğrulamadan geçer. Transport TLS ile doğrulanır; yerel/offline imzalı dosya yükleme mümkün. Hash tek başına kaynak doğrulamaz.

Durum makinesi: IDLE -> AUTHORIZED -> PREFLIGHT -> WRITING_INACTIVE -> VERIFIED -> SET_BOOT -> PENDING_VERIFY -> VALID. Her yazma hatası/timeout/cancel -> ABORT -> mevcut slot; PENDING_VERIFY hatası -> INVALID/ABORTED -> eski slot (uygun ve geçerliyse). Açılışta yalnız app_main'e ulaşmak başarı değil: explicit mark_app_valid_cancel_rollback, config dry-run, render/driver health, heap reserve, watchdog, yerel yönetim worker ve storage read/write testleri. İnternet bağlantısı başarı şartı değil. İlk boot hedefi 30 s içinde karar; watchdog reset/power loss onaydan önce rollback tetikleyebilir. Onaydan sonra meydana gelen hata için ayrıca boot-loop safe mode gerekir.

Config migrasyonu copy-on-write: eski şema ve eski slotun config generation'ı saklanır. Yeni slot yalnız staging generation'ı okur; onay sonrası yeni kayıt publish edilir; aradaki reset durumunda app/şema uyumlu kaydı seçer. Eski kopya rollback penceresi sona ermeden silinmez. Anti-rollback eFuse security epoch artırımı normal sürüm numarası değildir, sınırlı ve geri alınamaz; iki güvenli kurtarma yolunu doğrulamadan artırma. Önce test cihazlarında eFuse provisioning, sonra kademeli dağıtım. Eski slot epoch nedeniyle boot edemeyebilir; bu durumda onaylanmış aynı/yüksek epoch kurtarma imajı gerekir. Factory/test partition'larıyla anti-rollback uyumluluğu SDK hedefi bazında kontrol edilir.

Kesinti sonrası tam baştan tekrar indirme P0 için yeterli; resume/delta P2 (offset/hash/provenance ve güç kesintisi kanıtı gerekli). Aynı anda tek update, bounded chunk, toplam boyut kontrolü, ilerleme watchdog'u. OTA esnasında stream/efekt yükü düşürülür; global watchdog kapatılmaz. Kullanıcı onayıyla normal update, otomatik güvenlik güncellemesi opt-in ve zaman pencereli. Geçersiz imza veya downgrade hiçbir zaman UI bypass ile kabul edilmez.

## 4. R60 — Persistence, flash ömrü

[D4–D5] NVS küçük anahtar/değer ve credentials, LittleFS büyük preset/palette/scene için uygun aday. NVS commit'in çok anahtarlı uygulama işlemi olduğu varsayılmaz. LittleFS copy-on-write dosya sistemi garantisi uygulama çapında multi-file transaction garantisi değildir. CRC bozulma tespiti; saldırgana karşı MAC/imza başka gereksinimdir.

İki generation A/B: header magic, schema, generation, length, CRC + payload. Tek storage worker yeni generation'ı inactive konuma yazar, tüm return/byte count/flush/sync/close sonuçlarını kontrol eder, yeniden okuyup doğrular; tek atomik commit kaydı/rename ile yayınlar. Boot'ta doğrulanmış en yüksek uyumlu generation seçilir; pointer da bozulabiliyorsa iki kaydı tarar. Bir slot arızalıysa diğerini seç, ikisi arızalıysa salt okunur recovery ve kullanıcıya export/restore; mount failure'da otomatik format yok. Dirty ancak durable success sonra temizlenir. Config ACK applied (RAM) ve persisted (flash) ayrı. Preset değişikliği debounce 2 s, maksimum dirty bekleme 30 s; açık Save hemen kuyruklar; sürekli stream/slider, boot ve log olayları flash'a yazılmaz. Bu değerler ürün hedefi, ölçüm değildir.

**Ömür örneği:** varsayım 10.000 erase/sector (gerçek flash datasheet gerekir), 16 etkin 4 KiB sektör, write amplification 4, her kayıt ortalama 1 sektör eşdeğeri. İdeal dağılımda kayıt bütçesi 10.000×16/4=40.000. 60 kayıt/gün ≈ 1,83 yıl; 10/gün ≈ 10,96 yıl; 1/s ≈ 11,1 saat. Model NVS'nin gerçek append packing'ini temsil etmez; ölçülen fiziksel erase sayısı ile güncellenir. 5 yıl için örnekte günlük yaklaşık 21 kayıt üst sınırı, güvenlik katsayısı 2 ile yaklaşık 10. Gerçek NVS entry ve FS metadata, hot blocks, sıcaklık/retention ve minimum endurance hesaba katılır. Per-frame kalıcı yazma yasak; HIL flash erase sayacı ölçümü ve güç kesintisi. NVS NO_FREE_PAGES için kör erase yok, partition migration/recovery. SDK destekliyorsa erase verification denenir.

## 5. R61 — Boot, watchdog ve brownout

BOOT -> SAFE_OUTPUT -> LOAD_VALIDATED_CONFIG -> INIT_DRIVER -> START_LOCAL_SERVICES -> HEALTHY. Hata -> DEGRADED -> RECOVERY. Boot-loop politikası önerisi: 120 s stabil olmadan 3 ardışık panic/WDT reset -> safe mode, kötü config/efekt uygulanmaz. RTC retention sayaçları her power loss'ta kalıcı olmayabilir; reset nedeni ayrıştırılır, flash checkpoint seyrek ve sınırlıdır. Brownout bir güç sorunudur, başarılı kalıcı yazma garantisi değildir. Brownout detector aktif, kart için eşik ve güç rampası laboratuvarda belirlenir; besleme stabil olmadan flash yazma/LED güçleme yapılmaz.

IWDT ve TWDT farklı sorunları izler. Görevler yalnız anlamlı ilerleme olduğunda heartbeat verir; supervisor kayıp progress'i tespit eder. Task reset her durumda güvenli değildir: mutex/peripheral sahipliği belirsizse tam reset. Öneri WDT 5 s, OTA kendi ilerleme deadline'ı, heartbeat 250 ms (ölçümle ayarlanır). Recovery yerel, fiziksel presence ile provisioning; kimlik denetimi bypass yok. Fabrika reset fiziksel uzun basma + açık kullanıcı onayı veya güvenli yerel prosedür; otomatik veri silme yok.

## 6. R62 — Yerel ağ ve kimlik mimarisi

Varsayılan: açık admin/stream/OTA yok, UPnP port forwarding yok, telnet/debug yok, CORS kapalı; discovery yalnız minimum cihaz türü/adı. İlk eşleme fiziksel düğmeyle süreli (öneri 5 dk), benzersiz yüksek entropili kurulum sırrı veya QR, ortak fabrika parolası yok. TLS güveni kurulmadan kullanıcı parolasını ağ üzerinden taşıma; yerel self-signed sertifika için doğrulanmış fingerprint/pairing veya güvenilen yerel CA. Sertifika uyarılarını kör geçme çözüm değildir. Yerel kullanım için bulut/harici DNS/NTP bağımlılığı yok; saat yokken monotonic oturum timeout, sertifika bootstrap tasarımı ayrı test edilir.

| Yetki | İzin |
|---|---|
| Eşlenmemiş | minimum discovery, fiziksel açılan provisioning |
| Viewer | redacted state/info |
| Controller | ışık/efekt/sahne kontrolü |
| Admin | config, token yönetimi, reboot, imzalı OTA |
| Fiziksel recovery | sahiplik reseti ve doğrulanmış kurtarma |
| Integration | yalnız izin verilen endpoint/protokol, ayrı revoke edilebilir credential |

Merkezi deny-by-default policy; HTTP, WS, MQTT ve yerel komut yolları aynı yetki modeline bağlanır. Opaque rastgele 128+ bit session token, RAM'de sınırlı tablo, session başına scope/idle/absolute expiry (15 dk/8 saat admin önerisi), rotate login, revoke logout/password change, reset'te temizle. Cookie kullanılırsa Secure/HttpOnly/SameSite=Strict ve CSRF token; bearer için token URL/log/localStorage'a yazılmaz. WS Origin ve handshake auth + her mesajda scope, revoke sonrası kapatma. Exact origin/host allowlist, DNS rebinding/redirect testleri; CORS auth yerine geçmez. GET hiçbir state değişikliği yapmaz. Password hash salted KDF (PBKDF2-HMAC-SHA256 veya uygun SDK destekli alternatif) cihazda ölçülen 100–250 ms hedefiyle, minimum kullanıcı parola uzunluğu 12 ve yaygın parola reddi. Düşük entropili PIN tek uzaktan admin sırrı olmaz. Login 5 başarısızdan sonra artan gecikme, per-client + global bounded budget; kalıcı global kilit veya reboot yok. 16 KiB başlangıç HTTP body limiti (OTA hariç streaming), depth 16, 4 WS client başlangıç üst sınırı; hedefe göre revize. İstemciye genel hata; logda credential yok.

DDP/E1.31/Art-Net gibi kimlik doğrulamasız uyumluluk protokolleri kapalı gelir. Kullanıcı açıkça etkinleştirir, ayrı port/arayüz/VLAN ve kaynak sınırları, yalnız LED state, admin yolu yok. IP allowlist tek başına güvenilir kimlik değildir. Realtime timeout sonrası önceki güvenli sahne. TLS mümkün olmayan legacy mod açık risk bildirimiyle ayrı profil; üretim güvenli profilinde management plaintext yasak.

## 7. R63 — Donanım güvenliği ve bütçeler

[D6–D9] Secure Boot V2 destekli klasik ESP32 rev3+, S3 ve C3 rev0.3+ için RSA tabanlı doğrulama (seçilen IDF sürümü ve silikon revizyonunu doğrula); eski ESP32 V1 farklı mekanizma, eşdeğer kabul edilmez. Flash Encryption gizlilik sağlar, tek başına image authenticity sağlamaz. Klasik ESP32 ile S3/C3 XTS-AES şeması aynı değildir. NVS encryption ayrı ayar/anahtar bölümüdür; eFuse genel parola deposu değildir. Wi-Fi/MQTT credentials geri okunması gereken secret, parola hash'iyle aynı saklama biçimi değildir. Flash şifreleme runtime memory, kötü yetkili kod veya tüm fiziksel saldırılara karşı garanti değildir.

| Hedef | Kaynak özellikleri (nominal) | Önerilen profil |
|---|---|---|
| ESP32 rev3+ | 520 KiB SRAM, çift çekirdek tipik; PSRAM modüle bağlı | Legacy/uyum, TLS 1–2 bağlantı hedefi, sınırlı efekt |
| ESP32-S3 | 512 KiB SRAM, çift çekirdek; PSRAM seçenekleri | Referans üretim hedefi, 8+ MiB flash, PSRAM opsiyonu |
| ESP32-C3 rev0.3+ | 400 KiB SRAM, tek çekirdek | Minimal profil, tek TLS handshake, azaltılmış LED/segment/WS sınırı |

Nominal SRAM serbest heap değildir; IRAM, DMA-capable internal memory, Wi-Fi ve RTOS ayırmaları düşülür. PSRAM her DMA/ISR verisi için uygun değildir. Ölç: idf.py size/size-components, heap_caps_get_free_size, largest free block/minimum free, stack high water, render jitter, OTA flash erase latency, TLS handshake peak. Başlangıç bütçeleri (ölçülmemiş): opaque session 16×96 B=1.5 KiB; log ring 128×48 B=6 KiB; 2×RGB framebuffer 1000×3×2=6 KB (driver buffer/metadata hariç); command queue 32×128 B=4 KiB; TLS per-connection 25–60 KiB planlama aralığı (SDK örneği server ölçümü değildir). Hedef internal heap reserve 40 KiB/contiguous 24 KiB yoğun durumda; C3'te aynı eşiği sağlayamıyorsa özellik/bağlantı sayısını azalt, eşiği ölçmeden düşürme. SDK/build profilinin gerçek haritası şart.

Örnek flash hesabı (MiB): 8 MiB cihazda 0.125 boot/table/reserved + 0.016 otadata + 0.064 NVS/keys + 2×2.5 OTA + 0.125 core dump + 1.5 FS = 6.83 MiB, yaklaşık 1.17 MiB pay; gerçek alignment (app 64 KiB), encryption/signature overhead ve flash layout kontrol edilir. 4 MiB'de 2×1.5 + 0.125 + 0.016 + 0.064 + 0.125 + 0.5=3.83 MiB, yaklaşık 0.17 MiB pay; uygulama slotunu aşarsa özellik azalt veya daha büyük flash, A/B'den vazgeçme. Üretim imajı slotun %85'inden küçük hedefi.

Üretim anahtarları: offline/HSM signing, CI yalnız public verification key veya sınırlı imzalama hizmeti, development key üretimden ayrı, cihaz başına flash/NVS anahtarı. Key rotation için hedefin digest slot/revocation yeteneğini doğrula; klasik ESP32 ve S3/C3 aynı sayıda slot varsayılmaz. Key loss/revocation tatbikatı; yedek saklama ve iki kişi onayı. eFuse yazımı geri dönüşsüz; target/revision/voltage, blank state ve imza doğrulaması preflight; sacrificial board ile kurtarma kanıtı. JTAG/UART ROM download politikası SKU'ya göre, güvenli servis yolu doğrulanmadan kalıcı kapatma yok. S3 USB-OTG ROM DFU kısıtları ayrıca doğrulanır. Açık geliştirici kartında irreversible ayarlar varsayılan uygulanmaz; signed OTA ve threat model yine geçerli.

## 8. R64 — Test mimarisi

Host: saf C/C++ state/config/renderer core, fake clock/flash/network/allocator. Unity/CMock veya GoogleTest; deterministic property tests, ASan/UBSan ve ayrı TSan uygun host kodunda, coverage gcov/llvm-cov. Fuzz: JSON, binary parser, migration, manifest, segment geometry, frame length; seed corpus + regressions; yalnız yerel harness. Static: compiler warnings, clang-tidy, Cppcheck/Clang analyzer, secret scan; IDF Monitor bir statik analiz aracı değildir. Target: ESP-IDF Unity, gerçek board matrix, GPIO/power/logic analyzer, current monitor, relay ile güç kesme. CI her PR host/test/build; nightly fuzz ve HIL; release uzun soak ve imza. Debug sanitizers üretim firmware'de zorunlu değildir. Test failures artifact ve seed ile yeniden üretilebilir. Kritik state machine transition/negative branch coverage %100 hedefi; toplam coverage tek başına kalite değildir.

## 9. R65 — Diagnostics ve gizlilik

RAM bounded ring, monotonic timestamp + varsa doğrulanmış wall time, event_id, build ID, reset reason, operation, error code, free/largest heap, stack high water, frame p95/p99, dropped frames, network reconnect, OTA state, persistence generation ve fault counter. Her frame log yok; rate limit/dedup, loglar dolunca eskiyi at; kritik sayaçlar ayrı. UI kullanıcıya son kaydetme hatası, recovery, update rollback nedenini anlaşılır gösterir. Core dump ayrı şifreli partition, admin + fiziksel onay gerekirse export, secrets içerebilir; otomatik internete gönderim yok. Yerel redacted support bundle: SSID/parola/token/IP kişisel detayları varsayılan maskeli; binary dump ayrıca açık izin, retention ve silme. Build ID ile ELF/map arşivi; cihaz saati olmadan UTC uydurulmaz. Reset reason tek başına kök neden değildir.

## 10. R66 — Ölçülebilir kalite kapıları

Tüm değerler önerilen başlangıç kabul kriteridir, elde edilmiş sonuç değildir. Hedef profil: 1000 RGB pixel tek 800 kHz bus için fiziksel yaklaşık 30 ms/frame + reset süresi; 60 FPS bu topolojide mümkün değildir. 30 FPS veya paralel output ayrı test hedefi; diğer profiller kapasiteye göre ilan edilir.

| Gate | Başlangıç kabul ölçütü | Yöntem |
|---|---|---|
| G01 | Yetkisiz state/config/OTA/reboot değişikliği 0; endpoint matrisi %100 | İki istemci, expiry/revoke, WS origin/CSRF/Host, legacy isolation |
| G02 | Bozuk/yanlış hedef/imzasız/düşük epoch OTA kabulü 0 | Signed fixture, negative manifest, lab board |
| G03 | En az 100 güç kesintisi/board profili: boot edilebilir eski/yeni slot, kalıcı brick 0 | Her OTA fazında deterministik + rastgele kesme; rollback <=60 s hedef |
| G04 | En az 500 random persistence power cut/profil; old/new valid generation, kısmi kabul 0 | ENOSPC, short write, close/sync failure, migration ve rollback |
| G05 | 3 ardışık early crash sonrası safe mode, veri otomatik silinmez | WDT/panic fault; recovery <=60 s hedef |
| G06 | 72 saat soak nightly/RC öncesi, 168 saat release candidate; 0 beklenmeyen reset/panic, 0 monoton heap leak | Her hedefte en az 3 kart; heap 1 saat warmup sonrası drift <=2% (trendle) |
| G07 | Normal yükte UI komut ACK p95 <=100 ms, p99 <=250 ms; target 30 FPS senaryosunda dropped frame <=1% | Yerel lab ağı, 2 controller + 1 stream; fiziksel bus limiti ölç |
| G08 | Heap reserve >=40 KiB ve largest >=24 KiB; stack margin >=25% ve >=512 B | Worst case TLS + render + storage; hedefe göre profili daralt |
| G09 | Fuzz her kritik harness PR 5 dk, nightly 1 saat, release 8 saat; unresolved unique sanitizer crash 0 | Seed/corpus sakla; timeout/OOM sınıflandır |
| G10 | Host unit/integration pass %100, critical branch >=90%, state transition ve yetki matrisi %100, core line >=85% | Coverage trend; justified exclusions |
| G11 | Release benchmark p95 render/ACK/heap regressions <=10% aynı fixture'da ve mutlak limitler sağlanır | Önceki stable baseline, en az 5 repeat |
| G12 | 100 ağ disconnect/reconnect, yerel efekt sürer, recovery p95 <=15 s ağ geri geldikten sonra | AP/router fault, DHCP loss, queue saturation |
| G13 | Fiziksel rail/LED current/thermal limit aşımı yok, fault çıkışı güvenli | Kart/BOM limitine göre ölç; reset sonrası LED latch senaryosu dahil |
| G14 | SBOM tam, unresolved reachable critical/high güvenlik riski 0, release imza ve provenance doğrulanır | CI dependency scan + manual triage |
| G15 | Temiz iki bağımsız build unsigned payload hash eşit veya farklar belgelenip açıklanır; imzalı paket doğrulanır | Pinned environment, deterministic build |
| G16 | Log/export içinde secret fixture sızıntısı 0; crash dump erişimi yetkili ve açık onaylı | Redaction/ACL testleri |

0 başarısızlık 100 testte mutlak güvenlik değildir; bağımsız denemelerde yaklaşık %3 üst %95 hata olasılığı (rule of three), 500 için %0.6. Test çeşitliliği ve bağımsızlık sınırlamalarını raporla. Brownout ve kesintiler gerçek donanım/ölçümle yapılır; koruma devreleri devre dışı bırakılmaz.

## 11. R67 — Tedarik zinciri ve ürün yaşam döngüsü

[D10–D16] ESP-IDF/Arduino varsa toolchain, Python/node paketleri, submodules, SDK, CI action commit SHA ve dependency lock pin; kontrolsüz 'latest' yok. Her PR dependency review, SBOM SPDX veya CycloneDX (firmware + web UI + build bileşenleri), OSV/GH advisories/Espressif advisories, NVD/CVE doğrulaması, VEX reachability ve remediation owner. Üçüncü parti binary provenance/izin kontrolü, license notice ve kaynak sağlama yükümlülükleri dağıtım modeline göre incelenir; hukuki uygunluk iddiası yok.

Protected release branch, review, minimal CI permissions, untrusted PR'da signing secret yok, reproducible unsigned artifacts (SOURCE_DATE_EPOCH, stable paths, pinned compiler/container digest, networkless build), build ID ve signed manifest; randomize edilen imza byte'larının birebir eşit olması gerekmez. Publish immutable artifacts, checksum/provenance, version notes, rollback compatibility. Kademeli rollout lab -> pilot -> stable, alarm halinde durdur. Cloud zorunlu değil: yerel yükleme ve kullanıcı tarafından indirilmiş doğrulanmış artifact. Güvenlik triage hedefi kritik 24 saat, mitigasyon 72 saat, patch hedefi 7 gün; high 30 gün, diğerleri risk bazlı. Gerçek SLA ve destek süresi ürün satışından önce belirlenmeli (öneri son satıştan 5 yıl, kaynak/finans doğrulaması gerekir). SECURITY.md/PSIRT, özel bildirim kanalı, koordineli disclosure ve revocation prosedürü önerilir; bu araştırma bunları repo içinde oluşturmaz.

## 12. STRIDE tehdit modeli

Varlıklar: fiziksel LED/güç güvenliği, firmware signing trust, Wi-Fi/MQTT secrets, config/preset, admin/control session, uptime, build/provenance. Aktörler: sahip, yerel entegrasyon, aynı LAN'daki yetkisiz istemci, tarayıcıdaki yabancı origin, fiziksel erişimli kişi, kötü/bozuk update/dependency. Sınırlar: B1 fiziksel pairing; B2 LAN/transport->API; B3 parser->policy/state; B4 flash->boot; B5 build/sign/release; B6 renderer->electrical output. S/T/R/I/D/E = spoofing/tampering/repudiation/information disclosure/denial of service/elevation. Risk önceliği P0/P1/P2; değerlendirme tasarıma yönelik H, referans S/A/D varsa belirtilmiştir. Tüm testler yetkili lab/host'ta.

| ID / STRIDE / sınır | Koşul ve etki | Kanıt | Önleme | Kurtarma | Test |
|---|---|---|---|---|---|
| T01 S/E B1 P0 | ortak kurulum sırrı -> sahiplik kaybı | D12 | benzersiz secret, fiziksel pencere | revoke/re-pair | G01 |
| T02 E B2 P0 | ortak auth state -> admin yetkisi taşar | S+A SEC01 | session isolation | revoke all | G01 iki client |
| T03 I B2 P0 | config GET açık -> ağ metadata | S+A SEC02 | read ACL, redacted DTO | token rotate, audit | G01/G16 |
| T04 T/E B2 P0 | foreign origin/CSRF/WS -> state değişimi | S SEC03–05 | origin/host+CSRF+auth | session revoke | G01 |
| T05 S/I B2 P1 | dinleme/MITM -> credential çalma | D12 | verified TLS/pairing | rotate credentials | G01 lab TLS |
| T06 D B2 P0 | flood/çok socket -> heap exhaustion | H | rate/budget/timeout | reject/degrade | G07/G08 |
| T07 T/E B3 P0 | malformed payload -> parser crash/corruption | H | bounded validation | drop, safe restart | G09 |
| T08 T/D B3/B6 P0 | out-of-range config -> elektriksel/availability risk | H/S BUG03 | range/resource/power policy | safe output | G13 |
| T09 T/E B4/B5 P1 | unsigned/wrong image -> persistent takeover | D1/D6 | signed image/manifest + secure boot | verified rollback | G02/G03 |
| T10 T/E B4 P1 | old vulnerable firmware -> downgrade | D1–3 | epoch lifecycle | signed same/higher epoch recovery | G02 |
| T11 I B4 P1 | flash extraction -> credentials | S SEC06/D7 | flash/NVS encryption | revoke, re-provision | G16 + lab read |
| T12 T/E B5 P1 | compromised CI/dependency -> signed malicious release | D15 | isolated signing/review/provenance | halt, revoke/rotate | G14/G15 |
| T13 R B2/B5 P1 | admin/update action disputed -> diagnosis loss | H | bounded event/audit + build ID | export evidence | G16 |
| T14 I B2 P1 | support dump exposes secrets | H | ACL + consent/redaction | delete/rotate | G16 |
| T15 D B6 P0 | controller crashes, LEDs latch high -> unsafe output | H | independent electrical protection | power cut where required | G13 |
| T16 E B2 P0 | legacy realtime path reaches admin | H | scope separation | disable/revoke integration | G01 |
| T17 S/T B1/B2 P1 | fake recovery/update service -> takeover | H | physical presence + verified signing | signed recovery | G02 |
| T18 D B2 P0 | login lockout abuse -> owner inaccessible | H | bounded delay + local recovery | owner re-pair | G01/G12 |
| T19 T/R B3 P0 | retries/out-of-order commands -> stale config | H | revision/idempotence | resync snapshot | G04/G07 |
| T20 I/E B4 P1 | exposed debug/provisioning -> secret or code access | D6–9 | SKU-specific hardening | revoke/replace | provisioning HIL |

## 13. FMEA (Failure Modes and Effects Analysis)

Severity S: 1 negligible, 2 minor, 3 degraded, 4 unavailable/data loss, 5 safety/security critical. Occurrence O and Detection D: 1 low/easily detected, 5 high/hard to detect. Scores below are illustrative pre-test engineering estimates, not empirical probabilities. RPN=S×O×D prioritizes investigation; every S=5 is release-blocking until mitigated regardless of RPN. Re-score with measured test evidence and owner acceptance.

| ID / failure mode | Koşul / etki | Kanıt | S/O/D/RPN | Önleme | Kurtarma | Test |
|---|---|---|---|---|---|---|
| F01 allocation fail | fragmentation -> renderer unavailable | S BUG04/05 | 4/3/3/36 | bounded pools/invariants | lower profile | G08/G09 |
| F02 short write | FS full -> config loss | S BUG01/02 | 4/3/3/36 | check every return | old generation | G04 |
| F03 power cut save | half record -> invalid boot | D4/5 | 4/3/3/36 | A/B record | old valid | G04 |
| F04 flash wear | frequent saves -> bad sectors | D4/H | 4/3/4/48 | debounce/erase budget | read-only recovery | G04 wear |
| F05 OTA interrupted | inactive slot partial -> update fail | D1 | 4/3/2/24 | A/B verify first | retry old | G03 |
| F06 new firmware crash | pending boot -> unavailable | D1 | 4/3/2/24 | explicit health gate | rollback | G03/G05 |
| F07 migration mismatch | old app cannot read data -> loss | H | 4/3/4/48 | compatible generations | restore old | G04 |
| F08 antirollback misstep | epoch invalidates fallback -> brick | D1 | 5/2/4/40 | test both recovery paths | eligible signed image/service | G02/G03 |
| F09 brownout | rail collapse -> reset/data loss | H | 5/3/3/45 | detector + power margin | safe boot | G04/G13 |
| F10 task deadlock | mutex starvation -> no frames | H | 4/3/3/36 | ownership/deadlines | watchdog | G05 |
| F11 network outage | control loss | H | 3/4/1/12 | local autonomy | reconnect backoff | G12 |
| F12 stream overload | queue growth -> latency/OOM | H | 4/3/2/24 | bounded queue/drop | local state | G07/G08 |
| F13 bad segment map | invalid index -> wrong effect/crash | S BUG03/H | 3/3/2/18 | checked geometry | static scene | G09 |
| F14 LED latch | MCU reset with LEDs high -> thermal risk | H | 5/3/4/60 | zero frame/power interlock as required | hardware safe state | G13 |
| F15 log saturation | flash/heap wear -> lost diagnosis | H | 3/3/2/18 | RAM ring/rate limit | rotate/export | G06/G16 |
| F16 lost signing key | updates impossible | H | 5/2/4/40 | escrow/rotation drill | recovery trust path | G14 |
| F17 config both copies bad | cannot load -> unavailable | H | 4/2/3/24 | validation and backup | read-only setup | G04/G05 |
| F18 timing overflow | long uptime wrap -> freeze | H | 4/2/3/24 | modular arithmetic/fake clock | restart subsystem | G06 + wrap test |
| F19 bad peripheral init | wrong pin/driver -> unsafe output | H | 5/2/3/30 | GPIO capability/board profile | disable output | G13 |
| F20 compromised release | trusted bad code -> takeover | H/D15 | 5/2/5/50 | review, isolated signing | halt/revoke | G14 |
| F21 failed eFuse provisioning | irrevocable lock -> brick | D6–9 | 5/2/4/40 | sacrificial board + preflight | verified service/RMA | provisioning HIL |
| F22 watchdog false positive | OTA/flash stall -> reboot | H | 4/3/3/36 | measured deadline/worker | rollback/backoff | G03/G05 |

## 14. Uygulama sırası ve release kararları

1. Mimari sözleşmeler: state ownership, authorization matrix, validation/resource limits, physical safe-output contract. G01/G08/G13 test skeleton.
2. Persistence + reset/safe mode + diagnostics. G04/G05/G16.
3. Signed A/B OTA + config migration, offline pairing/TLS. G02/G03.
4. Host fuzz/static/CI and target HIL, profiles/budget measurement. G06–G12.
5. Production signing/provisioning, Secure Boot + flash/NVS encryption, supply chain lifecycle. G14/G15 + irreversible provisioning drill.

Release blocker: herhangi S5 kontrolü kanıtsız, herhangi P0/P1 test gate fail, imza/rollback/credential isolation yok, reachable high/critical risk unresolved, açıklanmamış build farkı, elektriksel sınır doğrulanmamış. Ürün profili/board revision/SDK pin ve test fixtures onaylandıktan sonra acceptance sayıları yeniden kalibre edilir; hiçbir hedef sessizce gevşetilmez. Gerçek HIL ve production qualification daha sonra geliştirme aşamasında yürütülecek işlerdir; araştırma tamamlandı demek bu testlerin geçtiği anlamına gelmez.

## 15. Kaynaklar ve açık doğrulamalar

Erişim/araştırma tarihi 2026-12-12. Sabit WLED kaynakları bölüm 1'de. Aşağıdaki Espressif stable/latest linkleri değişkendir; üretim seçimi yapıldığında aynı SDK release sürümüne sabitlenmelidir. Resmi kaynaklar öncelikli; üçüncü taraf blogları normatif kanıt sayılmaz.

- D1 [ESP-IDF ESP32 OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html); D2 [S3 OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html); D3 [C3 OTA](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/ota.html).
- D4 [ESP-IDF NVS](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/storage/nvs_flash.html); D5 [littlefs upstream](https://github.com/littlefs-project/littlefs).
- D6 [ESP32 Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/v4.4/esp32/security/secure-boot-v2.html); D7 [ESP32 flash encryption](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/flash-encryption.html); D8 [S3 Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/security/secure-boot-v2.html); D9 [C3 Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/security/secure-boot-v2.html).
- D10 [ESP-IDF mbedTLS memory example](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/protocols/mbedtls.html).
- D11 [OWASP IoT Security Testing Guide](https://owasp.org/projects/iot-security-testing-guide/); D12 [OWASP IoT Security Verification Standard](https://owasp.org/www-project-iot-security-verification-standard/); D13 [NISTIR 8259 series](https://www.nist.gov/itl/applied-cybersecurity/nist-cybersecurity-iot-program/nistir-8259-series).
- D14 [NVD CVE-2026-71264](https://nvd.nist.gov/vuln/detail/CVE-2026-71264); D15 [NIST SSDF SP 800-218](https://csrc.nist.gov/pubs/sp/800/218/final); D16 [Espressif security advisories](https://github.com/espressif/esp-idf/security/advisories).
- Ek uygulama referansları (bu turda tüm sayfalar ayrı ayrı denetlenmedi): [ESP-IDF watchdog](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/wdts.html), [core dump](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-guides/core_dump.html), [heap debug](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/heap_debug.html), [CWE](https://cwe.mitre.org/), [CycloneDX](https://cyclonedx.org/), [SPDX](https://spdx.dev/), [OSV](https://osv.dev/), [libFuzzer](https://llvm.org/docs/LibFuzzer.html), [reproducible builds](https://reproducible-builds.org/).

**Açık sınırlar:** WLED'in bütün build flags ve dependency CVE matrisi, SEC-07'nin tüm build'lerdeki imza davranışı, BUG04/05 runtime erişilebilirliği, kısmi GHSA kimliği ve AR2024-008 etkisi bu çalışmada kesinleştirilmedi; adaylar doğrulanmış yeni açık olarak sunulmadı. Luma donanım SKU, gerçek flash dayanımı, bellek/latency/power ölçümleri, sertifika bootstrap UX'i ve release destek bütçesi henüz belirlenmiş değil. Bu araştırma tasarım kararları ve doğrulama planı sağlar, sertifikasyon veya test sonucu değildir.

---

# İkinci doğrulama turu — 2026-12-12

Bu ek, bölüm 15'te açık bırakılan araştırma maddelerini yeniden ele alır. Çelişki halinde bu ekin daha yeni kanıtı ve açık düzeltmesi geçerlidir. Kaynak tabanı yine WLED v16.0.1 commit 29b389df1c1aaec6ff53aea742d17063b985906c. Yalnız bu araştırma dosyası güncellenir.

## 16. Önceki açık referansların ve sürüm risklerinin çözümü

**AR2024-008 — doğrulandı, sınıflandırma düzeltildi.** [Espressif resmi duyurusu, 02.07.2024](https://documentation.espressif.com/AR2024-008%20End-of-Life%20Advisory%20for%20ESP-IDF%20v4.4%20Release%20Branch%20EN.html) ve [advisory listesi](https://www.espressif.com/en/support/documents/advisories): ESP-IDF 4.4 dalı Temmuz 2024'te EOL oldu. Bu bir CVE veya tekil açığın kanıtı değildir; upstream destek ve düzeltme riski. Sabit [WLED platformio.ini 291–319](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/platformio.ini#L291-L319), Tasmota platform-espressif32 2024.06.00 ve Arduino 2.0.18/IDF 4.4.8 tabanı beyan ediyor. Bu statik yapılandırma kanıtı; dağıtılan her binary'nin gerçek SDK versiyonu veya downstream backport içeriği değildir. 16.0 release metnindeki büyük platform değişimi ile bu manifest arasındaki fark artifact seviyesinde çözülmeden SDK eşitliği iddia edilmez. Luma için EOL SDK seçimi release blocker; destek süresine göre güncel, sabit sürüm seçilmeli, sadece “5.x” demek yeterli değil (5.2 dalının EOL duyurusu da 15.09.2026). Build ID ve paket listesi artifact ile saklanmalı.

**GHSA-rrjq-j36x-xrpq — kimlik ve kaynak düzeltmesi bulundu.** [WLED PR #5909](https://github.com/wled/WLED/pull/5909), 15.10.2026 merge, commit e22d1ffcd6c92d7317f8c5b2ec3361ba688264f2. PR diff, playlist transition dizisinin boş olduğunda son elemandan doldurma döngüsüne it>0 koruması ekliyor. Sabit [playlist.cpp 65–114](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/playlist.cpp#L65-L114), blob c5acecdaf183d6ef754c59a436466598f603aae3: preset listesi boş değilse allocation; transition listesi boş ve null değilse it sıfır kalır, it-1 indeksine erişim statik olarak geçersizdir. GHSA tam kimliği [ekosistem digest'inde](https://moonmodules.org/MoonLight/friend-repos/wled-WLED.html) bu PR ile ilişkilendirilmiş; [advisory sayfası](https://github.com/wled/WLED/security/advisories/GHSA-rrjq-j36x-xrpq) doğrudan okunamadı ve connector API bu endpoint'e izin vermedi. Dolayısıyla kimlik/ilişki ikincil kanıt, PR ve kaynak hatası birincil S kanıtıdır; advisory severity ve affected range bağımsız doğrulanmadı. Buna ayrıca CVE numarası atfedilmez. Merge tarihi stable tag'den sonra; tüm daha yeni release'lere fix girdiği varsayılmaz.

**BUG-06 (S):** boş transition dizisi için geçersiz heap okuması; yerel parser'a ulaşabilen girdi ve uygun preset listesi önkoşuludur. Çıktı/etki, bellek yerleşimine göre değişebilir. Luma politika: boş, eksik ve yanlış tipte dizileri ayrı ayrı tanımla; default değerleri allocation anında initialize et; parse staging, tüm doğrulama sonrası publish. Düzeltme diff'i yalnız indeks hatasına guard ekler, bütün playlist alanlarının initialized olduğunu kanıtlamaz. Aynı dosyadaki boş durations dizisinin initialize edilmeyen dur alanına etkisi de ayrı inceleme adayıdır (struct 7–11, allocation 72, dur 82–98); çalışma zamanında doğrulanmadı. Test: host parser için missing/null/empty/short/long/wrong-type ve allocation failure matrisi, ASan/UBSan, live state değiştirilmeden hata döndürme.

CVE-2026-71264: önceki turda NVD kaydı okunmuştu; bu turda [NVD](https://nvd.nist.gov/vuln/detail/CVE-2026-71264) metni yeniden alınamadı. [CIRCL vulnerability lookup](https://cvepremium.circl.lu/search?product=WLED&vendor=Aircoookie) aynı CVE ve global PIN/config disclosure kaydını gösterdi. Asıl kaynak kodu S kanıtı bölüm 1'de kalır; yeni NVD doğrulaması yapılmış gibi sunulmaz.

## 17. WLED release profili, OTA güven zinciri ve bağımlılık denetimi

Sabit [release template](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/.github/platformio_release.ini.template#L16-L47) 29 release environment tanımlar. [build.yml 21–34, 48–96](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/.github/workflows/build.yml#L21-L96) template'i kopyalar, PlatformIO matrix'i hesaplar ve pio run ile artifact üretir. [release.yml](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/.github/workflows/release.yml) bin/bin.gz upload eder. Bu incelenen workflow'larda açık bir üretici imza adımı görülmedi; dış script, SDK config, özel build veya binary imzası olmadığı sonucu çıkarılamaz.

| Profil | Template environment | OTA kaynak davranışı / risk |
|---|---|---|
| ESP8266 | nodemcuv2, esp8266_2m, esp8266_2m_min, esp01_1m_full, nodemcuv2_160, esp8266_2m_160, esp01_1m_full_160, nodemcuv2_compat, esp8266_2m_compat, esp01_1m_full_compat | gzip OTA yolu; ESP32 mark-valid yok. Minimum/compat flags ayrı çözülmeli. Luma hedef dışı. |
| ESP32 classic | esp32dev, esp32dev_debug, esp32_eth, esp32_wrover | ESP32 app OTA; bootloader update kaynakta mevcut, silicon/build koşulları var. |
| ESP32-S2 | lolin_s2_mini | ESP32 app OTA; bootloader update kodu ayrı doğrulama ister. Luma ilk hedef değil. |
| ESP32-C3 | esp32c3dev, esp32c3dev_qio | ESP32 app OTA; bootloader OTA kaynakta unsupported. |
| ESP32-S3 | esp32S3_wroom2, esp32s3dev_16MB_opi, esp32s3dev_8MB_opi, esp32s3dev_8MB_qspi, esp32s3dev_8MB_none, esp32s3_4M_qspi | ESP32 app OTA; bootloader OTA unsupported; flash/PSRAM partition farkları. |
| HUB75 | esp32dev_hub75, esp32dev_hub75_forum_pinout, adafruit_matrixportal_esp32s3, esp32s3dev_16MB_opi_hub75, esp32s3dev_4MB_qspi_hub75, waveshare_esp32s3_32MB_hub75 | Classic/S3 ayrımı; ayrı output bağımlılığı ve flash/bellek yükü. Luma WS2812B referans profiline dahil değil. |

Kaynak kararları: [wled_server.cpp 497–607](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled_server.cpp#L497-L607) WLED_DISABLE_OTA ise endpoint 501; açıkken subnet, global PIN ve otaLock koşulları. [ota_update.cpp 248–256](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/ota_update.cpp#L248-L256) uyumluluk doğrulamasını atlama seçeneği vardır; bu, donanım secure boot imza kontrolünü atladığına kanıt değildir. [wled.cpp 570–598](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/wled.cpp#L570-L598) başlatma sonunda markOTAvalid çağırır; [ota_update.cpp 421–429](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/ota_update.cpp#L421-L429) yalnız PENDING_VERIFY ise valid işaretler. SDK rollback flag'i ve health check kapsamı derleme/çalıştırma ile ayrıca doğrulanmalı. Luma OTA kabulü network reachability yerine gerçek local functional health'i doğrulamalı.

### Bağımlılık envanteri (doğrudan kaynak, resolved SBOM değil)

[platformio.ini 150–319](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/platformio.ini#L150-L319), blob d764bc286ebeea4e20fdccbe67419b66608bc7ac; [package.json](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/package.json), blob cee8c42c83c8d78b2e59fa5564c58341489c0ed9. Aşağıdaki "açık kayıt bulunmadı" temiz olduğunun kanıtı değildir.

| Bileşen / beyan | Risk, kanıt durumu ve Luma kararı |
|---|---|
| Vendored ArduinoJson-v6.h 6.18.1 | S: [231–234](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/src/dependencies/json/ArduinoJson-v6.h#L231-L234), blob 6b79d7a2aa6b6d72f9051fb060597b550c757b4a. [Upstream 02.03.2026 güvenlik duyurusu](https://arduinojson.org/news/2026/03/02/security-update/) string-to-float dönüşümü için düzeltme 6.21.6 ve 7.4.3 dahil sürümlerde. Vendored eski sürüm öncelikli aday; WLED yerel patch/çağrı yolunun tam eşlemesi yapılmadan kesin istismar edilebilirlik yok. Luma patched parser, bounded coercion, regression. Manifest'teki eski ArduinoJson 5.13.5 yorumu gerçek başlık sürümü değil. |
| Aircoookie/ESPAsyncWebServer v2.4.2; compat v2.4.0 | Fork sürümleri ESP32Async upstream ile birebir karşılaştırılamaz. [GHSA-4phx-fcj6-46r4](https://github.com/ESP32Async/ESPAsyncWebServer/security/advisories/GHSA-4phx-fcj6-46r4) upstream multipart parser DoS duyurusu; WLED fork etkisi belirsiz. Luma upload/parser fuzz ve upstream fix eşlemesi. |
| esp32async/AsyncTCP 3.4.7, ESPAsyncTCP 1.2.2 | Network queue/lifecycle, resolved commit ve advisory eşlemesi gerekli; belirli açık ileri sürülmez. |
| NeoPixelBus commit 1d7ff38f14d04a976f9c6e365c83a232bcba04fc; compat 2.7.9 | Buffer/DMA/driver güvenilirliği; exact ref iyi, donanım fault regression gerekli. |
| IRremoteESP8266 2.8.2; AsyncMqttClient 0.9.0 | Untrusted input/control, optional compile surface; pin ve test. |
| QuickESPNow branch optional-debug | Mutable ref; reproducibility ve ESP-NOW SDK riski. Exact SHA ve API feature reachability gerekir. |
| ArduinoUZlib commit 20aff95cd80c141f80bdbf66895409a0046d2c2f | ESP8266 compressed OTA; decompression bounds; Luma scope dışı. |
| AnimatedGIF ^1.4.7; GifDecoder bc3af189b6b1e06946569f6b4287f0b79a860f8e | GIF decode attack surface; ^ range immutable değil, P2/disabled default. |
| esp_dmx 47db25d8c515e76fabcf5fc5ab0b786f98eeade0; HUB75 f17fb7fe9d487e9643f919eb5aeedea8d9d1f8d7 | Scope-specific parsers/driver; Luma default dışı. |
| Node clean-css ^5.3.3, html-minifier-terser ^7.2.0, web-resource-inliner ^7.0.0, nodemon ^3.1.14 | package-lock mevcut; lock-resolved versiyonlar, npm audit/OSV ve build dev/runtime ayrımı gerekli. Bunlar cihazda JS runtime değildir; build supply-chain riski. |
| ESP-IDF/Arduino platform + transitive lwIP/mbedTLS/FreeRTOS/Wi-Fi blobs | AR2024-008 ve SDK advisories ile eşleştir; binary resolved manifest ve patch set olmadan kesin CVE hükmü verilmez. |
| Vendored Time/E1.31 ve usermod manifestleri | Transitive, optional bağımlılıklar; tree'de çok sayıda manifest var, hepsinin build-resolved sürümleri çıkarılmadı. |

### Espressif advisory triage

[Üretici vulnerability listesi](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/security/vulnerabilities.html) üzerinden şu riskler doğrulandı. Bunlar SDK veya feature riskleridir; WLED veya henüz yazılmamış Luma'nın doğrulanmış CVE'si olarak sunulmaz.

| Kayıt | Özellik/etki | Luma kararı |
|---|---|---|
| CVE-2024-28183 | anti-rollback bootloader TOCTOU | SDK fix version/revision ve bootloader binary doğrulanmadan security epoch release yok |
| CVE-2023-35818 | klasik ESP32 rev3.0/3.1 fiziksel EMFI güvenlik bypass | Fiziksel saldırı sınırı ve silikon mitigasyonu; secure boot mutlak fiziksel güvence değil |
| CVE-2026-25532 | WPS enrollee fragment underflow | WPS gerekmiyorsa compile-out; patched SDK |
| CVE-2026-25508 / 25507 | BLE provisioning UAF/OOB read | BLE provisioning optional; patched SDK ve negative test |
| CVE-2025-68474 / 68473 / 66409 | Bluetooth AVRCP/SDP bellek erişimi | Classic Bluetooth gerekmiyorsa compile-out; SDK triage |
| CVE-2025-64342 | ESP32 Bluetooth controller invalid access address | Hedef silicon/feature doğrula; kapalı BT |
| CVE-2025-55297 | BluFi örneğinde memory overflow | Örneği kör kopyalama yok |
| CVE-2025-52471 | ESP-NOW integer underflow | ESP-NOW optional, SDK patch ve frame validation |
| CVE-2024-53845 | ESPTouch v2 AES/CBC sabit IV | Provisioning tasarımı doğrulanmış alternatif |
| CVE-2023-52160 | PEAP phase 2 authentication | Enterprise Wi-Fi gerekirse sertifika ve SDK kontrolü |
| CVE-2025-65092 | ESP32-P4 JPEG decoder | İlk üç Luma SoC kapsamı dışında |
| CVE-2024-30949, CVE-2021-32020, CVE-2021-43997 | Üretici ilgili Newlib syscall, FreeRTOS allocator veya ARM MPU portu açısından uygulanamaz belirtiyor | Genel CPE eşleşmesinden otomatik pozitif üretme; VEX ile gerekçe sakla |

Kapsamlı **artifact-level** tarama prosedürü: exact source SHA + release matrix + override snapshot; her env için pio project config ve pio pkg list çıktısı, .pio/libdeps manifest/hash, framework/SDK/version + binary bootloader config, package-lock resolved npm graph, vendored source fingerprints, transitive graph; CycloneDX/SPDX SBOM, OSV/GHSA/NVD + vendor advisory version/range ve fork patch diff; feature/link-map reachability, VEX status (affected/not affected/fixed/under investigation), owner, due date ve remediation; tekrar scan. Luma CI'da production artifact build edilmeden release claim yapılmaz. Bu oturumda pio ve idf.py mevcut değil; gerçek dependency install, npm audit ve release binary karşılaştırması çalıştırılmadı. Bu yüzden envanter genişletildi ancak tam resolved SBOM/CVE taraması olarak işaretlenemez.

## 18. Runtime adayı incelemesi ve çalıştırılmış host model testi

**BUG04:** Kaynak [FX_fcn.cpp 149–202](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L149-L202) failed allocation sonrası eski _dataLen bırakabilir; subsequent budget hesabı used+len-_dataLen; [FX.h 534,672](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX.h#L534-L672) muhasebe ve dataSize. Bu turda yerel g++ C++17, -Wall -Wextra -Werror -fsanitize=undefined ile izole minimal model derlenip çalıştırıldı, exit 0. Model başlangıcı diğer buffer 64 B + hedef 64 B = used 128; yeniden tahsis başarısızlığında used 64, data=false, length 64; tekrar tahsis 128 için projected 128, gerçek used 192. Düzeltilmiş model len=0 yapınca projected ve actual 192. Çıktı: "BUG04 model: stale length and underestimated projection reproduced"; "Fixed model: accounting invariant holds". Bu sonuç kaynakla uyumlu **T-model**, gerçek WLED sınıfı/ESP32 testi değildir. Modelde allocator bool ile temsil edildi, PSRAM/ownership/concurrency ve gerçek MAX sınırı test edilmedi. Luma invariant: (ptr==null) implies len==0; sum(live lengths)==used; allocation failure either retains old valid object or fully clears metadata. Integer overflow-safe checked budget.

**BUG05:** [FX_fcn.cpp 1677–1683](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L1677-L1683) show() null guard içerir. Bu pozitif karşıt kanıttır; normal show yolunda null dereference iddiası geri çekilir. [2055–2085](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L2055-L2085) ve [2149–2152](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/wled00/FX_fcn.cpp#L2149-L2152) map değişiminde reallocation yolları; inline accessor'lar null check içermiyor. Null halinde başka call graph erişimi, gerçek firmware runtime/test olmadan doğrulanmadı. Luma fault injection: init/resize/map değiştirme sırasında her allocation noktasını sırasıyla fail et; renderer, realtime writer, preview ve driver buffer invariants; hiçbir invalid pointer access, safe output ve açık hata. Full WLED regression için host stubs veya gerçek fixture ve source build gerekir. Canlı cihaz test edilmedi.

## 19. Gerçek olaylar ve güvenlik kontrol haritası

| Olay / kaynak | Kanıtlanmış durum | Luma dersi ve test |
|---|---|---|
| [Bosch resmi açıklaması, Haziran 2025](https://community.bosch-smarthome.com/t5/smart-home-news/unser-statement-zum-system-update-vom-23-06-2025/ba-p/91353) | 24 Haziran'da restart eden bazı controller'lar erişilemez oldu; üretici cloud dağıtılan sertifikaların boot'a engel olduğunu açıkladı, düzeltilmiş sertifika ve restart kurtardı. Firmware hatası olduğu varsayılmaz. | Expired/invalid/missing certificate boot'u engellemesin; cloud yokken local output ve local recovery; güvenlik kontrolünü bypass etmeden bağımsız recovery. G03/G12. |
| [Ortak devlet kurumları botnet advisory, 2024](https://www.cyber.gov.au/advisory/peoples-republic-of-china-linked-actors-compromise-routers-and-iot-devices-for-botnet-operations) | Router/IoT cihazları botnet operasyonlarında kullanıldı; default credential değiştirme ve gereksiz remote access kapatma önerildi. | Unique provisioning secret, minimal service, revoke, no UPnP; G01/G14. |
| [ArduinoJson güvenlik duyurusu, 02.03.2026](https://arduinojson.org/news/2026/03/02/security-update/) | Uzun sayısal string dönüşümündeki buffer overrun, remote crash ve potansiyel memory disclosure riski. | Parser KDF/TLS kadar kritik; bounded input, explicit type checking, patched dependencies, regression. G09/G14. |
| [ESP-IDF issue #19214](https://github.com/espressif/esp-idf/issues/19214) | Kullanıcı raporu: power cut sonrası NVS sonraki write kaybı; bağımsız reproduksiyon ve fix doğrulanmadı. | NVS transaction varsayma, power cuts sonrası tekrar write/read doğrulaması; G04. |
| [WLED PR #5909](https://github.com/wled/WLED/pull/5909) | Ekim 2026 boş transition dizisi OOB read guard değişikliği. | Empty array testleri ve default initialization. G09. |
| [WLED v16.0.1 release](https://github.com/wled/WLED/releases/tag/v16.0.1) | Ledmap parser bounds, segment destructor, C3 long strip glitches ve brownout iyileştirmeleri release notes'ta raporlanıyor. | Mapping geometry, destructor RAII, DMA/fault regression ve güç ölçümü. Release note her root cause'u kanıtlamaz. |

[OWASP IoT Security Testing Guide](https://owasp.org/projects/iot-security-testing-guide) ve [ISVS](https://owasp.org/projects/iot-security-verification-standard) doğrudan okundu; test ve requirement çerçevesi sağlar, Luma sertifikasyonu değildir. [NIST SSDF 1.1](https://csrc.nist.gov/pubs/sp/800/218/final) (Şubat 2022) eşlemesi: PO prepare organization = ownership, gates, PSIRT; PS protect software = signing, repository/build isolation; PW produce well-secured software = threat model, tests, code review, reproducibility; RV respond to vulnerabilities = SBOM, triage, incident/patch/rotation. G01/G02/G04/G09/G14/G15/G16 bu kontrollerin teknik kanıt başlangıcıdır, tam normatif compliance audit değil. CWE eşlemesi: access control 862/863, out-of-bounds read 125, improper input validation 20, uncontrolled resource consumption 400, unchecked return 252, cleartext storage 312, code signing verification 347, TOCTOU 367. Birden çok CWE olasıdır; CNA sınıflandırmasıyla karıştırılmaz.

## 20. Luma araştırmaları çapraz tutarlılık denetimi

Güncel docs/research dizini tarandı; 08–17, 18–27, 28–37, 38–47, 05 ve 06 dosyaları GitHub'dan okundu. Aşağıdaki blob kimlikleri bu turdaki snapshot'tır. 48–57 donanım araştırması bu okuma anında dizinde yoktu; önceki 05 dosyası mevcut. 01–04 ve 07 önceki turda referans alındı, bu turda tam yeniden okuma yok. Aşağıdaki kararlar tek dosyada öneri olarak kaydedilir, başka yazarların raporları değiştirilmez.

| Kaynak / blob | Tutarlılık / fark | Ortak sözleşme önerisi |
|---|---|---|
| 08–17 f9ebbe41ea578f4ebb858146cf77865a7722a91e | Tek writer, snapshot, finite HAL timeout, physical FPS; native IDF tercihi uyumlu. | Network/flash task render lock tutmaz; G07/G08'de gerçek LED sayısı/port/fps açık. SDK exact version EOL/support ile seçilir. |
| 18–27 9bd391d88127a02758ba30e863bcdf2cdf454826 | Bounded DAG, linear framebuffer ve transition snapshot; bu rapor RGB8 iki buffer 6 KB örneği yalnız output katmanı. | 1000 px RGB16 linear 6 KB tek snapshot, 2×12 KB; output 6 KB ayrı, toplam RAM hesabına bütün staging/driver/DSP dahil. User code yok. Power clamp en son fiziksel output sınırı; flash/dither safety. |
| 28–37 06e3b54ee43d7d465f7640c198ef17bc8a1731c2 | UI min internal heap 32 KiB ile burada 40 KiB farklı; asset firmware içinde sürümle bağlı. | 40 KiB hedefi worst-case güvenli referans profil için daha sıkı varsayım; UI 32 KiB tek başına release geçirmez. DMA largest block ayrıca driver ihtiyacına göre. UI asset ve API version aynı OTA slot'ta; offline cache secret/no-store. |
| 38–47 2d1e818f8c44500ad5d5ecf017d476613d958282 | Native patch 4096 B, depth 8, 32 ops; burada 16 KiB/depth16 üst transport cap. | Native command 4 KiB/depth8/32 ops daha sıkı endpoint limiti; 16 KiB genel tavan, import/OTA ayrı stream cap. WSS/TLS, deny-by-default, DDP opt-in, integration scopes ve revision uyumlu. |
| 05 996ef391c918f036d14e843a1102c87354fd17d0 | GPIO/flash/PSRAM ve N16R8 önerisi; 8 MiB örneğimiz minimum planlama varsayımı. | İlk ileri geliştirme N16R8 aday, SKU kullanıcı seçimi değil; hardware current/power/reset tests G13. |
| 06 384ba3f106c6f570335534ad778e8a4b4ac767a7 | Daha önce signed OTA P1 değerlendirme idi. | Bu araştırma signed OTA'yı dış dağıtım öncesi zorunlu öneriyor; dev key ayrı, secure boot üretim profili. |

Çapraz bağımlılıklar: boot health = driver init + config validation + local management worker, network/internet başarısı değil; config schema + asset/API epoch + firmware slot birbirine bağlı; render driver DMA memory ve security TLS aynı internal heap havuzunu paylaşır, bütçeler toplanmalı; raw realtime protokol güvenli admin API'den ayrılmalı. ADR onayı alınmadan bu sayılar kesin ürün kararı değildir.

## 21. Kapanış doğrulama matrisi ve sonraki iş

| Önceki açık madde | Bu tur sonucu | Kalan koşul |
|---|---|---|
| AR2024-008 | Kapandı: EOL duyurusu, CVE değil, manifest bağlantısı kuruldu | Artifact patch set doğrulama |
| GHSA-rrjq | Tam kimlik ve merged PR, kaynak diff doğrulandı | Advisory metnine erişim yok, affected range ve severity açık |
| BUG04 | Statik kanıt + gerçek çalıştırılmış minimal model | Tam WLED sınıfı ve ESP32 allocator HIL |
| BUG05 | show null guard karşıt kanıtı; iddia daraltıldı | Diğer call graph ve fault injection |
| Derleme profilleri | 29 release env gruplandı; flags/OTA kodu ve workflow incelendi | Her env resolved flags, sdkconfig, partition, binary signature ve exact SDK |
| Bağımlılık CVE | Direct inventory, vendor CVE triage ve ArduinoJson/AsyncWebServer adayları | Transitive SBOM, exact artifact scan, fork patch matching; pio/idf araçları yok |
| Gerçek vakalar | 6 kaynaklı olay ve kontrol/test eşlemesi | Issue iddiaları bağımsız test gerektirir |
| Çapraz tutarlılık | 6 mevcut dosya, 4 ana araştırma grubu; sayısal farklar için sözleşme | 48–57 henüz yok; ADR/ürün profili onayı |
| Kaynak denetimi | OTA 3 SoC, Secure Boot V2, Flash Encryption, NVS/NVS encryption, OWASP iki proje, NIST SSDF ve vendor advisories yeniden kontrol | Önceki tüm yardımcı referanslar ve her usermod için satır düzeyi audit yapılmadı |
| Üretim kabulü | G01–G16 ve test planı mevcut | Luma production firmware/board/test fixture olmadan gerçek gate sonuçları yok |

Ek release testleri: G17 invalid/expired/untrusted certificate ve DNS/NTP/broker yokluğu boot'u engellemez, offline control ve verified recovery çalışır; G18 empty/short/wrong-type arrays ve parser numeric conversion sınırları, host sanitizer hata 0; G19 her resolved dependency için purl/version/commit/hash/license/advisory/VEX ve build profile listesi, bilinmeyen kritik runtime bileşen 0; G20 her üretim profilinde explicit secure boot/rollback/encryption state ve signed binary doğrulaması, yanlış imza kabulü 0. G17–20 hedeflerdir, test geçişi değil.

Son durum: araştırma kapsamı 58–67 tamamı ele alınmış ve ikinci turla kaynak doğrulaması genişletilmiştir. Kapsamın %100 deneysel veya artifact-level doğrulandığı iddia edilmez. Şu anda kullanıcıdan yeni bilgi istemeden statik tasarım çalışması yapılabilir; nihai donanım profilini ve irreversible eFuse işlemini seçmek için ileride açık ürün kararı ve gerçek test kartı gerekir. Doğrulanamayan bulgular silinmedi veya kesin açık gibi sunulmadı.

---

# Üçüncü doğrulama turu — 2026-12-12

Bu bölüm önceki turlardaki açık noktaları daha yeni kanıtla günceller. Güvenlik araştırması üretim güvenlik garantisi değildir. Tamamlanmış belgesel kapsam, tekrarlanmış izole model, kaynak düzeyi bulgu ve gerçek binary/HIL testi farklı kanıt sınıflarıdır.

## 22. Kararlı sürüm ve güncel upstream karşılaştırması

GitHub latest-release API gözlemi: v16.0.1, 2026-07-07 18:19:48 UTC. Kararlı kaynak SHA 29b389df1c1aaec6ff53aea742d17063b985906c. Main snapshot bd325a45846fd5be1c95b877b299377d6a08be0e, commit tarihi 2026-12-11 01:05:51 UTC. Bunlar 12 Aralık erişimindeki sabit referanslardır; nightly, main ve stable aynı artifact değildir.

| Konu | Main snapshot kanıtı | Sonuç |
|---|---|---|
| Playlist OOB | [playlist.cpp 101–113](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/playlist.cpp#L101-L113), blob d8dde0c744e8c86ad41b868f6a71c28fccaee0ba, it>0 guard mevcut | PR #5909 düzeltmesi main'de gerçekten var; stable'da yok. Boş dizi sonrası initialization konusu ayrı aday: allocation 72, durations 82–98, kullanımlar 178–180. |
| Global PIN | [wled_server.cpp 423–458](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/wled_server.cpp#L423-L458), blob c139945537d845659ad8d5bd7a546fd458fcea57, global correctPIN ile config write kontrolü | Main'de bu handler'da session-bound kontrol görünmüyor; bütün yeni auth yolları bağımsız denetlenmedi. |
| CORS/reset | [server 354–356, 414](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/wled_server.cpp#L354-L414) | Wildcard ve GET reset kodu sürüyor. |
| Dosya yazma | [server 209–224](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/wled_server.cpp#L209-L224) | write dönüş değeri kullanılmıyor. |
| Config persistence | [cfg.cpp 877–894](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/cfg.cpp#L877-L894), blob 483dd489ff0a5bba8a1c1b7fa07eac4cd8f7f906 | dirty flag temizleme davranışı var; tüm hata yolları dinamik test edilmedi. |
| Allocation | [FX_fcn.cpp 147–198](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/FX_fcn.cpp#L147-L198), blob 41d61058d2bfba34bb641827385d2b1b84d90c37 | Budget hesabı hâlâ _dataLen çıkarıyor; show() null guard 1910 mevcut. |
| ArduinoJson | [header 231](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/wled00/src/dependencies/json/ArduinoJson-v6.h#L231-L234), aynı blob 6b79d7a2aa6b6d72f9051fb060597b550c757b4a | Stable ile aynı vendored içerik. Upstream 2026 düzeltmesi açısından inceleme gerekli. |
| SDK ve WebServer | [main platformio.ini 274–329](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/platformio.ini#L274-L329), blob 27afe9386797f9acb5998d4e4f65ec92d9d1ee8f | Main'de ESP32 default V5, Tasmota platform 2026.05.50, manifest IDF 5.5.4.260407/Arduino 3.3.8.260506 beyan ediyor; V4 de mevcut. WebServer main ref ac44e32abf2a69ae650412fb6bc193c59ccac38a, compat 2d3af2c32b1dd1a8fd9fb01d7b51fa3653221a89 (149–153, 260). Stable IDF4 EOL tespiti main'in tüm profillerine genellenmez. |

NVD arama indeksinde [CVE-2026-71264](https://nvd.nist.gov/vuln/detail/cve-2026-71264) config disclosure kaydı yeniden bulundu; doğrudan açılan sayfa okunabilir satır vermedi. [CIRCL kaydı](https://cvepremium.circl.lu/vuln/cve-2026-71264) ve sabit stable koduyla çapraz destek; bu turda doğrudan NVD tam metin yeniden okunmadı. [GHSA-rrjq-j36x-xrpq](https://github.com/wled/WLED/security/advisories/GHSA-rrjq-j36x-xrpq) yine erişilemedi; [PR #5909](https://github.com/wled/WLED/pull/5909) commit API'si advisory bildirimini ve e22d1ffcd6c92d7317f8c5b2ec3361ba688264f2 fix commit'ini doğruladı. Advisory affected ranges/severity için ikinci el referans kesin kanıt sayılmaz.

[ArduinoJson üretici açıklaması](https://arduinojson.org/news/2026/03/02/security-update/) tam metin yeniden okundu: numeric string conversion bug ve güncellemeler 7.4.3, 7.3.2, 7.2.2, 6.21.6, 5.13.6. Bunlar o duyurudaki düzeltmeler, her dalın bugün tamamen güvenli veya güncel olduğunun garantisi değil. Vendored WLED header için exact patch/çağrı zinciri denetimi hâlâ gerekir. [ESP32-C3 Secure Boot V2](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/security/secure-boot-v2.html) ECO3/v0.3 minimumu ve [4.4.5 belgesi](https://docs.espressif.com/projects/esp-idf/en/v4.4.5/esp32c3/security/secure-boot-v2.html) SoC ayrımını teyit ediyor.

## 23. Resolved web-build lock envanteri ve advisory eşlemesi

Sabit [package-lock.json](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/package-lock.json), blob 9181e1f5c6b57714281b64c8712c0069b5df3ec2, lockfileVersion 3; root hariç 67 package path, 67 integrity alanı. Integrity hash içeriğin beklenen bytes ile eşleşmesine yardım eder; güvenli yazılım veya imzalı artifact garantisi değildir. Aynı isim farklı nested path altında ayrı versiyonda bulunabilir. Bu, lock-resolved web-build envanteridir; npm install/audit veya çalıştırılan build sonucu değildir.

```text
@jridgewell/gen-mapping@0.3.8, @jridgewell/resolve-uri@3.1.2,
@jridgewell/set-array@1.2.1, @jridgewell/source-map@0.3.6,
@jridgewell/sourcemap-codec@1.5.0, @jridgewell/trace-mapping@0.3.25,
acorn@8.14.0, ansi-colors@4.1.3, anymatch@3.1.3,
balanced-match@4.0.4, binary-extensions@2.3.0, brace-expansion@5.0.5,
braces@3.0.3, buffer-from@1.1.2, camel-case@4.1.2, chokidar@3.6.0,
clean-css@5.3.3, commander@10.0.1, debug@4.4.0,
dom-serializer@1.4.1, dom-serializer/node_modules/domhandler@4.3.1,
dom-serializer/node_modules/entities@2.2.0, domelementtype@2.3.0,
domhandler@3.3.0, domutils@2.8.0,
domutils/node_modules/domhandler@4.3.1, dot-case@3.0.4, entities@4.5.0,
escape-goat@3.0.0, fill-range@7.1.1, fsevents@2.3.3,
glob-parent@5.1.2, has-flag@3.0.0, html-minifier-terser@7.2.0,
htmlparser2@5.0.1, htmlparser2/node_modules/entities@2.2.0,
ignore-by-default@1.0.1, is-binary-path@2.1.0, is-extglob@2.1.1,
is-glob@4.0.3, is-number@7.0.0, lower-case@2.0.2, mime@2.6.0,
minimatch@10.2.4, ms@2.1.3, no-case@3.0.4, nodemon@3.1.14,
normalize-path@3.0.0, param-case@3.0.4, pascal-case@3.1.2,
picomatch@2.3.2, pstree.remy@1.1.8, readdirp@3.6.0, relateurl@0.2.7,
semver@7.7.0, simple-update-notifier@2.0.0, source-map@0.6.1,
source-map-support@0.5.21, supports-color@5.5.0, terser@5.37.0,
terser/node_modules/commander@2.20.3, to-regex-range@5.0.1,
touch@3.1.1, tslib@2.8.1, undefsafe@2.0.5, valid-data-url@3.0.1,
web-resource-inliner@7.0.0
```

| Advisory (12 Aralık 2026 itibarıyla okunan kayıt) | Sürüm eşlemesi | Uygulanabilirlik |
|---|---|---|
| [CVE-2026-102276 / GHSA-6j4f-fj2g-mc7p](https://github.com/advisories/GHSA-6j4f-fj2g-mc7p), 14 Eylül, update 29 Eylül | brace-expansion 5.0.5, affected >=4.0.0 ve <5.0.10 | Paket sürümü eşleşir. Untrusted glob gerekli; WLED firmware runtime exposure veya CI saldırı yolu kanıtlanmadı. |
| [CVE-2026-118764 / GHSA-g3hv-75wg-m249](https://github.com/advisories/GHSA-g3hv-75wg-m249), 27 Ekim | minimatch 10.2.4, affected >=7.0.0 ve <11.0.1 | Paket sürümü eşleşir. Belirli preprocessing koşulu ve untrusted pattern gerekir. |
| [CVE-2026-140006 / GHSA-c859-jr93-m5j4](https://github.com/advisories/GHSA-c859-jr93-m5j4) | minimatch 10.2.4 ve brace-expansion 5.0.5, advisory davranış aralığına dahil | Glob literal escaping/selection logic riski; kullanıcı kontrollü pattern ve güvenlik açısından anlamlı match kullanımının ispatı gerekli. |

Bu 3 sonuç **dependency-version matches**, WLED cihazında doğrulanmış üç uzaktan açık değildir. Güncel advisory revizyonu, transitive path, build-only exposure ve fix compatibility ile VEX kaydı üretilir. Luma kendi web toolchain'inde bunları taşımak zorunda değildir; sabitlenmiş ve güvenlik taramasından geçen araçlar, untrusted PR'a imza/yayımlama secret'ı vermeme, build network isolation ve sandbox gerekir. Tam 67 paket için API tabanlı toplu advisory taraması tamamlanmadı; paketler clean sayılmaz.

## 24. Usermod tedarik zinciri ve izolasyon

Stable Git tree recursive sorgusu truncated=false ve 60 aktif usermod library.json yolu döndürdü (disabled uzantılar dahil değil). 60 manifesti tek oturumda toplu okumak connector çağrı sınırına takıldı. Yüksek riskli yüzeylerden 8 manifest tek tek okundu:
- wireguard: WireGuard-ESP32-Arduino, kienvu58 Git URL, immutable ref yok.
- audioreactive: kosme/arduinoFFT 2.0.1, espressif32.
- usermod_v2_RF433: sui77/rc-switch 2.6.4.
- sd_card, smartnest, usermod_v2_HttpPullLightControl, usermod_v2_klipper_percentage, boblight: bu manifestlerde dependencies alanı yok. Bu, kaynak include'ları veya platformio overrides ile ek bağımlılık bulunmadığı anlamına gelmez.

Kaynak: [stable usermods tree](https://github.com/wled/WLED/tree/29b389df1c1aaec6ff53aea742d17063b985906c/usermods) ve ilgili alt klasörlerin library.json dosyaları. Kalan 52 manifestin ayrıntılı okunması ve tüm opsiyonel profillerin resolved paket çözümü yapılmadı. Bunlar Luma P0 kapsamı için otomatik dahil edilmemelidir. Luma extension capability'leri: flash yazma, net socket, GPIO, stream ve DMA ayrı izin; modül init başarısızsa disable ve açık health status, ana controller boot'a devam; bounded resource/time budgets. ESP32 aynı privilege/address space içindeki native modül gerçek sandbox değildir; kötü amaçlı native kodu yalnız interface ile güvenli yapamazsın. Güvenilmeyen third-party executable modüller default dışı, curated build ve review zorunlu. User-defined effects bounded declarative DSL tercih etmeli.

## 25. Gerçekten yeniden çalıştırılmış C++ model ve düzeltme

Bu turda g++ Debian 14.2.0-19, C++17, -Wall -Wextra -Werror -fsanitize=undefined ile aşağıdaki izole model çalıştırıldı (exit 0). Bu, önceki modelin bağımsız tekrarıdır; gerçek WLED class veya firmware test sonucu değildir. Test edilen mantık kaynak bütçe invariant'ının basit sayısal temsili.

```cpp
#include <cassert>
#include <cstddef>
#include <iostream>
struct Buffer { size_t len=64; bool live=true; };
void model(bool clear_on_failure) {
    size_t used=128; Buffer b;
    used -= b.len; b.live=false;
    if(clear_on_failure) b.len=0;
    const size_t request=128, budget=160;
    size_t projected=used+request-b.len;
    const size_t actual=used+request;
    if(clear_on_failure) {
        assert(!b.live && b.len==0);
        assert(projected==actual && projected>budget);
    } else {
        assert(!b.live && b.len!=0);
        assert(projected<=budget && actual>budget);
    }
    std::cout << (clear_on_failure?"corrected":"original")
              << " projected=" << projected << " actual=" << actual << '\n';
}
int main(){ model(false); model(true); std::cout << "2 model cases passed\n"; }
```

Komut: g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined invariants.cpp -o invariants && ./invariants

```text
original projected=128 actual=192
corrected projected=192 actual=192
2 model cases passed
```

İlk case orijinal invarianta aykırılığı beklenen sonuç olarak assert eder; “pass” orijinal kod doğru demek değildir. Model allocator, PSRAM, concurrency ve WLED call graph'ını test etmez. G08/G09 release gate gerçek firmware üzerinde açık kalır.

## 26. Çapraz araştırma güncellemesi ve sayısal düzeltmeler

Son okunan bloblar:
- 08–17 f885fe6044473b5d916641fb1a00d7b700f7b690: IDF support policy ve 5.5.4/6.0.2 anchor, driver ownership/timeout, actual DMA buffer hesabı. SDK ADR'yi açık tut; güvenlik lifecycle ve driver benchmark birlikte seçilir.
- 18–27 9642c848bd8c866964032e5ec5c77e49392b5451: integer code budget, output completion ve dither state; yazılım akım limiti fiziksel güvenlik garantisi değil, optik geri bildirim yoksa tamamlanan TX fiziksel görüntünün ölçümü değil. G13 donanım koruması zorunlu inceleme.
- 28–37 32f4b5da593dc27f824674b76a69cf37290082d5: önceki dizin sorgusu sırasında daha eski blob görünüyordu, son fetch bu SHA'yı verdi; eşzamanlı yazar güncellemesi var. Trusted HTTPS production release veto, backup/restore ilk kalıcı kullanıcı verisiyle release gate, pairing per-device secret. Bu raporla uyumlu.
- 38–47 8b273792ce07091172e957fbc0c4a2ac31ba04bc: strict DDP, opt-in legacy compatibility, source verification, capture tests; source IP güvenli kimlik değildir, legacy stream fiziksel/VLAN policy ile sınırlandırılmalı, admin erişimi yok.
- 48–57 donanım raporu bu tur başlangıcı dizin sorgusunda yine yoktu; mevcut 05 hardware belgesi önceki turda incelendi. Eşzamanlı araştırmalar için nihai cross-review tüm dosyalar main'e geldiğinde yapılır.

Düzeltme: bölüm 20'nin RGB16 örneğindeki “2×12 KB” ifadesi hatalı/ambiguous. 1000 piksel × 3 × 2 byte = 6000 B bir RGB16 linear frame; iki frame = 12000 B toplam. RGB8 iki output buffer = 6000 B; bu iki sınıf birlikte 18000 B, alignment, renderer state, map, DSP, driver DMA, transition snapshot ve TLS hariç. Gerçek sürücü verisi için firmware raporunun target-specific encode/DMA hesabı kullanılır. 40 KiB internal reserve başlangıç hedefidir, tüm DMA allocation ihtiyacının yerine geçmez. Ölçülebilir fiziksel limitler için strip revision seçilir.

## 27. Kapanış: kabul, gerçek engeller ve gerekli girdiler

Belgesel ana kapsam 58–67 işlendi; 20 threat + 22 FMEA + 20 release gate ve kaynak bazlı regresyon planı mevcut. Stable/main ayrımı, 67 web-build lock package ve üç advisory eşleşmesi, seçilmiş usermod manifestleri, ikinci host model testi ve çapraz rapor güncellemeleri eklendi. Raporun doğrulanabilir ve uygulanabilir tarafları üretim tasarımında kullanılabilir; aşağıdaki açık maddeler bitmiş diye işaretlenemez.

| Açık iş | Engel / gerekli kanıt | Karar |
|---|---|---|
| Tam WLED 29 stable release profili / main profile build | Bu ortamda g++ ve npm var; pio, idf.py ve osv-scanner bulunamadı. Resolved build, firmware binary, bootloader, sdkconfig ve dependency listesi yok. | Doğrulanmış build artifacts veya network erişimli izole SDK/PlatformIO/OSV CI ortamı; tüm profiller binary compare ve SBOM. |
| Tüm transitive dependency ve 60 usermod CVE/patch audit | Connector batch limit; 8 manifest okundu, 52 ayrıntı açık. npm lock tamam ancak toplu advisory taraması yok. | Resolved package graph ve full advisory scan gerekir; opsiyonel usermod taraması core Luma P0 kararından ayrı scope. |
| Orijinal GHSA metni | GitHub advisory endpoint connector tarafından reddedildi; web erişimi başarısız. | Maintainer advisory export veya izinli erişim; başka kaynaklardan affected range uydurulmaz. |
| WLED allocation call graph/runtime ve Luma release gates | Gerçek firmware ve test kartları yok. Host model kanıtı yeterli değil. | İzole build fixture + HIL. Üretim öncesi G01–G20 sonuçları. |
| Donanım ve kaynak maliyetleri | Gerçek board/module, silicon rev, flash/PSRAM, LED revision, güç ve hedef topoloji bilinmiyor. | Kullanıcıdan veya donanım tasarım ADR'sinden exact BOM/kapasite; ölçümle karar. |
| Donanım raporu ile son çapraz denetim | 48–57 dosyası dizin snapshot'ında yok. | Dosya yayınlandığında yeniden compare. |
| Tüm yardımcı standart ve kaynaklara kapsamlı independent review | Sınırlı erişim ve sürekli değişen upstream; her referans satır satır yeniden doğrulanmadı. | Bağımsız review ve release için pinlenmiş sürüm/standart sürümü; hatasızlık garantisi verilemez. |

**Araştırma kabulü:** bu dosya statik tasarım araştırması ve kanıt planı olarak yeterli başlangıçtır; eksiksiz, hatasız ve tüm sonuçları doğrulanmış final qualification değildir. Bu noktada tekrar aynı açık kaynakları döngüsel aramak, eksik binary veya gerçek donanım verisini üretmez. Tam doğrulama için kullanıcı/proje sahibinden esas olarak test edilecek gerçek donanım profili ve build/HIL ortamı gerekir. İrreversible eFuse veya canlı sistem testi yapılmadı, üretim koduna dokunulmadı. GitHub arşivine sadece bu dosya yazılır; ölçüm sonuçları uydurulmaz.

---

# Dördüncü doğrulama turu — 2026-12-12

Bu ek, üçüncü turdan kalan statik manifest denetimini tamamlar ve yeni donanım araştırması ile güvenlik sözleşmesini birleştirir. Sonuçlar 58–67 araştırmasıyla sınırlıdır; başka raporları veya üretim kodunu değiştirmez.

## 28. Usermod manifest denetimi: 60/60

Kaynak: WLED v16.0.1 commit 29b389df1c1aaec6ff53aea742d17063b985906c, [usermods](https://github.com/wled/WLED/tree/29b389df1c1aaec6ff53aea742d17063b985906c/usermods). Recursive Git tree sorgusu truncated=false; regex usermods/…/library.json ile 60 yol. Önceki turda 8, bu turda kalan 52 dosya 13'erli gruplarla fetch_file ve JSON.parse üzerinden okundu; çağrı/parse hatası yok. Her satırın birincil kanıtı ilgili klasördeki sabit library.json dosyasıdır. Bu envanter manifest beyanını kapsar; PlatformIO override, source include, SDK-provided lib ve transitive resolution ayrı işlerdir.

| Usermod | Manifestte dependencies beyanı (sürüm/ref tam olarak veya eşdeğer kısaltmayla) |
|---|---|
| ADS1115_v2 | Adafruit_BusIO Git tag 1.13.2; Adafruit_ADS1X15 Git tag 2.4.0 |
| AHT10_v2 | enjoyneering/AHT10 ~1.1.0 |
| BH1750_v2 | claws/BH1750 ^1.2.0 |
| BME280_v2 | finitespace/BME280 ~3.0.0 |
| BME68X_v2 | boschsensortec/BSEC Software Library ^1.8.1492 |
| DHT | alwynallan/DHT_nonblocking Git URL, ref yok |
| INA226_v2 | wollewald/INA226_WE ~1.2.9 |
| LD2410_v2 | ncmreynolds/ld2410 ^0.1.3 |
| MAX17048_v2 | adafruit/Adafruit_MAX1704X Git tag 1.0.2 |
| Si7021_MQTT_HA | finitespace/BME280 3.0.0; adafruit/Adafruit Si7021 Library 1.5.3; SPI *; adafruit/Adafruit BusIO 1.17.1 |
| Temperature | paulstoffregen/OneWire ~2.3.8 |
| VL53L0X_gestures | pololu/VL53L0X ^1.3.0 |
| audioreactive | kosme/arduinoFFT 2.0.1 (espressif32) |
| mpu6050_imu | electroniccats/MPU6050 1.0.1 |
| quinled-an-penta | olikraus/U8g2 ~2.28.8; robtillaart/SHT85 ~0.3.3 |
| rgb-rotary-encoder | lennarthennigs/ESP Rotary ^2.1.1 |
| sensors_to_mqtt | adafruit/Adafruit BMP280 Library 2.6.8; CCS811 Library 1.1.3; Si7021 Library 1.5.3; Unified Sensor ^1.1.15 |
| sht | robtillaart/SHT85 ~0.3.3 |
| usermod_v2_RF433 | sui77/rc-switch 2.6.4 |
| usermod_v2_animartrix | netmindz/animartrix commit 81eb09b91c8c9c8c01f8ea442787f8127d56c72f |
| usermod_v2_four_line_display_ALT | U8g2 ~2.34.4; Wire boş sürüm |
| wireguard | kienvu58/WireGuard-ESP32-Arduino Git URL, ref yok |

38 diğer dosya (dependencies yok/null veya boş obje):
Analog_Clock, Animated_Staircase, Battery, Cronixie, EXAMPLE (boş), Fix_unreachable_netservices_v2, Internal_Temperature_v2, LDR_Dusk_Dawn_v2, MY9291, PIR_sensor_switch, PS_Comet, PWM_fan, RTC, SN_Photoresistor, TetrisAI_v2, boblight, buzzer, deep_sleep, multi_relay, pov_display, pwm_outputs, sd_card, seven_segment_display, seven_segment_display_reloaded, smartnest, stairway_wipe_basic, udp_name_sync (boş), user_fx, usermod_rotary_brightness_color, usermod_v2_HttpPullLightControl, usermod_v2_auto_save, usermod_v2_brightness_follow_sun, usermod_v2_klipper_percentage, usermod_v2_ping_pong_clock, usermod_v2_rotary_encoder_ui_ALT, usermod_v2_word_clock, wizlights, word-clock-matrix.

**Sonuç:** 22 nonempty dependency declaration + 38 none/empty = 60 manifest. Önceki “52 ayrıntılı manifest okunmadı” engeli kapanmıştır. Tam transitive dependency veya CVE kapsamı kapanmamıştır. Floating Git URL, caret/tilde, wildcard/boş sürüm ve değiştirilebilir tag ayrı risk; SHA ve archive digest ile pin önerilir. U8g2 ve BusIO gibi farklı modüllerin farklı sürüm gereksinimlerinde resolver sonucu build kombinasyonuna göre değişebilir; otomatik olarak ikisinin de çalıştığı varsayılmaz. BSEC paketinin lisansı/binary provenance ve hedef desteği ayrıca doğrulanır; lisans ihlali iddia edilmez. Native usermod'lar güven sınırı değildir. Network (wireguard, mqtt, HTTP pull), GPIO/relay, sensor, filesystem ve DSP modülleri ayrı test manifesti gerektirir. 60 manifestin hiçbiri sırf WLED'de bulunduğu için Luma'ya aktarılmaz.

## 29. 48–57 donanım araştırmasıyla çapraz doğrulama

[48–57 donanım raporu](https://github.com/decopa-eng/Luma/blob/main/docs/research/48-57-hardware-electronics.md) artık main'de mevcut; bu turda okunan blob c90e7ab570072a99f413e97204b028e63089715e, 367 satır. Önceki turdaki “rapor mevcut değil” engeli bu snapshot için kapanmıştır. İki raporun kanıt sınıfları aynı prensibe dayanır: tasarım hedefi ve gerçek ölçüm ayrımı.

| Konu | Hardware rapor satırları | Ortak sözleşme / test |
|---|---|---|
| LED latch, güç kesme | 10–13, 109–147, 207–227 | OFF frame, OE off ve rail power disconnect üç ayrı eylem. Fiziksel fault'ta independent hardware shutdown talebi, latch üstünlüğü; yazılım tek başına kısa devre koruması değil. G13 + H06/H07/H08/H10. |
| Dal sigortası ve backfeed | 63–74 | Her güç dalının kesme kapasitesi, I²t, inrush, tüm geri besleme yolları, USB/PSU sequencing. Yanlış firmware config fiziksel korumayı bypass edemez. |
| GPIO ownership ve boot | 175–203 | Board/SoC/flash/PSRAM profile immutable; strap ve reserved pins deny-by-default. EN/OE reset boyunca güvenli. G05/G13 + H08. |
| Brownout ve watchdog | 133–147, 223–227 | MCU internal watchdog ve bağımsız hardware watchdog farklı işlev. Power-good ve hardware fault latch yazılım heartbeat'inden üstün. Brownout recovery veri yazma fırtınası üretmez. |
| Sensor ve stale data | 133–144, 269–273, H10 | Basic sensorsüz ise açıkça estimated. Advanced zorunlu sensör stale başlangıç 100 ms hedefi; bu, kısa devre fiziksel trip süresi değil. I2C NACK/timeout/stuck, NTC açık/kısa ve calibration mismatch test. |
| Timing/FPS | 20–29, 175 | Nominal 800 kbit/s, reset 350 µs aday; 1000 px tek lane 30.35 ms, ideal wire-only ≈32.95 FPS, 30 FPS hedefinde render/network marjı ayrıca ölçülür. LED revizyonuna göre test; ortak timing varsayımı garanti değil. |
| Isıl ve elektriksel eşikler | 137–147, 295–307 | Sabit 60 mA/pixel veya termal limit garantisi yok. Per-lot ölçüm, düşük akımlı kontrollü fixture, komponent/terminal/fuse koordinasyonu; critical cutoff fiziksel. |
| SKU ayrımı | 10–11, 207–227 | Basic 1 lane, Advanced 4 lane aday; N16R8 ileri geliştirme, klasik ESP32 uyum. Exact BOM ve release current/thermal limits onaylanmadan ürün iddiası yok. |

**Öncelik tutarlılığı:** Donanım raporunun P1 bağımsız eFuse/ölçüm/latched fault özellikleri bir özellik yol haritasıdır; güvenlik raporunun P0 veto kuralı ürünün risk analizi gerektiriyorsa bağımsız fiziksel kesmeyi ilk release için zorunlu kılar. Hata güvenliği bir ürün opsiyonu değildir; hangi devreyle sağlanacağı SKU'ya bağlıdır. Basic örnek blokta bağımsız sigorta ve donanım kesici gereksinimi ayrıca belirtilmiştir. Kritik trip sonrası cloud/UI reboot veya factory reset ile otomatik re-enable yok; fiziksel arıza giderildikten sonra yetkili ve gerektiğinde fiziksel reset. Eşik, latch beslemesi ve default-off sinyalleri elektrik şeması/HIL olmadan onaylanmaz.

### Donanım/yazılım sözleşmesi (önerilen)

Driver state: OFF, PRECHECK, RUN, DERATED, FAULT_LATCHED. Firmware sürücüsünün enable talebi donanımsal izinle AND edilir; power-good=false, hardware fault=true, latched=true veya heartbeat expired durumunda yük etkinleşmemeli. FW fault handler OFF isteği verir ve varsa güvenle sıfır frame yollar; hardware cutoff geciktirilmez. Fault status immutable snapshot, event code, measured/estimated flag, timestamp/age, affected zone. UI, fiziksel düğme, automation ve legacy stream aynı fault interlock'u aşamaz. Critical fault'ta EEPROM/flash'a her olay yazılmaz; bağımsız latch ve bounded diagnostics. Testler H06–H10 ve G05/G13/G16'ya bağlanır. Bu mantık bir elektrik şeması veya onaylı devre değildir.

## 30. OTA, anti-rollback ve recovery kaynak denetimi

[ESP-IDF resmi OTA belgesi](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/system/ota.html) 12 Aralık 2026 erişiminde v6.1.1 stable dokümantasyonu gösteriyor. Bunun Luma'nın seçilmiş SDK sürümü olduğu söylenmez. mark_app_valid_cancel_rollback çağrısının anti-rollback aktifken secure version eFuse güncellemesi ile ilişkili olduğu teyit edilir; health onayı ve irreversible epoch geçişini bağımsız ve istenen sırada çalıştırabileceğimizi varsaymayız. Seçilen SDK'da eFuse bit bütçesi, partition restrictions, eligible previous slot ve API behavior test edilir. [Espressif security overview](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/security/security.html) Wi-Fi credentials için NVS encryption önerisini ve imzalı image ile Secure Boot ilişkisini destekliyor. [Espressif yeni recovery bootloader yazısı](https://developer.espressif.com/blog/2026/07/esp-idf-bootloader-recovery/) yeni ROM/bootloader recovery yetenekleri anlatır; klasik ESP32/S3/C3'e otomatik genellenmez. Luma ilk hedef SoC'lerde bootloader field-update özelliğini varsayılan kapalı tutar ve gerçek eligible recovery yolu test edilmeden anti-rollback epoch yükseltmez.

[ArduinoJson 6 release notes](https://arduinojson.org/v6/revisions/) 6.21.6 (02.03.2026) düzeltmesini yeniden destekliyor. Orijinal WLED GHSA metni bu tur arama sonucunda da bulunmadı; sabit PR kanıtının ötesinde severity/affected range sonucu üretilmedi. Önceki üç web-build CVE eşleşmesi bu tur yeniden bağımsız tam advisory audit olarak sunulmaz.

## 31. Bu tur gerçekten çalıştırılmış soyut testler

Yerel Python 3 ile aşağıdaki politika modelleri çalıştırıldı, exit 0. Model testleri flash controller, compiler-generated firmware, gerçek devre, kriptografik implementation veya adversarial input fuzz değildir. Yalnız sözleşme düzeyinde örnekleri ve truth table'ı kontrol eder. OTA ve hardware AND testlerinin bir kısmı tanımlanan boolean politikanın doğrudan sonucu olduğundan bağımsız güvenlik kanıtı sayılmaz.

1. Persistence: eski committed valid generation ve yeni kaydın 5 soyut hali (absent, empty uncommitted, full uncommitted, committed CRC mismatch, full committed). Seçim = compatible schema + committed + CRC geçerli kayıtlar arasından en yüksek generation. İlk dört halde eski, son halde yeni. 5/5.
2. Schema compatibility: schema1 eski, schema2 yeni kayıt; her app yalnız uyumlu kaydı seçiyor. 2/2.
3. OTA: authorization, signature, target, epoch, health booleans için 2^5 kombinasyon. Yeni valid ancak tümü true; diğer durumlar old_valid. 32/32, **eski slotun bootable ve epoch açısından eligible kaldığı varsayımıyla**. Aksi durumda gerçek recovery image ve provisioning yolu ayrıca gerekir.
4. Output enable: power-good, hardware-fault, latched-fault, software request, heartbeat booleans 2^5 kombinasyon. enable = pg AND NOT hw_fault AND NOT latched AND request AND heartbeat. İzinli tek kombinasyonda enable true; fault veto invariant 32/32. Timing, glitch ve component failure ölçülmedi.

Çıktı (aynen):
```text
Persistence abstract cut points: 5/5
Schema compatibility: 2/2
OTA abstract policy: 32/32; assumes old slot remains eligible
Output enable boolean policy: 32/32; not a circuit test
```

Toplam 71 kontrol; üretim acceptance G01–G20 geçilmiş sayılmaz. Persistence modelde CRC32 payload içindir; gerçek record header metadata ve commit marker da koruma/validation kapsamına alınmalıdır. Generation wrap-around, torn metadata, flash ECC/erase failure, duplicate generation tie, corrupt both records ayrı testler. Kriptografik integrity gereken tehdit modelinde MAC/imza gerekir; CRC saldırgana karşı yeterli değildir.

## 32. Çalışma ortamının doğrulanması ve kapanış kararı

Bu turda gerçek shell komutuyla g++ (Debian 14.2.0-19), Python3, Node/npm ve git mevcut olduğu görüldü. pio, idf.py, osv-scanner PATH'te bulunmadı; /dev/ttyUSB* ve /dev/ttyACM* eşleşmesi yok. OSV public API'ye 5 saniyelik HTTPS erişim denemesi DNS temporary failure ile sonuçlandı. Bu nedenle bu oturumdan SDK/paket indirerek tam firmware build veya 67 npm paketine toplu OSV sorgusu yapılamadı. Mevcut connector kaynak/manifest okuma yetkisi test donanımı ve ağ erişimli build ortamı yerine geçmez. Kullanıcı verisi veya private repo içeriği harici servise gönderilmedi.

| Önceki açık madde | Son durum |
|---|---|
| 52 usermod manifest okuma | Kapandı: 60/60, manifest beyanı tam envanter |
| 48–57 donanım cross-review | Kapandı: belirtilen blob için karşılaştırma ve güvenlik sözleşmesi |
| Stable/main kaynak ayrımı | Önceki turdaki iki sabit commit ile tamam |
| OTA/flash/security model | Yeni 71 soyut kontrol; gerçek firmware/donanım testi açık |
| Tam resolved CVE/SBOM taraması | Açık: SDK/toolchain, ağ ve artifact gerekir |
| GHSA birincil metni | Açık: maintainer export veya erişim gerekir |
| Tam WLED build profile ve binary imza kontrolü | Açık: resolved build environment veya mevcut release binary/metadata gerekir |
| Luma gerçek ölçümler ve acceptance | Açık: seçilmiş board/strip/PSU/topoloji, uygulanmış firmware, HIL ve bağımsız review gerekir |

Bu dört tur 10 araştırma alanının tasarım kapsamını, risklerini, karşıt kanıtlarını ve ölçülebilir release planını dokümante etmiştir. Araştırma “hatasız” garantisi değildir; gerekirse yeni kanıtla düzeltilir. Önceki statik eksiklerden iki tanesi bu tur kapatıldı. Artık asıl kalan kapsam erişilebilir kaynak metni değil, eksik artifact/test verisidir. Gerçek doğrulama isteniyorsa proje sahibinden gerekli girdiler: (1) erişilebilir ağlı izole PlatformIO/ESP-IDF CI ve/veya WLED build artifact + resolved SBOM/config, (2) Luma için exact ESP32 modül, LED part/rev, PSU ve maksimum port/pixel bilgisi ve erişilebilir test fixture; (3) birincil GHSA metni varsa export. Eşzamanlı değişen diğer raporlar için son birleşik ADR review ürün mimarisi aşamasındadır. Kullanıcı onayı olmadan üretim kodu, CI ayarı, başka araştırma dosyaları veya donanım eFuse değişikliği yapılmadı.


---

# Nihai kapanış — donanımdan bağımsız masa başı araştırması (2026-12-12)

**Kapsam kararı:** Proje sahibi, ağ erişimli PlatformIO/ESP-IDF derleme ortamı, fiziksel ESP32/WS2812B test düzeneği, kesin donanım/LED/güç profili, tam bağımlılık tarama araçları ve erişilemeyen özgün GHSA metninin sağlanmayacağını belirtti. Bunlar artık 58–67 araştırmasının kapanış önkoşulu değildir. Bu ek, önceki kapanış bölümlerindeki kullanıcıdan girdi bekleme ve tekrar araştırma şartlarının yerini alır. Tarihsel kanıtlar ve sınırlamalar korunur.

**Sonuç: masa başı araştırması tamamlandı (10/10).** Bu, kusursuzluk, gerçek cihaz doğrulaması, güvenlik sertifikasyonu, elektriksel güvenlik onayı veya üretim release gate'lerinin geçtiği anlamına gelmez. Deneysel doğrulama yapılmayacaksa sonuçlar tasarım varsayımı/önerisi olarak kalır. Bu kapsam kararı güvenlik mekanizmalarını, güvenli varsayılanları veya release veto kurallarını kaldırmaz.

## 33. Kapatılan kapsam ve kanıtların kullanım kuralları

| Sağlanmayacak girdi | Masa başı araştırmasındaki ikame | İzin verilen sonuç | İzin verilmeyen iddia |
|---|---|---|---|
| PlatformIO/ESP-IDF build ortamı | Sabit kaynak commit'leri, manifest, CI ve OTA API incelemesi; 29 stable release env gruplandırması | Kaynak düzeyinde mimari, risk ve gereksinim çıkarımı | Gerçek binary build başarılı, imza aktif, tam SDK konfigürasyonu doğrulandı |
| Fiziksel ESP32/WS2812B | Veri sayfalarına bağlı koşullu tasarım, matematiksel bütçe, soyut hata/karar modelleri | Güvenli varsayılanlar ve doğrulama protokolü | Ölçülmüş FPS/RAM/akım, doğrulanmış watchdog/rollback, elektriksel güvenlik |
| Kesin donanım/LED/güç modeli | ESP32/S3/C3 profil ayrımı, capability-driven limits, 48–57 donanım raporuyla sözleşme | SKU bağımsız HAL ve parametreli sınırlar | Herhangi bir pin, PSU, sigorta, timing veya maksimum LED sayısının kesin ürün onayı |
| Tam bağımlılık tarama araçları | 67 lock package, 60/60 usermod manifest, kaynak ve hedefli advisory eşlemesi | Envanter ve risk önceliklendirmesi | Tam resolved SBOM, tüm CVE'ler temiz, tüm optional modüller güvenli |
| Orijinal GHSA metni | Sabit playlist.cpp, PR #5909 ve merged fix commit | Kaynak düzeyinde OOB bulgusu ve main'deki guard düzeltmesi | Doğrulanmış advisory severity/range, tüm sürümlere uygulanabilirlik |

Kaynak erişimi olmayan iddialar kesin sonuçlardan çıkarılır; gerektiğinde yalnız “inceleme adayı” olarak korunur. CVE-2026-71264 kaydı için bölüm 1/16/22'deki NVD/CIRCL ve kaynak ayrımı geçerlidir; erişilemeyen GHSA için yeni CVE numarası, CVSS veya affected-range üretilmez. Üç web-build advisory sürüm eşleşmesi cihaz istismarı olarak genellenmez. 60 manifest envanteri tamdır; transitive resolution ve vulnerability scan değildir.

## 34. Nihai donanımdan bağımsız mimari sözleşme

- **Capability manifest:** board profile ID, silicon/SDK capability, GPIO reservations, storage capacity, LED/port limits, driver buffer class, timing profile, power safety capability. Bilinmeyen veya çelişkili hardware profile için LED power/output enable yok. Kullanıcıya sahne önizlemesi, config validation ve yönetim gibi donanımdan bağımsız işlevler sunulabilir; fiziksel çıkışa uygunluk iddia edilmez.
- **Memory admission:** her allocation checked arithmetic ile doğrulanır. Kullanılabilir internal/DMA/PSRAM havuzları ayrı ölçülebilir sınıflar; teorik SRAM kapasitesi free heap değildir. Yeni state staging sonrası atomik yayın; kapasite yetersizse eski valid state veya safe OFF. Tüm SKU'lar için sabit RAM/FPS hedefi zorlanmaz.
- **Power and output:** yazılım hesaplaması yalnız tahmini sınırdır. Fail-safe fiziksel davranış, koruma devresi ve parça/lot özellikleri bilinmiyorsa doğrulanmış sayılmaz. Controller reset, OE off ve power cutoff ayrı semantik. Risk gerektiriyorsa bağımsız koruma şartı korunur; üretim onayı olmadan bilinmeyen donanım enerjilenmez.
- **OTA:** A/B, imza doğrulama, hedef/epoch/size/manifest kontrolü, health gate ve eski uyumlu generation korunması mimari gereksinimdir. Eski slot her zaman eligible varsayılmaz. Eligible slot yoksa yalnız doğrulanmış recovery yolu; mevcut değilse recovery-required, otomatik downgrade veya güvenlik bypass yok. SDK ve irreversible eFuse işlemleri bu araştırmada seçilmez/uygulanmaz.
- **Security:** LAN trust yok, deny-by-default, per-session scope, authenticated administration, verified TLS/pairing tasarımı, bounded input, secret redaction; legacy protocol opt-in ve admin ayrımı. Native modül gerçek sandbox sayılmaz.
- **Persistence:** compatible committed ve bütünlüğü doğrulanmış generation seçilir. Hiçbiri geçerli değilse recovery, otomatik format yok. Generation eşitliğinde çelişen kayıtları sessiz seçme; wrap ve stale pointer politikası tasarımda tanımlanır. CRC yalnız bozulma tespiti, adversarial integrity için MAC/imza gerekir.
- **Supply chain:** bilinmeyen veya destek dışı bileşen otomatik güvenilir kabul edilmez. Luma yeni bağımlılıkları minimumda tutar, exact version/ref/hash ve lisans kaydı ister. İncelenmemiş native extension default kapalı. Tarama yapılamadığı için “açık yok” iddiası üretilmez.
- **Diagnostics:** bounded RAM log, reset reason, generation, state revision ve build ID; export redacted. Ölçülemeyen değer unknown/unsupported; sahte sayısal health sonucu yok.

## 35. Son soyut politika kontrolleri (çalıştırıldı)

Bu kapanış turunda yerel Python ile 179 ek soyut vaka gerçekten çalıştırıldı. Önceki modellerin tekrarından farklı olarak iki kayıt aynı anda bozuk/uyumsuz olabileceği ve OTA eski slotunun eligible olmayabileceği durumlar dahil edildi.

| Model | Vaka | Sonuç |
|---|---:|---|
| İki generation: compatible/committed/integrity kombinasyonları, equal-generation ambiguity | 65 | Beklenen model seçimleri ve recovery eşleşti |
| OTA kabul booleans + old-slot eligibility | 64 | NEW yalnız tüm kabul koşullarında; OLD yalnız eligible; aksi durumda RECOVERY |
| Beş role, beş operation ve geçerli/geçersiz oturum | 50 | Geçersiz session izin almadı; admin dışı config/OTA/reboot izin almadı |

Yeniden üretim algoritması: iki slotun her birine üç boolean (compatible, committed, integrity) ver, 8×8 kombinasyonu dene, valid kayıtların en yüksek generation'ını seç; hiç geçerli yoksa veya iki valid kayıt aynı generation ise RECOVERY. OTA modelinde 6 boolean için 64 kombinasyon, tüm beş kabul koşulu true ise NEW, aksi halde old_eligible ise OLD, değilse RECOVERY. Bu OTA tablosu soyut boot/recovery seçimini temsil eder, yetkisiz API isteğinin cihazı recovery'ye geçirmesini önermemektedir; yetkisiz istek yalnız reddedilir, state değişmez. Role modeli anonymous={}, viewer={read}, controller={read,control}, admin={read,control,config,ota,reboot}, integration={control}; valid session ve scope üyeliğini birlikte denetle.

Gerçek konsol sonucu:
```text
Record selection policy: 65 cases
OTA abstract decision incl. ineligible fallback: 64 cases
Role policy safety invariants: 50 cases
Total: 179 abstract cases; not firmware tests
```

Bu kontroller tanımlı basit modelin invariant'larıdır; gerçek flash atomikliği, signature verification, concurrency, endpoint implementation veya HIL kanıtı değildir. Önceki model sonuçları ile birleştirilerek firmware test geçiş oranı çıkarılmaz.

## 36. Nihai konu kabul tablosu

| Araştırma | Belgesel teslim | Karar |
|---|---|---|
| 58 Fault tolerance | Hata sınıfları, ownership, backpressure, safe degradation | Tamam |
| 59 OTA | Signed A/B, rollback, antirollback, recovery policy | Tamam |
| 60 Persistence | Generation, integrity, atomicity, wear model | Tamam |
| 61 Boot/watchdog | Safe startup, bounded recovery, brownout ayrımı | Tamam |
| 62 Local network security | Session, authz, CSRF/CORS/WS ve integration scopes | Tamam |
| 63 Hardware security | SoC ayrımı, provisioning, Secure Boot/flash/NVS encryption | Tamam |
| 64 QA | Host/HIL test stratejisi, fuzz, sanitizer ve static analysis gereksinimleri | Tamam |
| 65 Diagnostics | Logging, crash, privacy ve support bundle | Tamam |
| 66 Reliability | G01–G20 ölçülebilir hedefler ve failure injection planı | Tamam |
| 67 Supply chain | Manifest/lock envanteri, advisory riskleri, provenance ve lifecycle | Tamam |

20 STRIDE ve 22 FMEA ana senaryosu, 20 release gate, WLED stable/main karşılaştırması, 67 web-build package ve 60 usermod manifest envanteri korunur. Bu sayılar rapordaki kapsamı gösterir, güvenli cihaz sayısını veya test başarısını değil. G01–G20 **ölçülmemiş üretim kriterleri** olarak kalır. Proje sahibi yukarıdaki beş kaynağı sağlamayacaksa bu araştırma için yeni talep, bekleme veya aynı kaynakların tekrar eden denetimi yoktur. Ürün gerçek donanımda kullanılacaksa doğrulanmamış elektriksel/operasyonel güvenlik iddiaları yapılamaz; bu rapor tek başına deployment onayı değildir.

**Nihai durum: masa başı araştırması kapatıldı; deneysel yeterlilik değerlendirmesi kapsam dışı ve gerçekleştirilmedi.** Başka bir araştırma dosyası veya üretim kodu değiştirilmedi. Proje sahibinden bu araştırmayı kapatmak için ek işlem, bilgi, araç veya donanım istenmiyor.
