> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/05-wled-hardware.md).

# 05 — Donanım uyumluluğu (kaynak düzeyi)

## Stable MCU bütçeleri
[const.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/const.h#L65-L107), [LED limits](https://github.com/wled/WLED/blob/v16.0.1/wled00/const.h#L542-L576). Bunlar compile-time bütçe, garanti edilen eşzamanlı output veya kapasite değildir.
| MCU | RMT | I2S/LCD | Digital | PWM | Logical LED limit | LED memory |
|---|---:|---:|---:|---:|---:|---:|
| ESP8266 | 0 | 0 | 3 | 5 | 1536 | 8 KiB |
| ESP32 | 8 | 8 | 16 | 16 | 16384 | 85 KiB |
| S2 | 4 | 8 | 12 | 8 | 2048 | 28/48 KiB (PSRAM build) |
| S3 | 4 | 8 | 12 | 8 | 16384 | 192 KiB |
| C3 | 2 | 0 | 2 | 6 | 16384 | 100 KiB |
Default MAX_LEDS_PER_BUS=2048 nonvirtual. Real available pins, peripheral ownership, contiguous/DMA heap and output timing may reduce limits. MAX_LED_MEMORY is not total RAM. [Enforcement](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1215-L1288) computes buffer budget; placeholder bus on over-limit. Parallel DMA buffer depends on longest bus, cadence factor 3/4, 8x lanes, channel format.

## Build environments
[platformio.ini](https://github.com/wled/WLED/blob/v16.0.1/platformio.ini)
- ESP8266 nodemcuv2, compat/160, esp8266_2m variants, esp01_1m_full variants.
- ESP32 esp32dev, esp32dev_debug, esp32dev_8M, esp32dev_16M, esp32_eth, esp32_wrover.
- C3 esp32c3dev DIO, esp32c3dev_qio; match bootloader and board.
- S2 lolin_s2_mini.
- S3 esp32s3_4M_none, esp32s3_4M_qspi (LOLIN S3 mini), esp32s3dev_8MB_none, esp32s3dev_8MB_qspi, esp32s3dev_8MB_opi, esp32s3dev_16MB_opi, esp32S3_wroom2, esp32S3_wroom2_32MB.
- Typical S3 module N4=4M no PSRAM, N4R2=4M+2M quad, N8=8M none, N8R2=8M+2M quad, N8R8=8M+8M octal, N16R8=16M+8M octal. qio_qspi=quad flash/quad RAM; qio_opi=quad flash/octal RAM; opi_opi=octal both. Exact module datasheet/board configuration required, N4R2 generic may need overrides. Flash partitions and bootloader compatibility matter.
- HUB75 dedicated envs below. Stable ESP-IDF 4.4.8/Arduino 2.0.18. [S3 builds](https://github.com/wled/WLED/blob/v16.0.1/platformio.ini#L602-L745).

## Implemented LED type registry
[BusDigital::getLEDTypes](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.cpp#L352-L373), [const.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/const.h#L316-L369), [driver selection](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_wrapper.h#L1300-L1404).
| Type | ID | Format |
|---|---:|---|
| WS281x incl WS2812B compatible | 22 | RGB |
| WS2811 legacy 400kHz | 24 | RGB |
| TM1829 | 25 | RGB |
| UCS8903 | 26 | RGB |
| APA106/PL9823 | 27 | RGB |
| FW1906/WS2811 RGBCCT | 28 | RGBCCT |
| UCS8904 | 29 | RGBW |
| SK6812/WS2814 | 30 | RGBW |
| TM1814 | 31 | RGBW |
| WS2805 | 32 | RGBCCT |
| TM1914 | 33 | RGB |
| SM16825 | 34 | RGBCCT |
| WS2811 White (three single-channel per IC) | 19 | white |
| WS281x WWA | 21 | amber ignored per source |
| WS2801 | 50 | clock/data |
| APA102 | 51 | clock/data |
| LPD8806 | 52 | clock/data |
| P9813 | 53 | clock/data |
| LPD6803 | 54 | clock/data |
WS2813/WS2815/WS2818 compatible variants depend on strip protocol; actual voltage, grouping, color order, current and reset timing datasheet-specific. Typical WS2812B 5V, WS2815 12V, SK6812 RGBW often 5V, WS2805 often 24V RGBCCT. Not universal.
PWM white 41, CCT 42, RGB 43, RGBW 44, RGBCCT 45, pins 1..5, external MOSFETs. 6-channel constant not implemented in registry. [PWM](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.cpp#L606-L616). On/off 40, virtual DDP RGB 80/RGBW 88, Art-Net RGB 82/RGBW 89 shown in network registry; check actual path before use.

## Drivers
Stable RMT preference and available channel -> RMT; otherwise I2S/LCD if available -> else I_NONE. First parallel I2S bus locks driver type (mixed timings caveat). Classic I2S1, S2 I2S0, S3 LCD parallel, C3 no I2S LED path. First ESP32 clocked bus hardware SPI, subsequent soft SPI. ESP8266 GPIO1 UART0, GPIO2 UART1, GPIO3 DMA, others bitbang. DMA memory overhead. RMT preferable for differing protocols. [bus_wrapper](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_wrapper.h#L1300-L1404).

## GPIO checks
[PinManager](https://github.com/wled/WLED/blob/v16.0.1/wled00/pin_manager.cpp#L206-L275): SDK pin validity and output capability plus reservations.
- Classic ESP32: ordinary flash pins 6–11 excluded; PICO/U4WDH exceptions; 16/17 conditional PSRAM except chip-specific cases. 34–39 input-only where exposed, GPIO20/24/28–31 generally absent. Strap/serial caution 0/2/5/12/15/1/3. Output candidates 4,13,14,18,19,21,22,23,25,26,27,32,33 if available.
- S3: 22–32 rejected (unconnected/flash); 33–37 reserved Octal flash or active Octal PSRAM; 19/20 USB when enabled; strap 0/3/45/46; 46 input-only; board-specific LED/USB/UART reservations. Quad PSRAM can expose 33–37 on appropriate package/board.
- S2: 22–32 rejected, strap 0/45/46, GPIO46 input only, JTAG 39–42 caution.
- C3: 12–17 rejected (comment describes 11–17 flash; SDK/package also matters), 18/19 USB conditional, strap 2/8/9, 20/21 UART.
- ESP8266 0–5 and 12–16 candidates; boot strap 0/2/15; 6–11 flash. Pin ownership and actual board exposure must be separately validated.

## HUB75
[HUB75 code](https://github.com/wled/WLED/blob/v16.0.1/wled00/bus_manager.cpp#L792-L865) flag WLED_ENABLE_HUB75MATRIX, experimental warning, ESP8266 compile error. Clamp physical panel width 16..128, height 16..64, chain 1..4. 64-high >1 panel limited to 1 without working PSRAM; half/quad scan, FM6124 special path, classic/S2 color depth reductions for large displays. No blanket guarantee all ICs. [Builds](https://github.com/wled/WLED/blob/v16.0.1/platformio.ini#L790-L894): esp32dev_hub75, esp32dev_hub75_forum_pinout, esp32s3dev_4MB_qspi_hub75 (HD-WF2 no PSRAM), adafruit_matrixportal_esp32s3, waveshare_esp32s3_32MB_hub75, esp32s3dev_16MB_opi_hub75. Default mic pins disabled to avoid conflicts.

## Memory and throughput
Composite+segment: 4*N+4*sum(L_i); ordinary RGB driver double buffer illustration 6*N extra; CCT/transition/driver DMA/effect overhead separate. Starting test sizes (not max): 8266 100–300, C3/S2 300–600, ESP32 500–1000, S3 1000–2000; S3 PSRAM start 2000 and test. Wire at 800kbit/s RGB 30us/pixel. T_ms=ceil(N/lanes)*8*channels/kbit_per_s + reset_ms; assuming full simultaneous balanced lanes and 0.3ms reset: 1200 RGB 1 lane 27.5 FPS, 2 lanes 54.6, 4 lanes 107.5, 8 lanes 208.3 theoretical. Actual driver/reset/render constraints lower.
Raw stream = N*channels*FPS*8 bit/s.

## Ethernet/audio/peripherals
[network.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/network.cpp#L1-L181), [ethernet](https://github.com/wled/WLED/blob/v16.0.1/wled00/wled_ethernet.h): esp32_eth, WLED_USE_ETHERNET, classic RMII profiles LAN8720/IP101; reserve RMII pins; S3+W5500 stable not established. PoE board must match profile.
[Audio source](https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_source.h): I2S INMP441, ICS-43434, SPH0645 timing; ADC platform-specific; PDM limitations S2/C3, S3 known SDK issues. Digital I2S uses I2S_NUM_0; check LED/audio conflicts. Example classic ESP32 3.3V/GND, SCK GPIO14, WS GPIO15 (strap caution; alternate pin advisable), SD GPIO32, L/R GND; configure software accordingly.
Usermod references: BH1750_v2, BME280_v2, AHT10_v2, ADS1115_v2, Temperature (DS18B20), LD2410_v2, multi_relay, PIR_sensor_switch, rotary encoder, OLED/TFT, SD, INA226, PWM fan, motion sensor. Exact path/support of every listed peripheral not independently established; verify directory and manifest. [Usermods](https://github.com/wled/WLED/tree/v16.0.1/usermods).

## Electrical
Strip-rated regulated power (WS2812B typically 5V); separate suitable ESP32 power regulation; common ground; 74AHCT125 5V logic buffer as appropriate, series resistor typically 220–470 ohm depending on signal, decoupling, branch fuses and power injection. Never power strip directly from MCU GPIO or apply 12/24V to 3.3/5V input. Long data runs differential transmission when appropriate. I=N*I_unit_mA/1000; P=V*I; margin e.g. 25% plus controller load; actual rated worst-case current per unit and wire/fuse limits. 300*55mA=16.5A, 5V=82.5W, 25% margin=20.625A/103.125W (illustrative). ABL not current sensor or overcurrent protection.

## Main development changes
[main const.h](https://github.com/wled/WLED/blob/main/wled00/const.h#L65-L150), [main LED limits](https://github.com/wled/WLED/blob/main/wled00/const.h#L596-L629), [main platformio](https://github.com/wled/WLED/blob/main/platformio.ini).
| MCU | RMT | Parallel hardware | BitBang |
|---|---:|---:|---:|
| ESP32 | 8 | 8/16 | 0 |
| S2 | 4 | 8/16 | 8 |
| S3 | 4 | 8/16 | 0 |
| C3 | 1 | 4 SPI | 8 |
| C5 | 1 | 8 PARLIO | 8 |
| C6 | 1 | 8 PARLIO | 8 |
| C61 | 0 | 0 | 8 |
| P4 | 0 (untested RMT) | 8 PARLIO | 8 |
C3/C5/C6 RMT 1 due to ISR flicker notes; C3/C5/C6/C61 MAX_LEDS=4096 main vs C3 16384 stable. C5/C6/P4 new build envs; C61 dedicated env not established. ESP8266 main digital budget 8, bitbang 4 configurable. Budgets do not guarantee simultaneous output. Main snapshot mutable.
Target recommendation from earlier research: ESP32-S3 N16R8 primary advanced development, classic ESP32 secondary mature/Ethernet; C3 compact lower channel count. This is a proposal, not hardware selected by user. Verify actual chip, flash, PSRAM, GPIO, strip voltage/current, firmware build, heap, FPS, Wi-Fi, OTA recovery and long-run behavior.
