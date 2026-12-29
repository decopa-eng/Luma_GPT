# Paket inceleme kaydı şablonu

Paket: Rxxxx | Plan: LGRP-001 | Agent: <tanımlayıcı> | Durum: IN_PROGRESS / PARTIAL / BLOCKED / DONE
Başlangıç ve bitiş UTC zamanı, başlangıç Luma_GPT HEAD, kaynak branch commit'leri, kullanılan ZIP/erişim yöntemi, plan shard ve blob kimlikleri. Başlangıçta mevcut STATE ile eşleştir.

## Kapsam (her slice için bir satır)
| path @ commit | Git blob SHA | nominal byte [start,end) | tam satır aralığı (1-based, inclusive) | doğrulanmış hash | okunan / kalan | semantik özet / sözleşme | referans / bulgu |
|---|---|---|---|---|---|---|---|
| | | | | | | | |

Bir satırın tamamı yalnız ilk byte'ı plan aralığındaysa bu slice'a aittir. Sınır bağlamı okunabilir, ancak ikinci kez kapsam sayılmaz. Empty file: 0 satır, rolünü kaydet. Büyük dosya için önceki slice özetini ve açık sembol/section bağlantısını taşı. Kaynakta doğrulanmayan noktayı açık işaretle.

## İnceleme
- Dosya amacı, giriş/çıkış, temel algoritma ve invariant; hata ve güvenlik yolları; bağlayıcı/ tarihsel karar ayrımı; bağımlı dosyalar ve karşılığı.
- Bulgular LG-ID + doğrulanmış satır bağlantısı + sınıf + öneri; bulgu yoksa bunu belirt. Çapraz inceleme gerektiğinde plan paket kimliği ve ilişki kaydet; bitmemiş işi DONE sayma.
- Test: NOT_RUN veya gerçekten gerekli yetkili çalıştırma ve kanıt. Tarihsel PASS farklı.
- Kapanış kontrolü: tüm slice hash/byte/line kapsamı, semantik notlar, bulgu listesi ve STATE sayaçları uyumlu.
- Devre hazır: son tamamlanan slice, sonraki slice/paket, açık sorular, engeller, takip işinin yeri.

Kayıt yolu `review/records/Rxxxx.md`; makine kaydı `review/records/Rxxxx.json` (plan_version, package_id, status, source_heads, slices[{blob,start,end,first_line,last_line,verified,read}], finding_ids, tests, next). Aynı commit içinde record + STATE + HANDOFF + CURRENT + gerektiğinde FINDINGS. Tamamlanmamış ara kayıt ilerleme sayacını artırmaz. Eski kayıt silinmez; düzeltme gerekçesi eklenir.
