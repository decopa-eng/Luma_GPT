> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/02-wled-source-architecture.md).

# 02 — WLED kaynak mimarisi

## Model
HTTP/JSON, WebSocket, MQTT, UDP/DDP ve yerel girişler -> uygulama durumu -> segment efekt zamanlayıcı -> segment tamponları -> kompozit frame -> overlay/gamma/mapping/ABL -> BusManager -> fiziksel RMT/I2S/LCD/SPI/PWM veya network bus. Realtime stream normal efekt yolunu kısmen veya tamamen bypass edebilir.

## Başlangıç ve döngü
- [wled_main.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_main.cpp#L18-L24): setup()/loop() WLED::instance() nesnesine delege eder.
- [wled.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled.cpp#L365-L640): seri/hardware, JSON tamponu, filesystem, boot-loop kontrolü, config recovery, bus ve segment başlangıcı, boot preset, usermods, Wi-Fi, servisler, watchdog ve OTA doğrulaması. beginStrip önce sıfır parlaklıkla başlar; boot preset/başlangıç ayarı uygulanır.
- [loop](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled.cpp#L41-L247): time, IR, connection, serial, Improv, notifications, transitions, DMX, IO, usermods, nightlight, Hue, playlist, presets, strip.service(), WebSocket, status LED. Kooperatif loop, async ağ ve platform görevleri; bloklayan usermod render ve watchdog'u etkiler.
- Normal render koşulu: !realtimeMode || realtimeOverride || (realtimeMode && useMainSegmentOnly). Realtime sahipliği ve timeout ile yönetilmeli.

## Segment ve efekt motoru
[FX.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h#L419-L1055), [FX_fcn.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp)
- Segment geometri: start/stop, startY/stopY, grouping, spacing, offset; görsel: colors, opacity, cct, palette, blendMode; efekt: mode, speed, intensity, custom1/2/3, check1/2/3; runtime: step, call, aux0/1, data, _dataLen, pixels ve transition.
- Bitfield: selected/reverse/on/mirror/freeze/reset vb. Her efekt speed/intensity'yi farklı yorumlayabilir.
- WS2812FX: uint32_t* _pixels, vector<Segment> _segments, vector<mode_ptr> _mode. Function pointer registry. service() [1318+](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1318-L1390) frame zamanlaması, shared timebase, segment reset ve transition, _currentSegment=&seg; _mode[seg.mode](); seg.call++; gerektiğinde eski efekt render; show().
- Solid: fill(SEGCOLOR(0)); Rainbow: pozisyon ve zamandan renk fazı; Fire 2012: heat buffer, cooling/diffusion/spark/palette, allocateData başarısızsa solid fallback. [FX.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L136-L139), [Rainbow](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L530-L540), [Fire](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L2157-L2205).
- O(N) solid/rainbow/chase; fire O(N) / virtual strip, particles parçacık sayısı ve çizime, cellular automata grid boyutuna, GIF decode'a bağlı. Ölçüm değil.

## Render ve geçişler
[show()](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1677-L1740): composite buffer varlık kontrolü, gerekirse CCT buffer, clear, segment blend, overlay callback, gamma/CCT, logical->physical mapping, BusManager::setPixelColor ve show, FPS bilgisi.
17 blend türü: top, bottom, add, subtract, difference, average, multiply, divide, lighten, darken, screen, overlay, hard light, soft light, dodge, burn, stencil. Gerçek uygulamada RGBW, opacity ve saturation dikkate alınır. [Blend kodu](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1390-L1465).
[Transition](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L295-L364): eski renk/palet/bri/cct/state, gerektiğinde segment copy; yeniden gelen komutta ara durum yakalanır, karmaşık effect geçişinde CPU/RAM artar.

## BusManager
[bus_manager.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.h), [bus_manager.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.cpp), [bus_wrapper.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_wrapper.h).
Bus abstract; BusDigital, BusPwm, BusNetwork, BusOnOff, BusHub75Matrix, BusPlaceholder. show/setPixelColor polimorfik. Global pixel örn. 350, bus aralığı 300-499 -> local 50. B bus ve N piksel için routing worst-case O(NB); büyük kurulumda profil çıkar. ABL ölçüm değildir; tahmini akım, global/per-bus limit, renk/idle akım üzerinden parlaklık azaltılır. Yaklaşık B_out=B_req*min(1,I_limit/I_est). [ABL](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.cpp#L183-L228). Donanımsal sigorta yerine geçmez.

## Bellek
32 bit composite + 32 bit segment pixels: M=4N+4*sum(L_i). Tam boy tek segment yaklaşık 8N byte; örtüşme, eski transition kopyaları, CCT (yaklaşık N byte), driver ve simulation, heap overhead, stack ve network eklenir. [allocateData](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L149-L218): tekrar kullanım, temizleme, ortak bütçe, DRAM önceliği, fallback. MAX_SEGMENT_DATA varsayılan 8266 6KiB, S2 20KiB, diğer kapsanan ESP32 64KiB; BOARD_HAS_PSRAM derlemesinde compile-time budget check atlanabilir fakat allocation yine başarısız olabilir. [FX.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h#L80-L102).
[Heap recovery](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled.cpp#L171-L212): yaklaşık 5 sn periyodik kontrol; sürdürülen düşük heap ile yaklaşık 15 sn sonra segment/transition/solid sadeleştirme, 30 sn segment reset, 45 sn render nesnesi rekonstrüksiyonu ve olası ağ reconnect. Koşullara bağlı; ölçülmedi.

## API ve eşzamanlılık
[wled_server.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_server.cpp#L405-L464) -> shared JSON lock -> deserializeState [json.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/json.cpp#L370-L570) -> deserializeSegment -> stateUpdated [led.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/led.cpp#L85-L160) -> notify/transition -> scheduler render. HTTP başarı cevabı fiziksel LED transferinin bittiği anlamına gelmez.
Alanlar: on,bri,seg,id,fx,sx,ix,pal,col,transition,ps,psave,mainseg,lor,v. callMode değişimin kaynağını belirler, rebroadcast kontrolü.
[util.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/util.cpp#L252-L298): shared pDoc, ESP32 recursive mutex, 250 tick timeout ve owner flag; ESP8266 cooperative wait. HTTP defer ve preset retry mümkündür. JSON kilidi tüm state için genel kilit değildir. Yoğun poll + preset + config contention adaydır.
WebSocket [ws.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/ws.cpp), MQTT [mqtt.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/mqtt.cpp), UDP [udp.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/udp.cpp).

## Realtime
[e131.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/e131.cpp#L20-L95): DDP 10 byte header, flags/seq/type/dest/offset/length, payload length validation, RGB/RGBW, push, realtime timeout; bazı bilinmeyen type RGB24 kabul edilebilir. [realtimeLock/exitRealtime](https://github.com/wled/WLED/blob/v16.0.1/wled00/udp.cpp#L409-L458). Raw stream bandwidth=8*N*channels*FPS bit/s; 1000 RGB 30 FPS 720 kbit/s payload (overhead hariç). E1.31/Art-Net/UDP ve network bus ayrı yollar. Ethernet büyük kurulumda faydalı.

## Persistence ve recovery
LittleFS: cfg.json genel, wsec.json hassas, presets.json, ledmap.json, özel varlıklar. [cfg.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/cfg.cpp#L774-L841) backup/restore, [security config](https://github.com/wled/WLED/blob/v16.0.1/wled00/cfg.cpp#L1269-L1368). [presets.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/presets.cpp#L127-L215): applyPreset pending ID -> handlePresets -> lock -> read object -> deserializeState -> notify; recursive load kısıtları. [file.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/file.cpp): JSON object bazlı okuma/yazma ve boşluk tarama; düşük RAM karşılığı karmaşıklık ve power-loss test gereksinimi. Güvenilirlik açıkları ayrı belgede.

## 2D ve GPIO
[FX_2Dfcn.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_2Dfcn.cpp#L21-L245): setPixelColorXY/getPixelColorXY; serpentine örneği row y even: y*w+x; odd: y*w+w-1-x. [Mapping](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L2056-L2155). Çok panel, mirror/reverse/transpose.
[PinManager](https://github.com/wled/WLED/blob/v16.0.1/wled00/pin_manager.cpp): pin geçerliliği, output capability, sahiplik, ortak I2C/SPI ve Ethernet. Usermod doğrudan rastgele GPIO kullanmamalı.

## Teknik borç / profil adayları
Global state ve callback eşzamanlılığı; O(NB) routing; transition allocation; shared JSON contention; power-loss fault injection; host unit tests + HIL. Kaynak navigasyonu: FX.cpp efektler, FX.h API, FX_fcn.cpp scheduler, FXparticleSystem.cpp particles, bus_wrapper.h drivers, bus_manager.cpp ABL, json.cpp API, wled_server.cpp HTTP, ws.cpp WebSocket, wled00/data frontend, cfg.cpp config, presets.cpp preset, playlist.cpp playlist, udp.cpp sync, e131.cpp stream, usermods/ extensions, platformio.ini build.
