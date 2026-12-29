# Luma Mimari Anayasası — LMA 2.0

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

13 Aralık kullanıcı onayı ile aşağıdaki ürün/mimari yön bağlayıcıdır. Önceki V5 F21=P1 varsayımını değiştirir; V5 çift hedef donanım ve güvenlik şartları korunur. Teknik eşikler aday; ADR ve etki analizi olmadan kural değişmez.

1. Tek ürün, ortak kaynak kodu, ayrı doğru hedef binary.
2. İki fiziksel ESP32-D0WD-V3 (DEV-01 v3.1, DEV-02 v3.0; her ikisi IDF `esp32`) eşit öncelikli. Eski ESP32-C3 varsayımı ADR0080 ile düzeltilmiştir.
3. Full/Lite ayrımı yok.
4. 4 MiB flash; hedefe özel boot/partition doğrulaması.
5. PSRAM, çift çekirdek ve FPU zorunlu değil.
6. Sadece 1D WS2812B; matrix/2D/3D/HUB75 yok.
7. INMP441 iki hedefte; capture yerel açık izinle.
8. Home Assistant P0 temel ürün gereksinimi.
9. HA, broker, WAN ve cloud olmadan yerel core çalışır.
10. Her modül sınırlı sorumluluğa sahip.
11. Private implementasyon dışarıya kapalı.
12. Döngüsel/izinsiz bağımlılık yasak.
13. Donanım kodu ortak mantıktan ayrı.
14. Kritik sözleşmeler sürümlü ve test edilebilir.
15. Veri ve çevre birimi tek yetkili sahibi.
16. Web, HA ve otomasyon ortak komut sınırı.
17. Peak kaynak rezervasyonu ve admission.
18. RT veri yolu ağ/flash işlemlerinden ayrı.
19. Efektler bağımsız, ortak registry.
20. Mic privacy/mute veto; ham PCM dışarı çıkmaz.
21. Güvenlik/elektriksel koruma normal komutla aşılamaz.
22. Eski veri/preset migration ile korunur.
23. OTA uygun rollback ve wired recovery dikkate alır.
24. Bounded recovery, gerektiğinde safe mode/reset.
25. Her değişiklik etki analizi ve regresyon.
26. İki hedef ortak kalite kapıları.
27. Host test fiziksel doğrulama yerine geçmez.
28. Architecture Guard ve CI ile kurallar denetlenir.
29. Gereksiz task/buffer/dependency/soyutlama yok.
30. Ölçülmeyen performans ve yapılmayan test PASS sayılmaz.

Sıfır etki veya tam process isolation garanti edilmez: ortak adres alanı, CPU, heap, interrupt ve güç. Hedef etkileri sınırlamak/ölçmek. WLED iki kartta sorunsuz kullanıcı gözlemi, benchmark değil. Mevcut kapsam yeni MCU eklemeyi içermez.

## Bağlayıcı teknoloji eki — ADR 0002
Kullanıcı seçimi: Modern C++20 + Native ESP-IDF; C low-level drivers/ABI, FreeRTOS, CMake, fixed-point DSP + ESP-DSP (backend qualification required), HTML5/CSS/Vanilla JavaScript. Exceptions/RTTI off; bounded allocation and explicit RAII/lifetime discipline. This supplement implements the existing 30 principles, not a renumbering or relaxation. [Technology policy](TECHNOLOGY_STACK.md) · [ADR 0002](../adr/0002-cpp20-native-esp-idf.md).

Technology refinement: [ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) sets v6.1.1/Picolibc/ESP-DSP 1.8.2 preferred candidates without changing C++20 or the 30 principles. Promotion requires both targets and unchanged safety gates.
