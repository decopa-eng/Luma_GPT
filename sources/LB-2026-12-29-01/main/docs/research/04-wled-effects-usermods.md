> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/04-wled-effects-usermods.md).

# 04 — Özel efektler ve usermod geliştirme

## Extension seçimi
Efekt = render fonksiyonu; usermod = lifecycle/API/sensor/hardware; dış dashboard = JSON/WS/MQTT; yeni chipset = bus layer; core mimari değişikliği ayrı. WLED 16 usermod içinde yeni efekt kaydı sağlar; FX.cpp fork zorunlu değil.
[User FX] (https://github.com/wled/WLED/tree/v16.0.1/usermods/user_fx), [EXAMPLE](https://github.com/wled/WLED/tree/v16.0.1/usermods/EXAMPLE). User_fx: diffusion fire, spinning wheel, lava lamp, magma, ants, Morse code.

## Registry
[addEffect](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L10950-L10970): uint8_t addEffect(uint8_t id, mode_ptr mode_fn, const char* mode_name); id=255 reserved slot veya append, return 255 fail, 0..254 valid. Dolu slot overwrite yok. Build değiştikçe ID değişebilir; /json/eff discover, preset migration. [Usermod registration](https://github.com/wled/WLED/blob/v16.0.1/usermods/user_fx/user_fx.cpp#L1265-L1310).
WLED 16 effect signature void, eski uint16_t delay örnekleri doğrudan uyumlu değil.
[Macros](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h#L105-L113): SEGMENT/SEGENV aynı current segment, SEGLEN virtual length, SEG_W/H, SEGCOLOR(0..2), SEGPALETTE. Yalnız render context. speed/intensity/custom1/custom2 8 bit, custom3 5 bit, check1..3 bool. call increment scheduler; step effect managed; aux0/aux1 uint16_t; data segment heap. Static per-effect variables segmentler ve transition arasında ortak olduğundan per-segment state kullan.
Metadata: name@slider1..5,checkbox1..3;color fields;palette;flags;defaults. /json/fxdata ve [spec](https://kno.wled.ge/interfaces/json-api/#effect-metadata).
Math: WLED 16 sin8_t, eski sin8 değil. [wled_math.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_math.cpp#L82-L89).

## Original Plasma Wave example (not compiled)
```cpp
#include "wled.h"
static void mode_plasma_wave() {
  const unsigned n = SEGLEN;
  if (!n) return;
  const unsigned waves = 1U + SEGMENT.intensity / 32U;
  const uint8_t phase = (strip.now * (1U + SEGMENT.speed)) >> 10;
  for (unsigned i=0; i<n; ++i) {
    const uint8_t pos = (i * waves * 256UL) / n;
    const uint8_t wave = sin8_t(pos + phase);
    SEGMENT.setPixelColor(i, color_blend(SEGCOLOR(0), SEGCOLOR(1), wave));
  }
}
static const char plasma_wave_data[] PROGMEM =
  "Plasma Wave@Speed,Wave density;Primary,Secondary;";
class PlasmaWaveUsermod : public Usermod {
public:
  void setup() override {
    if (strip.addEffect(255, &mode_plasma_wave, plasma_wave_data) == 255)
      Serial.println("Plasma Wave registration failed");
  }
  void loop() override {}
};
static PlasmaWaveUsermod plasmaWave;
REGISTER_USERMOD(plasmaWave);
```
O(N), no per-segment extra heap; interpolate C0/C1 by sine w=(1+sin(2*pi*f*i/N+phase))/2. Speed example phase can jump when speed changes; phase accumulator is an improvement. No delay, no physical GPIO, scheduler handles show.

## 2D and particle examples
[2D API](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_2Dfcn.cpp): set/get/blend/addPixelColorXY, fill, blur, fadeToBlackBy. Guard WLED_DISABLE_2D and SEGMENT.is2D. Radial: d=sqrt((x-cx)^2+(y-cy)^2); index=(uint8_t)(uint32_t)(d*(2+intensity/8)); wave=sin8_t(index-phase), blend colors. Precompute lookup or fixed-point after profiling. Geometry via SEG_W/H, no physical wiring logic.
Particle {float position; float velocity; uint32_t color;} typical 12 bytes; SEGENV.allocateData(count*sizeof(Particle)) checked, fallback fill, reinterpret_cast only trivial storage; initialize on call==0 and resize. Integrate v+=a*dt, x+=v*dt; cap dt for stall, avoid frame-dependent movement. Memory approx 12*count*segments, plus transition copies. [FXparticleSystem](https://github.com/wled/WLED/blob/v16.0.1/wled00/FXparticleSystem.cpp), [FX.h allocator/API](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h#L670-L756).

## Usermod lifecycle
[Usermod interface](https://github.com/wled/WLED/blob/v16.0.1/wled00/fcn_declare.h#L346-L415), [manager](https://github.com/wled/WLED/blob/v16.0.1/wled00/um_manager.cpp). static instance + REGISTER_USERMOD(instance), linker-managed collection. setup and loop mandatory. readFromConfig before setup, can recur; false indicates missing config/default save. Guard pre-init (boot preset). connected, handleOverlayDraw, handleButton, getUMData, addToJsonInfo, addToJsonState, readFromJsonState, addToConfig, readFromConfig, appendConfigData, onMqttConnect/Message, onEspNowMessage, onUdpPacket, onStateChange, onUpdateBegin, getId. Some feature-gated; callbacks may be async. Do not retain JSON view pointers. GPIO via PinManager. Avoid blocking and flash writes per frame. Unique usermod ID for discovery following upstream conventions.

## System Monitor example (not compiled)
```cpp
#include "wled.h"
class SystemMonitor : public Usermod {
  bool enabled=true, initialized=false;
  uint32_t intervalMs=5000, lastUpdate=0, freeHeap=0;
public:
  void setup() override {
    lastUpdate=millis(); freeHeap=ESP.getFreeHeap(); initialized=true;
  }
  void loop() override {
    if (!initialized || !enabled) return;
    uint32_t now=millis();
    if (now-lastUpdate < intervalMs) return;
    lastUpdate=now; freeHeap=ESP.getFreeHeap();
  }
  void addToJsonInfo(JsonObject& root) override {
    if (!initialized) return;
    JsonObject u=root["u"];
    if (u.isNull()) u=root.createNestedObject("u");
    JsonArray a=u.createNestedArray("System Monitor Heap");
    a.add(freeHeap); a.add(" bytes");
  }
  void addToJsonState(JsonObject& root) override {
    if (!initialized) return;
    JsonObject m=root.createNestedObject("SystemMonitor");
    m["enabled"]=enabled; m["interval"]=intervalMs;
  }
  void readFromJsonState(JsonObject& root) override {
    if (!initialized) return;
    JsonObject m=root["SystemMonitor"];
    if (m.isNull()) return;
    if (m["enabled"].is<bool>()) enabled=m["enabled"].as<bool>();
    if (m["interval"].is<uint32_t>()) {
      uint32_t v=m["interval"].as<uint32_t>();
      if (v>=1000 && v<=60000) intervalMs=v;
    }
  }
  void addToConfig(JsonObject& root) override {
    JsonObject m=root.createNestedObject("SystemMonitor");
    m["enabled"]=enabled; m["interval"]=intervalMs;
  }
  bool readFromConfig(JsonObject& root) override {
    JsonObject m=root["SystemMonitor"];
    bool complete=!m.isNull();
    complete &= getJsonValue(m["enabled"], enabled, true);
    complete &= getJsonValue(m["interval"], intervalMs, uint32_t(5000));
    if (intervalMs<1000 || intervalMs>60000) {
      intervalMs=5000; complete=false;
    }
    return complete;
  }
};
static SystemMonitor systemMonitor;
REGISTER_USERMOD(systemMonitor);
```
API POST /json/state: {"SystemMonitor":{"enabled":true,"interval":5000}}. Runtime vs persistence separated. For production, handle task concurrency via immutable snapshots or synchronization; example not thread-safety tested.
Manifest per module in usermods/Name/library.json: {"name":"SystemMonitor","version":"1.0.0","build":{"libArchive":false},"dependencies":{}}. Name and cpp per directory.

## Build integration
[load_usermods.py](https://github.com/wled/WLED/blob/v16.0.1/pio-scripts/load_usermods.py), [platformio.ini](https://github.com/wled/WLED/blob/v16.0.1/platformio.ini). Local override:
```ini
[platformio]
default_envs = custom_wled
[env:custom_wled]
extends = env:esp32dev
custom_usermods =
    PlasmaWave
    SystemMonitor
    audioreactive
```
Explicit list replaces inherited, include audio if needed. External libs supported by loader. pio run -e custom_wled; upload only after verified matching board and backup. Audio source via UsermodManager::getUMData(&audioData, USERMOD_ID_AUDIOREACTIVE) with type/index checked against implementation; no FFT in frame callback; fallback if unavailable. Digital I2S mic / FFT / shared bands / renderer. [Audio source](https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_source.h).

## Optimization and tests
Frame CPU budget=1000/FPS ms, plus wire/driver time as applicable; profile full path. Integer LUT, buffer reuse, bounded loops, time-based simulation, DRAM hot/PSRAM cold, no delay, no global particle state, no fixed length or effect ID, no strip.show() per effect, no unsafe JSON pointers or unchecked network parameters. Test 1 pixel, max length, multi-segments, transitions, missing palette/audio, 2D-disabled build, allocation failure, malformed config, resource conflicts, reboot, long-run heap.
