# İnceleme kapsamı ve kanıt sınırları

2026-12-29 yerel ZIP snapshot: üç dal, 1086 dosya girişi, 125943 satır (Python splitlines), 669 benzersiz SHA-256 içerik, 78932 tekrarsız satır (önceki envanter). UTF-8 çözümleme ve ZIP CRC denetimi tekrar doğrulandı. Geliştirme dalı diğer iki dalın bütün dosya yollarını içerir; bağımsız doğrulama dalıyla 80 ortak dosya farklıdır. Bu, semantik eşdeğerlik kanıtı değildir.

| Alan | Düzey |
|---|---|
| Arşiv envanteri, hash ve yapısal indeks | Tam mekanik |
| 92 konu, 51 özellik, 25 yetenek | Sentez ve kapsam incelemesi |
| 80 ADR | Envanter tam, karar zinciri seçili inceleme |
| 225 görev | Envanter tam, görev-kanıt bağlantısı yapısal |
| Runtime, render, DSP, MQTT, storage, OTA | Seçili kritik kod yolları derin inceleme |
| Test ve derleme araçları | Yapısal ve seçili semantik inceleme |
| Her dosyanın her satırının semantik incelemesi | Açık |
| Yeni host/native/physical test | NOT RUN |

Önceki yerel üretilen JSON haritaları aşağıda SHA-256 ile izlenebilir. Bu büyük dosyaların içerikleri bu GitHub commit'ine kopyalanmadı; yalnız kimlikleri kaydedildi. Haritalardaki bağlantılar test coverage veya ürün tamamlanması değildir.

| Yerel dosya | SHA-256 |
|---|---|
| LUMA-kaynak-haritasi-2026-12-29.json | 283b6f1b86fcd2c38b25400e334131bcc70dd14f2740aacc69b3c31b9a0a6965 |
| LUMA-gorev-izlenebilirlik-2026-12-29.json | e497062b4e539ff8b7e6966c235de50b2620478f1e2413504f3ea7f2c0da9c83 |
| LUMA-ADR-karar-haritasi-2026-12-29.json | 2cd0046d70b6b5564132cfff4ef93312d14f9a1c1686b4e1bf47cddcc3f1f034 |
| LUMA-test-kapsam-haritasi-2026-12-29.json | 43db0254e9cae022af8e6516f204da69df1f4a03cca0706a6c9808ccfb01bfb2 |
| LUMA-urun-uygulama-haritasi-2026-12-29.json | f0eb036f23d7e814f505118f5f535d7c2ab478851ae5f700fabf65adeadfbd77 |

Görev haritasındaki 99 doğrudan görev referansı ve 126 doğrudan bağlantısız görev kayıt izlenebilirliğidir; 99 tamamlandı anlamına gelmez. Test haritasındaki 19 ortak CTest adı gerçek gereksiz tekrar kararı için yeterli değildir; derleme profili ve çalışma koşulu eşdeğerliği doğrulanmalı. Önceki raporlarda bildirilen test sayıları kayıt envanteridir, yeni yürütme değil.
