# LUMA_GPT — canlı devir kaydı

Plan: LGRP-001. Durum: READY. İlk iş: **R0001** ( root ), [plan shard](plan/R0001-R0012.json).

Bu deponun [CURRENT.md](../CURRENT.md), [AGENTS.md](../AGENTS.md), [STATE.json](STATE.json), [plan](plan/INDEX.json), [kaynak indeksini](index/INDEX.json) ve [FINDINGS](../docs/FINDINGS.md) oku. Önceki bilgi özetleri resmi tamamlanma kanıtı değildir.

- Kapanan: 0/401; kaynak kapsamı 0/669 benzersiz blob. Önceki 13 bulgu korunur.
- İlk paketin girdi aralıkları: `AGENTS.md` [0,5972); `README.md` [0,3382); `research/README.md` [0,167).
- Sabit kaynak SHA'ları STATE.json içinde. Upstream HEAD değişirse mevcut planı sessizce kaydırma; fark indeksini ayrı revizyon olarak kaydet, etkilenmiş kapsamı tekrar aç, aynı blob'u yeniden okuma.
- Bir tur = bir paket; yalnız gerçekten okunan aralıklar kanıt olarak kaydedilir. Tamamlanmazsa PARTIAL/BLOCKED, checkpoint ve sonraki okunacak slice ile bırakılır.
- Devralan ajan yeni commit'i ve STATE'i okur; aktif paket varsa var olan checkpoint'i doğrular ve yalnız kalan işi sürdürür. CAS expected HEAD ile yaz; çakışmada yeniden oku, force push yok.
- Bu tur yalnız indeks/plan hazırlığı; test veya ürün değişikliği yok. Fiziksel işlem/release yok.
