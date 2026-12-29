> **ADR0080 (2026-12-17):** Both physical reference boards are ESP32-D0WD-V3 v3.1/v3.0, common IDF target esp32. Prior C3 responsibilities re-scoped without renumbering work IDs. Native/physical tests remain NOT RUN. [Decision](../adr/0080-corrected-two-esp32-reference-boards.md).

# LUMA — İş paketleri ve ayrıntılı görevler

2026-12-13 · Kullanıcı onaylı iş planı · Başlangıç main: `d6d2bfa3a5e806b286452d76dfb66a5087995b71`. İlk planlama kaydı; 2026-12-13 itibarıyla B01 kapsamında geliştirme/build yetkisi verilmiştir. Donanım/release ve diğer ayrı izinler saklıdır.

[Makine planı](work-packages.json) görev kimlikleri/bağımlılık/owner otoritesidir; bu belge aynı kayıttan üretilmiştir. [İlerleme](PROGRESS.md) durum kaynağı. Tüm görevler planlanmış olup uygulama/cihaz kanıtı yok; WP01 plan kayıtları teslim, kalan WP01 görevleri açık. Görev ID değişikliği etkisi incelenmeden tekrar kullanılmaz.

## WP01 — Mühendislik hazırlığı ve proje yönetimi
Aşama: G1. Ön koşullar: —.
Başlangıç: Güncel main ve kullanıcı onayıyla planlama; uygulama izni ayrı.
Çıkış: İş paketleri, görev/test/risk izlenebilirliği, açık kararlar, araç erişimi, izin sınırları ve kanıt şeması hazır; G1 kalan teknik/izin kapıları açıkça kayıtlı.
Ana özellikler: —. Kapsam reddi: —. Ana A kapıları: —. Ana riskler: R20, R34, R37.
| Görev | Çıktı/iş |
|---|---|
| WP01.01 | Güncel GitHub kararlarını kontrol et |
| WP01.02 | Tarihsel araştırma ve bağlayıcı karar ayrımı |
| WP01.03 | Ana iş planını kaydet |
| WP01.04 | İş paketi ve bağımlılık kayıtları |
| WP01.05 | Özellik–görev–test–risk eşlemesi |
| WP01.06 | Açık teknik karar envanteri |
| WP01.07 | Geliştirme ortamı ve araç erişimi kontrolü |
| WP01.08 | Lisans, kaynak kökeni ve katkı politikası (hak sahibi kararı) |
| WP01.09 | Tehdit modeli başlangıcı |
| WP01.10 | Test kanıtı ve rapor standardı |
| WP01.11 | GitHub çalışma ve birleştirme politikası |
| WP01.12 | Kullanıcı izni gerektiren işlemler |

## WP02 — SDK, build sistemi ve bağımlılıklar
Aşama: G1–G2a; G3 nihai yeterlilik. Ön koşullar: WP01.
Başlangıç: WP01 kapsam/izin ve araç hazırlığı; üretim kodu/gerçek build için ayrı yetki. İlk derleme adayı, nihai release lock değil.
Çıkış: İki gerçek hedef ve host C++20 derlemeleri, gerçek flags/config, linker/header/partition ve bağımlılık kökeni; T/C uygulanabilir erken kontroller. Nihai T01–08 ve release lock WP13 kanıtından sonra.
Ana özellikler: F49. Kapsam reddi: —. Ana A kapıları: A26, A30. Ana riskler: R17, R26.
| Görev | Çıktı/iş |
|---|---|
| WP02.01 | Native ESP-IDF proje iskeleti |
| WP02.02 | esp32 hedef yapılandırması |
| WP02.03 | ESP32 DEV-02 rev3.0 profile/flash qualification |
| WP02.04 | Efektif C++20 ve C ABI |
| WP02.05 | Exceptions/RTTI off kontrolü |
| WP02.06 | Ayrı hedef build dizinleri |
| WP02.07 | SDK/component/toolchain hash ve lock |
| WP02.08 | Partition generator ve boot alanları |
| WP02.09 | ESP32 rev3.0/3.1 image header/min-revision and profile guards |
| WP02.10 | Picolibc/Newlib ABI ve karşılaştırma |
| WP02.11 | ESP-DSP gerçek backend compile/link |
| WP02.12 | Managed MQTT/cJSON, PSA TLS, WebSocket uyumluluk probe |
| WP02.13 | ELF/MAP/BIN ve imzalı boyut |
| WP02.14 | SBOM/lisans/advisory |
| WP02.15 | Tekrarlanabilir build ve kontrollü optimizasyon |

## WP03 — Modüler çekirdek, sözleşmeler, CI ve Virtual Luma
Aşama: G2a. Ön koşullar: WP01, WP02.
Başlangıç: WP02 host ve hedef iskeleti hazır; saf host sözleşmeleri daha erken tasarlanabilir.
Çıkış: Ortak C++20 çekirdek, gerçek iki build, owner/lease/fence sözleşmeleri, negatif guard ve CI denetimleri; fiziksel test yerine host PASS verilmez.
Ana özellikler: F08. Kapsam reddi: F28, F37, F40, F47. Ana A kapıları: A08. Ana riskler: R09, R10, R32, R33.
| Görev | Çıktı/iş |
|---|---|
| WP03.01 | LMA 15 grup/32 bağımlılık sınırı ve composition root |
| WP03.02 | Result/Status, DeviceCapabilities ve checked arithmetic |
| WP03.03 | ControlCommand, StateSnapshot, SceneSnapshot |
| WP03.04 | ResourceReservation ve bounded pool/queue |
| WP03.05 | AudioFeatures, RenderFrame, DriverCompletion, StorageTransaction |
| WP03.06 | Tek State Owner ve atomik commit, OFF fence/revision/epoch |
| WP03.07 | Resource Manager peak admission ve rollback |
| WP03.08 | Runtime/lifecycle, monotonic clock, bounded event bus |
| WP03.09 | Architecture Guard gerçek CMake/include/map, negatif ihlal fixture |
| WP03.10 | CI host, sanitizers, fuzz, iki target build ve gerçek merge gate |
| WP03.11 | Virtual Clock ve LED, completion fault |
| WP03.12 | Virtual Microphone ve kaynak fail injection |
| WP03.13 | Virtual Storage ve Network, test MQTT broker adapter |
| WP03.14 | Schema ve registry generator altyapısı, geometri reddi |
| WP03.15 | Transitively affected tests ve kaynak regresyonu |

## WP04 — Güvenlik ve güven altyapısı
Aşama: G1–G2d. Ön koşullar: WP01, WP02, WP03.
Başlangıç: Tehdit modeli ve trust bootstrap WP01 ile başlar; uygulama WP02/03 portlarıyla. Güvenlik sonraya ertelenmez.
Çıkış: Doğrulanmış yerel güvenli kanal/pairing, ayrı scope ve TLS/ACL, mute/safety veto, negatif testler. Gerçek cihaz/broker doğrulaması gerekli.
Ana özellikler: F07. Kapsam reddi: F38. Ana A kapıları: A07. Ana riskler: R06, R07, R08.
| Görev | Çıktı/iş |
|---|---|
| WP04.01 | Tehdit modeli ve saldırı yüzeyi |
| WP04.02 | Cihaz sahipliği ve pairing |
| WP04.03 | Güven zinciri, zaman ve sertifika yaşam döngüsü |
| WP04.04 | Oturum ve kimlik doğrulama |
| WP04.05 | Light/control ve admin yetkileri |
| WP04.06 | HTTPS/WSS ve handshake auth |
| WP04.07 | MQTT TLS ve cihaz bazlı ACL |
| WP04.08 | Secret storage ve redaction |
| WP04.09 | Replay, rate-limit, bounded input |
| WP04.10 | CSRF, Origin, Host doğrulaması |
| WP04.11 | Yerel mikrofon izni/mute veto |
| WP04.12 | Koruyucu OFF ve bağımsız elektriksel koruma sınırı |
| WP04.13 | İmza/OTA key custody tasarımı (secret provisioning ayrı izin) |
| WP04.14 | Negatif güvenlik ve privacy fixtures |

## WP05 — HWDiag ve fiziksel kart doğrulaması
Aşama: G2b. Ön koşullar: WP01.
Başlangıç: Pasif plan ve envanter WP01 ile; tanılama build WP02, fiziksel işlem ayrı izin; kart/pin/yedek doğrulaması olmadan çıktı yok.
Çıkış: DEV-01/02 ayrı kimlik/pin/lot/flash/PSU kayıtları, çift yedek SHA256 ve yetkili recovery, gerçek HW-01–10 uygulanabilir kanıt; bilinmeyen GPIO fail closed.
Ana özellikler: F01. Kapsam reddi: F50. Ana A kapıları: A01, A29. Ana riskler: R01, R02, R03, R16, R24, R28, R38.
| Görev | Çıktı/iş |
|---|---|
| WP05.01 | DEV-01 ve DEV-02 kimlik/revizyon/flash doğrulaması |
| WP05.02 | Kart fotoğrafı/pin, strap ve fiziksel bağlantı haritası |
| WP05.03 | Her cihaz için iki ayrı 4MiB yedek, hash/size ve identity manifest |
| WP05.04 | Yetkili geri yükleme/recovery planı ve testi |
| WP05.05 | WS2812B/INMP441 lotu, 3.3V seviyeleri ve bağımsız PSU/koruma |
| WP05.06 | Ortak HWDiag schema ve ayrı hedef uygulaması (önceki tek hedef v0.1.0 otomatik taşınmaz) |
| WP05.07 | Heap/min/largest/DMA, stack ve CPU ölçümü |
| WP05.08 | RMT dalga/IRQ, I2S slot/BCLK/DMA ve DSP probe |
| WP05.09 | Wi-Fi/TLS/mixed stress ve reset diagnostics |
| WP05.10 | Optik, akım/gerilim/termal ve pin güvenli kabul |

## WP06 — LED, renk, render ve efekt motoru
Aşama: G2c. Ön koşullar: WP02, WP03.
Başlangıç: WP02/03 portları ve host fixture; WP05 onayı fiziksel çıktı için; WP07 AudioFeatures sözleşmesi ses efektlerinden önce.
Çıkış: RMT non-DMA güvenli TX, 1D scene/renk/segment/palet, ortak registry, son güç clamp, 10–15 temsilî algoritma ve golden; gerçek E/A kapsamı iki hedefte.
Ana özellikler: F02, F03, F12, F15. Kapsam reddi: F39. Ana A kapıları: A02, A03, A14, A21. Ana riskler: R04, R15.
| Görev | Çıktı/iş |
|---|---|
| WP06.01 | RMT portu |
| WP06.02 | ESP32 RMT adapter |
| WP06.03 | DEV-02 ESP32 RMT board-profile qualification (no unverified GPIO) |
| WP06.04 | Frame ownership, latest-ready ve completion fence |
| WP06.05 | Linear RGB16 modeli |
| WP06.06 | Integer/Q-format checked math |
| WP06.07 | Gamma/LUT |
| WP06.08 | Palette engine |
| WP06.09 | 1D mapping/segment/reverse/group/mirror |
| WP06.10 | Güç tahmini ve quantization sonrası anlık sınır |
| WP06.11 | Monotonic animasyon zamanı |
| WP06.12 | Frame scheduler ve bounded deadline |
| WP06.13 | Effect instance state, deterministic PRNG |
| WP06.14 | Compile-time registry, stable ID |
| WP06.15 | Versioned metadata, schema ve kaynak maliyeti |
| WP06.16 | Golden frame ve numerik oracle |
| WP06.17 | Frame pacing, waveform ve deadline testleri |
| WP06.18 | Temsilî efektler, sesli prototipleri WP07 ile, preset davranışı WP08 ile |

## WP07 — INMP441, DSP ve ses modülasyonu
Aşama: G2c. Ön koşullar: WP02, WP03.
Başlangıç: WP02/03 port ve DSP aday backend; gerçek capture WP05 pin/lot ve WP04 yerel izin vetosu sonrası.
Çıkış: I2S STD RX DMA, 24k/N512/H256 Q15 aday backend; Float64 oracle, calibration/manual fallback, mute/stale/gap, CPU/gecikme ve eşdeğerlik iki gerçek hedefte.
Ana özellikler: F04, F05, F06, F23. Kapsam reddi: F45. Ana A kapıları: A04, A05, A06. Ana riskler: R05, R25.
| Görev | Çıktı/iş |
|---|---|
| WP07.01 | I2S capture portu |
| WP07.02 | DEV-01/DEV-02 ESP32 I2S profile qualification |
| WP07.03 | DMA ve bounded PCM ring |
| WP07.04 | Signed24 slot/alignment decode |
| WP07.05 | DC offset filtresi |
| WP07.06 | RMS/peak |
| WP07.07 | ESP-DSP Q15 FFT |
| WP07.08 | Float64 oracle ve ölçekleme |
| WP07.09 | Bant normalizasyonu ve Nyquist/DC |
| WP07.10 | Smoothing/gain |
| WP07.11 | Otomatik hassasiyet (quiet consent) |
| WP07.12 | Manuel hassasiyet |
| WP07.13 | Clipping, gap, invalid data |
| WP07.14 | AudioFeatures snapshot/epoch |
| WP07.15 | Audio modulation attack/release/clamp |
| WP07.16 | Local mic consent/mute, stop/delete ACK |
| WP07.17 | Gerçek backend benchmark ve parity |
| WP07.18 | Ses-ışık p95 ve mixed stress |

## WP08 — Depolama, preset ve sahne yönetimi
Aşama: G2a–G2d. Ön koşullar: WP03, WP04.
Başlangıç: WP03 storage/state portları, WP04 trust/secret sınırı; host torn-write testleri erkenden.
Çıkış: Transaction/migration/backup/recovery, stable IDs, preset off-preserving, generation readback; fiziksel güç kesintileri ve OTA iki nesil WP12 ile.
Ana özellikler: F09, F48. Kapsam reddi: F43. Ana A kapıları: A09. Ana riskler: R11, R23.
| Görev | Çıktı/iş |
|---|---|
| WP08.01 | Config schema |
| WP08.02 | Storage portu |
| WP08.03 | NVS adapter adayı |
| WP08.04 | LittleFS adapter adayı |
| WP08.05 | Atomik veri nesli |
| WP08.06 | CRC/commit marker/readback |
| WP08.07 | Preset Manager |
| WP08.08 | Scene Manager |
| WP08.09 | Kalıcı kimlikler |
| WP08.10 | Migration Engine |
| WP08.11 | Data-only backup/export |
| WP08.12 | Recovery/import dry run/undo |
| WP08.13 | Flash aşınma/coalescing ve maintenance barrier |
| WP08.14 | Torn write/power cut fault injection |
| WP08.15 | OTA rollback uyumlu eski nesil ve WP12 handoff |

## WP09 — Web uygulaması ve yerel API
Aşama: G2c. Ön koşullar: WP04, WP06, WP08.
Başlangıç: WP04 trust + WP06/08 şema; UI mock ve kontrat testleri daha erken, gerçek ses ekranı WP07 features ile.
Çıkış: Güvenli yerel responsive TR/EN UI, REST/WS state sync, IP fallback, bounded preview ve aynı sıkıştırılmış asset hash; browser + iki target test.
Ana özellikler: F11, F13, F16. Kapsam reddi: —. Ana A kapıları: A11, A12, A15. Ana riskler: R18, R22.
| Görev | Çıktı/iş |
|---|---|
| WP09.01 | Design system ve responsive layout |
| WP09.02 | HTML5/CSS/Vanilla JS local assets |
| WP09.03 | REST API ve ortak komut gateway |
| WP09.04 | WebSocket lifecycle/state sync |
| WP09.05 | Registry metadata'dan dinamik UI |
| WP09.06 | Renk/palet bileşenleri |
| WP09.07 | Bounded 1D preview |
| WP09.08 | Preset/scene ekranları |
| WP09.09 | Audio ekranı ve mute |
| WP09.10 | Güvenli ilk kurulum |
| WP09.11 | Ağ/entegrasyon ayarları |
| WP09.12 | Timer/diagnostics ekranları WP11 |
| WP09.13 | Recovery/OTA arayüzü WP12 |
| WP09.14 | TR/EN lokalizasyon |
| WP09.15 | Erişilebilirlik/klavye/reduced motion |
| WP09.16 | Gzip asset ve flash bütçesi |
| WP09.17 | Browser/API/regression ve HA eş zamanlı kontrol |

## WP10 — MQTT ve Home Assistant
Aşama: G2c–G2d. Ön koşullar: WP04, WP06, WP08.
Başlangıç: WP04 TLS/ACL, WP06 registry, WP08 stable IDs/preset; host discovery ve fixtures daha erken; gerçek broker/HA ve WP07/09/12 birlikte stres.
Çıkış: P0 Light/Select Discovery, nonoptimistic state, LWT, replay bounds, cleanup, offline core; HA01–34 uygulanabilir P0 her iki hedef, HA24 P2.
Ana özellikler: F21. Kapsam reddi: —. Ana A kapıları: A20. Ana riskler: R29, R30, R31, R35.
| Görev | Çıktı/iş |
|---|---|
| WP10.01 | Managed ESP-MQTT dependency |
| WP10.02 | Bağlantı lifecycle/reconnect |
| WP10.03 | TLS hostname/CA ve broker ACL |
| WP10.04 | Kalıcı cihaz/entity IDs |
| WP10.05 | Registry tabanlı Discovery |
| WP10.06 | MQTT Light |
| WP10.07 | Preset Select/Manual |
| WP10.08 | Uygulanmış nonoptimistic state |
| WP10.09 | Availability ve LWT |
| WP10.10 | Retained state/nonretained set |
| WP10.11 | QoS1 tekrar/interleaved replay, OFF fence |
| WP10.12 | Bounded outbox ve parçalanmış mesajlar |
| WP10.13 | Discovery cleanup/disable/revoke |
| WP10.14 | Broker ve HA restart |
| WP10.15 | Çoklu cihaz kimlik çakışması |
| WP10.16 | Mic consent veto |
| WP10.17 | Web–MQTT eş zamanlı kontrol, preview/render load |
| WP10.18 | HA01–34 uygulanabilir testler ve pinned HA/broker |

## WP11 — Otomasyon ve tanılama
Aşama: G2c–G2d. Ön koşullar: WP03, WP08.
Başlangıç: WP03 clock/control ve WP08 durable scene; güvenlik WP04, UI WP09, gerçek ölçüm WP05/06/07.
Çıkış: P0 bounded timer (valid clock, DST/backward jump, OFF veto) ve redacted diagnostics/export; düşük maliyet ve kaynak testleri.
Ana özellikler: F14, F17. Kapsam reddi: —. Ana A kapıları: A13, A16. Ana riskler: R19.
| Görev | Çıktı/iş |
|---|---|
| WP11.01 | Monotonic vs wall clock ve invalid-time skip |
| WP11.02 | Temel timer ve durable referanslar |
| WP11.03 | Manual/automation lease, OFF priority ve no catch-up surprise |
| WP11.04 | Bounded event/log ve diagnostic export redaction |
| WP11.05 | FPS/jitter/CPU/heap/stack/DMA/deadline counters |
| WP11.06 | MQTT queue/reconnect ve reset nedenleri |
| WP11.07 | Ölçüm örnekleme/telemetry budget |
| WP11.08 | Clock/DST, flood, fault ve regression tests |

## WP12 — OTA, recovery ve güvenli yaşam döngüsü
Aşama: G2d. Ön koşullar: WP02, WP04, WP08.
Başlangıç: WP02 image/partition, WP04 trust/signature, WP08 staged data; fiziksel flash ayrı izin ve WP05 backup; RT maintenance WP06/07.
Çıkış: İmzalı A/B, target/profile/revision checks, maintenance/ACK, staged generation and image-valid/selector power-cut, eligible rollback veya wired recovery; gerçek iki hedef.
Ana özellikler: F10. Kapsam reddi: —. Ana A kapıları: A10. Ana riskler: R12, R36.
| Görev | Çıktı/iş |
|---|---|
| WP12.01 | Firmware manifest |
| WP12.02 | İmza ve public trust doğrulaması |
| WP12.03 | Target/silicon revision/profile guard |
| WP12.04 | A/B slot yönetimi |
| WP12.05 | Maintenance barrier |
| WP12.06 | RMT/I2S/DMA quiescence |
| WP12.07 | Pending image sağlık testi (WAN/broker zorunlu değil) |
| WP12.08 | Image-valid/data-selector ayrı commit |
| WP12.09 | Eski uyumlu veri nesli |
| WP12.10 | Eligible rollback |
| WP12.11 | Kablolu recovery (yetkili) |
| WP12.12 | Yanlış/bozuk firmware negatif fixtures |
| WP12.13 | Güç kesintisi ve reset sınırı testleri |
| WP12.14 | Release provenance ve signing key isolation |
| WP12.15 | OTA sonrası HA kimliği, eski discovery ve migration |

## WP13 — Entegre ürün yeterliliği
Aşama: G3. Ön koşullar: WP05, WP06, WP07, WP09, WP10, WP11, WP12.
Başlangıç: Bileşenler için gereken uygulama/kanıtlar hazır; WP01–12 ilgili tüm çıkışlar, fiziksel erişim/izin ve araçlar. Planlama/host testleri daha erken.
Çıkış: İki hedefte tüm uygulanabilir P0 A/E/HA/C/T/HW ve uzman kapıları, A20/A28/A27, eş WLED, 24h soak ve mevcut daha ileri release soak/power-cut koşulları; lisans/trust ve gerçek CI, owner release izni ayrı.
Ana özellikler: —. Kapsam reddi: —. Ana A kapıları: A25, A27, A28. Ana riskler: R27.
| Görev | Çıktı/iş |
|---|---|
| WP13.01 | Entegre release aday build/provenance ve signed size |
| WP13.02 | Target parity/schema/catalogue/UI hash |
| WP13.03 | 100/150/300 LED ve 300/60 nominal deadline |
| WP13.04 | RMT waveform ve optik/elektriksel güvenlik |
| WP13.05 | DSP oracle, p99 ve ses-ışık p95 |
| WP13.06 | Wi-Fi/web/HA/TLS/reconnect mixed stress |
| WP13.07 | Heap/DMA/stack/CPU peak ve no-frame-allocation |
| WP13.08 | Güvenlik, privacy ve negatif API/HA |
| WP13.09 | Persistence/OTA power-cut ve eligible recovery |
| WP13.10 | 1h stress/24h soak, ayrıca geçerli pre-RC/RC süreleri |
| WP13.11 | Eş WLED A27/E11 iki cihazda, önceden eşik/workload |
| WP13.12 | T01–08 nihai aday promotion, tek SDK lock |
| WP13.13 | Tüm uygulanabilir A/E/HA/C/T/HW ve uzman kapı ledger |
| WP13.14 | Release readiness, residual risks, kullanıcı izni olmadan publish yok |

## WP14 — Gelişmiş premium özellikler
Aşama: G4. Ön koşullar: WP13.
Başlangıç: G3 P0 kabulünden sonra, her özelliğin demand/resource/safety/owner koşulları. Ek donanım veya çıkış zorunlu değil.
Çıkış: Kabul edilen P1 kapsamı her iki hedefte ilgili A/E/HA kapıları ve P0 regresyonu; talep/ölçüm gerektiren F24/F25 ayrı onay.
Ana özellikler: F18, F19, F20, F22, F24, F25, F26, F34, F35, F44, F46, F51. Kapsam reddi: F36. Ana A kapıları: A17, A18, A19. Ana riskler: R13, R14.
| Görev | Çıktı/iş |
|---|---|
| WP14.01 | DDP opt-in bounded lease |
| WP14.02 | Statik WLED preset import/dry run/undo |
| WP14.03 | Sınırlı WLED JSON adapter; kimlik taklidi yok |
| WP14.04 | Crossfade ve curated palette |
| WP14.05 | İsteğe bağlı INA226/NTC fizibilite (donanım zorunluluğu yok) |
| WP14.06 | Ek 1D çıkış yalnız talep ve ölçüm (F25) |
| WP14.07 | Gelişmiş parçacık/noise ve Composer |
| WP14.08 | Ölçüme bağlı adaptif kalite/enerji |
| WP14.09 | Signature/deterministic generative scenes |
| WP14.10 | Yerel koşullu otomasyon |
| WP14.11 | Versioned effect SDK metadata |
| WP14.12 | Bounded 1D preset playlist |
| WP14.13 | Gelişmiş HA entity'leri, güvenli transition/admin scopes |
| WP14.14 | P1 parity, admission, safety ve regresyon |

## WP15 — Effect Studio ve ileri entegrasyonlar
Aşama: G5. Ön koşullar: WP13, WP14.
Başlangıç: G3 kabulü ve ilgili WP14 primitives; bütün P1 bitişi gerekmez. P2/P3 ayrı fizibilite/admission; F42 P3.
Çıkış: Typed bounded 1D graph/Studio/timeline ve onaylanan P2 deneyleri için maliyet/doğruluk/security/UX; P3 yalnız fizibilite; native HA isteğe bağlı, HA24 migration test.
Ana özellikler: F27, F29, F30, F31, F32, F33, F41, F42. Kapsam reddi: —. Ana A kapıları: A22, A23, A24. Ana riskler: R21.
| Görev | Çıktı/iş |
|---|---|
| WP15.01 | Typed 1D DAG graph ve kaynak admission |
| WP15.02 | Görsel Effect Studio, katman/palet/audio mapping |
| WP15.03 | Timeline/keyframe |
| WP15.04 | Tempo/BPM/beat confidence ve gerçek corpus |
| WP15.05 | Authenticated audio feature sync (PCM yok) |
| WP15.06 | Multi-device groups, stale clock/epoch |
| WP15.07 | Temporal dithering/flicker/power validation |
| WP15.08 | Art-Net/E1.31 talep ve güvenli profile fizibilitesi |
| WP15.09 | Native brokerless HA, pairing/discovery ve HA24 migration |
| WP15.10 | Sürümlü data-only efekt export/import |
| WP15.11 | Matter-over-Wi-Fi P3 fizibilite, scope değişimi yok |
| WP15.12 | P2/P3 ilgili kapılar ve P0/P1 regresyon |

## WP16 — Sürdürülebilir bakım ve sürüm yönetimi
Aşama: Sürekli. Ön koşullar: WP01.
Başlangıç: WP01 ile yönetişim başlar; yayın sonrası bakım tekrar eden görevler.
Çıkış: Sürekli paket; her maintenance increment kanıtla ayrı kapanır, pakete sahte DONE verilmez.
Ana özellikler: —. Kapsam reddi: —. Ana A kapıları: —. Ana riskler: —.
| Görev | Çıktı/iş |
|---|---|
| WP16.01 | SDK lifecycle ve vulnerability review |
| WP16.02 | Lisans/SBOM/provenance güncellemesi |
| WP16.03 | Geriye uyumluluk/API deprecation |
| WP16.04 | Preset schema/migration ve backup/recovery drill |
| WP16.05 | HA/broker sürüm desteği |
| WP16.06 | Performans/golden baseline history |
| WP16.07 | Teknik borç ve risk takibi |
| WP16.08 | Release/support lifetime ve güvenlik müdahale politikası |
| WP16.09 | Kullanıcı belgeleri ve lokalizasyon |
| WP16.10 | Etki analizi, regression ve yetkili release |

## Ortak uygulama ayrıntıları
- WP03: 15 grup/32 bağımlılık aynen [policy](../architecture/dependency-policy.json); 32 mantıksal sorumluluk ayrı task veya buffer değil. Gerçek source guard + CI ihlal fixture'ı; host reference ve SDK/HIL farklı kanıt.
- WP06: temsilî 15 aday (nihai ID/katalog değil): Solid, Gradient, Breathing, Rainbow Flow, Color Wave, Scanner, Chase, Twinkle, Fire, Noise Flow, Aurora Borealis, Living Ember, VU Meter, Spectrum, Bass Pulse. Signature/ileri fizik prototipleri P0 kapsamını büyütmez; [efekt vizyonu](../research/LUMA_EFFECT_ENGINE_VISION.md) ve registry esas. 100 aday ve Signature korunur, kota değil.
- WP09: Dashboard, Effects, Colors/Palettes, Audio, Presets/Scenes, Automations, Integrations, Settings, Diagnostics, Update/Recovery; metadata driven, same compressed assets, local/offline.
- WP10: HA01–34, HA24 P2; transition/flash doğrulanmamış P0 ilan edilmez; stable ID, Manual preset ve no hidden ON, QoS1 exactly-once değil.
- WP13: uygulanabilir tüm P0 testleri ve uzman kapıları; ayrı DEV-01/02 evidence; T01–08 gerçek finalist; A27/E11 matched comparison ve A28 zorunlu. [DoD](../architecture/DEFINITION_OF_DONE.md) tüm uygulanabilir maddeler.
- WP14/15: ek 1D çıkış ve ölçüm sensörü F24/F25 yalnız talep, ölçüm ve ayrı donanım kararı; F41 deferred, F42 yalnız P3 fizibilite. Native HA P2; ileri HA P1. X özellikleri hiçbir pakette geliştirilecek iş değil, reddetme/negatif test sorumluluğu.
