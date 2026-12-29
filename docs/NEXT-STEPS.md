# Devam planı

Bu bağımsız öneri planı resmi upstream WP01-WP16 planının yerine geçmez.

## Öğrenme tamamlanması
1. Kalan semantik incelemeyi dosya ve kaynak SHA bazında kaydet; tüm satırların okunduğunu ancak gerçek inceleme tamamlanırsa söyle.
2. LG-011 bağımsız ACK semantiğini native retirement, session, expiry ve proof sırası ile karşılaştır.
3. LG-009/LG-010 test güvenilirliğini kaynak ve gerekli minimum hedefli senaryolarla doğrula; testleri yalnız yetkili geliştirme/denetim kapsamında çalıştır.
4. 225 görev / 51 özellik / 80 ADR / kaynak / gerçek kanıt zincirini doğrula. Yalnız mekanik referansla görev kapatma.
5. Güncel HEAD ile snapshot farkını al, bulguları eskimişse yeniden sınıflandır.

## Geliştirme talimatı geldiğinde
Önce upstream yetki, HEAD ve bağlayıcı kararları kontrol et. WP02 SDK yeterlilik sorunu (strict argv), WP03 güvenli native composition, WP06 RMT, WP07 I2S/FFT, WP08 depolama, WP04 güvenlik, WP09 web/API, WP10 MQTT/HA, WP11 otomasyon ve WP12 OTA entegrasyonu; WP05 donanım ve güvenlik kapıları ilgili fiziksel etkinleştirmeden önce, WP13 bütünleşik kabul. Bu sıra öneridir; bağımlılıklar ve resmi iş planı belirleyicidir.

Sadece gerçekten gerekli testler: değişiklikten etkilenen birim, kontrat, negatif ve entegrasyon yolları; derleyici/SDK ayarı değişirse ilgili native yapısal denetim. Gerçek cihaz testlerini taklit edilmiş host sonuçlarıyla kapatma. Kullanıcı yetkisi olmadan cihaz flash, eFuse, enerjilendirme veya release yok.

## 2026-12-29 — plan sırası değişikliği

Kullanıcının kademeli, tek tura sığan ve devredilebilir inceleme talimatı için [LGRP-001](../review/WORK-PLAN.md) artık öğrenme çalışmasının yürütme sırasıdır. Yukarıdaki öncelikler bağlam ve bulgu referansı olarak kalır; gerçek sonraki paket [STATE](../review/STATE.json) içindedir.
