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

## Aktif çalışma: LGRP-004 (FROZEN_ACCEPTED)

- [Nihai kabul P10](review/preparation/rounds/P10.md), [10/10 hazırlık](review/preparation/STATE.json), [FREEZE](review/execution/FREEZE.json)
- **[Canlı yürütme STATE](review/execution/STATE.json) · [Aktif ajan devri](review/execution/HANDOFF.md)**
- [Exact 1761-unit plan](review/execution-candidate/INDEX.json), [forecast](review/execution-candidate/FORECAST.json), [ledger](review/execution/CONTRACT.md), [atomic handoff](review/execution/HANDOFF-PROTOCOL.md)
- [Frozen baseline](review/baseline/SCOPE.json), [separate upstream delta](review/delta/STATE.json), [acceptance](review/acceptance/CONTRACT.md), [deliverables](review/acceptance/DELIVERABLES.json), [automation](review/automation/PROTOCOL.md), [CI policy](review/automation/POLICY.json)

Initial execution READY, 0/1761; first R3-0001. Current progress from live STATE only. Preparation complete; semantic work separate. Frozen plan exact successful units, actual retries separate; product tests NOT_RUN. Main Luma never written.
