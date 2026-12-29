# LUMA_GPT çalışma sözleşmesi

Bu depo proje sahibinin bağımsız inceleme ve geliştirme hazırlığı alanıdır. Ürün otoritesi decopa-eng/Luma ve kullanıcının bağlayıcı kararlarıdır. Bu deponun önerileri kendiliğinden ürün ADR'si, kabul sonucu veya release yetkisi olmaz.

1. Her oturumda önce CURRENT.md ve açık bulguları oku; görev için ilgili upstream HEAD, ADR, kaynak ve testleri doğrula.
2. Sabit commit ve dosya referansı olmadan bulguyu doğrulanmış olarak kaydetme. Mekanik envanter, anlamsal kod incelemesi, eski kanıt kaydı ve yeni test ayrı tutulur.
3. Üründe modern C++20, native ESP-IDF, LMA 2.0, sınırlandırılmış kaynak, açık sahiplik, güvenli OFF, yerel mikrofon onayı ve no-cloud ilkeleri korunur. Geçerli teknoloji/donanım kararlarını upstream ile doğrula.
4. Gereksiz test/iş/rapor tekrarlarından kaçın. Risk temelli hedefli regresyon seç; ölçülmemiş performansı ve yürütülmemiş testi PASS sayma.
5. Fiziksel yazma, eFuse, enerji verme, üretim provisioning ve release ayrı onay ve güvenlik koşullarına tabidir. Ham PCM, cihaz yedeği, sır, anahtar, kişisel cihaz kimliği depoya koyma.
6. Bulgu kimlikleri kalıcıdır; durum değişiminde tarih, upstream commit ve kanıt kaydet. Tarihsel bulguyu sessizce silme.
7. Luma_GPT için verilen yazma yetkisi ana Luma deposunu değiştirme yetkisi değildir. Bu aşama öğrenme ve denetimdir.

8. Kullanıcı 2026-12-29: önce tam Luma indeksi, sonra tek tura sığan kademeli paketler, her an ajan devri. LGRP-001 [planı](review/WORK-PLAN.md), [STATE](review/STATE.json) ve [HANDOFF](review/HANDOFF.md) bağlayıcı çalışma sırasıdır. Eski NEXT-STEPS öğrenme öncelikleri plan kapsamı içinde uygulanır, sıra atlanmaz. Her tur tek paket; checkpoint, satır/byte kanıtı, bulgu ve CAS commit zorunlu. Tamamlanmamış kapsamı tamamlandı gösterme.
