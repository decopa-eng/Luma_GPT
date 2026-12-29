> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/01-wled-overview.md).

# 01 — WLED genel değerlendirme

## Referans ve sürümler
- [wled/WLED](https://github.com/wled/WLED), kamuya açık C++/Arduino firmware, EUPL-1.2. [Resmî dokümantasyon](https://kno.wled.ge/).
- 12 Aralık 2026 incelemesinde stable v16.0.1 (7 Temmuz 2026), v16.0.0 (3 Mayıs 2026), v0.15.4 (14 Mart 2026), v0.15.3 (4 Aralık 2025), v0.15.1 (31 Temmuz 2025), nightly 12 Aralık 2026 olarak kaydedildi. Bunlar araştırma anı verileridir, güncel durum garantisi değildir.
- İlk incelenen main snapshot: bd325a45846fd5be1c95b877b299377d6a08be0e, 11 Aralık 2026; stable karşılaştırmasında diverged, ahead 944, araç 238 dosya döndürdü (tüm değişikliklerin sayısı olmayabilir). [Karşılaştırma](https://github.com/wled/WLED/compare/v16.0.1...main).
- Seçilen değişiklikler: FX_fcn.cpp +754/-361, platformio.ini +681/-214, Battery.cpp +233/-578, user_fx.cpp +566/-207, FX.cpp +566/-196; ESP-IDF talimatları, ADC manager, audio ve LED sürücü revizyonları. Bu sayılar ilk karşılaştırmadan, son main ile karıştırılmamalıdır.
- Stable ESP-IDF 4.4.8, Arduino-ESP32 2.0.18; main ESP-IDF V5/pioarduino ve yeni C5/C6/P4 hedefleri içeriyor. Daha sonra incelenen main platform tanımında 55.03.39 görülmüştür.

## İşlevler
16.0 serisi: yeni efektler, gerçek segment katmanları ve blend, geçişler, parçacık sistemi, GIF ve PixelForge, özel palet/fontlar, HUB75, seri DMX, ESP-NOW, geliştirilmiş pin yönetimi, PSRAM, yeni usermod mekanizması, bootloop recovery, OTA kontrolleri, dahili matematik fonksiyonları. 16.0.1: HUB75, FM6124, renk/gamma, boot preset, Art-Net kısa paketleri, C3 glitch, segment yaşam döngüsü, audio, Ethernet ve UI düzeltmeleri. Readme'de 200+ efekt, 50+ palet, 250 preset, çoklu Wi-Fi, JSON/HTTP, MQTT, E1.31, Art-Net, DDP, TPM2, analog PWM, 2D ve çeşitli çıkışlar belirtilmiştir. Çıkış sayıları sürücü ve kaynak kısıtlarına bağlıdır.

## Kullanım ve entegrasyon
- Web UI, mobil istemci, Home Assistant, MQTT, Node-RED, xLights, LedFx, Hyperion; IP tabanlı yerel kontrol.
- JSON: /json/state, /json/info, /json/eff, /json/pal, /json/fxdata, /json/cfg; WebSocket canlı durum, DDP UDP 4048 (RGB/RGBW).
- Örnek: POST /json/state, Content-Type application/json, {"on":true,"bri":128,"seg":[{"id":0,"fx":0,"col":[[255,100,0]]}]}.
- Yerel ağ güven varsayımı; internete doğrudan açma, yetkilendirme sınırları için güvenlik belgesine bak.
- Yapılandırma/preset/özel mapping/palet yedeklerini koru; gizli ayarları ifşa etme.

## Derleme
```sh
git clone https://github.com/wled/WLED.git
cd WLED
git checkout v16.0.1
npm ci
pio run -e esp32dev
# Uygun donanım ve yedek sonrası:
# pio run -e esp32dev -t upload
# pio device monitor -b 115200
```
PlatformIO env ve flash/PSRAM seçimini donanıma göre doğrula. Örnek komutlar çalıştırılmadı.

## Proje yapısı
wled00/ (FX, JSON, ağ, bus, settings), usermods/, lib/, boards/, include/, tools/, pio-scripts/, test/, .github/workflows/, platformio.ini, platformio_override.sample.ini, package.json. CI build/nightly/release/test/usermods işleri. Upstream usermod ile değiştirme, dış API veya bağımsız Luma mimarisi seçenekleri ayrı değerlendirilmelidir. EUPL-1.2 kodunun kopyalanması/türetilmesi halinde lisans yükümlülüklerini değerlendir; bağımsız yeniden geliştirme ile aynı şey değildir.

## Araştırma anındaki issue örnekleri
[#5962](https://github.com/wled/WLED/issues/5962) 16.1 hazırlığı; [#6003](https://github.com/wled/WLED/issues/6003) GIF preset WebSocket durumu; [#6057](https://github.com/wled/WLED/issues/6057) HA sync grubu; [#6034](https://github.com/wled/WLED/issues/6034) UDP portları; [#4391](https://github.com/wled/WLED/issues/4391) universe kanalları; [#4448](https://github.com/wled/WLED/issues/4448) IPv6; [#2188](https://github.com/wled/WLED/issues/2188) CAN/TWAI; [#6065](https://github.com/wled/WLED/issues/6065) 2D Peek. Durumlar tekrar doğrulanmadı.
