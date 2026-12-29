# LUMA_GPT — bağımsız mühendislik çalışma alanı

Bu depo, proje sahibinin 2026-12-29 tarihinde ayırdığı LUMA inceleme, teknik bilgi birikimi ve gelecekteki geliştirme hazırlığı alanıdır. Ürün kaynak otoritesi [decopa-eng/Luma](https://github.com/decopa-eng/Luma) olarak kalır. Bu depo ürün fork'u veya resmi kabul kaydı değildir.

## Başlangıç kapsamı

- İnceleme referansı: Luma geliştirme dalı `docs/wp01-execution-readiness`, commit `c58c97656f242bb959449073ae957992fd2adf31`.
- Karşılaştırma: `main` / `788281d82736f1366e82716bc2c2ded674fb725a`; bağımsız MQTT doğrulama dalı `validation/ev103-independent-ack-repair` / `7c18c0d3d34b9cc0cfd217d7f6e8f60876510c7a`.
- Yerel arşivlerin tamamı mekanik olarak okunabilir ve CRC kontrolünden geçti; tam satır bazlı anlamsal denetim henüz bitmedi.
- Önceki kanıt kayıtları yeni test çalıştırması sayılmaz. Kaynak kodu, tasarım hedefi, host kanıtı, native derleme ve fiziksel ürün kabulü ayrı sınıflardır.

## Çalışma ilkesi

Her bulgu sabit kaynak revizyonu, dosya/konum, kanıt sınıfı, açık belirsizlik ve önerilen sonraki adımla kaydedilir. Güncel Luma HEAD'i geliştirme öncesinde yeniden doğrulanır. Gereksiz test ve belge tekrarı yok; doğrulanmamış iş kapatılmaz. Ana Luma deposuna bu kayıt işlemi kapsamında değişiklik yapılmaz. Cihaz yazma/enerjilendirme ve release işlemleri ayrı yetki ve güvenlik kapıları gerektirir.

## Başvuru dizini

- [Güncel durum ve inceleme referansı](CURRENT.md)
- [Bağlayıcı çalışma ilkeleri](AGENTS.md)
- [Ürün ve mimari](docs/PRODUCT-ARCHITECTURE.md)
- [İnceleme kapsamı](docs/REVIEW-COVERAGE.md)
- [13 açık bulgu](docs/FINDINGS.md)
- [Devam planı](docs/NEXT-STEPS.md)
- [Makine okunabilir snapshot](records/snapshot-2026-12-29.json)

## Aktif çalışma: LGRP-PREP-10 (hazırlık)

- [Hazırlık planı ve kuralları](review/preparation/README.md)
- [Güncel hazırlık STATE](review/preparation/STATE.json), [devir](review/preparation/HANDOFF.md)
- [P01 kaynak aktarım](review/preparation/rounds/P01.md), [P02 kapsam denetimi](review/preparation/rounds/P02.md)
- [Immutable baseline](review/baseline/manifest.json), [doğrulanmış kapsam](review/baseline/SCOPE.json), [dev](sources/LB-2026-12-29-01/dev/), [main](sources/LB-2026-12-29-01/main/), [validation](sources/LB-2026-12-29-01/validation/)
- [Kaynak erişimi](review/SOURCE-ACCESS.md), [Upstream delta](review/delta/STATE.json)
- [Önceki provisional plan](review/WORK-PLAN.md), [anlamsal STATE](review/STATE.json) — PAUSED, P10 öncesi yürütme yok.

P02 tamamlandı (2/10), P03 sıradaki. Frozen kaynaklar ana Luma'nın canlı gelişmesinden ayrı. 13 bulgu korunuyor.
