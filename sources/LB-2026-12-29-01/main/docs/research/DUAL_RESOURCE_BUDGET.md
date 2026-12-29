# Equal dual-target resource budgets and optimization decisions

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.
All quantities H arithmetic or T design estimates except pinned source facts K. No target build/measurements. Common product features, no tier; plan conservative common envelope, optimize each backend and require both. See [baseline](DUAL_PLATFORM_BASELINE.md).
## Flash: 4MiB each
Shared [CSV](DUAL_PARTITIONS_CANDIDATE.csv), partition table 0xE000, bootloader offsets classic 0x1000, C3 0x0 by pinned [bootloader Kconfig L7–14](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/bootloader/Kconfig.projbuild#L7-L14). Table consumes 4KiB. Signed bootloader padding/size and silicon-specific limits must fit BEFORE table (classic secure boot V2 max constraints apply, cannot assume all 52KiB usable; C3 independent build). No extra app slot.
| Region | Start | KiB | End exclusive |
|---|---:|---:|---:|
|Boot/pretable reserve|0|56|0xE000|
|Table|0xE000|4|0xF000|
|NVS|0xF000|24|0x15000|
|OTA metadata|0x15000|8|0x17000|
|PHY|0x17000|4|0x18000|
|NVS keys candidate|0x18000|4|0x19000|
|Align/reserve|0x19000|28|0x20000|
|OTA0|0x20000|1792|0x1E0000|
|OTA1|0x1E0000|1792|0x3A0000|
|LittleFS|0x3A0000|320|0x3F0000|
|Tail reserve|0x3F0000|64|0x400000|
Total 4096KiB; app aligned64KiB, data4KiB. Slot 1,835,008B, signed/padded target floor(.85×slot)=1,559,756B=1523.20KiB both. Actual bootloader table generator/signing/map not run. NVS keys not enabled encryption. No factory third app, recovery UI both slots, verified wired recovery if both invalid; do not promise universal anti-rollback. 
Flash image reservation model (KiB not size measurement): SDK+RTOS+WiFi/lwIP+network/TLS 900; app state/render/audio/driver 240; web compressed 96 including recovery12, initial≤48; integrations/diagnostics 80; metadata/rodata/signing/padding 80; unassigned inside target 127.2. Sum 1523.2. **Same ceiling both**, separate linker maps: C3 RISC-V soft float/libgcc cost versus Xtensa FPU libraries unknown; no prediction that C3 smaller. Map each object into one category, avoid double counting SDK; actual image size including signature decisive. Compare -Os baseline vs -O2 selective hot functions and LTO only measured correctness/size/timing. Data 320KiB raw, candidate 32 presets/8 segments common, staged import≤32KiB P1, two generations and write scratch admission, FS metadata/wear actual. No coredump partition or raw PCM/secret logs; limited redacted counters. If either fails flash budget, reduce shared optional assets/implementation costs or defer same feature on both; do not remove signatures/rollback/auth or require replacement MCU.

## SRAM and lifetimes
Nominal 520 vs400KiB, C3 cache and ROM/revision differences, neither free heap. Use actual map, post-Wi-Fi baseline B (8BIT|INTERNAL and DMA), peak allocations, capability intersections (do not sum DMA+general), explicit largest block. RGB16 logical L×6, RGB8 TX double physical P×6; optional old transition +6L; map via arithmetic 1D where possible, preallocate state and effect scratch, no per-frame malloc. RMT SRAM hardware blocks separate from heap. 
| Component (KiB; incremental plan) | DEV-01 | DEV-02 | Evidence/ownership |
|---|---:|---:|---|
|RGB core arrays 300=3600B|3.52|3.52|H both; transition extra 1.76KiB |
|Audio standard upper planning reserve 31752B|31.01|31.01|T conservative both, target fixed/float delta measured |
|Render/segment/palette/state scratch|8|8|T common |
|Other task stacks/queues/pools|20|20|T excludes audio stack; C3 combine roles if measured not delete features |
|Web parse/transport|12|12|T streamed/chunked |
|TLS handshake transient placeholder|32|32|T one handshake, may exceed |
|RMT/driver+other overhead|8|8|T actual heap driver objects differ |
|Post-peak internal free reserve|40|40|T common |
|Total extra envelope|154.53|154.53|T; not SDK/WiFi baseline |
Deliberately equal conservative incremental reservation until target evidence; separate nominal arithmetic residual 365.47/245.47KiB **not available heap**. C3 smaller nominal and single core mean tighter headroom; reduce actual allocations not feature catalog. Optional Q15 arrays 2N int16 complex=4N vs float complex=8N, N window Q15=2N vs float4N: at512 save up to 3072B across these two arrays alone if no duplicate allocation; ring, twiddles, backend, DMA, stack and alignment separately measured. Keep 31752B reserve until target measured. Low profile 25608B (6,144B less) applies both, not C3-only edition. 
Peak threshold both free internal≥40960B, largest general≥24576B, DMA largest≥1.25×next aligned allocation, stack remaining≥max(25%,512B), early 32KiB alarm below admission. Check idle/boot/Wi-Fi/TLS handshake/render+audio+preview+commands, maintenance, long-run fragmentation; no unsafe heap queries in hot RMT window. Coalesce sampled counters after TX or bounded idle (WLED C3 evidence). Reserve network disconnect recovery memory. Single in-flight UI command, queue16, preview1 subscriber; one HTTPS handshake initially, separate UI control/WS sockets. Reject additional peak requests busy and retry backoff. 
## CPU and real-time admission
Classic 2×240MHz does not mean 480MHz available to one task; report per-core occupancy; C3 160MHz all tasks share one. Initial mean audio ≤15% of **one** core including capture/FFT, separate p99 DSP≤3ms (stretch2), target end-to-end p95≤100ms at 300px/60Hz; no guarantee. Both use budgets measured against simultaneous Wi-Fi+render+audio, reserve idle/WDT and CPU headroom. Illustrative full period 16.667ms for60Hz; classic 4.0M cycles/core, C3 2.667M cycles total before overhead. At 15% audio allocation 24k/H256 hop10.667ms: 384k vs256k cycles per hop equivalent; 16k/H128 8ms:288k vs192k; 24k/H512 21.333ms:768k vs512k. At p99 3ms, 720k vs480k cycles; p99≠mean or WCET. On C3 initial *planning* mean occupancy audio15%, render25%, control/network+WiFi/ISR≤35%, ≥25% slack incl idle/other (actual sample classification nonoverlap); for classic same per-busy-core limit 75% provisional with work split only after measurement. Not measured or validated; deadline misses, burst/ISR latency and p99 separately gate. C3 FFT overrun: fixed point and data layout, optimize windows/LUT, skip obsolete analysis with explicit gap/quality if appropriate, maintain capture; common H512 alternative 46.875 featureHz and additional analysis latency; compare same-band definitions and quality. 16k/256/128 has higher update rate and lower Fmax; not guaranteed less CPU, no forced profile downgrade. If required common performance fails, optimize/re-budget, report not ready rather than ship degraded SKU. 
RMT pinned [ESP32 caps](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32/include/soc/soc_caps.h#L279-L286), [C3 caps](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32c3/include/soc/soc_caps.h#L247-L260), [driver allocation/refill](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_tx.c#L103-L154), L244–253 unsupported DMA. Both one symbol per WS bit model. 
| target | symbols candidates | blocks | hardware bytes | half-buffer at1.30µs |
|---|---|---|---|---|
|classic|64 /128 /256|1/2/4|256/512/1024|41.6/83.2/166.4µs|
|C3|48 /96|1/2|192/384|31.2/62.4µs|
C3 96 candidate uses both TX blocks if assigned at first channel, no second TX simultaneously; actual occupancy/driver bounds measured, do not allocate across RX by assumption. GDMA C3 3 pairs (not all free; I2S+SPI DMA share controller). Native RMT no DMA. 20MHz clock candidate, real lot timing not universal. Dedicated SPI-DMA alternative if RMT refill fails: encode 3 bits per LED bit=9P bytes, or 4 bits=12P, reset tail ceil(reset_us×SPI_Hz/8e6), alignment/descriptors; 300 pixels 2700/3600B plus tail (105B at2.4MHz or140B at3.2MHz/350us). Actual symbol high/low and SPI idle-low/reset need lot validation, dedicated bus/no CS ambiguity, immutable DMA transfer, completion fence, no double count with RMT path; both architecture candidates. I2S LED parallel excluded to preserve mic, C3 has only one. 
Wire=24P×bit+350µs example. Both same serialization limit; no guarantee equal measured CPU/FPS. 
|LEDs|1.25us ms|max FPS|1.30us ms|max FPS|60Hz serial slack ms|RGB bytes L=P|
|---:|---:|---:|---:|---:|---:|---:|---:|
|100|3.35|298.51|3.47|288.18|13.20|1200|
|150|4.85|206.19|5.03|198.81|11.64|1800|
|300|9.35|106.95|9.71|102.99|6.96|3600|
|450|13.85|72.20|14.39|69.49|2.28|5400|
|500|15.35|65.15|15.95|62.70|0.72|6000|
|600|18.35|54.50|19.07|52.44|-2.40|7200|
|1000|30.35|32.95|31.55|31.70|-14.88|12000|
|2000|60.35|16.57|62.75|15.94|-46.08|24000|
Theoretical 60Hz ≤543/522 px at two bit profiles; 1000/30 theoretical slack1.783ms 1.30us. P0 common reference 100/150/300, 300/60 nominal, delivered≥55 only explicit degraded floor, normal frame miss<0.1% defined test; 600/1000/2000 capacity characterization only. 300/60 serial slack6.957ms 1.30us, overlap possible with buffer fence; C3 cannot assume independent cores. Stress logic analyzer zero corrupt/unexpected pulses incl WiFi reconnect/heap sampling/TLS, jitter and delivered/latch (not submitted) FPS. 
## DSP detail and optimization tradeoffs
Common 24k/512/256 periodic Hann and fixed band schema initial; alternate 16k/256/128; 24k/512/512 same bins slower update candidate both. BCLK64Fs=1.536/1.024MHz; bin spacing46.875/62.5Hz; window21.333/16ms; update93.75/125/46.875Hz; Fmax min(10000,.423Fs,15000)=10000/6768Hz. 6×128×8=6144B DMA, staging1024; nominal coverage32/48ms (actual smaller); 19456+24N+8 =31752/25608 conservative bytes includes stack/driver estimate. Startup first 4096 frames discard then fresh history; 170.67+21.33ms /256+16ms not steady-state latency. Signed24 alignment/slot confirmed by logic trace; clip before gain; DC15Hz, RMS/peak/fast bass IIR, Hann, power spectrum one-sided normalization (special DC/Nyquist, window energy) and physically valid band aggregation, feature gain bounded, smoothing, snapshot. 
WLED direct source integer FFT on C3 [L130–152,449–474](https://github.com/wled/WLED/blob/29b389df1c1aaec6ff53aea742d17063b985906c/usermods/audioreactive/audio_reactive.cpp#L130-L152); L449 comment about C3 timing TODO not benchmark. ESP-DSP ANSI fixed-point and float reference candidates; actual library exact version/license/normalization/scale/bit reversal required. Q15 fixed reference model independent, per-stage 1/2, wide intermediate, saturation counters, float64 DFT oracle. [18 cases /3474 bins](DUAL_PLATFORM_MODEL_RESULTS.md) passed limited absolute thresholds, 0 intermediate saturation in sample; small amplitudes relative error may be high, real quiet noise and musical features need validation. Do not mistake tested JS model for ESP-DSP code or target timing. For implementation fixed point DC/RMS/squared energy uses bounded accumulators and explicit widening (512×32768² exceeds signed32); FFT output block scaling normalized to common power units; Q15 rounding/saturation, low-amplitude precision and DC removal regression, compare both backends identical sample traces. Float on classic possible if same semantic tolerance; C3 soft float acceptable only cold setup math or proven performance. No per-pixel float requirement; LUT for palette/sine/gamma, integer lerp with checked wide products; power clamp final quantized codes; avoid sqrt per bin if power suffices, finite table/gain. 
| optimization | adoption / tradeoff |
|---|---|
|Fixed point Q15/Q16|candidate shared hot path, explicit scale/rounding/saturation; compare oracle and real CPU|
|Float32 DSP|classic candidate FPU; C3 softfloat reference/cold only unless measured; maintain parity|
|Radix2 shared FFT vs DFT/Goertzel|FFT common bands, Goertzel/IIR bass narrow use, DFT oracle not hot|
|Preallocation/arena|allocate at prepare, admission and checked size; retained idle buffers trade RAM for predictable timing|
|Zero-copy|only immutable lease/driver completion, bounded copies for small AudioFeatures; avoid dangling DMA|
|Bounded queues/event scheduling|latest preview/feature overwrite, no command silent drop, cooperative yield/no core1 on C3|
|IRQ/cache/flash|IRAM-safe full path verify, maintenance serialization, no disabled watchdog|
|LUT/asset compression|prebake browser/build, gzip same content both, avoid device decompression; map cost|
|Adaptive quality|same effect identity and explicit telemetry; optional preview/detail first, actual quality comparison|
|Power/clock|monotonic scheduler, no light sleep disrupting I2S/RMT without tested lock; measure thermal/energy, not assume FPS saves LED power|
Evidence: [C3 GDMA and I2S caps](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32c3/include/soc/soc_caps.h#L155-L225), [I2S read/disable code](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_i2s/i2s_common.c#L1372-L1404), L1514–1559 per wait timeout. Real signed artifact, memory, CPU, latency, electrical and endurance tests all open.

HA P0 delta: explicitly account permanent MQTT socket, discovery generation, finite outbox, TLS handshake/reconnect overlap with UI/audio/render, storage and OTA. Prior numeric targets are candidates, not proof of fit. [LMA resource policy](../architecture/RESOURCE_MANAGEMENT.md).

SDK6 candidate impact: remeasure libc/stdio and allocator overhead, Mbed TLS 4.x/PSA code and transient heap, managed MQTT/cJSON dependencies, WebSocket and network state, IRAM/DRAM map, bootloader/partition alignment and signed padded size. No vendor example savings deducted from budget. Preserve 1,559,756 B signed target and 40/24 KiB thresholds, DMA and stack reserves, actual 300/60 target. [Qualification](../architecture/TOOLCHAIN_QUALIFICATION.md).
