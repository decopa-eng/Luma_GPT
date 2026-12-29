# Luma — WLED araştırma arşivi

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.

Tarih: 2026-12-12. Hedef: ESP32 + WS2812B tabanlı Luma projesinin araştırma ve tasarım referansı.

| Belge | Kapsam |
|---|---|
| [01 — WLED genel değerlendirme](01-wled-overview.md) | Sürümler, ekosistem, geliştirme ve lisans |
| [02 — Kaynak mimarisi](02-wled-source-architecture.md) | Başlangıç, render, segmentler, bellek, API, kalıcılık |
| [03 — Güvenlik ve hata denetimi](03-wled-security-reliability.md) | Kaynak bulguları, düzeltme yaklaşımı ve testler |
| [04 — Efekt ve usermod](04-wled-effects-usermods.md) | Kayıt, metadata, efekt belleği, örnekler, build |
| [05 — Donanım](05-wled-hardware.md) | MCU, GPIO, sürücü, LED tipleri, güç, bellek ve FPS |
| [06 — Luma çıkarımları](06-luma-design-directions.md) | Önerilen mimari, öncelikler, karar ve test kapıları |
| [07 — İlişkili GitHub projeleri](07-wled-related-projects.md) | Resmî WLED deposu dışında incelenen 11 proje; özgün rapor içeriği korunmuştur |

| [08–17 — Firmware, mimari ve performans](08-17-firmware-architecture-performance.md) | Firmware, mimari ve performans; kaynak temelli rapor, ürün doğrulaması ayrı |
| [18–27 — Renk bilimi ve efekt motoru](18-27-effects-color-rendering.md) | Renk bilimi ve efekt motoru; kaynak temelli rapor, ürün doğrulaması ayrı |
| [28–37 — UI/UX ve web](28-37-ui-ux-web-application.md) | UI/UX ve web; kaynak temelli rapor, ürün doğrulaması ayrı |
| [38–47 — Ağ ve otomasyon](38-47-network-automation-integrations.md) | Ağ ve otomasyon; kaynak temelli rapor, ürün doğrulaması ayrı |
| [48–57 — Elektronik ve donanım](48-57-hardware-electronics.md) | Elektronik ve donanım; kaynak temelli rapor, ürün doğrulaması ayrı |
| [58–67 — Güvenlik ve kalite](58-67-security-reliability-quality.md) | Güvenlik ve kalite; kaynak temelli rapor, ürün doğrulaması ayrı |
| [68–75 — Ürün stratejisi ve inovasyon](68-75-product-strategy-innovation.md) | Ürün stratejisi ve inovasyon; kaynak temelli rapor, ürün doğrulaması ayrı |
| [76 — Eleştirel çapraz teknik denetim](76-independent-technical-audit.md) | Eleştirel çapraz teknik denetim; kaynak temelli rapor, ürün doğrulaması ayrı |
| [77 — Koşullu nihai tasarım baseline](77-LUMA-MASTER-BLUEPRINT.md) | Koşullu nihai tasarım baseline; kaynak temelli rapor, ürün doğrulaması ayrı |
| [78–92 — INMP441 I2S DSP](78-92-inmp441-i2s-dsp-audio-reactive.md) | INMP441 I2S DSP; kaynak temelli rapor, ürün doğrulaması ayrı |

## Güncel bağlayıcı tasarım — V5 / iki eşit referans platformu
- [Ana vizyon, gereksinimler ve ortak HAL](DUAL_PLATFORM_BASELINE.md)
- [Donanım envanteri ve yetenekler](REFERENCE_HARDWARE.json)
- [25 ortak ürün yeteneği / özellik eşitliği](PLATFORM_PARITY.md)
- [01–92 denetim ve uyarlama matrisi](DUAL_RESEARCH_AUDIT.md)
- [Flash, SRAM, CPU, LED, DSP ve web bütçeleri](DUAL_RESOURCE_BUDGET.md)
- [Ortak 4MiB bölümleme adayı](DUAL_PARTITIONS_CANDIDATE.csv)
- [HWDiag, WLED karşılaştırması ve iki hedefli test planı](DUAL_PLATFORM_TEST_PLAN.md)
- [ADR ve değişiklik kaydı](ARCHITECTURE_DECISIONS.md)
- [Çalıştırılmış host referans modelleri](DUAL_PLATFORM_MODEL_RESULTS.md)

DEV-01 ve DEV-02 eşit birinci sınıf; tek ürün/kod/UI, ayrı işlemci hedeflerine derlenmiş imajlar. 4MiB, no PSRAM/FPU/dual-core requirement, 1D WS2812B, INMP441 both. No S3, hardware tier, matrix/2D/3D. Both qualification gates required. Historical 01–76 and 78–92 source evidence retained; V5 overrides conflicting older proposals. 77 points to V5. All real target/product tests NOT RUN.

### Historical V4 single-board design (not active)
- [V4 HW394 baseline](HW394_BASELINE.md)
- [V4 crosswalk](HW394_RESEARCH_CROSSWALK.md)
- [V4 profile](HW394_PROFILE.json)
- [V4 CSV](HW394_PARTITIONS_CANDIDATE.csv)
- [V4 checks](HW394_DESIGN_CHECKS.md)

## Sentez kayıtları
- [Özellik kararları](FEATURE_DECISIONS.md)
- [Riskler](RISK_REGISTER.md)
- [Kabul kriterleri](ACCEPTANCE_CRITERIA.md)
- [Geliştirme yol haritası](DEVELOPMENT_ROADMAP.md)

**Durum V5:** 01–92 arşiv kapsamı tam; her numara çift hedef denetim matrisinde mevcut. Tüm uzman raporları tarihsel kanıttır, V5 aktif. Tüm uzman raporları korunmuştur. 76 bağımsız insan denetimi değildir; 77 üretim onayı değildir. Fiziksel/deneysel yeterlilik, SDK build, gerçek güvenlik ve ürün karşılaştırmaları NOT RUN. 01–07 erken arşiv sınırları aşağıda korunur; sonraki raporların kendi kanıt/kapanış bölümleri geçerlidir.

## Kanıt ve kapsam
- Tarihsel kaynak referansı: [WLED v16.0.1](https://github.com/wled/WLED/tree/v16.0.1); ayrıca ilgili main dosyaları incelendi. Main hareketli bir ref'tir; farklı incelemelerde farklı snapshot'lar alınmış olabilir.
- Bu belgeler erişilebilir sohbet raporlarının teknik içeriğinin yeniden düzenlenmiş Markdown arşividir; sohbetlerin kelimesi kelimesine dökümü veya bütün ham araç çıktıları değildir. İnteraktif arayüzler formül, tablo ve açıklama olarak aktarılmıştır.
- Kaynak düzeyinde inceleme yapılmıştır; derleme, cihaz testi, dinamik fuzzing, elektrik ölçümü, exploit doğrulaması veya bağımlılıkların eksiksiz denetimi yapılmamıştır.
- Öneriler Luma'da uygulanmış özellikler değildir. Başka sohbetlerin tam metinlerine erişim yoktur; mevcut ayrı ekosistem raporu korunmuştur. Sayısal sınırlar sürüme/derlemeye özgüdür; lisanslar ve CVE iddiaları bağımsız olarak teyit edilmelidir.

## Güncel efekt ürün vizyonu
- [Luma Effect Engine, Composer, Signature, Effect Studio](LUMA_EFFECT_ENGINE_VISION.md): kullanıcı onaylı 18–27 sentezi; 100 aday, ortak katalog, E01–E11; V5 genel donanım ve güvenlik kapıları ile birlikte uygulanır.

## LMA 2.0
[16 architecture documents, index and machine policy](../architecture/README.md) · [ADR 0001](../adr/0001-lma2-modular-architecture-ha-p0.md). F21/A20 P0, all 01–92 source evidence retained.

## 2026-12-13 karar çapraz denetimi
[Current decision authority](../architecture/DECISION_AUTHORITY.md) and [audit](../architecture/DECISION_AUDIT_2026-12-13.md). The numbered source evidence remains historical. F21/A20 P0, A27 required for final owner quality acceptance. V5/LMA architecture and budgets not rewritten by historical proposals.

## Uygulama iş planı
[Master Work Plan](../planning/MASTER_WORK_PLAN.md) · [Traceability](../planning/TRACEABILITY_MATRIX.md) · [Evidence index](../validation/EVIDENCE_INDEX.md). 01–92 araştırma dosyaları değişmedi; planlama ve ürün yeterliliği ayrı.
