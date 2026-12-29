# LUMA — Ana iş planı ve geliştirme yol haritası

2026-12-13 · Kullanıcı onaylı iş planı · Başlangıç main: `d6d2bfa3a5e806b286452d76dfb66a5087995b71`. İlk planlama kaydı; 2026-12-13 itibarıyla B01 kapsamında geliştirme/build yetkisi verilmiştir. Donanım/release ve diğer ayrı izinler saklıdır.

## Amaç ve karar otoritesi
Araştırmadan kanıta dayalı geliştirmeye geçiş için G0–G5 altında iş paketleri. [AGENTS](../../AGENTS.md), [karar otoritesi](../architecture/DECISION_AUTHORITY.md), [mimari anayasa](../architecture/ARCHITECTURE_CONSTITUTION.md), [teknoloji](../architecture/TECHNOLOGY_STACK.md), [SDK yeterliliği](../architecture/TOOLCHAIN_QUALIFICATION.md), [çift platform baseline](../research/DUAL_PLATFORM_BASELINE.md), [bütçe](../research/DUAL_RESOURCE_BUDGET.md), [roadmap](../research/DEVELOPMENT_ROADMAP.md) ve [DoD](../architecture/DEFINITION_OF_DONE.md) bağlayıcıdır. Plan onların yerine geçmez. 92 araştırma, F01–51, A01–30, E01–11, HA01–34, C01–06, T01–08, R01–38 ve uzman H/V/N/UX/G vb. kapıları korunur.

Tek yerel ürün: DEV-01 HW-394 ESP32-D0WD-V3 rev3.1 ve DEV-02 ESP32-D0WD-V3 rev3.0 (owner esptool 2026-12-17; [ADR0080](../adr/0080-corrected-two-esp32-reference-boards.md)), 4MiB her biri. Aynı C++20 core/katalog/schema/UI ve sürüm; ayrı doğru imaj/profil, no Full/Lite, PSRAM/FPU/ikinci çekirdek zorunlu değil. 1D WS2812B + INMP441, güvenli yerel web, HA MQTT Discovery ışık/preset P0 opt-in, broker/WAN bağımsız core. SDK6.1.1/Picolibc/ESP-DSP1.8.2 öncelikli aday; 5.5.6/Newlib karşılaştırma/geri dönüş, tek ortak nihai lock. Güvenli OTA, eş WLED ve kaynak kanıtı zorunlu; sayı veya özellik uğruna kalite kapısı gevşetilmez.

## Aşamalar
| Gate | Plan |
|---|---|
| G0 | Araştırma/karar belgeleri teslim; fiziksel doğrulama değil |
| G1 | WP01, WP02 aday/erken derleme planı, WP04 tehdit/trust başlangıcı |
| G2a | WP02/03 host ve iki hedef iskeleti, sözleşmeler, gerçek guard/CI; WP08 host |
| G2b | WP05 ayrı HWDiag ve güvenli donanım doğrulaması |
| G2c | WP06/07/09/10/11 temel ürün, WP08 kalıcılık |
| G2d | WP04/08/10/12 güvenli yaşam döngüsü ve bütünleşme |
| G3 | WP13 iki hedefte tüm uygulanabilir P0 kapıları, A20/A28/A27, release aday yeterliliği |
| G4 | WP14 premium P1; ayrı admission, no P0 regression |
| G5 | WP15 P2/P3; bounded 1D Studio ve isteğe bağlı native HA |
| Sürekli | WP16 bakım/yönetişim, WP01 ile başlar |

| Paket | Alan | Ön koşul (minimum ilgili teslim) |
|---|---|---|
| WP01 | Mühendislik hazırlığı ve proje yönetimi | — |
| WP02 | SDK, build sistemi ve bağımlılıklar | WP01 |
| WP03 | Modüler çekirdek, sözleşmeler, CI ve Virtual Luma | WP01, WP02 |
| WP04 | Güvenlik ve güven altyapısı | WP01, WP02, WP03 |
| WP05 | HWDiag ve fiziksel kart doğrulaması | WP01 |
| WP06 | LED, renk, render ve efekt motoru | WP02, WP03 |
| WP07 | INMP441, DSP ve ses modülasyonu | WP02, WP03 |
| WP08 | Depolama, preset ve sahne yönetimi | WP03, WP04 |
| WP09 | Web uygulaması ve yerel API | WP04, WP06, WP08 |
| WP10 | MQTT ve Home Assistant | WP04, WP06, WP08 |
| WP11 | Otomasyon ve tanılama | WP03, WP08 |
| WP12 | OTA, recovery ve güvenli yaşam döngüsü | WP02, WP04, WP08 |
| WP13 | Entegre ürün yeterliliği | WP05, WP06, WP07, WP09, WP10, WP11, WP12 |
| WP14 | Gelişmiş premium özellikler | WP13 |
| WP15 | Effect Studio ve ileri entegrasyonlar | WP13, WP14 |
| WP16 | Sürdürülebilir bakım ve sürüm yönetimi | WP01 |

Bağımlılık DAG'i başlangıç/uygulama için gereken sözleşme veya minimum teslimi gösterir, bütün paketin DONE olmasını şart koşmaz. WP04 güvenlik tasarımı G1'de, WP05 pasif envanter WP01 ile, host port/fixture geliştirme bağımsız ilerleyebilir. WP05 tanılama build WP02; WP06/07 fiziksel kullanım WP05 doğrulanmış pin/lot ve ayrı izin, mic WP04 yerel izin; WP09 audio WP07, WP10/12 gerçek entegrasyon WP06/07/08/09, WP11 güvenli kontrol WP04. WP13 tüm ilgili WP01–12 çıkış/kanıtları gerektirir; WP02 nihai SDK promotion WP13 kanıtına bağlıdır, erken build lock ile karıştırılmaz. WP15 ilgili WP14 primitives yeterli, bütün P1 zorunlu değil. Bu aşama interlock'ları DAG'de paket bitiş kenarı olarak gösterilmez, aksi halde yapay döngü oluşur.

## Ortak yeterlilik hedefleri (ölçüm değil)
| Ölçüt | Korunan hedef |
|---|---|
| Flash | 4 MiB; 2×1792 KiB A/B slot adayı; signed+padded ≤1559756 B |
| Heap | Post-peak internal ≥40 KiB; general largest ≥24 KiB |
| DMA/stack | DMA largest ≥1,25×sonraki hizalı tahsis; stack ≥max(%25,512 B) |
| Render | 100/150/300 LED; 300/60 Hz nominal, <0,1% misses; ≥55 yalnız açık degraded |
| DSP | p99 ≤3ms; ses-ışık p95 ≤100ms; mean audio ≤%15 bir core aday |
| UI | gzip ilk ≤48 KiB, toplam ≤96 KiB, recovery ≤12 KiB (toplama dahil) |
| Preview | 32 RGB örneği ×5Hz, bir ortak abone ilk aday |
| Kararlılık | 1h stress + 24h soak; mevcut geçerli pre-RC/RC uzun soak gereksinimleri ayrıca |
| Hot path | Dinamik tahsis yok; bounded work, no network/storage/JSON |

[Dual bütçe](../research/DUAL_RESOURCE_BUDGET.md) ve [test planı](../research/DUAL_PLATFORM_TEST_PLAN.md) sayısal ve metodolojik kaynaktır; daha sıkı uygulanabilir şartlar korunur. 128 KiB ön alan, 2×1792 KiB slot, 320 KiB data, 64 KiB rezerv analitik aday; gerçek generator/header/imza/hizalama şart. 24k/N512/H256 → 93,75 featureHz, 21,33ms window, 46,875Hz bin; 31752 B ses rezervi aday, gerçek backend ölçülmeli. RMT 1,30µs/bit+350µs örneği: 300 LED 9,71ms salt seri aktarım, 16,667ms 60Hz periyodunda 6,957ms teorik boşluk; fiziksel kapasite iddiası değil. İki hedefte ayrı gerçek ölçüm, nominal SRAM heap değildir. WLED A/B predeclared equivalent settings, 3 tekrar ≥10dk/iş yükü ve ayrı soak; no superiority without evidence.

## Uygulama sırası ve çalışma döngüsü
1. WP01 plan/erişim/izin ve izlenebilirlik; blocker envanteri.
2. Yetkili WP02 çift hedef iskeleti ve karşılaştırma adayları; ilk gerçek derleme, nihai release lock değil.
3. WP03 port, guard/CI, State/Resource, Virtual Luma; WP04 trust ve WP05 güvenli HWDiag paralel.
4. WP06/07 temel görsel/ses motorları; WP08 veri nesli ve migration; WP09/10 web/HA; WP11 timer/diagnostics; WP12 OTA/recovery.
5. WP13 bütünleşik kanıt, release izni ve sonra WP14/15; WP16 sürekli.

Her bütünleşik teslim: current HEAD+AGENTS+ilgili sözleşme → ilgili hazır görevler ve etki/risk/DoR → tasarım ve test fixture → yetkili uygulama → gerçek uygulanabilir test/karşıt senaryo → düzelt/etkilenen testleri tekrarla → DoD/kanıt ve yetkili kayıtların güncellenmesi → commit ve uzak ref doğrulaması. Her değişiklik etki analizine tabidir; engel/risk/karar kayıtları yalnız etkilenmişse güncellenir. Bağımsız iş varsa fiziksel engel bütün çalışmayı durdurmaz; sonsuz döngü veya sahte PASS yok. İzin/erişim/fiziksel işlem için gerekli olduğunda kullanıcıya dön.

2026-12-14: [ADR 0006](../adr/0006-focused-development-execution.md) governs execution method: continuous core improvement, early memory optimization and host-test emphasis retained; coherent increments, conservative risk-based regression, lean records and independent parallel work under the existing DAG adopted. All DoD, evidence and product gates remain unchanged.

## Yönetim ve GitHub
[İş paketleri](WORK_PACKAGES.md), [machine plan](work-packages.json) (yapısal görev/dependency/owner otoritesi), [izlenebilirlik](TRACEABILITY_MATRIX.md), [ilerleme](PROGRESS.md) (durum otoritesi), [engeller](BLOCKERS.md), [kanıt indeksi](../validation/EVIDENCE_INDEX.md). Karar/risk/threshold kaynakları yukarıdaki belgeler; plan kopyaları yeni bağlayıcı sayılmaz. GitHub merkezi, kısa ömürlü feat/wp03-state-owner, fix/, test/, docs/, experiment/ dalları, bütünleşik ve incelenebilir PR; main doğrulanmış, force push yok. Gerçek branch protection/checks ayrı yetki ve kanıt ister. Eş zamanlı işler farklı görev/owner, ortak sözleşme değişikliği ADR/etki ve güncel HEAD, conflict resolve; hiçbir ajan ortak dosyayı stale overwrite etmez. Doküman planı doğrudan main'e yetkili kayıt, ileride code branch/PR önerisi.

Görev sohbetleri gerektiğinde açılır: Project Management WP01/16; Build & Toolchain WP02; Core & Architecture WP03; Security & Recovery WP04/12; Hardware & Diagnostics WP05; Graphics & Effects WP06/14; Audio & DSP WP07; Storage & State WP08; Web Application WP09; Home Assistant & Network WP10; Automation/Diagnostics WP11 (Core/Network ile); Quality Engineering WP13; Product Development WP14/15/16. Aynı kaynak otoritesi ve durum kaydı, görev sahipliği atanmış kişi değildir. Kullanıcı lisans/scope, ilk üretim/build yetkisi, fiziksel bağlantı/backup/flash/erase/eFuse/provisioning/enerjilendirme ve release için gerekli olduğunda açık onay verir. Geliştirme yetkisi bu plan onayından türetilmez.

## Kilometre taşları ve bakım
Önerilen iç sürümler: 0.1.0-dev build/mimari, 0.2.0-dev state/resource, 0.3.0-dev LED/renk, 0.4.0-dev audio/DSP, 0.5.0-dev web, 0.6.0-dev HA/storage, 0.7.0-dev güvenlik/OTA, 0.9.0-alpha P0 bütünlüğü, 1.0.0-beta.1 yeterlilik, 1.0.0-rc.1 sürüm adayı, 1.0.0 tüm kabul ve yayın izni. Bunlar tag/release değildir, zorunlu takvim değildir. Sürüm/SDK/ID/schema bağımsız versioning; destek ömrü, CVE müdahalesi, deprecation ve recovery drill public release öncesinde hak sahibiyle kesinleştirilecek. Teknik borç, resource ledger, performance history, license/provenance, regression ve kanıt kayıtları hafif Markdown/JSON ile; ayrı ağır yönetim sistemi şart değil.

## Plan denetimi
16 paket, 225 alt görev; 13 temel paket/31 temel kenar, tüm DAG 35 kenar; 51 F-ID (21 P0, 12 P1, 7 P2, 1 P3, 10 X ret sahibi), 30 A ve 38 R için birer ana sorumlu paket. 10/10 karşı örnek reddedildi. Bu yapı denetimi, hedef veya ürün yeterliliği değildir. [Kanıt](../validation/EVIDENCE_INDEX.md).
