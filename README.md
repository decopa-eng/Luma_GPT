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

- [Hazırlık planı](review/preparation/README.md), [STATE](review/preparation/STATE.json), [devir](review/preparation/HANDOFF.md)
- [P01](review/preparation/rounds/P01.md), [P02](review/preparation/rounds/P02.md), [P03](review/preparation/rounds/P03.md), [P04](review/preparation/rounds/P04.md), [P05](review/preparation/rounds/P05.md), [P06](review/preparation/rounds/P06.md), [P07](review/preparation/rounds/P07.md), [P08](review/preparation/rounds/P08.md), [P09](review/preparation/rounds/P09.md)
- [Immutable baseline](review/baseline/manifest.json), [sabit kapsam](review/baseline/SCOPE.json), [upstream delta](review/delta/STATE.json)
- [Exact candidate plan](review/execution-candidate/INDEX.json), [forecast](review/execution-candidate/FORECAST.json), [candidate STATE](review/execution/STATE.json), [ledger contract](review/execution/CONTRACT.md), [atomic handoff](review/execution/HANDOFF-PROTOCOL.md)
- [Acceptance](review/acceptance/CONTRACT.md), [deliverables](review/acceptance/DELIVERABLES.json), [authority](review/dependencies/AUTHORITY.md), [automation](review/automation/PROTOCOL.md), [CI policy](review/automation/POLICY.json), [rehearsal](review/automation/REHEARSAL.md)

P09 tamamlandı (9/10), P10 sıradaki. 1761 aday görev; final count P10. 13 gerçek bulgu korunuyor. Tüm gerçek yürütme PAUSED.
