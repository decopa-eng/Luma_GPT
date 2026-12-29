# Kademeli LUMA öğrenme planı — LGRP-001

Bu plan kullanıcı talebiyle tüm canlı upstream Luma dosyaları için oluşturuldu. Sabit snapshot: üç dal, 1086 dosya yolu/sürüm, 669 benzersiz Git blob, 7559471 benzersiz byte. 417 yinelenen blob referansı; aynı hash'e sahip içerik bir kez anlamsal okunur, tüm yol/dal takma adları [indekste](index/INDEX.json) korunur. Yerel ZIP'ler commit, dosya sayısı, byte toplamı ve sıralı yol/Git blob SHA1/byte/mode envanter FNV-1a64 fingerprint'iyle canlı ağaçla eşleşti; bu kriptografik eşitlik kanıtı değildir, her slice ayrıca Git blob SHA1 ile doğrulanır. Tüm kaynaklar UTF-8; en uzun gözlenen LF satırı 3985 byte.

## Sıra ve iş yükü

| Aşama | Konu | Tur aralığı | Tur | Blob |
|---|---|---|---:|---:|
| 01 | Yönetim, ürün hedefleri ve güncel referans belgeleri | R0001–R0015 | 15 | 19 |
| 02 | Mimari sözleşmeler ve ADR kararları | R0016–R0048 | 33 | 105 |
| 03 | Firmware bileşenleri: contracts, domain, resources, control, effects, render, audio, platform, network, storage, lifecycle | R0049–R0072 | 24 | 64 |
| 04 | Uygulama çekirdeği ve çalışma zamanı entegrasyonu | R0073–R0091 | 19 | 35 |
| 05 | Derleme, SDK, yeterlilik araçları ve CI | R0092–R0124 | 33 | 51 |
| 06 | Birim, entegrasyon, mutant ve referans test kaynakları | R0125–R0222 | 98 | 223 |
| 07 | Araştırma arşivleri ve tarihsel tasarım gerekçeleri | R0223–R0280 | 58 | 31 |
| 08 | Kanıt kayıtları, ilerleme ve açık kapılar | R0281–R0319 | 39 | 37 |
| 09 | Main ve bağımsız doğrulama dalındaki farklı içerikler | R0320–R0400 | 81 | 104 |
| 10 | Nihai kapsam mutabakatı ve devir | R0401–R0401 | 1 | 0 |
| Toplam | | | 401 | 669 |

[Kesin tur dosya ve byte aralıkları](plan/INDEX.json) (shard listesi); [tüm dal/yol/blob envanteri](index/INDEX.json). Önceden yapılan incelemeler ve 13 açık bulgu referans olarak kullanılır, ancak plan kapsamı için otomatik DONE sayılmaz.

## Tur sınırı
Bir turda en fazla 24 KiB nominal byte ve sekiz slice. Büyük dosya bölümü tek pakettir; 0-based [start,end) aralığında ilk byte'ı bulunan tam LF satırları okunur, böylece UTF-8 veya satır ortasından kopma olmaz. Gerçek okuma en çok yaklaşık 28 KiB (gözlenen max satırla), ayrıca gerekirse dar bağlam. Tam dosya tek slice ise tümünü oku. Bütün kayıtlı byte aralıkları çakışmasız ve boşluksuz: plan üretiminde kontrol edildi. Nominal byte ilerlemesi ürün ilerlemesi değil. Bir paket beklenmedik şekilde ağırsa PARTIAL checkpoint al, gerekçeli plan revizyonuyla daha küçük parçaya böl, önceki kimliği superseded olarak sakla; kapsamı artırmadan yeniden dağıt. Plan sayısı revizyonla değişebilir.

## Her tur için zorunlu akış
1. STATE, HANDOFF, CURRENT, AGENTS, FINDINGS ve ilgili plan shard'ını aç; HEAD ve kaynak ref'leri doğrula. Başka ajan aktifse yalnız açık checkpoint'ten kontrollü devir; iki ajan aynı paketi kapatmaz.
2. İlgili ZIP veya sabit commit'ten gerçek dosya byte'larını al; Git blob hash ve boyut uyuşmalı. [Okuma aracı](../tools/read_review_slice.py) yerel ZIP/checkout için aralıkları tam satırlara dönüştürür. Kopya yoksa connector ile sabit commit dosyasını alıp byte hash'i doğrula. Kaynak yoksa BLOCKED.
3. Yalnız bu paketin içeriğini baştan sona anlamsal incele; amaç, kontrat, algoritma, failure, bağımlılık, test/kanıt sınıfı ve tarihsel kararları not et. İlişkili gelecekteki paketleri çapraz referansla. Yeni bulgu için LG-ID ver.
4. [Şablon](RECORD-TEMPLATE.md) ile her slice için exact line, hash, okuma ve sonuç kaydı yaz. Kalan nokta varsa PARTIAL/BLOCKED; DONE yalnız tüm slice ve kapanış şartı tamamlanınca.
5. GitHub'da record + STATE + HANDOFF + CURRENT + gerekiyorsa FINDINGS atomik commit; expected parent ile CAS, force yok. Aktif turda kesilme riski varsa ara checkpoint commit'i. Son HEAD ve kayıtları tekrar oku, next pointer'ı doğrula. Her tur sonunda DONE/partial, plan ilerlemesi ve bir sonraki ID raporla.
6. Final R0401: plan kaydı üzerinden tüm slice kapsamını ve yol eşleşmelerini kontrol et; phase rollup'ları ve açık bulgularla mutabakat, eksik varsa final BLOCKED. Bu, resmi ürün kabulü değildir.

## Devir kuralları
Devir için sohbet geçmişine ihtiyaç yok: `STATE.json` tek makine pointer'ı, `HANDOFF.md` insan özeti, `records/Rxxxx.*` kalıcı kanıt, `plan/INDEX.json` tur ataması, `index/INDEX.json` kaynaklar. Bir ajan beklenmedik biçimde kesilirse son commit'ten devam edilir; commit edilmemiş çalışma tamamlanmış kabul edilmez. Her aktif tur başında IN_PROGRESS/agent/claim-base kaydet, kapanışta sıfırla. Aynı dosya revizyonu farklı branch'te farklı hash ise ayrı inceleme; önceki revizyonu karşılaştır, kör merge yok. Yeni upstream HEAD tespit edilirse frozen baseline korunur, yeni delta planı ayrı kaydedilir. Aşamalar bitince küçük özetini kayıtla; final yalnız özetleri ve makine ledger'ını kontrol eder.
