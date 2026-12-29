> **P03 notu:** Bu LGRP-002 dokümanı tarihsel, paused scaffold. Yeni [LGRP-003 aday atamaları](plan-v3/INDEX.json) 1366 paket, kaynak kapsamı aynı; hazırlık [P04](preparation/STATE.json) devam eder. Her iki plan da P10 öncesi yürütülmez.

> **DURAKLATILDI / PROVISIONAL:** Kullanıcı 10 hazırlık turu istedi. Aktif sıra [LGRP-PREP-10](preparation/STATE.json); P10 freeze öncesi bu yürütme planı başlatılmaz. Kaynak tabanı artık bu deponun [immutable baseline](baseline/manifest.json) ağaçlarıdır. Bu belge hazırlık denetiminde revize edilecek.

# Kademeli LUMA inceleme planı — LGRP-002

Aktif plan LGRP-001'i hiçbir kaynak kapsamını çıkarmadan değiştirir. Üç sabit upstream commit, 1086 dal/yol sürümü, 669 benzersiz blob, 7.559.471 byte ve 78.932 LF satırı. 417 aynı blob referansı tekrar okunmaz; altı farklı-path alias blob için ayrı yol rolü notu zorunlu. Luma_GPT bağımsız öğrenme ve denetim; ürün otoritesi upstream.

| Aşama | Konu | Paket aralığı | Okuma | Kontrol | Satır |
|---|---|---|---:|---:|---:|
| 01 | Karar otoritesi, ürün hedefleri ve iş planı | R2-0001–R2-0020 | 19 | 1 | 3374 |
| 02 | Mimari sözleşmeler ve ADR | R2-0021–R2-0054 | 33 | 1 | 2746 |
| 03 | Firmware modülleri | R2-0055–R2-0079 | 24 | 1 | 7083 |
| 04 | Uygulama çekirdeği ve çalışma zamanı | R2-0080–R2-0098 | 18 | 1 | 5599 |
| 05 | Derleme, SDK, optimizasyon ve CI | R2-0099–R2-0132 | 33 | 1 | 9493 |
| 06 | Test kaynakları ve doğrulama | R2-0133–R2-0226 | 93 | 1 | 26978 |
| 07 | Araştırma arşivleri ve tarihsel gerekçeler | R2-0227–R2-0274 | 47 | 1 | 8317 |
| 08 | Kanıt kayıtları, ilerleme ve açık kapılar | R2-0275–R2-0303 | 28 | 1 | 3053 |
| 09 | Diğer dallardaki farklı içerikler | R2-0304–R2-0381 | 77 | 1 | 12289 |
| 10 | Nihai kapsam mutabakatı ve devir | R2-0382–R2-0382 | 0 | 1 | 0 |
| Toplam | | | 372 | 10 | 78932 |

[Kesin atamalar](plan-v2/INDEX.json). Teknik/karar max 24 KiB; araştırma/kanıt anlatısı max 32 KiB; teknik 8, karar/anlatı 6 slice. 769 tam satır aralığı, boş yok. Gerçek ölçüm medyan 193 satır, p90 yaklaşık 379, max 924 (work-packages JSON), max 32767 byte. Paket bir turda bitirme hedefidir, süre/karmaşıklık garantisi değil. Büyük çıktı küçük parçalarla okunur; gerekirse PARTIAL/BLOCKED checkpoint veya gerekçeli yeni plan revizyonu. Bir tur bir paket. 13 eski bulgu korunur; eski özetler DONE kredisi değil.

## Tur akışı
1. [STATE](STATE.json) tek aktif pointer; [HANDOFF](HANDOFF.md), [AGENTS](../AGENTS.md), [FINDINGS](../docs/FINDINGS.md), plan index ve ilgili shard/önceki kayıtları aç. Canlı upstream HEAD karşılaştır.
2. Claim: main HEAD'i oku, IN_PROGRESS; claim.id benzersiz, owner, package_id, base_head, claimed_utc. Revision artır, atomik CAS commit expected_sha, readback. Otomatik claim expiry yok. Ajan açıkça bırakır veya kullanıcı/atanmış devralan açık gerekçeyle stale claim'i alır; önceki id ve sebebi commit'te kaydet. Eski claim sahibi finalize edemez.
3. [Exact source reader](../tools/read_review_slice.py), [source access](SOURCE-ACCESS.md): tam blob hash/size, commit/path ve exact LF line range. Kesik çıktı okunmuş sayılmaz. Kesinti öncesi commit'li line/slice checkpoint; commit edilmemiş bölüm tekrar okunur.
4. Her slice: amaç, API/algoritma, invariant, kaynak sahipliği/failure, bağımlılık, veri/format, karar otoritesi ve kanıt. Uygulanmayan alan N/A + sebep. LG-ID bulgu; Q-ID cross-file soru, source satır, target package veya blocker. Ürün testini kendiliğinden çalıştırma.
5. [Record](RECORD-TEMPLATE.md) exact JSON/MD ve alias notları. create_blob ile iki kayıt Git SHA; faz ledger'a yalnız sıradaki DONE. Sayaçlar tamamlanmış prefix'ten türetilir; son slice öncesi blob artmaz; partial/blocked kredi yok. Claim ve HEAD tekrar kontrol; record + ledger + STATE + HANDOFF + CURRENT + gerekirse FINDINGS tek CAS commit; push sonrası HEAD/record hash ve next readback. Hata varsa DONE iddia etme.
6. Her GATE: faz ledger/record hash, exact kapsam ve plan checks; faz özeti ve açık soru/target/disposition kaydı. Eksik kayıt BLOCKED. Açık ürün bulgusu var diye okuma kapsamı kaybolmaz; ürün kabulü iddia edilmez.
7. Final RECONCILE: dokuz gate kaydı + on faz ledger + Git tree ve exact plan. Tüm 669 blob/1086 alias/78932 satır ve açık konular. Makine kontrolü semantik doğruluk veya ürün kabulü değildir.

## Denetim ve devir
`python tools/check_review.py <Luma_GPT checkout> --with-records`: bütün plan/ledger, exact record hash ve tamamlanma yapısı. Bu seçenek olmadan yalnız ledger yapısı. Connector-only ise her kapanışta atanan shard, state/ledger ve record readback; gate'de faz shard'ları ve ledger record_blob/notes_blob değerleri sabit HEAD'deki recursive Git tree ile eşleşir; finalde 10 ledger + 9 gate. Truncated tree alt parçalara bölünür. Tool çağrı sınırı için faz bazında işle, bütün yüzlerce kaydı tek çağrıda çekme. Yerel clone engelliyse yerel checker canlı checkout'ta koşmuş gibi raporlama.

Frozen kaynaklar sessiz değişmez. Yeni HEAD delta envanteri (eklenen/silinen/değişen path/blob, değişen authority rolü); etkilenmiş kayıtlar stale, önceki git kayıtları korunur. Plan split/revizyonunda kapsam denkliği, taşınan kayıtlar, ledger prefix, yeni pointer ve denetleyici uyumu kaydedilir. Denetleyici LGRP-002 özel; yeni sürüm uyarlaması gerekir. Devirde son commit ve checkpoint yeterli; commit edilmemiş çalışma yeniden yapılır. Ana Luma/cihaz/release ayrı talimat.
