> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/78-92-inmp441-i2s-dsp-audio-reactive.md).

# LUMA — 78–92: INMP441, I²S, DSP ve ses tepkili aydınlatma
Tarih: 2026-12-12. Durum: **INCOMPLETE — doğrulanmış kısmi araştırma ve düzeltme revizyonu.** Bu dosya önceki Deep Research metninin hatalı önerilerini geçersiz kılar; tam kaynak denetimi veya cihaz benchmarkı yapılmış izlenimi vermemelidir. Üretim kodu değildir. Kullanıcı gereksinimi: ESP32 + WS2812B + INMP441, özgün yerel firmware. S3 referans aday, klasik ESP32 uyumluluk profili; SKU kesinleşmedi.
 
## 0. Kanıt sınıfları, kapsam ve denetim geçmişi
[D] veri sayfası / resmi doküman; [K] bu oturumda okunan kaynak; [H] hesap; [T] tasarım tahmini veya hedef; [A] açık doğrulama. Bağımsız fiziksel ölçüm yok. Üreticinin yayımladığı benchmark Luma ölçümü değildir. İki dilde aynı üretici sayfası bağımsız ölçüm değildir.
- Tur 1: önceki metin ve ilk 15 maddelik komut yeniden okundu. Hatalar: FPU yok, 8×64 byte DMA, Fs ikiye katlama, 22.05 kHz geçersiz, RMS yerine mutlak ortalama, MF4 senkronizasyon, timestamp varsayımı, 33 dBA zorunlu üst sınır, dijital gain ile akustik clipping giderme, 30 ms koşulsuz hedef. Hepsi aşağıda düzeltilmiştir.
- Tur 2: üretici DS-INMP441-00 rev 1.1 (2014-05-21) sayfa 4/5/10/11/12 görsel tabloları; Espressif I2S ve SMP belgeleri; ESP-DSP benchmark; WLED stable iki dosya; Luma ilgili dokuz belge metninden hedefli eşleşmeler. Lifecycle sayfaları farklı durum veriyor (NRND vs obsolete), garanti tedarik sonucu çıkarılmadı.
- Tur 3: formül üzerinden 42 FFT kombinasyonu, zaman penceresi/hop/clock/CPU/RAM hesabı, 1000 LED fiziksel aktarım alt sınırı; kaynaklar arası çelişki ve karşıt görüş. Matematiksel model gerçek zamanlı test değildir. İlk turda host testi yapılmadı; ek turda 42 profil için NumPy matematiksel oracle yürütüldü (§16); aday firmware backend testi değildir. Tam bağımsız uzman incelemesi yapılmadı.
- Git başlangıç HEAD: 6034326058078a8e21c1fe1945c340f822b03c0e, main. Bu rapor dışındaki dosyalar değiştirilmemelidir.
 
## 1. INMP441: fiziksel gerçekler
[D1] tablo 1–3, şekil 7–11. MEMS + analog conditioning + sigma-delta ADC/dijital alçak geçiren filtre + I2S. Omni, tek kanal, alt port, 4.72×3.76×1 mm; -40…85°C. 24-bit signed two's complement, MSB-first, Philips I2S bir bit gecikmeli; 32 clock/slot, 64 clock/frame. L/R=0 sol, 1 sağ, boş slot ve LSB sonrası SD yüksek empedans. 24-bit taşıyıcı çözünürlüğü gerçek 24-bit akustik hassasiyet demek değildir.
| Özellik | Değer / koşul |
|---|---|
| VDD çalışma | 1.62–3.63 V; 3.3 V ortak mantık önerisi |
| Akım normal | 1.8V: 1.4 tipik /1.6 mA maks; 3.3V: 2.2/2.5 mA |
| Standby | maks 0.8 mA |
| Power-down | maks 2 µA @1.8V, 4.5 µA @3.3V |
| Duyarlılık | -26 dBFS tipik, -29…-23, 1 kHz /94 dB SPL |
| SNR / EIN | 61 dBA /33 dBA SPL tipik, A-weighted |
| Dinamik aralık / max giriş | 87 dB /120 dB SPL peak; ürün sayfası 120 dB SPL @10% THD |
| THD | 105 dB SPL'de maks %3 |
| Akustik -3 dB sınırları | 60 Hz, 15 kHz; bu aralık tam düz veya tüm Fs için garanti değil |
| Digital filtre | passband 0.423Fs; stopband 60 dB min, group delay maks 17.2/Fs; ripple ±0.04 dB |
| Noise floor | -87 dBFS A-weighted RMS, tipik; sessiz odada ölçülen toplam gürültü garanti üst sınırı değildir |
| SCK / WS | 0.5–3.2 MHz /7.8–50 kHz; yüksek/düşük süre ≥50 ns, WS hold ≥20 ns |
| Logic | VIH≥0.7VDD, VIL≤0.25VDD; 5V bağlanmaz |
 
[H] 94 dB SPL 1kHz nominal peak 10^(-26/20)≈0.05012 FS, yaklaşık 420426 signed24 count; RMS≈0.03544. Datasheet sinüs referanslı dBFS ile peak-FS RMS metrik farkı 3.0103 dB; UI ölçü birimini açık etiketle. SPL tahmini yalnız kalibre 1kHz referans ve tanımlı weighting ile; telefon ses seviyesi ölçer yerine pazarlanmaz. 120 dB SPL ve dijital full-scale aynı olay değildir.
[H] 24k: BCLK 1.536MHz, 4096 frame ilk startup sıfırı ≈170.67ms, standby dönüş 256 frame≈10.67ms, CHIPEN power-down dönüş 2048 frame≈85.33ms. Datasheet startup ile VDD restart ifadesi farklı; ilk açılışta en az 4096 frame at ve ölç; standby↔power-down doğrudan geçiş önerilmez. Güçsüz mikrofon girişine aktif clock verilmez.
[A] TDK İngilizce [D2] NRND, Almanca ürün sayfası obsolete; tarih/snapshot çelişkisi açık. INMP441 şartı korunur; lot/tedarikçi, doğrulanmış stock, PCN/PDN, yeni tasarım için second-source mekanik/elektrik profili ve örnek kabul testi gerekir. ICS-43434/SPH0645 karşılaştırma adayları, pin/clock/port ve lifecycle doğrulanmadan drop-in kabul edilmez. Sahte modül teşhisi: işaret/lot izlenebilirliği, 1 kHz 94dB referans, quiet chamber noise, akım, frame/padding, swept frequency; tek bir semptom sahtelik kanıtı değil.
 
## 2. ESP32 / ESP32-S3 I2S ve DMA
[D3,D4,D5] modern channel RX API: i2s_new_channel, i2s_channel_init_std_mode, enable, bounded i2s_channel_read, disable, delete; legacy i2s_driver_install/i2s_read ayrı sürücü ailesi (aynı portta karıştırma). Arduino wrapper seçilen core/IDF sürümüne bağlı; kaynak [D6]. Klasik ESP32 ve S3 iki I2S denetleyici; klasik ESP32 single-precision FPU içerir. Double software maliyeti nedeniyle float; S3 SIMD avantajı ölçüme bağlı. SDK 5.5.x başlangıç adayı, sürüm kilitlenmeli; upstream güncel IDF 6.x API farkları ayrıca denetlenmeli.
 
**Güvenli başlangıç:** ESP master RX, Philips format, stereo wire ve stereo DMA 32-bit slot, WS 32 BCLK/yarı frame, MCLK pin kullanılmaz, mic L/R=GND; iki 32-bit sözcükten yalnız sol sample seçilir. Slot mask mono optimizasyonu ancak logic analyzer + signed test ile; Fs ikiye katlanmaz. DMA düzeninde söz dizimi ile gerçek wire format farklı olabilir. Little-endian RAM kelimesi I2S MSB-first tel sıralamasını değiştirmez. Varsayılan left-justified varsayımı ölçülmeden üretimde kullanılmaz.
 
Pseudocode, doğrulanmış left-aligned word için:
    u = (word_unsigned >> 8) & 0xffffff
    s = u >= 0x800000 ? int64(u)-0x1000000 : int64(u)
    x = float(s)/8388608.0
Test vektörleri 0x00000000→0, 0x7fffff00→8388607, 0x80000000→-8388608, 0xffffff00→-1. Alt 8 bit mic high-Z olduğundan her zaman sıfır varsayılmaz. Sağ slot, byte order, bir-bit kayması ve sessiz slot regresyon testi. Clipping sayacı gain öncesi; 105 dB THD davranışı ayrıca test. Clock source/APLL seçimi frekans doğruluğu ve başka kaynakların sahipliğine bağlı; gerçek WS/BCLK osiloskopla ölç.
 
[H] DMA frame 2×32 bit=8 byte. 6 descriptor ×128 frame ×8=6144 B (+descriptor/alignment/driver overhead). Her descriptor 1024 B, 5.333ms @24k, toplam nominal 32ms; gerçek overflow marjı aktif/in-flight descriptor ve queue doluluğuna bağlı. Eski raporun 8×64=512 B hesabı frame ile byte'ı karıştırır: 8×64×8=4096B (stereo32), mono32 2048B. DMA callback ISR yalnız notification/counter; read timeout 20ms aday, short read biriktir/sequence gap işaretle; RX overflow olayını say, eski data ile FFT karıştırma. TX underrun ayrı LED sürücüsü metriği. DMA descriptor pointer ömrü sürücüye ait; callback pointer'ı kalıcı depolama yok. Statik ring SPSC veya tek görev; ring doluysa bounded drop + discontinuity, stale veri yığma yok.
 
Classic: I2S RX portunu LED parallel I2S'den ayır; RMT non-DMA interrupt refill Wi-Fi/flash yükünde sınanmalı; SPI dedicated DMA alternatif. S3: RMT DMA tek TX kapasitesi kabulü, LCD_CAM alternatif; GDMA ve internal memory rezervasyonu test. İki I2S portu var diye DMA, GPIO, APLL, IRQ sınırsız değil. PSRAM sıcak ses ve descriptor için varsayılan değil; SDK capability, cache-off, alignment ve largest block doğrula. Flash/OTA sırasındaki IRAM-safe tüm çağrı zinciri ve buffer yerleşimini doğrula; gerekiyorsa ses pipeline güvenli duraklatılır. Wi-Fi modem sleep kapatma test değişkeni, router WMM kapatma evrensel çözüm değil. GPIO matrix yön ve pin/strap/USB/flash/PSRAM çakışmasını board profile engeller.
 
## 3. Elektronik ve mekanik
[D1] fig 7: 0.1 µF VDD yakınında, SD 100k pulldown, L/R ve CHIPEN tanımlı. 3.3V regüle rail; GND ortak ve sürekli plane, yüksek LED akımı mic dönüş hattından akmamalı. Yüksek akım dağıtımı/fuse/level shifter ayrı 48–57 raporu. LED data level shifter tasarımını I2S clock hattına kopyalama; SCK/WS kısa, SD giriş; ground referansı, scope ringing/overshoot olursa kaynak uç 22–47Ω seri direnç deneme (hedef değil zorunlu). I2S kart içi/çok kısa kablo; uzun kabloda kesin metre garantisi yok; uzak mikrofon için differential taşıma veya ayrı cihaz feature sync. Pull-down modülde var mı ölç. Modül PCB üzerinde VDD kondansatör ve CHIPEN bağlantısı bilinmiyorsa şeması/süreklilik testi; çıplak MEMS üretici land pattern, akustik delik, reflow ve keepout esas. Toz/mesh/gasket portu tıkamamalı; bas sızıntısı ve rezonans sweep. RF anteninden/indüktörden/LED güç dönüşünden uzaklık; ferrit/LC ancak regülatör stabilitesi ve gürültü ölçümüyle. ESD harici erişim noktalarında düşük kapasitans koruma; port tıkanma, montaj gerilimi, titreşim testleri. 
 
Referans bağlantı (pinler aday, kart onayı değil):
| INMP441 | Klasik ESP32 örnek | S3 örnek |
|---|---|---|
| VDD/GND | 3V3/GND | 3V3/GND |
| SCK | GPIO26 çıkış | GPIO4 çıkış |
| WS | GPIO25 çıkış | GPIO5 çıkış |
| SD | GPIO32 giriş | GPIO6 giriş |
| L/R | GND | GND |
| CHIPEN (varsa) | VDD veya güvenli mute control | aynı |
Pinler gerçek modül, diğer çevre birimleri ve boot/strap/USB/PSRAM sahipliğine göre değişir. GPIO 25/26 klasik DAC alternatif fonksiyonları nedeniyle pin ownership gerekli. Mic supply switch kullanılırsa clock/SD backpower engellenir, GPIO high-Z/low, power sequencing test. 5V LED rail'e doğrudan mic bağlama.
 
## 4. Kaynak düzeyi WLED ve rakipler
[K1,K2] 2026-07-07 yayınlanan v16.0.1 stable (release API), main HEAD 2026-12-11 bd325a45846fd5be1c95b877b299377d6a08be0e; ilk yol 404 döndürdü; sonraki tree incelemesi yeni audioreactive_v1 dizinini buldu, aşağıdaki ek denetimle güncel kaynaklar okundu. Stable blob SHA: audio_reactive.cpp 196fba353ccb6f2eed43cd519767efbb37c2da90, audio_source.h 5afb83bd3ac7de569720525c6f5a38d7652a113c. 
- audio_reactive.cpp L234–245: Fs=22050, N=512, 256 lower bins; 23.22 ms pencere. L282–340: ArduinoFFT<float>, ESP-DSP float veya int16 compile branches, allocation/alignment/twiddle/window. L350–379 scheduling/read/mic filter. L399–433 DC removal, Blackman-Harris/Flat-top compile seçenekleri, FFT, magnitude, major peak, ESP32/S3 optimize. Bu kaynak tek bir FFT kütüphanesi kullanıldığı iddiasını çürütür. L1207–1325 send/receive/version checks; L1514–1516 multicast; L1721 task creation. 16 bant GEQ, AGC, squelch, volume feature; tam AGC katsayıları, band map ve task stack/priority audit açık.
- audio_source.h L180–188: 8 DMA block, _blockSize; L273–298 legacy install/set pin/clock; L325 blocking i2s_read portMAX_DELAY; L785–786 özel SPH0654 timing workaround (INMP441 genellemesi yapılmaz). Luma bounded timeout, owned pin/driver release, explicit error/diagnostics önerir.
- Stable V2 sync L800–812 packed 44B: header6, reserved2, raw float offset8, smoothed float12, peak byte16, reserved17, FFT16 bytes18–33, reserved34–35, magnitude float36, major peak float40. V1 L814–825 88 B ABI padding. V2'de timestamp/sequence/auth yok; MF4 ve zaman etiketli native paket iddiası geri çekildi. WLED dokümanı multicast 239.0.0.1:11988. WLED uyumu ayrı opt-in adapter, finite/range/length/version kontrolleri, golden wire fixtures; native Luma güvenli protokol yerine geçmez.
- WLED-MM release notu [R1] audio sync latency; MoonModules AudioReactive usermod issue #7 [R2] major peak, FFT kalite testi ve gate konusunda pratik ipuçları, ölçüm verisi değildir. Atuline/WLED SR kökeni [R3], athom fork Luma 07 raporunda. LedFx [R4] PC audio/Mel yaklaşımı, FastLED [R5] callback/LED sürücü, Pixelblaze [R6] pattern API; tam commit-pinned algoritma karşılaştırması açık. MoonLight [R7] release notları Hann/DC/16 band, ayrı proje. Govee, Nanoleaf, Twinkly, SignalRGB, xLights ticari/desktop işlevlerine dair algoritma iç yapısı doğrulanmadı; yalnız tasarım fikirleri, ürün üstünlüğü iddiası yok.
- Örnek issue: WLED #5596 (DDP fanout/HTTP starvation), #5842 (AirPlay talebi), audio_source main web indexinde #5391 APLL/ethernet conflict notu; çözümün tüm sürümler için geçerli olduğu söylenemez. Luma 28–37 #5904 / #6001 kayıtları bağımsız tekrar doğrulanmalı.
 
## 5. DSP: matematik, maliyet, ters görüşler
x normalized signed24, block B=128; fs=24k, float32, no heap per frame. Aşağıdaki işlem/memory değerleri teorik, target runtime değil. Eşik/gain özellik alanında, ham FFT öncesi sert sample gate/compressor uygulama (harmonik distorsiyon, yanlış onset). DSP de-mean yerine düşük fc streaming DC filter, ham clip ayrı; gain yalnız görsel feature. 
| Yöntem | Matematik / pseudocode | Maliyet ve gecikme | Karar / risk |
|---|---|---|---|
| DC removal | y=x-prevx+r*prevy; r=exp(-2πfc/Fs) | O(1), 2 state=8B, örnek başına 1 mul/2 add; fc=15Hz r≈0.99608 | MVP; bass korunur, reset transient |
| HP/LP/BP IIR | y=b0*x+b1*x1+b2*x2-a1*y1-a2*y2 | 5mul+4add, 4 state+5coeff=36B, group delay frequency-specific | bass envelope için 45–160 Hz aday; katsayı stability/response ölç |
| FIR | y=sum b[k]x[n-k], k=0..M-1 | O(M), ~8M B, linear-phase delay (M-1)/2Fs, M=63→1.29ms | yalnız decimation veya ihtiyaç; pahalı |
| Noise floor | quiet block dBFS alt percentile/slow EWMA; freeze during events | O(1) EWMA veya O(K) histogram; 64 bins=256B | ortam uyumu; müzikte floor creep engelle |
| Hysteretic gate | open if L>floor+10dB; close if L<floor+6dB 300ms | O(1), 3 state, hold intentional | false trigger/silence tradeoff; manuel override |
| Adaptive suppression | band power max(0,P-noiseP) | O(bands), 16×4B estimate | opt-in; spectral subtraction gerçek müziği silebilir |
| RMS | sqrt(sum(x²)/B) | O(B), one sum, 1 sqrt/block | tüm örnekleri kullan; EMA(abs) RMS değildir |
| Peak | max(abs(x)) | O(B), 4B state | hızlı transient, click hassas |
| Envelope | y=a*y+(1-a)*v, a=exp(-dt/tau), attack/release ayrı | O(1), 4B + coeff; tau=15/180ms aday | zaman tabanlı, frame rate bağımsız |
| AGC | target dB - level dB; clamp gain -12…+24dB, slow boost/fast reduce | O(1)/block; freeze silent, bounded slew | görsel normalize; noise pumping önle |
| Compressor | above threshold T, Lout=T+(L-T)/ratio | O(1)/feature, ratio 3:1 aday | dinamik renk tepkisi; ham ses kırpma yok |
| Limiter | clamp(output,0,1), soft knee optional | O(1) | LED parlaklığı ayrıca güç güvenliği; mic clipping geri dönmez |
| Normalization | gain applied to features, bounded reference scale | O(bands) | max per frame ile ritim kaybolur; fixed/slow reference |
| Smoothing | EMA veya median3 onset path hariç | O(1) per band, 3 values median | excessive smoothing gecikme yaratır |
| Clipping | abs signed sample≥0.99FS say, consecutive near-rail ayrıca | O(B), counter | akustik overload gain ile giderilmez; kullanıcıya uzaklaştır uyarısı |
| Silence | gate state + 1s quiet timer, wake 2 frames | O(1) | ambient crossfade, microphone fault ile karıştırma |
 
Pipeline pseudocode:
    read bounded block; verify sequence / sample count / valid
    if discontinuity: reset history, invalidate onset, publish degraded
    normalize; raw_peak_and_clip; dc_block; compute RMS and bass energy
    update quiet_floor only on confidently quiet blocks
    gate = hysteresis(level, floor); update gain only if valid and gate open
    append cleaned samples; every H new samples:
        window; FFT; power; band integration; flux from pre-AGC log power
        if valid and gate: onset candidate; else reset onset history
        publish timestamped feature snapshot, quality/confidence
    renderer maps features through bounded gain/attack/release and power limiter
No adaptive feedback from rendered brightness to mic gain except interference diagnostics; LED PSU acoustic coil noise can form positive feedback. Floor learning with LEDs on and off; calibrate without music, abort if nonstationary.
 
## 6. FFT, tüm kombinasyonlar ve kütüphane
[H] Fs=8000,16000,22050,24000,32000,44100,48000 tümü INMP441 clock aralığında (64Fs 0.512–3.072 MHz); N mikrofondan bağımsız yazılım parametresi. 8k çok alt sınıra yakın, clock toleransı ölç. Nyquist=Fs/2, passband=0.423Fs; akustik 60–15k ayrı limit. N güç 2; 2048/4096 hardware değil memory/CPU/latency admission koşullu. Aşağıda 50% overlap H=N/2, 0% hop=N, 75%=N/4. 0% FFT/s ve FFT CPU yarıya, 75% iki katına. Pencere süresi latency garantisi değil; hop, age, pipeline ayrıca. 
| Fs Hz | N | BCLK MHz | Δf Hz | Pencere ms | %50 hop ms | FFT/s | RAM KiB* | FFT çekirdek % klasik/S3** |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 8000 | 128 | 0.5120 | 62.500 | 16.000 | 8.000 | 125.00 | 3.01 | 0.54 / 0.47 |
| 8000 | 256 | 0.5120 | 31.250 | 32.000 | 16.000 | 62.50 | 6.01 | 0.60 / 0.52 |
| 8000 | 512 | 0.5120 | 15.625 | 64.000 | 32.000 | 31.25 | 12.01 | 0.67 / 0.58 |
| 8000 | 1024 | 0.5120 | 7.813 | 128.000 | 64.000 | 15.63 | 24.01 | 0.74 / 0.64 |
| 8000 | 2048 | 0.5120 | 3.906 | 256.000 | 128.000 | 7.81 | 48.01 | 0.81 / 0.70 (tahmin) |
| 8000 | 4096 | 0.5120 | 1.953 | 512.000 | 256.000 | 3.91 | 96.01 | 0.88 / 0.76 (tahmin) |
| 16000 | 128 | 1.0240 | 125.000 | 8.000 | 4.000 | 250.00 | 3.01 | 1.08 / 0.94 |
| 16000 | 256 | 1.0240 | 62.500 | 16.000 | 8.000 | 125.00 | 6.01 | 1.21 / 1.05 |
| 16000 | 512 | 1.0240 | 31.250 | 32.000 | 16.000 | 62.50 | 12.01 | 1.34 / 1.16 |
| 16000 | 1024 | 1.0240 | 15.625 | 64.000 | 32.000 | 31.25 | 24.01 | 1.47 / 1.27 |
| 16000 | 2048 | 1.0240 | 7.813 | 128.000 | 64.000 | 15.63 | 48.01 | 1.62 / 1.40 (tahmin) |
| 16000 | 4096 | 1.0240 | 3.906 | 256.000 | 128.000 | 7.81 | 96.01 | 1.77 / 1.53 (tahmin) |
| 22050 | 128 | 1.4112 | 172.266 | 5.805 | 2.902 | 344.53 | 3.01 | 1.48 / 1.29 |
| 22050 | 256 | 1.4112 | 86.133 | 11.610 | 5.805 | 172.27 | 6.01 | 1.67 / 1.45 |
| 22050 | 512 | 1.4112 | 43.066 | 23.220 | 11.610 | 86.13 | 12.01 | 1.85 / 1.60 |
| 22050 | 1024 | 1.4112 | 21.533 | 46.440 | 23.220 | 43.07 | 24.01 | 2.03 / 1.76 |
| 22050 | 2048 | 1.4112 | 10.767 | 92.880 | 46.440 | 21.53 | 48.01 | 2.23 / 1.93 (tahmin) |
| 22050 | 4096 | 1.4112 | 5.383 | 185.760 | 92.880 | 10.77 | 96.01 | 2.44 / 2.11 (tahmin) |
| 24000 | 128 | 1.5360 | 187.500 | 5.333 | 2.667 | 375.00 | 3.01 | 1.62 / 1.41 |
| 24000 | 256 | 1.5360 | 93.750 | 10.667 | 5.333 | 187.50 | 6.01 | 1.81 / 1.57 |
| 24000 | 512 | 1.5360 | 46.875 | 21.333 | 10.667 | 93.75 | 12.01 | 2.01 / 1.74 |
| 24000 | 1024 | 1.5360 | 23.438 | 42.667 | 21.333 | 46.88 | 24.01 | 2.21 / 1.91 |
| 24000 | 2048 | 1.5360 | 11.719 | 85.333 | 42.667 | 23.44 | 48.01 | 2.43 / 2.10 (tahmin) |
| 24000 | 4096 | 1.5360 | 5.859 | 170.667 | 85.333 | 11.72 | 96.01 | 2.65 / 2.29 (tahmin) |
| 32000 | 128 | 2.0480 | 250.000 | 4.000 | 2.000 | 500.00 | 3.01 | 2.15 / 1.87 |
| 32000 | 256 | 2.0480 | 125.000 | 8.000 | 4.000 | 250.00 | 6.01 | 2.42 / 2.10 |
| 32000 | 512 | 2.0480 | 62.500 | 16.000 | 8.000 | 125.00 | 12.01 | 2.68 / 2.32 |
| 32000 | 1024 | 2.0480 | 31.250 | 32.000 | 16.000 | 62.50 | 24.01 | 2.95 / 2.55 |
| 32000 | 2048 | 2.0480 | 15.625 | 64.000 | 32.000 | 31.25 | 48.01 | 3.24 / 2.80 (tahmin) |
| 32000 | 4096 | 2.0480 | 7.813 | 128.000 | 64.000 | 15.63 | 96.01 | 3.54 / 3.06 (tahmin) |
| 44100 | 128 | 2.8224 | 344.531 | 2.902 | 1.451 | 689.06 | 3.01 | 2.97 / 2.58 |
| 44100 | 256 | 2.8224 | 172.266 | 5.805 | 2.902 | 344.53 | 6.01 | 3.33 / 2.89 |
| 44100 | 512 | 2.8224 | 86.133 | 11.610 | 5.805 | 172.27 | 12.01 | 3.70 / 3.20 |
| 44100 | 1024 | 2.8224 | 43.066 | 23.220 | 11.610 | 86.13 | 24.01 | 4.06 / 3.51 |
| 44100 | 2048 | 2.8224 | 21.533 | 46.440 | 23.220 | 43.07 | 48.01 | 4.47 / 3.86 (tahmin) |
| 44100 | 4096 | 2.8224 | 10.767 | 92.880 | 46.440 | 21.53 | 96.01 | 4.88 / 4.21 (tahmin) |
| 48000 | 128 | 3.0720 | 375.000 | 2.667 | 1.333 | 750.00 | 3.01 | 3.23 / 2.81 |
| 48000 | 256 | 3.0720 | 187.500 | 5.333 | 2.667 | 375.00 | 6.01 | 3.63 / 3.15 |
| 48000 | 512 | 3.0720 | 93.750 | 10.667 | 5.333 | 187.50 | 12.01 | 4.02 / 3.48 |
| 48000 | 1024 | 3.0720 | 46.875 | 21.333 | 10.667 | 93.75 | 24.01 | 4.42 / 3.82 |
| 48000 | 2048 | 3.0720 | 23.438 | 42.667 | 21.333 | 46.88 | 48.01 | 4.86 / 4.20 (tahmin) |
| 48000 | 4096 | 3.0720 | 11.719 | 85.333 | 42.667 | 23.44 | 96.01 | 5.31 / 4.59 (tahmin) |

* RAM modeli: mono float ring 4N, complex float FFT 8N, window 4N, twiddle rezervi 4N, power/prev arrays toplam 4N+8 =24N+8 B; DMA, stack, descriptor, FFT backend ekstra ayrı. 2048/4096 değerleri varsayılan backend table limitiyle doğrulanmalı. 
** ESP-DSP resmi benchmark [D7], radix2 float complex, O2 cycle klasik/S3 N128=10342/8999, N256=23210/20139, N512=51503/44594, N1024=113205/97847. 240MHz tek çekirdek varsayımı; dönüşüm çekirdeği yalnız, window/reorder/power/band/RTOS dahil değil. N2048/4096 NlogN extrapolation, ölçüm değil. 24k/512 core FFT yaklaşık 2.01% /1.74%, compute 0.215/0.186ms. Tüm DSP ölçülene dek P0 p99 işlem≤2ms ve core≤%15 hedef.
 
| Teknik | Maliyet | karar |
|---|---|---|
| DFT | O(N²) tüm bins | host oracle, MCU reddet |
| FFT/STFT | O(NlogN), hop per frame | MVP, shared features; real FFT optimizasyonu sonra |
| Goertzel | O(KN), K×2 state | az hedef frekans için deneysel; gerçek kick tek frekans değil |
| IIR filter bank | O(K) per sample, 5K mul | hızlı bass path / düşük maliyetli fallback, bant response/group delay ölç |
| Mel filter bank | FFT sonrası sparse triangle weighted sums O(N+K) | seçenek; tam MFCC sınıflandırma yok |
| CQT | değişken pencere/Q, düşük frekansta uzun | ertele, bass path yeterliyse reddet |
| Wavelet | DWT O(N), CWT çok ölçekli maliyet | transient faydası A/B kanıtlanırsa |
 
Hann periodic w[n]=0.5-0.5cos(2πn/N), coherent gain 0.5, ENBW≈1.5 bins; Hamming CG≈0.54, ENBW≈1.36; Blackman CG≈0.42 ENBW≈1.73; Blackman-Harris daha düşük sidelobe fakat geniş mainlobe, Flat-top amplitude ölçümü iyi fakat ayırım zayıf. Rectangular leakage. Hann başlangıç. Amplitude bin-centered A=2|X|/sum(w), DC/Nyquist double edilmez; one-sided energy PSD scale=2|X|²/(Fs sum(w²)) interior. Integrate PSD*Δf, bin overlap ağırlığı approximation. White noise ile band width normalization (total power vs mean PSD seçimi görsel hedefe bağlı). Zero padding frekans çözünürlüğü artırmaz. N512, fs24k Δf46.875Hz; 60Hz yakın komşuları ayırmaz; Hann mainlobe daha geniş. 45–160Hz IIR path ile transient; alt bass kesin 20–40Hz iddiası yok. 
Kütüphane: [D7,D8] ESP-DSP Apache-2.0, optimized float ESP32/S3; [R8] ArduinoFFT GPL-3.0-or-later kaynak header, lisans kararı gerekli; [R9] KissFFT BSD-3-Clause port/benchmark aday, lisans source pin tekrar doğrulanmalı; [R10] CMSIS-DSP Apache-2.0 aday, ARM optimize yol Xtensa'da native değil, portable scalar olasılığı ayrı port testi, mutlak kullanılamaz iddiası yanlış. 
Profiller: low 16k/256/H128 (16ms, 62.5Hz, 8ms hop); default 24k/512/H256 (21.33ms, 46.875Hz,10.67ms hop); detail 24k/1024/H512 (42.67ms,23.44Hz,21.33ms hop); 48k ancak tiz ihtiyacı, clock/CPU/response test. 16k passband 6768Hz; 24k 10152Hz; 48k 20304Hz dijital fakat mic akustik 15k -3dB. Default 10k üstünde false precision yok. Seçim kullanıcı testine bağlı.
 
## 7. Müzik analizi
16 başlangıç log-benzeri band edges Hz = [60,100,160,250,400,630,1000,1400,2000,2800,4000,5000,6300,7600,8800,9600,10000]. Dar ilk bantlar FFT512 ile bağımsız değil; ilk iki band birleştir veya bass IIR ile 3 geniş band; UI resolution flag. Bass60–250, mid250–2000, treble2k–10k; overlap weights ve normalize. Oktav veya 1/3 octave exact merkezler 2^(k/3) * reference; düşük bins çözünürlük yetmez. 
- Subbass: mic -3dB 60Hz, odanın/port etkisi; <60Hz weak feature only, doğrulama olmadan boost yok. Kick/snare/hihat: low/mid/high transient proxy, gerçek enstrüman sınıflandırması değil. Bass energy envelope ile fast onset, positive spectral flux = sum max(0, log(ε+P[k])-prevlogP[k]); normalize band weights, threshold local median+K*MAD (örnek 1s history); refractory 100ms aday. Düşen enerji onset değildir; squared signed fark kullanma. Log/epsilon valid silence; discontinuity reset.
- Centroid=sum(f*mag)/sum(mag), rolloff min f cumulative P≥0.85 totalP; silence invalid, O(N). Spectral energy=sum(P*Δf), transient onset event id/time/strength; ayrı peak hold.
- BPM: 8–12 s onset envelope ring @≈94Hz, lag range 60–180 BPM, normalized autocorrelation veya IOI histogram; confidence from peak ratio/consistency, octave half/double ambiguity, no beat lock until confident. TempoTracker updates 1Hz, beat phase PLL simple bounded correction, loss hold 2 periods sonra fade. Onset≠beat, speech applause may trigger. No guaranteed genre, chords, exact section or instrument separation from mono. HPSS median time/freq mask, lookahead/CPU/memory risk; section change slow feature novelty, no semantic verse/chorus; speech/music/noise classification heuristic confidence, ML only explicit dataset/privacy/benchmark. Silence/music start via gate+onset state, no cloud. 
- Fast transient path (5.33ms block) independent of FFT update; BPM prediction only confident; no user-visible fake stereo. Mono stereo-like mirroring labeled spatial animation. Source separation/DOA unavailable with single mic.
 
## 8. Efekt inovasyonu: ortak DSP, ayrı render
P=pixel sayısı, K=particle cap, all render work per frame; measured limits not yet known. Feature inputs shared once. Current limiting, gamma/color handling render owns. Acceptance is proposed target, not test result.
| Efekt | Girdi / algoritma | Parametre / maliyet | Fayda ve kabul hedefi |
|---|---|---|---|
| Spectrum | 16 band→spatial groups/height | palette, hold; O(P) | tone sweep doğru dominant bölge ≥95% resolved bins |
| VU | RMS→bar, peak marker | scale, release; O(P) | step monotonic, silence stable |
| Bass pulse | fast bass onset→decay envelope | threshold, intensity; O(P) | p95 onset-to-light ≤50ms 300px profile |
| Beat orbit | confident beat phase→position | speed, confidence; O(P) | no confident beat→ambient, no jitter jump |
| Mirrored wave | mono envelope→center-out wave | symmetry, speed; O(P) | görsel simetri, stereo etiketi yok |
| Energy wave | band energy→travelling wave | decay, wavelength; O(P) | no stale input movement escalation |
| Particles | onset event id→bounded spawn | K≤64 start, decay; O(P+K) with binning | cap reached drop, no heap growth |
| Plasma | time/centroid→noise/color modulation | speed/complexity; O(P) | render budget p99; degrade complexity |
| Color mapping | log bands→hue/brightness | palette weights; O(P) | bounded hue change, no flicker |
| Adaptive palette | slow energy ratio→blend | 0.5–2s smoothing; O(P) | stable under stationary tone |
| Percussion accents | low/mid/high onset proxies→layers | attack/release; O(P×layers) | trigger labels heuristic, cap layers |
| Ambient | quiet confidence→slow motion | 1–3s fade; O(P) | quiet false onset ≤1/min target |
| Scene director | slow energy/tempo confidence→preset | hysteresis, min dwell 10s; O(1)+transition | no rapid scene switching |
| Parameter mapping | feature→clamp/curve→typed property | bounds, tau; O(M) | invalid mapping reject, no unsafe brightness override |
| Layered | base+bounded additive/alpha transient | max2 MVP; O(P×2) | memory admission, power limiter after blend |
 
MVP VU/spectrum/bass/wave/ambient/mapping. Full-strip high contrast strobe off by default; user brightness/power cap non-overridable, reduced-motion profile and immediate mute/off. WCAG screen guidance not physical safety certification. Rapid flashes can present risk; conservative hard caps and actual safety assessment. Counterargument: more effects consume memory/UI complexity; shared features and preset library, A/B test against WLED with same hardware, no unsupported superiority claim.
 
## 9. System architecture, task and budgets
Components: AudioCapture owns I2S & stop state; AudioBuffer fixed pool+sample sequence; AudioPreprocessor owns filter history; AudioAnalyzer level/gate; FrequencyAnalyzer FFT/bands; BeatDetector fast onset; TempoTracker lower rate confidence; AudioFeatureStore immutable feature snapshot; AudioReactiveEffectEngine renderer consumer; AudioCalibration quiet-profile manager; AudioDiagnostics counters/state. No PCM to renderer/network/UI.
P0 single audio worker blocks on I2S with deadline; per 128 sample process fast path; every second block FFT; bounded copy snapshot queue length1 per consumer; avoids lock-free complexity. P1 split capture and DSP, SPSC preallocated ring 1024 mono samples, high-water/drop metrics; capture never waits for render. P2 S3 with measured multi-output, dedicated render/output. Candidate priorities (IDF application range, not system task priorities): capture 18, DSP 12, render 10, network/control 5–8, UI diagnostics 3; core affinity initial capture+DSP core1, render core1 or core0 depending network/IRQ measurement, Wi-Fi core0 default config; task starvation and TWDT tests; no claim core0 is reserved universally. One core configuration lower profile and benchmark.
 
Queue by value snapshot 128B max candidate; one per consumer overwrite latest; beat sequence monotonic avoids missing edge but intermediate events require bounded event queue or accumulated counter. Atomic index double buffer alone unsafe: reader can access while writer cycles twice; use copy under short lock, queue by value or owned triple buffer state FREE/WRITING/READY/READING with release/acquire and no overwrite active readers. C++ atomic large struct may not lock-free; use tested synchronization. Mutex short critical section outside FFT; no blocking ISR; no dynamic memory hot path. Publish seq, sample index/time, valid/stale/clip/drop, level, 16 band, flux, onset id, confidence, BPM/phase. Use monotonic sample-index-derived time plus measured clock offset, not wall-clock or UI clock. 
[H/T] P0 24k N512:
| Budget | B |
|---|---:|
| DMA 6×128×8 | 6144 |
| read staging | 1024 |
| mono ring+FFT+window+twiddle+power model 24N+8 | 12296 |
| feature store / queues / diagnostics reserve | 2048 |
| tempo history and scratch | 4096 |
| stack P0 worker | 6144 |
| descriptors/driver overhead reserve | 4096 |
| total P0 tentative | 35848 (~35.0 KiB) |
P1 extra ring1024×4=4096B if separate from FFT history, capture stack 4096B; queues/TCB extra. P0 audio incremental, add to firmware baseline after deduplication; do not count DMA reserve twice. Internal free ≥40KiB peak security report stricter than 32KiB other reports, provisional until harmonized; largest contiguous DMA requirement measured, reserve next allocation plus margin. PSRAM optional cold palette/history only where measured; no dependence for basic audio. Heap fragmentation + flash/OTA/TLS concurrent peak admission. 
Latency budget [H/T]: microphone filter max0.717ms; fast block wait ≤5.33ms ideal no backlog; DSP p99 target2ms; scheduler render wait ≤16.67ms at 60fps or 33.33ms at 30fps; WS2812B serial RGB 800kbits/s, 30µs/pixel, reset example0.3ms depends revision; 300 pixels9.3ms, 1000 30.3ms. Example fast path no extra queue ≈34ms for 300 @60fps, 71.7ms for1000 @30fps; actual p99/worst-case can exceed due scheduling, onset smoothing/group delay and render work. FFT end timestamp hop10.67ms + window energy time distribution (~10.67ms center age); do not simply add full window for every onset. Cold start adds170.7ms. 1000 single lane theoretical max33fps, impossible universal <30ms. End-to-end photodiode measured targets P0 300px p95≤50ms p99≤80ms; 1000px p95≤100ms, p99≤150ms (validate, no guarantee); no DMA drop in defined stress. Compare balanced multi-lane hardware if user demands faster. No formal WCET without measurement/analysis. 
 
## 10. Calibration and fault recovery
Wizard: pin profile validated→startup discard→2–5s quiet recording only RAM→estimate P20/P50/P90 noise and variability→if nonstationary ask retry/manual→music check level/clip and bounded target gain→save validated config version/CRC in NVS, debounce write on explicit apply, never raw PCM. Privacy consent before capture. Quiet/normal/party profiles; adaptive sensitivity freeze during silence/loud music, bounded slow update, reset on profile/mic change; frequency EQ only measured response, no huge bass boost. Absolute SPL calibration optional calibrated acoustic source, not automatic ambient correction. Faults: timeout/zero/constant/stuck bit/saturation/implausible energy/WS mismatch distinct; digital silence after boot expected, high-Z may read zero even disconnected, quiet mic not definitively absent. Use status UNKNOWN/STARTING/ACTIVE/QUIET/DEGRADED/FAULT/MUTED, retry exponential bounded, release driver/GPIO after stop, static ambient fallback; never reboot storm. Manual override, revert defaults, diagnostic history without PCM.
 
## 11. UI/UX
Basic: enable with explicit consent, source status, sensitivity, calibration button, quiet/normal/party, brightness limit and mute. Advanced: gain/noise gate, attack/release, beat sensitivity, band editor constrained by profile, mapping preview. Expert: sample/FFT/hop profile, clock measurement, per-band diagnostics, clip/drop counters, latency/CPU p99, internal/DMA heap, staleness, protocol/version. Don't expose arbitrary unstable biquad coefficients; bounded validated param. Wizard pin conflict before commit, preview no flash writes. Screen meter dBFS definition, chart not SPL unless calibrated. Browser gets decimated features only at 10Hz, 128B binary payload≈10.24kbps/client plus overhead; 250B JSON≈20kbps/client, 4 clients≈80kbps payload. Latest-only backpressure, auth, no PCM; background tab pause, mobile low motion, text labels; accessibility AA UI as separate test. UI slow client cannot block DSP; test API p95.
 
## 12. Multi-device sync
Native opt-in authenticated LAN feature protocol, manual master default; packet schema version, length, device/session epoch, seq, sample timestamp monotonic, 16 quantized bands, RMS, peak event id, BPM/confidence, validity flags, HMAC or AEAD tag, explicit byte order. Proposed fixed 96B total incl tag; 50Hz =>38.4kbps payload; IPv4 UDP+IP 28B =>49.6kbps without Wi-Fi overhead. PCM mono int24 @24k 576kbps packed or int32 768kbps; stereo32 transport 1.536Mbps. No raw network or storage, features still leak activity/rhythm. Session keys and access policy align security; verify length, version, finite bounds, HMAC before state, anti-replay window, rate limit and bounded buffer; forged/flood tests; UDP TLS does not exist by itself (DTLS/AEAD alternatives). 
Clock offset via paired timestamps/RTT filtering; estimate drift, jitter target 20–40ms optional presentation buffer, larger synchronization latency vs local immediacy. Sequence gaps count, latest data only, stale>250ms degrade, >1s ambient; no repeats of old onset. Packet reorder/drop 1/5/10%, burst tests; manual master recovery first, automatic leader election opt-in with unique epoch, deterministic tie-break and split-brain handling, not MVP. WLED V1/V2 compatibility disabled by default, untrusted LAN, isolated adapter no auth assumption; exact header magic, endian/float fixture and decode tests pending. No timestamp in V2; local arrival time cannot give tight clock sync.
 
## 13. Privacy/security and reliability
No mandatory cloud, no PCM storage/logging/upload even on debug production; bounded RAM retention and zeroize on stop as feasible (compiler-safe, stop DMA first); only explicit consent starts mic, visible state from actual driver, authenticated control. Hardware CHIPEN mute reduces sensor operation, actual power switch with sequencing provides stronger boundary; physical indicator tied to mic power where possible, user-visible distinction standby vs hardware off. Software mute stops capture, clears buffers/features and network publish, releases pins; verify no stale packet after ack. Hardware switch cannot be bypassed by remote firmware; handle GPIO backfeed, module not exposing CHIPEN. No silent audio reactivation after reboot except explicit persistent user setting; safe OFF under invalid config. Threats: unauthorized feature stream, inference, firmware OTA, parser overflow, NaN, replay, DoS, flash logging, telemetry; secure boot/signed OTA considered in security report, no raw PCM debug path, local ACL, key handling. Do not use effect output to encode private audio intentionally. 
 
## 14. Test matrix and reproducibility
All below pending unless explicitly H calculation or §16 host oracle reference-only result. Host oracle script design (not production): Python numpy/scipy float64 FFT and freqz, deterministic seed, generate sine at bin centers/offsets, multitone, noise, silence, impulse, step, metronome, gap, signed packing. Compare candidate float32 output with reference; isolate feature normalization and thresholds. Raw fixtures synthetic only, public/licensed tracks if real music evaluation. Record SDK/toolchain flags, board, sample rate actual, exact firmware SHA, LED lane count, power, router load, case/port geometry, time, temperature.
| ID | Test | Proposed acceptance / evidence |
|---|---|---|
| V01 | logic analyzer clock/data L/R both | 64 clocks/frame, correct one-bit delay, known signed values exactly |
| V02 | power/standby/mute | startup zero discard, no backpower, current within design; measure CHIPEN / VDD |
| V03 | FFT oracle | bin centered peak correct; calibrated amplitude error≤0.5dB, normalized float relative error≤1e-4 for nonzero reference, off-bin peak within 1 bin |
| V04 | noise/PSD/white/pink | integrated power Parseval/reference ≤0.5dB; no 33dBA guarantee without lab |
| V05 | sweep 60–15k/94dB1k | compare datasheet typical, calibrated reference; tolerance -29…-23dBFS at conditions |
| V06 | clipped/step/DC/quiet | count known clipped samples, DC settles; gate false event ≤1/min quiet environment defined |
| V07 | bass/mid/treble | ≥95% correct dominant resolved band on defined tone grid away boundaries, no subbass false precision |
| V08 | onset/tempo | synthetic 60–180BPM after 8–12s, ±2BPM or confidence invalid, onset F1≥0.9 with ±50ms tolerance; real tracks separate F1/confusion |
| V09 | faults | timeout/stuck/disconnect/gap classified or unknown within 1s, no watchdog reset, recover bounded |
| V10 | LED EMI | full white/RGB PWM patterns, Wi-Fi load; rail/scope/audio floor delta target ≤3dB in controlled fixture, no extra false onset |
| V11 | performance | 300/1000/2048 LED, profiles, 2/4 UI clients, UDP/HTTP/TLS/OTA; 24h no RX loss within advertised supported profile, no heap decline, p99 DSP≤2ms default |
| V12 | latency | speaker electrical trigger+mic sample timestamp+photodiode logic analyzer; ≥1000 events/profile, p50/p95/p99/max; targets §9 |
| V13 | FPS | 300px≥55fps target,1000px≥29fps single lane under declared workload; no incorrect color/latch; wire rate limit |
| V14 | sync | replay/malformed/auth/loss/jitter/drift, p95 device skew ≤20ms in controlled LAN; network latency trade-off |
| V15 | privacy | network capture/file scan after enable/disable/OTA; no PCM; mute clears snapshot and stops capture; hardware power verification |
| V16 | calibration | quiet/noisy/music startup, source distance/clip, manual override; no gain pumping; save/reboot/revert |
| V17 | accessibility/visual | high contrast flashing disabled, reduced motion, keyboard/mobile; blind A/B WLED comparable hardware, subjective and latency scores |
| V18 | lifecycle | three lots / representative sample incoming inspection, genuine supply evidence, replacement qualification |
 
Benchmarks: driver read jitter and watermark, CPU per-task cycles/runtime stats, stack high-water (IDF bytes), min heap largest DMA, sample gaps, render/TX frame timestamps, flash stalls; report p99 and max not avg alone. Host numerical tests cannot prove hardware latency/EMI. No actual physical testing or firmware flashing performed.
 
## 15. Luma cross-check, final decisions and open register
Targeted excerpts from repository (not whole-document line-by-line independent reread):
| File | Finding / integration |
|---|---|
| INDEX.md | archive not raw transcripts; no hardware/compile evidence |
| 05-wled-hardware.md L65,70 | 30µs/pixel, I2S0 conflict; example strap pin avoid; our alternative board profile |
| 07-wled-related-projects.md L6,35 | fork provenance; license/lifecycle claims need independent verification |
| 08-17-firmware-architecture-performance.md L7,100–107,179,211–224 | single RMT P0, DMA limits, buffer fences, internal memory reserve; add 35KiB audio without double count |
| 18-27-effects-color-rendering.md L246,342,376,404–420,496 | same 24k/512/256 option, snapshot, quality governor, photosensitivity; resolve actual audio memory vs 11KiB estimate (FFT only vs total), priority test |
| 28-37-ui-ux-web-application.md L129,271,314,437 | bounded UI/TLS, audio issue claims to verify; pin release/mute, 10Hz features, accessibility |
| 38-47-network-automation-integrations.md L107 | IP vs payload overhead, queue and heap budget; native audio protocol separate |
| 48-57-hardware-electronics.md L220,226,234,327 | S3 RMT DMA single TX, mic lifecycle, resource allocation; hardware validation |
| 58-67-security-reliability-quality.md L95,412,508,611 | reserve 40KiB vs other 32KiB; provisional stricter; arduinoFFT dependency not exclusive; secure admission |
 
01–04 ve 06 ek turda hedefli olarak okundu (§16), bütün belgelerin satır satır bağımsız doğrulaması yapılmadı. 68–77 and any other concurrent research missing from initial directory snapshot; do not claim completion or contents. İlk main 404 sorunu yeni dizin bulunarak çözüldü; ayrıntılar §16. 
| Decision | Acceptance / contrary argument |
|---|---|
| INMP441 required | keep, supply lifecycle risk; abstraction allows tested future alternative only |
| 24k/512/H256 Hann, 16k fallback | good responsiveness, lower bass resolution; fast band IIR separate; 1024 optional |
| ESP-IDF modern RX | legacy easier with WLED code but portability/ownership; verify pin/clock |
| ESP-DSP float | optimized classical/S3, permissive; fixed point only if benchmark benefit |
| Feature-only AGC/gate | avoids false spectral changes; user calibration manual |
| Immutable queue latest | copy small cost better than unsafe lock-free; split capture only measured |
| Basic effects and typed mapping | avoid unbounded usermod code, power/flash constraints |
| Native secure sync optional | WLED adapter separate, no automatic election MVP |
| No raw audio/log/cloud | security requirement; lab synthetic test only |
| Reject initial heavy CQT/HPSS/ML/true stereo | complexity and false promise; reconsider with evidence |
 
MVP: validated capture/mute, fixed DSP + shared bands/RMS/onset, core diagnostics/calibration, 5–6 effects, explicit fault fallback, local UI. V1.1 native sync and BPM confidence after tests. V2 multi-profile detail/scene/mapping and optional richer analysis based on evidence. No features called implemented.
 
Open validation register (critical gates):
- A1 exact ESP32 board/SDK pin matrix and DMA ownership → hardware/firmware owners, V01/V02/V11; close with pinned build and logic trace.
- A2 current TDK lifecycle conflict and authentic lots → authorized supplier PCN/PDN evidence + V18.
- A3 stable tag commit SHA, latest main files location, full AGC/band/FFT config/sync magic/priority lines and source diff → fetch correct tree, record immutable commits, source audit. İlk yol 404 çözüldü; güncel main ve stable commit tespiti, modern driver/AGC/GEQ/sync/stack kaynak incelemesi §16; tüm satırların diff audit'i henüz açık.
- A4 full WLED-MM/SR/FastLED/LedFx pinned source and issue sample, licenses and competitor product comparison → evidence matrix and same-hardware test; currently partial.
- A5 SDK legacy vs modern driver descriptor layout and cache safety source-level line references → pinned IDF + Arduino core source review, V01/V11.
- A6 all 42 profiles target runtime and exact RAM, library commit/license audits, CPU 2048/4096 extrapolation → benchmark; host float64 oracle executed (§16); target float32/backend comparison and timings remain open.
- A7 acoustics/EMI and mute safety → calibrated fixtures, scope, V02/V05/V10/V15.
- A8 real music onset/BPM/false triggers, UX benefit vs WLED, photosensitivity review → V08/V17.
- A9 native sync threat model, interoperability wire fixture and clocks → V14/V15, network/security owners.
- A10 other reports full read and cross-conflict signoff, 68–77 pending; reconcile reserve/CPU priorities, board and API schema.
- A11 external URL link check and independent specialist review, no guarantee every source current. Complete status only after solvable gaps A3–A6/A10–A11, remaining hardware tests explicitly separate. Current state INCOMPLETE, not COMPLETE WITH VALIDATION REQUIREMENTS.
 
## Sources (links read or explicit follow-up)
[D1] Manufacturer DS-INMP441-00 rev1.1 2014-05-21 https://product.tdk.com/system/files/dam/doc/product/sw_piezo/mic/mems-mic/data_sheet/inmp441.pdf pages 4,5,10,11,12 visually verified. 
[D2] https://product.tdk.com/en/search/sw_piezo/mic/mems-mic/info?part_no=INMP441 and https://product.tdk.com/de/search/sw_piezo/mic/mems-mic/info?part_no=INMP441 (lifecycle conflict).
[D3] https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32/api-reference/peripherals/i2s.html
[D4] https://docs.espressif.com/projects/esp-idf/en/release-v5.5/esp32s3/api-reference/peripherals/i2s.html
[D5] https://docs.espressif.com/projects/esp-idf/en/v4.2/esp32/api-guides/freertos-smp.html ; https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32/api-reference/system/freertos_idf.html
[D6] https://github.com/espressif/arduino-esp32/blob/master/docs/en/api/i2s.rst 
[D7] https://docs.espressif.com/projects/esp-dsp/en/latest/esp32/esp-dsp-benchmarks.html (published library cycles not Luma); https://documentation.espressif.com/esp-dsp/en/latest/esp32/esp-dsp-library.html
[D8] https://github.com/espressif/esp-dsp/blob/master/README.md 
[K1] https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_reactive.cpp#L234-L245 ; https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_reactive.cpp#L282-L433 ; https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_reactive.cpp#L800-L825
[K2] https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_source.h#L180-L188 ; https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_source.h#L273-L325
[R1] https://github.com/MoonModules/WLED-MM/releases 
[R2] https://github.com/MoonModules/WLED-AudioReactive-Usermod/issues/7 
[R3] https://github.com/MoonModules/WLED-AudioReactive-Usermod ; https://github.com/atuline/WLED (latter follow-up)
[R4] https://github.com/LedFx/LedFx (follow-up source audit)
[R5] https://github.com/FastLED/FastLED (follow-up source audit)
[R6] https://electromage.com/ (follow-up pattern API)
[R7] https://github.com/MoonModules/MoonLight/releases 
[R8] https://github.com/kosme/arduinoFFT/blob/master/src/arduinoFFT.h 
[R9] https://github.com/mborgerding/kissfft/blob/master/LICENSES/BSD-3-Clause 
[R10] https://github.com/ARM-software/CMSIS-DSP (follow-up)
[R11] https://github.com/wled/WLED/issues/5596 ; https://github.com/wled/WLED/issues/5842 ; https://github.com/wled/WLED/issues/5391
[R12] https://kno.wled.ge/advanced/audio-reactive/ 
Research literature follow-up: spectral flux/onset evaluation, Ellis beat tracking dynamic programming, HPSS Fitzgerald median filtering, window Harris 1978; citations not claimed independently reviewed. No unsupported benchmark or percent completion. All explicit numeric design acceptance targets subject to test.

 
## 16. Ek doğrulama turu — kaynak yolu, SDK, lisans ve host sayısal test
Bu bölüm önceki açık kayıtları daraltır; A3, A5, A6, A10 **kısmen kapatıldı**, tüm alt maddeleri kapatılmadı. Raporun nihai durumu halen INCOMPLETE.
 
### 16.1 WLED stable/main: kaynak taşınması çözüldü
Stable v16.0.1 commit SHA 29b389df1c1aaec6ff53aea742d17063b985906c (2026-06-30 commit; 2026-07-07 release). Main commit bd325a45846fd5be1c95b877b299377d6a08be0e (2026-12-11). Recursive git tree main yeni yolu usermods/audioreactive_v1 olarak gösterdi. Main audio_reactive.cpp blob a654f13eaa8543966c8aa0843064e564d721d20c (2334 satır), audio_source.h blob 027bf61328ddcb954a83b37f9ffb93864a1b2820 (1130 satır), library.json blob 9ac276df5055d8b745169a8737f2804e73d21949. Stable §4 kaynak bloblarıyla karşılaştırıldı; tag SHA ve main SHA ayrıdır. 
- Main [audio_source L317–390](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_source.h#L317-L390): IDF5 RX-only modern auto I2S port, 8 descriptors × blockSize frames, IRQ priority2 >=5.1; Philips mono vs MSB special mic, slot mask, MCLK256; PDM ayrı branch. Stable legacy I2S0 install; main IDF4 branch legacy korunur. Bu yeni sürümün her donanımda doğru 64 clock ürettiğini ölçmeden söyleyemeyiz. Luma explicit board resources + wire test. APLL rev0 classic ve Ethernet conflict kontrolleri L310–314,416–418.
- [L509–560](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_source.h#L509-L560): stack raw buffer 512×4=2048B 32bit path, blocking portMAX_DELAY, exact bytes_read check, erken void return. Float path divides signed32 by 65536 to 16-bit-scale float preserving fraction; integer path >>16. Luma explicit normalized signed24, finite timeout_ms, status+validity, stale buffer never processed after failed read; do not label a proven upstream exploit or bug without caller/build analysis. VLA and alias/alignment audit before reusing approach. 
- [Main audio_reactive L239–249](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L239-L249): unchanged Fs22050 N512, block128 at L171; FFT branch Arduino/ESP-DSP float and fixed; [L403–470](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L403-L470) confirms Blackman-Harris/Flat-top and target-specific optimized path. 
- [L490–548](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L490-L548): gate sampleAvg>0.5; active GEQ starts avg bins(1,2),(2,3),(3,5),(5,7), then (7,10),(10,13),(13,19),(19,26),(26,33),(33,44),(44,56),(56,70),(70,86),(86,104),(104,165),(165,215). Top bands scaled .88/.70. Filter-enabled first bins shifted and top capped205 ×.75. Comments on 10240 Hz are in disabled #if0, not active map. Δf=43.0664 Hz; band edges for Luma must be expressed in Hz and mapped per profile, not copied bin indices. Actual endpoint inclusion depends fftAddAvg semantics, no stronger claim.
- [L994–1076](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L994-L1076): PI AGC, update time guard >2ms, gain clamp 1/64..32, two setpoints, integrated error anti-windup, quiet integrator decay, fast vs slow zone, output 0..255, raw EMA .8/.2 and smoothed path. Luma simpler bounded log gain first; counterargument WLED PI tuned for reactive output could outperform if music test proves it. Match elapsed real dt rather than assumed loop rate. No raw PCM reconstruction.
- [L1730–1738](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L1730-L1738): xTaskCreateUniversal stack arg3592, FFTTASK_PRIORITY, core0; code comment says words but actual wrapper/IDF stack unit verified separately; ESP-IDF API byte semantics. Do not blindly multiply by four. 
- [L802–825](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L802-L825) V2 44B / V1 legacy; [L2329–2330](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L2329-L2330) magic ASCII "00002"/"00001" with null as sixth byte; [L1244–1272](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L1244-L1272) receive memcpy aligned struct, nonnegative clamp, peak arrival millis, magnitude and frequency constrain. No cryptographic auth or native source timestamp in shown format; finite checks needed in Luma. Main [library.json](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/library.json) dependency arduinoFFT2.0.1; this is not exclusive runtime branch. 
- Open: full stable/main diff of all macros, shared data and race audit, all feature lifecycle/CPU/stack actual, exact WLED build variants. Source inspection alone not exploit confirmation.
 
### 16.2 Espressif pinned source checks
- ESP-IDF v5.5.1 [i2s_common.c L417–442](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_i2s/i2s_common.c#L417-L442) blob 05637081d08e09cf0f0be306c4d4e8a61c6c5fb2: frame bytes sizing, frame alignment adjustments; L394–395 ISR callback IRAM requirement where configured; L605–607 and 690–693 overflow callback; L966 descriptor count ≥2; L1014–1019 RX frame count; L1349 read timeout_ms. Driver adjusts allocation, check actual size instead of theoretical only.
- v5.5.1 [i2s_std.c L29–35](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_i2s/i2s_std.c#L29-L35), [L116](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_i2s/i2s_std.c#L116): blob f2743b9f20ca4e203ad8b3568234ee0f2c4d1180, real slot bit width, active_slot mono 1/stereo2; active DMA samples != number of wire slots. 
- Legacy ESP-IDF v4.4.8 [i2s.c L692–694](https://github.com/espressif/esp-idf/blob/v4.4.8/components/driver/i2s.c#L692-L694), [L740–747](https://github.com/espressif/esp-idf/blob/v4.4.8/components/driver/i2s.c#L740-L747): blob 9f4b0eb2cc810ca7b60866ebbe502479e0098610, length in frames multiplied by bytes/frame and capped; DMA-capable buffers/descriptors. Independently corrects 512B error. 
- Arduino core 3.3.0 [ESP_I2S.cpp L143–178](https://github.com/espressif/arduino-esp32/blob/3.3.0/libraries/ESP_I2S/src/ESP_I2S.cpp#L143-L178), [L917–941](https://github.com/espressif/arduino-esp32/blob/3.3.0/libraries/ESP_I2S/src/ESP_I2S.cpp#L917-L941), blob 6bf8089e48ade9627f8762546cef3ec5eaca451b: read wrapper and optional 32→16 / stereo16→mono transforms; default descriptor6/frame240 at L24, not assumed for Luma. Distinguish app bytes from wire. These refs pinned release tags and blob IDs, exact tag commit resolution not yet recorded.
- License files fetched: ESP-DSP Apache2 LICENSE blob d645695673349e3947e8e5ae42332d0ac3164cd7 https://github.com/espressif/esp-dsp/blob/master/LICENSE ; KissFFT BSD3 COPYING blob 6b4b622e7bd7053be8531deaf4242603bca4c85b https://github.com/mborgerding/kissfft/blob/master/COPYING ; CMSIS-DSP Apache2 LICENSE blob 8dada3edaf50dbc082c9a125058f25def75e625a https://github.com/ARM-software/CMSIS-DSP/blob/main/LICENSE . ArduinoFFT 2.0.1 ref without v prefix returned 404; upstream header GPL3-or-later, pinned dependency exact commit and license still required. These license reads do not certify transitive dependency obligations.
 
### 16.3 Executed host numerical oracle — reproducible
Python NumPy float64 rfft and scipy.signal.freqz, seed441. 7 Fs ×6 N, Hann periodic. **Actually executed on host**, not device, not a test of ESP-DSP or Luma firmware, not runtime benchmark. Max bin-centered amplitude error 3.85731e-15 dB; max window-weighted Parseval absolute residual 2.220446e-16; +0.37 bin off-center maximum argmax error 0.37 bins. Signed24 test vectors 0→0, 0x7fffff00→8388607, 0x80000000→-8388608, 0xffffff00→-1, 0xffffffab→-1 passed by formula. DC blocker fs24k fc15: r=0.9960807097281633, magnitude dB at 15Hz -2.99325, 60Hz -0.24624, 1kHz +0.01607. Confirms filter mild high-band gain and nonzero low-band attenuation; include normalization if exact unity required.
 
```python
import numpy as np
from scipy.signal import freqz
rng = np.random.default_rng(441)
for fs in (8000,16000,22050,24000,32000,44100,48000):
    for n in (128,256,512,1024,2048,4096):
        t = np.arange(n)
        w = .5 - .5*np.cos(2*np.pi*t/n)
        k = n//8
        x = .25*np.sin(2*np.pi*k*t/n)
        X = np.fft.rfft(x*w)
        assert abs(20*np.log10((2*abs(X[k])/w.sum())/.25)) < 1e-10
        x = rng.standard_normal(n)
        X = np.fft.rfft(x*w)
        P = abs(X)**2/(fs*(w*w).sum())
        P[1:-1] *= 2
        assert abs(P.sum()*fs/n - ((x*w)**2).sum()/(w*w).sum()) < 1e-12
        x = .25*np.sin(2*np.pi*(k+.37)*t/n)
        assert abs(np.argmax(abs(np.fft.rfft(x*w)))-(k+.37)) <= 1
```
Test note: the displayed assert version expresses the same checks; executed version accumulated max errors without assert statements. No synthetic beat detector implementation benchmark yet, no target runtime. Host oracle validates normalization math, not physical accuracy. 
 
### 16.4 Additional project cross-check
All 13 numbered reports plus INDEX retrieved, long reports searched for audio-related relevant excerpts. 01 L34 EUPL1.2 code reuse legal issue: independent design/clean-room and dependency licensing. 02 L8–10,31,34 cooperative loop and HTTP acknowledgement vs physical output, audio cannot block render/network. 03 L18,41 auth/recovery/fuzz testing; no actual fuzz results. 04 L4–10 per-segment effect state and ID stability: use feature store plus stable typed parameter ids, no global mutable per-effect state. 06 L6–16 state store/typed queue/pin registry, L33 audio P2: tension with user requirement audio core capability; propose hardware/pipeline/feature contract P0, advanced effects and sync P2, avoid deferring architecture. No other files modified. Full cross-document independent external verification not completed. 
Git archive first revision 5f1333ab80fa033ed20394594692850823d977fa read back byte-equivalent UTF-8 text (46640 characters), compare base showed only assigned file added 320 lines. This appended revision will also be read back and diff checked by caller; its own commit SHA cannot be self-embedded without changing it.
 
### 16.5 Remaining work after extra round
Main path issue resolved, but A3 full source diff and build matrix open. A4 deep competitor/licensed code and real issue histories, A5 remaining driver IRQ/DMA/cache/clock driver audit, A6 target benchmarks and host implementation comparison, A10 whole-report external verification, A11 exhaustive links/literature and independent specialist review open. Physical tests all remain pending. These are limitations not percentages, and no success declaration is made.

 
## 17. Üçüncü arşiv revizyonu: rakip kodu, hata vakaları ve deneysel tempo denetimi
Tarih 2026-12-12. Önceki iki commit korunuyor. Durum **INCOMPLETE**. A4 rakip kaynakları ve A6 host onset/tempo prototipi somut biçimde ilerledi; üretim kodu, fiziksel ölçüm veya bağımsız uzman onayı yok. A3/A5/A10/A11 tam kapsamlı denetim henüz tamamlanmadı.
 
### 17.1 Kaynak kodu rakip matrisi (immutable ref)
Aşağıdaki tarih ve lisanslar GitHub repository metadata ve HEAD commit yanıtından; dosya içi lisans/üçüncü taraf bağımlılık denetimi yerine geçmez. Satırlar bu oturumda dosya içeriği okunarak saptandı. WLED ve fork'lar ortak kod soyu nedeniyle bağımsız teknik doğrulama sayılmaz.
 
| Proje | İncelenen SHA, commit tarihi | Repo license metadata | Yöntem ve sınır |
|---|---|---|---|
| MoonModules/WLED-MM | 25a6073a61098deee4ed731c726f8e5a53db84bf, 2026-10-21 | EUPL-1.2 | Ayrı AudioReactive dependency; build aynı commit'e sabit değil |
| MoonModules/WLED-AudioReactive-Usermod | a4338f2ae26e303653c8fffbbb9af975401cefc5, 2026-10-25 | EUPL-1.2 | Mikrofon/GEQ/peak/gain profilleri ve FFT; WLED-MM derlemesinde kullanılan kesin dependency SHA ayrı doğrulanmalı |
| atuline/WLED | ce6b9d80273575419fecf2a752162f08e28361e0, 2024-08-08 | GPL-3.0 | 10.24kHz /512, legacy I2S, ses gate/AGC; tarihsel yaklaşım |
| LedFx/LedFx | 28ad9d514501fc5b52178565e2c84f748543ff08, 2026-11-14 | GPL-3.0 | Host audio, phase vocoder, Mel/Bark, aubio tempo/onset/pitch |
| FastLED/FastLED | aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33, 2026-12-11 | MIT | Gömülü audio processor, beat/tempo/detector API, INMP441 örneği |
| kosme/arduinoFFT | 44d0c4a737590703d47dbfcff579c9d8005ea765, 2026-12-11 | GPL-3.0 | HEAD tespit edildi; WLED 2.0.1 ile aynı sürüm değildir |
 
**MoonModules ayrımı:** [WLED-MM platformio.ini L1216–1222](https://github.com/MoonModules/WLED-MM/blob/25a6073a61098deee4ed731c726f8e5a53db84bf/platformio.ini#L1216-L1222) blob 858fe486a9a5dce23b69435cea8d49a4b0ae34fe, aktif development bağımlılığı hareketli Git URL'si; eski SHA satırı yorum. [patch_audioreactive.py](https://github.com/MoonModules/WLED-MM/blob/25a6073a61098deee4ed731c726f8e5a53db84bf/pio-scripts/patch_audioreactive.py) blob 0f8df0deb79a4a7bff213bccdd5ad75856238d10, library.json compile exclusion patch. Risk: aynı WLED-MM commit'i farklı tarihte farklı ses kodu üretebilir. Luma SDK/dependency lock, manifest, compiler flags ve build provenance zorunlu. Ayrı usermod repo SHA bu çalışmada bağımsız snapshot, WLED-MM binary'si için kesin eşleşme değil.
 
[MoonModules AudioReactive header](https://github.com/MoonModules/WLED-AudioReactive-Usermod/blob/a4338f2ae26e303653c8fffbbb9af975401cefc5/audio_reactive.h), blob c31a14e641b4f642caf0cd0fe3885d2135148ea2; .cpp yalnız 7 satır, önemli uygulama header içinde. L422–427 INMP441 ve ICS-43434 için hoparlör/voice koşuluna göre EQ çarpanları; bunlar kalibre mic transfer function değildir ve güçlü boost noise yükseltebilir. L479–502 hedefe göre 22050/18000 Hz dalları. L932 Blackman-Harris, L943–978 major peak stabilizasyonu/smoothing; L1253–1260 seçili frekans eşiği peak'in gerçek onset olmadığını geliştirici notu açıkça ayırıyor. L1713–1717 sampleMax decay ve hacim peak yaklaşımı beat değildir. L2132–2140 effect API'de ortak değişken adresleri, efekt tarafından threshold/bin atanması. Luma'da kullanıcı parametreleri typed, effect-scoped olmalı; tek global eşik tüm efektleri etkileyebilir. Kalibrasyon profilleri işe yarar hipotez, transfer response ölçümü olmadan sabit inverse EQ kabul edilmez.
 
[atuline audio_reactive.h](https://github.com/atuline/WLED/blob/ce6b9d80273575419fecf2a752162f08e28361e0/wled00/audio_reactive.h) blob 489d9d8fa994bc76dd329138c1be6f711b0390f1: L23–24 volatile flag, opsiyonel input bandpass; L53–59 10240 Hz, block128, min FFT cycle45ms; L139–150 512 FFT, dört 512 float dizisi (8192 B sadece bu diziler); L230–246 gate closing delay. 50ms pencere ve 20Hz bin aralığı, Luma24k/512 için 21.33ms/46.875Hz. Daha iyi bas ayırımı ↔ daha uzun zaman geçmişi ve düşük Nyquist; klasik eski profilin yavaşlığı tek başına kötü görsel kalite kanıtı değil. Volatile C++ thread synchronization değildir. Bu snapshot tarihsel referans; aktif geliştirme iddiası yok.
 
[LedFx audio.py](https://github.com/LedFx/LedFx/blob/28ad9d514501fc5b52178565e2c84f748543ff08/ledfx/effects/audio.py) blob 8b48cdc3d7a2aab3c3d1702acee8dbf78e9f7adf; L10–25 aubio/sounddevice, L183–221 cihaz kaybında geçici fallback tercihini koruma, L572 pipeline config anahtarları, L732–761 pre-emphasis/phase vocoder, L1170–1172 aubio tempo/onset/pitch, L1250/1329/1399 onset/beat güç/oscillator API, L1567–1605 melbank tüketimi. [melbank.py](https://github.com/LedFx/LedFx/blob/28ad9d514501fc5b52178565e2c84f748543ff08/ledfx/effects/melbank.py) blob 6ea2b05bccca60e8370b64afd4a95258283af973; L31–33 FFT4096, MIC_RATE30000 (analiz referansı, fiziksel cihaz capture hızıyla özdeş değil); L93–124 Mel/Bark/Slaney filtreleri, L325–338 farklı exponential filters ve filterbank. Δf=7.324Hz, nominal pencere136.53ms; phase vocoder hop ayarı ayrıdır. Masaüstü CPU/host ses doğrudan yakalama, Luma mono mikrofona birebir port edilemez. Özgün Luma yaklaşımı: 16 triangular/log bant, hızlı bağımsız onset, per-band attack/release, fallback state ve kullanıcı seçtiği mic config'i geçici hata yüzünden silmeme. Desktop kalitesini aynı işlemciye atfetme.
 
**FastLED hakkında önceki rapor önemli ölçüde eksikti.** [audio_processor.h](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/audio_processor.h) blob 22883f6e10a4246ad6544f615d1fe9e206d3a8bc L27–54 beat, frequency bands, tempo, transient, silence, pitch, chord/key/mood, buildup/drop, percussion/vocal detector sınıfları; L72–79 onset/tempo/confidence event API. [beat.h](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.h) blob f429ccb9c793e33f2a7713a467b792b08a004904 L38,60–70 threshold, adaptive threshold, tempo. [beat.cpp.hpp](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.cpp.hpp) blob 1742826957135889d64b02b0b31ed14d9b65a8bb L51–54 threshold/tempo update; L104,130–138 spectral flux, confidence ve tempo implementation. [ESP32AudioInput example](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/examples/AudioInput/ESP32AudioInput.h#L26-L39) blob 057397dbd2494ed31520af186bdf217dc4e857f4 explicit CreateInmp441, right channel. API'nin varlığı doğru müzik sınıflandırması, benchmark üstünlüğü veya Luma pin uygunluğu kanıtı değil. MIT metadata nedeniyle karşılaştırılabilir aday; full transitive lisans ve heap/CPU/code size ölçümünden sonra seç. Luma baseline ESP-DSP + küçük özgün feature detector; alternatif FastLED audio-only build üzerinde aynı oracle/fixture/target benchmark, bağımlılık boyutu ve API uyumunu ölç. Ortak FFT/cache reuse, callback execution ownership ve latency test edilmeden detector zincirini üretime alma.
 
### 17.2 Gerçek hata bildirimleri — kaynak ve sınırları
GitHub issue API body/state tekrar okundu. Bunlar kullanıcı bildirimidir; deneyler bu oturumda yeniden üretilemedi. Açık issue, bütün cihazları etkileyen kanıtlanmış kök neden değildir.
| Issue / tarih / durum | Bildirim | Luma kabul testi |
|---|---|---|
| [#5832](https://github.com/wled/WLED/issues/5832), 2026-09-04 open, 3 yorum | ESP32-WROOM-32 + INMP441, v16.0.1: legacy I2S sessizlikte yüksek örnek, aynı donanım modern Arduino ESP_I2S ile normal; kullanıcı karşılaştırması | V01/V06: aynı mic/clock/slot ile legacy ve modern raw signed fixtures, quiet/full-scale histogram, sample packing; modern sürücü tercihini destekler, nedeni ispatlamaz |
| [#5904](https://github.com/wled/WLED/issues/5904), 2026-10-14 open, 4 yorum | 54 SK6812 RGBW + WROOM + INMP441, sync Send açıkken ping ve web UI gecikmesi; v16.0.1, v0.15.4 ve 17 dev, raporlanan >1s ping; tam dağılım yok | V11/V14: idle/off/send kıyas, router multicast/airtime, rate limit, bounded queue; UI p95 ve sample gap birlikte |
| [#6001](https://github.com/wled/WLED/issues/6001), 2026-11-29 open, 2 yorum | S3 16MB OPI v16.0.1, devre dışı usermod GPIO15 sahipliğini bırakmıyor; kullanıcı kaynak teşhisi partial allocation | V09/V15: disabled mic zero pin claims, inject failure at each allocation, reverse rollback, enable/disable 1000 cycles, next LED claim success; root cause ayrı caller audit |
| [#5391](https://github.com/wled/WLED/issues/5391), 2026-02-21 open / 2026-02-27 closed, 20 yorum | Ethernet + PDM mikrofonda ağ donması; klasik ESP32 self-build 439d4a0e98c947b1778a826c2a5cc3742a976eca | board resource registry includes APLL/clock; PDM issue INMP441 Philips I2S genellemesi değil, closed state her varyantın düzeldiği anlamına gelmez |
 
### 17.3 Ürün/UX kaynakları ve tedarik çapraz kontrolü
Pixelblaze [sensor board](https://electromage.com/docs/sensor-expansion-board/) ve [language reference](https://electromage.com/docs/language-reference/) frequencyData/energyAverage/maxFrequencyMagnitude pattern API'lerini doğrular. [Ayrı sensor board firmware](https://github.com/simap/pixelblaze_sensor_board) ve [parser library](https://github.com/simap/PixelblazeSensorBoardLibrary) ilave kaynak denetimi adayı; özel mikrodenetleyiciye ses analizi offload seçeneği gerçek örnek. Luma tek MCU önceliği; dış DSP ancak CPU bütçesi ölçümle aşılırsa. Govee [Desktop user guide](https://desktop.govee.com/user-manual/user-guide) bilgisayar sesini spectrum/rhythm/energy moduna bağlar; [device capabilities](https://developer.govee.com/reference/get-you-devices) musicMode arayüz örneği. Nanoleaf [Orchestrator](https://support.nanoleaf.me/hc/en-us/articles/36106561315604-In-the-App-Feature-Orchestrator) desktop doğrudan ses yakalama/premium, [Rhythm API](https://nanoleaf.atlassian.net/wiki/spaces/nlapid/pages/2789310530/Nanoleaf%2BLight%2BPanels%2BOpen%2BAPI%2BDocumentation) music sync. Bunlar görünür ürün işlevleri, kapalı DSP algoritması kanıtı değil. Luma local ücretsiz microphone workflow, açık sensitivity/calibration, explicit mic state ve mode presets ürün farkı hipotezi, kullanıcı A/B ile test. Twinkly, SignalRGB ve xLights özel kaynak/ürün denetimi açık.
 
TDK [İngilizce ürün sayfası](https://product.tdk.com/en/search/sw_piezo/mic/mems-mic/info?part_no=INMP441) yeniden NRND olarak bulundu; [DigiKey exact ordering code INMP441ACEZ-R7](https://www.digikey.jp/en/products/detail/tdk-invensense/INMP441ACEZ-R7/2606606) obsolete/no longer manufactured. Aynı üretici sayfası farklı dilde bağımsız kanıt değildir; distributor kayıtları tedarik riskini artırır ama üretici PCN/PDN değildir. Seri üretim satın alma onayı öncesi yazılı üretici/distributor lot trace, alternatif footprint ve akustik doğrulama. Mevcut INMP441 zorunluluğu korunur.
 
### 17.4 Bilimsel yayınlar: destek ve karşıt argüman
- J.P. Bello et al., 2005, A tutorial on onset detection in music signals, [IEEE publication abstract](https://ieeexplore.ieee.org/document/1495485/). Amplitude envelope, spectral magnitudes/phases, time-frequency ve probabilistic change point yöntemlerinin karşılaştırılmasını destekler. Bu oturumda abstract okundu; makalenin tamamı/tabloları incelenmiş değildir. Basit flux MVP hipotezi; bütün müzik türleri için üstünlük ispatı yok.
- D.P.W. Ellis, 2007, Beat Tracking by Dynamic Programming, [journal abstract](https://www.tandfonline.com/doi/abs/10.1080/09298210701653344). Global tempo estimation + beat placement tradeoff. Offline global-tempo/whole-piece yöntem causal MCU garantisi vermez; Luma onset, tempo, phase ayrı feature ve confidence; causal lag-window update. 
- D. FitzGerald, 2010, Harmonic/Percussive Separation using Median Filtering, [DAFx archive](https://www.dafx.de/paper-archive/details/DsmIVcydPX66AuaqEmKyTQ), [institutional abstract](https://arrow.tudublin.ie/argart/9/). Time-axis median percussive events suppress, frequency-axis median harmonic ridges suppress; mono HPSS mümkündür fakat enstrüman/stem separation garantisi değildir. Centered median 17-frame at H256/24k future lookahead8×10.667=85.33ms, plus FFT and render. 257bins×17×4=17476B history only, scratch and mask extra. Causal variant no lookahead but biased onset and reduced quality, measure. MVP ret.
- F.J. Harris, 1978, On the use of windows for harmonic analysis with the discrete Fourier transform, [IEEE publication](https://ieeexplore.ieee.org/document/1455106/). Window choice leakage/mainlobe tradeoff. Full paper review remains open. §6 formulas independently computed as discrete window definitions, not a verbatim table.
No full-paper peer-review claim. Literature does not directly validate ESP32 target performance.
 
### 17.5 Yeni yürütülen host deneyi — onset ve tempo
**Ölçülen host referans prototipi**, üretim firmware değil. Python NumPy/SciPy ortamında deterministik RNG441, fs24000, N512, H256 (93.75Hz analysis), 16s signals, decaying 100Hz sinus pulse amplitude .4, duration50ms, decay12ms, BPM60/90/120/150/180, Gaussian noise sigma0/.003/.02. Causal log1p power positive spectral flux, preceding94 frames median+6×1.4826 MAD with floor1, RMS gate max(.008,1.8×known noise), refractory100ms rounded to hop. Note: gate here uses **known synthetic noise sigma**; real adaptive estimator not tested. No speaker/mic/room. Match one-to-one ±50ms. Time assigned frame end (not center or photodiode).
 
| BPM | sigma | events / detected / matched | F1 | naive autocorrelation BPM | median delay ms |
|---:|---:|---|---:|---:|---:|
|60|0|15/14/14|.966|59.84|6.67|
|60|.003|15/14/14|.966|59.84|6.67|
|60|.02|15/14/14|.966|59.84|8.00|
|90|0|23/22/22|.978|89.29|5.33|
|90|.003|23/22/22|.978|89.29|5.33|
|90|.02|23/22/22|.978|89.29|10.67|
|120|0|30/29/29|.983|119.68|6.67|
|120|.003|30/29/29|.983|119.68|6.67|
|120|.02|30/29/29|.983|119.68|9.33|
|150|0|37/36/36|.986|75.00|5.33|
|150|.003|37/36/36|.986|75.00|5.33|
|150|.02|37/36/36|.986|75.00|10.67|
|180|0|45/44/44|.989|181.45|6.67|
|180|.003|45/44/44|.989|181.45|6.67|
|180|.02|45/44/44|.989|181.45|9.33|
 
Result: all 15 runs missed first beat due 94-frame warmup; all remaining synthetic pulses matched, zero extra detected; F1 .966–.989. **Tempo failed at 150 BPM: selected 75 BPM for every noise level**. Lag rounded bounds allow 181.45 BPM despite advertised 60–180; output must enforce range (ceil lower lag/floor upper lag; boundary still needs interpolation or range tolerance). Do not hide octave errors by clamping or scoring ±2 BPM on only favorable inputs. 12/15 within ±2 BPM (including 181.45 vs 180), 3/15 failure. No confidence implementation tested, so cannot count invalid confidence fallback as passed. 
Countermeasure design: top-k lag peaks, normalized correlation with overlap count (current unnormalized), parabolic interpolation for fractional lag, candidates at T/2,T,2T, multi-band accent evidence, explicit octave ambiguity, no beat phase output when competing peaks close. Test 3/4, syncopation, swing, alternating accents, tempo ramp, speech, ambient noise, silence, gain steps; use held-out licensed annotated recordings and F1/AMLt/CMLt (define tolerance), BPM error and confidence calibration. May reject tempo for MVP even if onset passes. RMS gating should use estimated floor and frame energy; log power should be normalized across profiles before fixed threshold. Algorithm median+MAD naive sort O(W logW) per hop, W94; on MCU bounded rolling histogram/selection or lower-rate statistics only after comparison, not assumed O(1).
 
Reproduction (research-only Python):
```python
import numpy as np
fs=24000; n=512; h=256; fr=fs/h
rng=np.random.default_rng(441)
w=np.hanning(n+1)[:-1]
for bpm in [60,90,120,150,180]:
 for noise in [0,.003,.02]:
  duration=16
  x=rng.normal(0,noise,fs*duration)
  truth=np.arange(1,duration-.2,60/bpm)
  for tt in truth:
   i=round(tt*fs); t=np.arange(1200)/fs
   x[i:i+len(t)]+=.4*np.sin(2*np.pi*100*t)*np.exp(-t/.012)
  frames=np.lib.stride_tricks.sliding_window_view(x,n)[::h]
  p=abs(np.fft.rfft(frames*w))**2
  db=np.log1p(p)
  flux=np.r_[0,np.maximum(np.diff(db,axis=0),0).sum(1)]
  rms=np.sqrt(np.mean(frames**2,1))
  hits=[]; last=-1000
  for i in range(94,len(flux)):
   hist=flux[i-94:i]; med=np.median(hist)
   mad=np.median(abs(hist-med))
   threshold=max(1,med+6*1.4826*mad)
   if flux[i]>threshold and rms[i]>max(.008,noise*1.8) and i-last>=round(.1*fr):
    hits.append(i); last=i
  ts=(np.array(hits)*h+n)/fs; used=set(); errors=[]
  for t in truth:
   opts=[(abs(u-t),j,u-t) for j,u in enumerate(ts) if j not in used and abs(u-t)<=.05]
   if opts:
    _,j,e=min(opts); used.add(j); errors.append(e)
  tp=len(used); f1=2*tp/(len(truth)+len(ts))
  env=flux[-round(12*fr):]; env=env-env.mean()
  ac=np.correlate(env,env,'full')[len(env)-1:]
  lo=round(fr*60/180); hi=round(fr*60/60)
  lag=lo+np.argmax(ac[lo:hi+1]); est=60*fr/lag
  print(bpm,noise,len(truth),len(ts),tp,round(f1,3),round(est,2),round(1000*np.median(errors),2) if errors else None)
```
 
### 17.6 Son kararlar ve açık kayıtlar
- A4: beş rakip repo kaynak incelemesi ilerledi; FastLED audio detector gerçek alternatif olarak eklenmiştir. Diğer kapalı ürünler ve tam source/dependency/benchmark kıyası açık.
- A6: onset prototip host testi yapıldı; tempo failure doğrulandı, algoritma geliştirilmeden beat phase üretim kabulü yok. V08 iki ayrı gate: onset synthetic reference, gerçek müzik tempo confidence ve octave error.
- A2: NRND/obsolete risk distributor exact order code ile güçlendi; PCN/PDN yok, tedarik onayı açık.
- A10: Luma 28–37 raporundaki iki issue artık bağımsız olarak GitHub issue API ile teyit edildi; 68–77 halen dizinde görünmüyor. 
- A11: dört bilimsel yayın tanımlandı ve abstract/metadata incelendi, tam metin ve bütün URL'ler denetlenmedi.
- İlave kabul koşulu: audio feature protocol v1 ile native presentation jitter buffer ve WLED adapter ayrı clock domain; confidence invalid halinde UI 'BPM belirsiz' ve efekt yalnız onset/RMS üzerinden devam; tempo confidence skoru gerçek olasılık diye sunulmaz.
- Kayıt: önceki HEAD 7ae41cc33ea38b640af4224e7d9e3d82c441ef63, blob 7d5f88d6efa453ef90a868444a5fa04080186df7 yeniden okundu; önceki içerik aynen korunarak bu bölüm eklenir. Yalnız atanmış dosya değiştirilecek. Tamamlanma statüsü INCOMPLETE; daha ileri araştırma, fiziksel test ve bağımsız uzman denetimi gerekir.


## 18. Dördüncü revizyon — bağımsız yeniden üretim, tempo karşı örnekleri, FastLED maliyetleri, rakip UX ve literatür
Tarih 2026-12-12. Durum INCOMPLETE. Önceki araştırma ve başarısız deneyler korunur; aşağıdaki sonuçlar bu turda gerçekten yürütülen Python hesapları ve doğrudan okunan kaynaklardır. A4/A6/A11 ilerledi. Üretim kodu veya fiziksel test yok.

### 18.1 Önceki deneyin yeniden üretimi ve daha basit tempo adayı
§17.5 kodu NumPy ile yeniden yürütüldü: 15/15 satırdaki event sayıları, F1, autocorrelation BPM ve medyan gecikme, yazılı yuvarlama hassasiyetinde aynen eşleşti. Seed441, aynı FFT, Hann, known-noise oracle. Bu, önceki sentetik deneyin yeniden üretilebilirliğini doğrular; gerçek ses ve adaptif gate doğrulaması değildir.

Yeni aday: inter-onset interval (IOI) medyanı. Son 12s içindeki onset timestamp farkları, en az 6 fark, medyan d, consistency q=mean(abs(dt-d)/d <= .08), q>=.85 ise BPM=60/d. Deneyde sınır [59,182] (hop quantization tolerance); ürün hedefi [60,180] ile aynı değil. q bir düzenlilik göstergesidir, müzik/tempo doğruluğu olasılığı değildir. 
| BPM | Gürültü sigma | Eski autocorrelation | IOI adayı | q |
|---:|---:|---:|---:|---:|
|60|0|59.84|59.84|1|
|60|.003|59.84|59.84|1|
|60|.02|59.84|59.84|1|
|90|0|89.29|90.00|1|
|90|.003|89.29|90.00|1|
|90|.02|89.29|90.00|1|
|120|0|119.68|119.68|1|
|120|.003|119.68|119.68|1|
|120|.02|119.68|119.68|1|
|150|0|75.00|150.00|1|
|150|.003|75.00|150.00|1|
|150|.02|75.00|148.03|1|
|180|0|181.45|181.45|1|
|180|.003|181.45|181.45|1|
|180|.02|181.45|181.45|1|

15/15 within ±2 BPM versus 12/15 prior, maximum error1.97 BPM, no rejection. **Same dataset on which candidate was designed; not held-out validation.** Strict [60,180] range still violated at both edges; UI range, confidence and quantization handling must be resolved. This is a simpler event-based baseline, not a general beat tracker or production solution.

### 18.2 Deliberate counterexamples (independent event-level test)
NumPy seed912, timestamps only (no FFT/no audio waveform). Base regular120 = arange(1,16,.5). Actual executed results:
| Scenario | Estimated BPM | q | Interpretation |
|---|---:|---:|---|
| regular120 |120|1|pass|
| 10ms Gaussian timestamp jitter |119.63|1|pass|
| every fourth onset missing |invalid|.667|abstention|
| every second onset missing |60|1|wrong octave, falsely high regularity|
| extra eighth notes |invalid|1|240 BPM outside trial range|
| swing subdivisions |invalid|0|abstention|
| alternating .4/.6s intervals |invalid|0|abstention|
| ramp 90→150 BPM |invalid|.417|cannot track changing tempo|
| random intervals .2–.9s |invalid|.043|abstention|
| silence |invalid|0|abstention|
| periodic nonmusic events 1Hz |60|1|false musical interpretation|

The alternating-missing and nonmusic cases disprove the sufficiency of q. A mono sensor cannot distinguish identical event patterns from different sources from timestamps alone. Do not merely tune threshold to hide these failures. Tempo mode requires explicit user opt-in, sustained fresh input, multiple candidate periods including 2×/3× ambiguity, distinct musical confidence vs periodicity, and expiry based on sample time even if caller stops. UI can display periodic pulse estimate separately from verified music BPM. **MVP remains onset/RMS/spectrum; tempo phase lock is a gated later feature**. FastLED alternative also evaluated below. 
Reproduce after §17.5:
```python
def ioi(ts):
    ts=np.asarray(ts)
    if len(ts)<7: return None,0
    dt=np.diff(ts[ts>=ts[-1]-12])
    if len(dt)<6: return None,0
    d=np.median(dt)
    q=np.mean(abs(dt-d)/d<=.08)
    bpm=60/d
    return (round(float(bpm),2) if q>=.85 and 59<=bpm<=182 else None),round(float(q),3)
base=np.arange(1,16,.5)
rng2=np.random.default_rng(912)
cases={"regular120":base,"jitter10ms":base+rng2.normal(0,.01,len(base)),
"missing_every4":base[np.arange(len(base))%4!=0],
"alternating_missing":base[::2],"extra_eighth_notes":np.arange(1,16,.25),
"swing":np.sort(np.r_[base,base+.333]),"alternating_intervals":np.cumsum(np.tile([.4,.6],15)),
"ramp90to150":np.cumsum(60/np.linspace(90,150,30)),
"random":np.cumsum(rng2.uniform(.2,.9,30)),"silence":[],"regular_nonmusic_1Hz":np.arange(1,16,1)}
for key,ts in cases.items(): print(key,ioi(ts))
```

### 18.3 Adaptive noise gate counterexample (waveform, no known sigma)
Replace oracle noise level in §17.5 by P20 of preceding94 frame RMS; retain log1p FFT flux, median+6×1.4826 MAD, absolute flux floor1, RMS threshold max(.008,1.8×P20), refractory rounded 100ms. Actual executed Python, seed919, 16s each, same FFT/Hann/fs. No MCU runtime measurement.
| Case | Number of events | Times (s) / interpretation |
|---|---:|---|
| Digital silence |0|pass|
| Stationary white noise sigma .02 |0|pass for this fixture|
| Hum .03*sin(100Hz) + sigma .003 |0|pass|
| White-noise level step sigma .003→.03 at8s |6|8.0107,8.1067,8.2027,8.2987,8.3947,8.4907: false onset burst|
| 440Hz tone amplitude .01→.1 at8s |1|8.0107, real amplitude transient but not music beat|
| Steady 440Hz amplitude .1 |0|pass|

Noise estimator lag means sudden environmental noise increase may trigger a burst. Proposed mitigation: nonstationarity detector (fast vs slow noise estimates, multi-band spectral flatness), suppress repeated events in suspected broadband floor jump while continuing RMS/VU and ramping gain; explicit threshold adaptation bounds. Counterargument: musical crash cymbal or music start also broadband transient, suppression could lose valid event; measure both false positives and recall. Do not adopt untested suppression. Acceptance: stationary silence/noise false events ≤1/min measured over sufficient duration and multiple seeds; step transient ≤1 visual accent then recover to quiet within1s, genuine music start recall target ≥95% in defined dataset, p95 latency constraint. 16s single fixtures cannot prove rates or generalize.
Reproduction code:
```python
def detect(x):
    frames=np.lib.stride_tricks.sliding_window_view(x,n)[::h]
    p=abs(np.fft.rfft(frames*w))**2
    flux=np.r_[0,np.maximum(np.diff(np.log1p(p),axis=0),0).sum(1)]
    rms=np.sqrt(np.mean(frames**2,1)); hits=[]; last=-1000
    for i in range(94,len(flux)):
        hist=flux[i-94:i]; m=np.median(hist); mad=np.median(abs(hist-m))
        floor=np.quantile(rms[i-94:i],.2)
        if flux[i]>max(1,m+6*1.4826*mad) and rms[i]>max(.008,1.8*floor) and i-last>=round(.1*fr):
            hits.append(i); last=i
    return (np.asarray(hits)*h+n)/fs
rng3=np.random.default_rng(919); tt=np.arange(fs*16)/fs
cases={"silence":np.zeros(len(tt)),"white noise":rng3.normal(0,.02,len(tt)),
"stationary hum":.03*np.sin(2*np.pi*100*tt)+rng3.normal(0,.003,len(tt)),
"noise level step":rng3.normal(0,1,len(tt))*np.where(tt<8,.003,.03),
"amplitude step tone":np.where(tt<8,.01,.1)*np.sin(2*np.pi*440*tt),
"steady 440Hz":.1*np.sin(2*np.pi*440*tt)}
for key,x in cases.items(): print(key,detect(x))
```
RMS/flux thresholds still dependent on scaling; fixed floor1 in unnormalized FFT power is not portable across profiles; for production design use normalized energy/relative thresholds. No target allocation or runtime claim.

### 18.4 FastLED deeper source review
Immutable ref aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33. Read complete Beat implementation and header, plus Context cache code and AudioFrame.
- [Beat L28–65](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.cpp.hpp#L28-L65): requests 16-band CQ_NAIVE with min30Hz, calculates flux, compares to prior threshold before updating, then tempo/phase. Actual upper frequency depends defaultMaxFrequency; comments mention differing values (14080 and 4698), not evidence of real band edges. INMP441 30Hz sensing not guaranteed by analysis bins.
- [L80–135](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.cpp.hpp#L80-L135): positive magnitude flux averaged across lower half, running average threshold ×threshold×sensitivity, hard floor50, cooldown. Confidence is threshold exceedance, not tempo confidence. Sensitivity multiplies threshold, higher numeric value may reduce detection; UI semantics should be explicit.
- [L138–186](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.cpp.hpp#L138-L186): interval smoothing alpha .2, phase wraps independent of new beats, callback sends onset confidence with tempo event. No expiry in this specific Beat class path; external processor may handle silence; do not claim whole library failure. On this path 500ms prior, integer u32 smoothing truncation, 250–2000ms allowed interval. 43-sample moving average history ([beat.h L50–65](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/detector/beat.h#L50-L65)) at Luma93.75Hz would represent .459s, not 1s. Adopt elapsed-time parameterization. Logical float payload alone: previous16×4=64B, moving history43×4=172B (236B minimum), excludes object metadata, FFT bins/kernel tables, dynamic vector/shared_ptr, frame history. CQ cost unknown; no CPU superiority claim.
- [Context header L32–54,76–94](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/audio_context.h) blob 1e0e2b64ab740eba410921a43ff63cd2fc16a03d and [Context implementation L35–89](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/audio_context.cpp.hpp#L35-L89) blob 9961da054f4a9e51b258adb0d196774f90034d7a: lazy FFT keyed by arguments, actual equality check, recycling pool and make_shared fallback, max4 cache entries, eviction and run on cache miss. Thus same parameters can share computation but different detector requests can incur additional transforms and allocations. A max4 cache is not a proof of total bounded heap with externally retained references. Test 1/2/4/8 detector mix, same/mismatched arguments, cache eviction and retained references, map/heap high-water, startup allocations vs frame allocations. Luma baseline single fixed STFT + precomputed bands, no hidden callback allocation. [AudioFrame](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/audio_frame.h) blob 87b5ed1917520789ac59e37b8fecf4599437589b timestamped snapshot principle matches Luma. 
- Candidate matrix: simple IOI O(K) storage + median/select, ACF 12s×93.75Hz≈1125 samples, 63 lag candidates ≈68k multiply-add operations per 1s estimate (not target runtime), FastLED CQ_NAIVE cost depends kernel lengths and cache; actual build benchmark required. No code reused. MIT repo license metadata not complete dependency audit. 
Decision: use shared DSP feature extraction and timestamped snapshot principle, retain FastLED as comparative candidate, reject immediate substitution of full detector suite. Separate onset/periodicity/music/tempo confidence and valid/stale flags. Test same synthetic fixtures and real annotated audio, same CPU clocks/board with RMT and Wi-Fi.

### 18.5 Remaining competitor UX: direct official documentation
- [SignalRGB Audio Visualizer](https://docs.signalrgb.com/developer/lightscripts/audio-visualizer/) official API: level (-100..0), density (0..1), freq array200. Pattern writers can remap and downsample spectrum. No algorithm internals disclosed. Luma proposal normalized features with typed ranges, explicit invalid state, shared computation. Optional spectral flatness = geometric mean(P+eps)/arithmetic mean(P+eps) as a candidate roughness proxy (not identical to proprietary density). Flatness unstable with silence and dependent on window/frequency range; no raw PCM expose. 
- [Twinkly Music Generation II](https://help.twinkly.com/hc/en-gb/articles/18277791544093-how-do-i-use-twinkly-music-with-generation-II-devices) official article updated 15 May 2025, title/body generation inconsistency explicitly noted; describes same-Wi-Fi dongle and lights, moods/drivers (Dance, Classic, Ambient, Fluo, Chillout, Pop), limited driver customization, separate on/off. [App music sync](https://help.twinkly.com/hc/en-gb/articles/18277784181917-how-do-i-sync-music-to-my-lights-using-the-app) built-in mic dongle alternative to app streaming. Luma opportunity mood presets layered over user-editable mapping; do not claim genre recognition or proprietary algorithm. 
- [xLights VU Meter manual](https://manual.xlights.org/xlights/effects/off/vu-meter) search index describes audio level effect, timing track, logarithmic axis; direct open inaccessible in this session. [Timing Tracks manual](https://manual.xlights.org/xlights/chapters/chapter-four-sequencer/timing-tracks) indexed descriptions of timeline events. Source-level xLights VUMeter still open. Differentiation: pre-authored cue/timing tracks vs unpredictable live microphone; optional explicit imported local timing cues later, not microphone beat ground truth. 
These comparisons close missing product names only, not comprehensive product testing or proprietary source audit.

### 18.6 Full-text literature access progressed
[Ellis 2007 author PDF](https://www.ee.columbia.edu/~dpwe/pubs/Ellis07-beattrack.pdf), text sections 2–4 and screenshot page2 inspected. Objective combines onset and log period consistency; DP predecessor search in bounded interval and final backtrace (offline global optimum, not causal guarantee). Section3.1 uses 8kHz resampling, 32ms window, 4ms hop, 40 Mel bands and positive log-spectral differences. Section3.2 explicitly addresses multiple metrical levels and temporal autocorrelation ambiguity, adding human tempo prior and alternate 2/3 ratios; Section4 reports limited exact-tempo accuracy even on real corpora. This supports our octave ambiguity counterexample and staged deployment; not a justification to copy coefficients without evaluation. 
[Bello et al. 2005 author-paper mirror](https://cs-web.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf), parsed sections III-C and V: temporal amplitude methods fail with overlapping sources/modulation; magnitude spectral differences miss certain tonal onsets, phase methods sensitive to noise/distortion; adaptive moving median threshold used for evaluation. Screenshot request page8 returned inaccessible, visual review not completed. Robust phase/complex-domain alternative deserves A/B if real tonal music misses onset; no full-paper audit claimed. 
Remaining: Fitzgerald and Harris full text; annotated corpora, license and evaluation metric implementation; do not generalize synthetic test F1. 
   
### 18.7 Quality gates and final status for this revision
- Reproduction confirmed all §17.5 results; independently found IOI high-q wrong octave and nonmusic false positive, boundary errors still open; adaptive noise floor step causes 6 false events. These are actual tests, not estimates.
- Updated design: MVP no guaranteed tempo sync; feature onset independent of beat prediction; future confidence invalid→fallback, expire without fresh data. Adaptive gate not yet approved for production, step recovery test required.
- FastLED detailed class/cache review done; exact CQ kernels, allocation behavior across detectors and target benchmarks still open.
- A4 official UX comparison for remaining products added; xLights source inaccessible in this pass, deeper implementation comparison open. 
- A10 68–77 not present in repository directory at beginning of this pass; no other reports modified. Full cross-document audit remains open.
- A11 literature sections progressed, screenshot failure for Bello recorded; all citations not individually verified. Physical validation, supplier written PCN/PDN, independent specialist review remain external dependencies. 
- Record prior HEAD 384ac125b47961b89b8f6a09cbf7c93d0c6f722e, blob 82da20c24ead256760d5864f49c47bc73ed01699, 76363 characters. Preserve entire prior report verbatim; append this section only. No production firmware code, no flash, no changes to INDEX.md or other researchers. State INCOMPLETE, not COMPLETE or COMPLETE WITH VALIDATION REQUIREMENTS: solvable source and algorithm gaps remain.


## 19. Beşinci revizyon — gürültü karşı deneyleri, tempo belirsizliği, CQ maliyet modeli, xLights ve sistem çelişkileri
Tarih: 2026-12-12. Durum **INCOMPLETE**. Önceki belge korunur; bu bölüm çelişen eski öneriler üzerinde önceliklidir. Kaynak kodu ve sayısal deneyler bu turda gerçekten incelendi/çalıştırıldı; hiçbir MCU benchmark, gerçek müzik korpusu veya fiziksel test yapılmadı. Python NumPy ve SciPy kullanıldı. Hipotezler üretim algoritması değildir.

### 19.1 Tempo: yarım/çift/üçlü metrik seviyelerin ayırt edilemezliği
Önceki §18.2 yüksek q ile yanlış 60 BPM ve mekanik ritim karşı örneği çözümü için düzenli olay aralığının kestirimini müzik tempo iddiasından ayır. Yeni aday:
- Son 12s event timestamp, en az 7 onset, en az6 aralık; last onset age >1.25s veya yetersiz data ise invalid. Gerçek implementasyonda now ve timestamp aynı monotonic domain; gap/reset/disable epoch invalidates. 1.25s 60 BPM'de bir kaçırılan vuruşta bile expire edebilir: gecikme/güvenlik tradeoff.
- q = medyan IOI d'ye ±%8 içinde aralık oranı; q≥.85. Kümülatif olay indeksi k = sum(max(1,round(IOI/d))). Least-squares t(k) eğimi ile period; raw BPM=60/slope. 59.5–180.5 trial tolerance içinde 60–180'e clamp; **ham değer ayrıca kaydedilmeli**, clamp doğru metrik seviye kanıtı değil.
- Alternatif adaylar raw × {1/3,1/2,1,2,3}; aralık toleransı aynı; çıktı sadece periodic pulse estimate + plausible metrical candidates. No auto select musical BPM without independent rhythmic/accent evidence. q ≠ probability; cannot distinguish mechanical signal from music. User tap or explicit manual tempo override legitimate phase source; label manual vs estimated. 
- İlk adayda alternatifleri strict 60–180 ile filtreleme hatası bulundu: jitter nedeniyle 90/120 BPM'nin alternatifleri bazen listeden düşüyordu. Seed556, 50 repeat per BPM, quantization+jitter, 90 BPM 20/50 ve 120 BPM 21/50 ambiguous raporlanmıştı; tolerance + ratios1/3,3 ile tüm 50/50 ambiguous. Başarıyı yalnız görünür tahmin doğruluğu olarak sayma.

Gerçekten çalıştırılan event-level deney: np.random.default_rng(556), 12s, jitter sigma4ms, timestamp nearest hop1/93.75s, 50 tekrar ×7 hız =350 fixture; final aday.
| Truth BPM | Valid | Max abs error (BPM) | Ambiguous candidates |
|---:|---:|---:|---:|
|60|50/50|.05|50/50|
|67|50/50|.06|50/50|
|90|50/50|.06|50/50|
|120|50/50|.08|50/50|
|150|50/50|.08|50/50|
|179|50/50|.11|50/50|
|180|50/50|.09|50/50|
These are direct event timestamps (not audio detector accuracy), no hold-out real music. Boundary 60/180 error measured after disclosed clamp. Regular120 produces [60,120]; alternating missing120 produces 60,[60,120,180], same as periodic 1Hz mechanical; stale returns invalid; raw 240 BPM outside allowed range returns invalid. **Every tested in-range pulse has ambiguity by this design**, so no autonomous musical beat lock on these data. This is intentional abstention, not solved BPM classification. Rejection policy must distinguish periodicity, musicality, metrical level and phase. 
Research reproduction:
```python
import numpy as np
fr=24000/256
def pulse2(ts,now):
    ts=np.asarray(ts,float)
    if len(ts)<7 or now-ts[-1]>1.25: return None,[],0
    ts=ts[ts>=now-12]; dt=np.diff(ts)
    if len(dt)<6: return None,[],0
    d=np.median(dt); q=np.mean(abs(dt-d)<=.08*d)
    if q<.85: return None,[],q
    k=np.r_[0,np.cumsum(np.maximum(1,np.rint(dt/d)))]
    raw=60/np.polyfit(k,ts,1)[0]
    if not 59.5<=raw<=180.5: return None,[],q
    c=sorted(set(round(float(np.clip(raw*m,60,180)),2)
                 for m in [1/3,.5,1,2,3] if 59.5<=raw*m<=180.5))
    return round(float(np.clip(raw,60,180)),2),c,q
rng=np.random.default_rng(556)
for bpm in [60,67,90,120,150,179,180]:
    errors=[]; amb=0
    for i in range(50):
        ts=np.arange(0,12,60/bpm)
        ts=np.round((ts+rng.normal(0,.004,len(ts)))*fr)/fr
        p,c,q=pulse2(ts,ts[-1])
        errors.append(np.nan if p is None else abs(p-bpm)); amb+=len(c)>1
    print(bpm,np.isfinite(errors).sum(),np.nanmax(errors),amb)
```
Host helper lacks malicious/nonfinite timestamp and duplicate checking; internal fixed event buffer, increasing finite sequence, safe integer time required before embedded use. Regression O(K) sums after medians, no polynomial solver needed on MCU; actual cycles not measured. Real data must use annotated beat references and evaluate strict metrical accuracy vs alternate levels, confidence precision/coverage, onset F1, latency, expiry and phase slip. Do not tune on held-out split or treat user tap as detected beat.

### 19.2 Noise gate: two competing guards, 320 waveform fixtures
24k, FFT512, H256, Hann periodic, log1p magnitude squared flux, preceding94 frames median/MAD, RMS P20 as in §18.3. 12s each. Seeds1000–1019 (140 fixtures, 7 scenarios), seeds2000–2019 (180 fixtures, 9 scenarios including sustained music bed and long cymbal proxy). Baseline and one candidate compared on each: 640 detector evaluations; same base waveform within pair. Separate candidate design/second seed set but synthetic same generator, not independent music corpus. Reference pulses t=2..9.5s step .5s (16 per clip), one-to-one ±50ms. White step and colored step not musical onsets (all detections counted false, desired ≤1 optional visual accent); tone amplitude step actual sound onset but not musical beat. Colored noise = AR(1) filter [1]/[1,-.85], normalized std, **not pink noise**. No known noise sigma fed to estimator.
Candidate G1: on accepted onset if flatness >.25 over bins2..213 and recent five-frame median RMS >max(.006,1.5*floor), hold .65s. 
| 20 clips/category | Baseline detections / matched (pulse cases) | G1 detections / matched | Finding |
|---|---:|---:|---|
|White noise step|120 / 0|40 / 0|still 2/clip|
|Colored noise step|120 / 0|113 / 0|fails, max6|
|Stationary noise|0|0|both|
|Hum amplitude step|20|20|1/clip|
|Bass pulses|320 /320|320 /320|both|
|Broadband pulses|320 /320|320 /320|both|
|Mixed pulses|320 /320|320 /320|both|
G1 rejected: spectral flatness alone misses colored noise; no fixture among either step type passed ≤1 onset criterion.

Candidate G2: after accepted onset hold until 3 consecutive frames RMS < max(.008,1.5*floor_at_first_onset) or max1.1s since first event; no flatness. New seeds, added continuous tone and cymbal tails. 
| 20 clips/category | Baseline TP / FP | G2 TP / FP | Decision evidence |
|---|---:|---:|---|
|White step|0/120|0/20|20/20 ≤1|
|Colored step|0/120|0/20|20/20 ≤1|
|Stationary noise|0/0|0/0|no event in 240s|
|Hum step|0/20|0/20|one amplitude accent each|
|Bass pulses|320/0|320/0|recall 100% on fixtures|
|Broadband short pulses|320/0|320/0|recall 100%|
|Mixed short pulses|320/0|320/0|recall 100%|
|Music bed (440Hz continuous with pulses)|320/0|280/0|recall 87.5%; 40 valid lost|
|Long cymbal proxy|283/100|247/0|baseline recall88.44%, precision73.89%, F1≈80.51%; G2 recall77.19%, precision100%, F1≈87.13%; 36 further true lost|
G2 reduces false events, but violates ≥95% intended recall in difficult scenes and deliberately inhibits valid consecutive musical transients. First valid event on long cymbal may have a sound tail overlapping next beat; absolute RMS cannot distinguish. **Reject G2 as universal detector**; optional Calm aesthetic accent governor (only render event rate, retain raw analysis and onset events), user can choose Dynamic; do not suppress source events used for tempo. This separates analysis accuracy from perceived visual smoothness. Next candidate: per-band novelty vs sustained normalized RMS, transient spectral change rather than global hold; multi-band independent refractory and bounded render governor; test real acoustic/fan/motor vs music start, step vs ramp, gain changes, clipped samples; retain measured failures. No claim of statistically guaranteed stationary false rate from 240s; zero observed can still be nonzero population rate.

Reproduction (research only; actual code used vectorized preceding-window statistics; functions below identical logic):
```python
import numpy as np
from scipy.signal import lfilter
fs=24000;n=512;h=256;fr=fs/h;w=np.hanning(n+1)[:-1]
def detect(x,mode):
    a=np.lib.stride_tricks.sliding_window_view(x,n)[::h]
    p=abs(np.fft.rfft(a*w))**2
    flux=np.r_[0,np.maximum(np.diff(np.log1p(p),axis=0),0).sum(1)]
    rms=np.sqrt(np.mean(a*a,axis=1))
    b=p[:,2:214]+1e-12
    flat=np.exp(np.mean(np.log(b),axis=1))/np.mean(b,axis=1)
    hist=np.lib.stride_tricks.sliding_window_view(flux,94)[:-1]
    m=np.median(hist,axis=1)
    mad=np.median(abs(hist-m[:,None]),axis=1)
    floor=np.quantile(np.lib.stride_tricks.sliding_window_view(rms,94)[:-1],.2,axis=1)
    candidates=(flux[94:]>np.maximum(1,m+6*1.4826*mad)) & (rms[94:]>np.maximum(.008,1.8*floor))
    hits=[]; last=-1000; until=-1; held=False; ref=0; low=0
    for i in range(94,len(flux)):
        if mode==2 and held:
            low=low+1 if rms[i]<max(.008,1.5*ref) else 0
            if low>=3 or i-last>=round(1.1*fr): held=False
        if not candidates[i-94] or i-last<round(.1*fr) or i<until or held: continue
        hits.append(i);last=i
        if mode==1 and flat[i]>.25 and np.median(rms[i-4:i+1])>max(.006,1.5*floor[i-94]):
            until=i+round(.65*fr)
        if mode==2: held=True; ref=floor[i-94]; low=0
    return (np.asarray(hits)*h+n)/fs
def match(ts,truth):
    used=set()
    for a in truth:
        opts=[(abs(b-a),j) for j,b in enumerate(ts) if j not in used and abs(a-b)<=.05]
        if opts: used.add(min(opts)[1])
    return len(used),len(ts)-len(used),len(ts)
t=np.arange(fs*12)/fs;truth=np.arange(2,10,.5)
for mode,seed0 in [(1,1000),(2,2000)]:
    results={}
    for seed in range(seed0,seed0+20):
        rng=np.random.default_rng(seed);white=rng.normal(size=len(t))
        colored=lfilter([1],[1,-.85],white);colored/=colored.std()
        cases={'white_step':(.003+.027*(t>=6))*white,
               'colored_step':(.003+.027*(t>=6))*colored,
               'steady_noise':.03*white,
               'hum_step':.003*white+(.005+.05*(t>=6))*np.sin(2*np.pi*100*t),
               'bass_pulses':.003*white.copy(),'broadband_pulses':.003*white.copy(),
               'mixed_music':.003*white.copy()}
        if mode==2:
            cases['music_bed']=.003*white+.025*np.sin(2*np.pi*440*t)*(t>=2)
            cases['long_cymbal']=.003*white.copy()
        for tm in truth:
            i=round(tm*fs);u=np.arange(1200)/fs
            a=.3*np.sin(2*np.pi*100*u)*np.exp(-u/.012)
            b=.15*rng.normal(size=len(u))*np.exp(-u/.02)
            for key,y in [('bass_pulses',a),('broadband_pulses',b),('mixed_music',a+b)]:
                cases[key][i:i+len(u)]+=y
            if mode==2:
                cases['music_bed'][i:i+len(u)]+=a+b
                u=np.arange(12000)/fs
                cases['long_cymbal'][i:i+len(u)]+=.15*rng.normal(size=len(u))*np.exp(-u/.18)
        for key,x in cases.items():
            ref=truth if key in ['bass_pulses','broadband_pulses','mixed_music','music_bed','long_cymbal'] else []
            for v in [0,mode]:
                results.setdefault((key,v),[]).append(match(detect(x,v),ref))
    for key in cases:
        a,b=[np.array(results[key,v]) for v in [0,mode]]
        print(key,a.sum(0),b.sum(0),sum(a[:,2]<=1),sum(b[:,2]<=1))
```
Existing absolute flux floor1 is still profile-dependent. Future normalized feature thresholds and fixed-capacity quantile histogram must be tested for profile changes, not claimed calibrated by this result.

### 19.3 FastLED CQ actual source and costs
Immutable aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33. Prior §18 cache model extended:
- [fft.h L31–40,124–148](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/fft/fft.h#L124-L148) blob 5befa6a7c2df5b42f45679705a10f70288d8a138: default Fmax=14080, Fs=44100, N512. Luma Fs24k Nyquist12000 and mic digital passband10152. Beat class requests default max14080 with fmin30, CQ_NAIVE explicitly; inspected args and context constructor pass fmax directly; no clamping at those call sites. **Risk**: above Nyquist kernels unless caller/profile constrains. Need full path/target test, not universal FastLED defect claim. For 16 log centers 30–14080, N_window=floor(512*30/f): actual Python result [512,339,225,149,99,65,43,29,19,12,8,5,3,2,1,1]. Two highest kernels single-sample, physically poor frequency selectivity. Mic30Hz limited by physical response. No 16 independently resolved musical bands from this config.
- [fft.cpp.hpp L203–258](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/fft/fft.cpp.hpp#L203-L258) blob 4fbdfe5f89a3f91b04e6e6f6dee9e6b830808bb4: **second cache layer** global LRU default10 Impl, mutex around lookup/construction, run outside lock. Separate per-AudioContext max4 results. Cache miss builds kernels under mutex, potential config latency spike; shared_ptr extends lifetime; maximum entries not total bytes/lifetime guarantee. Comment ~850ms 128 CQ init lacks verified benchmark setup, not Luma result. L269–298 AUTO <=32 LOG_REBIN else conditioning chooses CQ_NAIVE/CQ_OCTAVE; Beat explicit override. 
- [fft_impl.cpp.hpp L62–95,288–337](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/fft/fft_impl.cpp.hpp#L288-L337) blob e6870ddbd6961c11f56916be0bb5d8e81b983907: real FFT setup, zeroed cq config -> HAMMING enum0, N-sized complex output scratch, N/2+1 re/im/magnitude arrays, stack band CQ accumulator, sparse apply. FL_FFT_MIN_VAL5000 comment Q15 scaling at L45–46; float mode scaling/precision flags must be audited; do not assume 5000 valid float threshold.
- [cq_kernel.h L1–59](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/third_party/cq_kernel/cq_kernel.h#L1-L59) blob 71fdeb827004ace4bd55c9d0dab6be956397d7a9: **Apache-2.0 third-party header** despite FastLED repository MIT metadata. [cq_kernel.cpp.hpp L31–54,67–140,155–168](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/third_party/cq_kernel/cq_kernel.cpp.hpp#L67-L140) blob a50e463a09747240863ba81986fd9e0bf2201092: center exponential spacing, Hamming centered temporal window scaled inverse f; allocate per-band sparse complex coefficients thresholded magnitude, generate FFT per band, malloc/calloc temp arrays, frees. apply complex multiply-accumulate per nonzero. Analyze allocation failure behavior and precision overflow separately; no reported vulnerability asserted.
- Cost model for 32-bit pointer/int and Q15 scalar2 bytes: sparse_arr header 8B/band and elem int index4 + complex 4 =8B (confirm sizeof alignment), S=sum retained nnz; kernel heap 8B*bands+8S, excludes allocator and context. Each real FFT supplies at most N/2+1 nonzero bins if unused temp tail remains zero; conservative source scan loops N so explicit structural bound S≤BN; for B16,N512 => S≤8192, kernel bound65664B; tighter conditional bound S≤4112 =>33024B if only first257 populated. Real S depends threshold/frequencies/precision. Float32 or Q31 complex8 and elem12B, same scan bound98432B. Runtime O(NlogN+S+B); startup O(B*NlogN+B*N); no measured cycles. Q15 CQ_NAIVE basic scratch payload: N×4 complex output=2048, 2×257×2 re/im=1028, mag257×2=514, band accumulator16×4=64, subtotal3654 B excluding linear LUT, input, bins, context, FFT plan, stack alignment and cache. Peak generation temp complex2048 + time buffer1024 + frequency64=3136 B plus FFT plan and already allocated kernels. Not additive to current Luma35KiB budget without deduplication. Global10 cached profiles potentially large; admission check actual allocation and cap byte budget not only count. 
- [fft_impl.cpp.hpp L582–669,692–765](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/fft/fft_impl.cpp.hpp#L692-L765) CQ_OCTAVE groups bins, decimates current work buffer and zero-pads to N, FFT per occupied octave plus full-rate baseline and additional floor path after excerpt. Does not automatically create longer physical observation; zeros do not improve real resolution. For fmin30/fmax10000 floor log2 ratio=8, up to8 octave transforms before extra floor; actual occupied octave count and code path measured separately. 
- [L1149–1166](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/fl/audio/fft/fft_impl.cpp.hpp#L1149-L1166) halfband coefficients [-1,0,9,16,9,0,-1]/32. Python scipy.freqz actual normalized-frequency response: f/Fs .1 -0.225dB, .2 -2.801, .25 -6.021, .3 -11.194, .35 -19.178, .4 -31.830, .45 -55.054, .5 ideal zero. Comment '-45dB per stage/ -135dB 3 stages' cannot be uniform alias rejection guarantee; alias folding frequencies differ between stages, stopband definition matters. Need swept folded tones, short-frame boundary conditions, Q15 scaling, in-place decimation saturation, cache concurrency; no target test. Source note: run outside global cache mutex while context contains reusable buffers: ensure sole owner or analyze thread-local/member scratch and concurrent same args before multi-task use. 
Decision: central ESP-DSP STFT + low-band IIR remains baseline. FastLED separate benchmark target, no code reuse now. Exact NNZ distribution, target sizeof/cycles and 10-profile admission still pending. To avoid misleading estimates, report theoretical bound not actual expected typical allocation.

### 19.4 xLights source audit — successful new directory discovery
[xLights commit 7ea480b4351f5a3ebaea3f7efbcba62bf2be0c49](https://github.com/xLightsSequencer/xLights/tree/7ea480b4351f5a3ebaea3f7efbcba62bf2be0c49) tree complete (not truncated); new paths src-core/effects and src-core/media. 
- [VUMeterEffect.cpp](https://github.com/xLightsSequencer/xLights/blob/7ea480b4351f5a3ebaea3f7efbcba62bf2be0c49/src-core/effects/VUMeterEffect.cpp) blob 6ddc503cecb6968e0e875f10455f9c7ce6331868, 3655 lines. L44–85 timing modes spike/sweep/pulse/color/bar/chase; L208–218 validates required named timing track; L331–370 level and note-level pulse/jump/bar plus spectrogram modes. Distinguish timing track authored/imported events from autonomous live microphone onset. Luma P2 typed cue importer with bounded timeline, local/remote mode explicit. No external note analysis mandated for MVP.
- [AudioManager.cpp L315–356](https://github.com/xLightsSequencer/xLights/blob/7ea480b4351f5a3ebaea3f7efbcba62bf2be0c49/src-core/media/AudioManager.cpp#L315-L356) blob b571fe5008e5d1af2dd79c6de624eca3a4945d1d, total2126 lines. Kiss real FFT plan allocated/free per call, n/2+1 output allocated, 127 MIDI-note buckets from f(j)=440*2^((j-69)/12), max magnitude within inclusive start/end bin, log10 max floor0. Nearby note bins overlap and multiple notes can map to same FFT bin; not a proof of polyphonic recognition. Possible allocation-failure path: out buffer allocated but cfg allocation fails, subsequent magnitude loop still operates on out. Needs caller/injection audit, not confirmed crash/exploit. Luma never process invalid result, preallocate plan, finite checks. 
- [L697–736](https://github.com/xLightsSequencer/xLights/blob/7ea480b4351f5a3ebaea3f7efbcba62bf2be0c49/src-core/media/AudioManager.cpp#L697-L736): frame data shared mutex, PrepareFrameData, 5ms sleeps until prepared, optional polyphonic transcription, time→frame index. Host sequencing preprocesses entire media; wait/precompute viable offline, unsuitable for live deadline and bounded MCU RAM. API idea (time-indexed feature cache, typed cue validation) useful; do not transplant blocking frame loader or per-call allocation.
This closes initial xLights source accessibility gap, not entire 3655-line effect audit, codec/license/real device comparison. xLights actual audio source provenance and build-specific dependencies remain outside MVP.

### 19.5 Primary literature and independent window calculation
[Harris 1978 full PDF](https://www.site2241.net/sdr/Use-of-Windows-for-Harmonic-Analysis-Harris-1978.pdf) Table I page55 screenshot visually reviewed, ENBW, overlap and scalloping sections read. [DOI](https://doi.org/10.1109/PROC.1978.10837). Distinguish frequency bin step vs window main lobe, coherent tone amplitude loss and noise power bandwidth. Independent executed scipy.signal.windows.get_window(fftbins=True), N512. 
| Window | Coherent gain | ENBW bins | Half-bin scallop dB (signed) | 50% shift normalized inner product |
|---|---:|---:|---:|---:|
|Rectangle|1|1|-3.922|.5|
|Hann|.5|1.5|-1.424|.16667|
|Hamming|.54|1.36283|-1.751|.23377|
|Blackman|.42|1.72676|-1.099|.08963|
|Blackman-Harris (4-term SciPy)|.35875|2.00435|-.826|.03760|
|Flat-top (SciPy)|.21558|3.77025|-.010|-.01526|
Harris Table I rounded values close, e.g. Hann -1.42dB, ENBW1.50; Hamming table -1.78 vs computed -1.751, do not silently treat distinct coefficients/conventions as identical. 24k/512 Hann ENBW70.3125Hz; 4-term BH≈93.95Hz; flat-top≈176.73Hz. Bin spacing46.875Hz unchanged. For narrowband amplitude calibration flat-top helpful; for musical spectrum resolution and CPU baseline Hann. Overlap correlation of window weights not independence guarantee for nonstationary music. Code:
```python
import numpy as np
from scipy.signal import windows
for name in ['boxcar','hann','hamming','blackman','blackmanharris','flattop']:
    a=windows.get_window(name,512,fftbins=True)
    print(name,a.mean(),512*np.sum(a*a)/a.sum()**2,
          20*np.log10(abs(np.sum(a*np.exp(1j*np.pi*np.arange(512)/512)))/a.sum()),
          np.dot(a[:256],a[256:])/np.dot(a,a))
```
[FitzGerald 2010 full PDF](https://www.audiolabs-erlangen.de/resources/aps-w23/papers/2010_FitzGerald_HarmonicPercussiveSep_DAFx.pdf) sections2–4 parsed directly; screenshot pages2/3 tool returned inaccessible, no visual figure verification claimed. Author's examples use Fs44.1k,N4096,H1024, median17, soft mask p2; centered time median lookahead 8×1024/44100≈185.76ms; frequency/time medians generate relative masks, not instrument identity. Their comparison/informal listening tests are not ESP32 real-time results; guitar/piano attacks and changing pitches can enter percussion component. Our §17's85.33ms applies solely 24k/H256 hypothetical17 centered; 17 frames across different hops not equivalent temporal support. MVP HPSS remains deferred; feature-only causal approximation can avoid iFFT but must be assessed against simple spectral flux and short IIR. Remaining full visual verification and annotated music dataset metrics still open. No quoted paper passages required.

### 19.6 Luma cross-document concrete contradictions (pinned repo snapshot)
Re-read six relevant project reports at f4ad09b283af3e31fb978a3bd723195dbf454125, targeted matching sections; full line-by-line external audit of all docs not performed. Existing INDEX and other files read-only. 
| Conflict | Evidence in reports | Resolution proposal in THIS file only |
|---|---|---|
| **GPIO profiles conflict** | 48–57 L252–266: classic LED18/19/23/27, button32, encoder33/25, mic14/26/35. S3 LED4/5/6/7, mic15/16/17. §3 earlier classic SCK26 WS25 SD32 collides encoder/button; S3 SCK4 WS5 SD6 collides LED outputs. | **Supersede §3 example pin table for integration**: use hardware-report board candidate classic BCLK14 WS26 SD35 (input-only no internal pull; external SD pull-down required if module absent); S3 BCLK15 WS16 SD17. Not final pinout; actual board revision/strap/USB/flash/PSRAM/enable constraints test. Pin registry validates entire config and acquires transactionally, no partial ownership on failure. Audio-disabled release; no new claims without consent. |
| Audio priority P2 vs core requirement | 18–27 L15–17 puts I2S audio P2; 06 prior P2; original user audio core. | P0 architectural capture/feature/privacy/fault contract, basic spectrum/RMS/onset MVP. Advanced tempo/sync/DAG effects later; not change others' roadmap without explicit project decision. |
| Internal heap threshold | 08–17 L224/238 ≥32KiB, 28–37 L129 same; 28–37 L822 already reconciles with 58–67 L122 G08 ≥40KiB and largest≥24KiB. | 32KiB early warning, **40KiB production worst-case reserve**, largest max(24KiB, next DMA allocation×1.25) by correct capability; thresholds still design estimates. Audio incremental ~35KiB needs shared SDK/task/DMA dedup and runtime admission, no fallback dropping safety reserve. |
| Latency/performance goals | 18–27 L276 DSP p99≤3ms, 300px median≤60/p95≤100ms; audio §9 stricter p99≤2ms and p95≤50ms. | Shared initial acceptance ceiling p95≤100ms (existing effects report), stretch p95≤50ms, DSP ceiling3ms/stretch2ms; release profile owner agrees after HIL. Neither proven measured or WCET. |
| Network jitter buffer | 38–47 L75–78 50ms group scene default 20–100 adaptive vs audio proposal20–40ms. | Distinct protocol clock domains; unify monotonic leaderEpoch/seq/expiry/uncertainty. Latency mode local immediate vs group synchronized, no universal buffer; use measured jitter+render lead, explicit audio timestamp and presentation delay, drop old event. |
| Safety/visual governor | 58–67 L543 hardware safety veto; effects §27 default no strobe, power limit. | Audio onset rate governor after features; clamp final output, hardware fault/mute veto outrank audio sync/scene/timeline; expired old audio never re-enables output. |
| UI preview bandwidth | 28–37 L138 preview max2, 128 RGB samples/10Hz; audio §11 proposed 4 clients as cost example. | Separate audio feature subscriber cap initial2, shared per-device telemetry budget, combined preview+audio load tested; 4 clients stress only, not guaranteed support. |
This is a set of audio integration proposals, not unilateral modifications to shared documents. Hardware pin conflict is highest priority because concrete incompatible mapping. Register validation V01/V09 and hardware owner signoff before firmware. 68–77 report not present in beginning snapshot; other docs preserved. Complete system verification still open.

### 19.7 Completion gate and audit log
New defects found: G1 misses colored noise, G2 loses sustained music transients, IOI metrical ambiguity and boundary candidate filtering, FastLED default fmax exceeds candidate Nyquist and high CQ bands degenerate, potential per-context/global cache memory duplication and shared-state race to verify, xLights host allocation-failure path hypothesis, GPIO pin collisions, latency/heap target inconsistencies. Corrected proposals or marked pending with exact tests; no claim of confirmed upstream vulnerabilities. 
A4: xLights source now accessed, FastLED CQ model and third-party Apache2 license established; exact target build/NNZ and third-party dependency review remain. A6: new Python host experiments performed; do not promote tempo or universal noise gate to production; need normalized feature detector, independently licensed annotated music corpus, real-time MCU benchmark. A10: concrete conflicting GPIO/targets identified, proposed reconciliation; all report lines/external citations not exhaustively audited. A11: Harris Table I and Fitzgerald text examined, latter screenshot access failed; link-by-link validation remains. A1/A2 physical pin/clock and supplier signoff; A3/A5 whole source diff and SDK corner cases; A7/A8/A9 physical tests, safety, native sync protocol and threat model. 
Prior HEAD f4ad09b283af3e31fb978a3bd723195dbf454125, blob f5e4a2a2f96c4e8a3bc489900945fd5087bfed52. Prior 92493 characters preserved verbatim, append-only. GitHub readback, diff and HEAD verification outside this document; no other file modification. **INCOMPLETE**, remaining actionable research gaps, not just physical validation. 


## 20. Altıncı revizyon — çok bantlı onset, native sync ve karşıt testler
2026-12-12. Durum **INCOMPLETE**. Bu bölümdeki deneyler bu turda Python/NumPy/SciPy ile gerçekten çalıştırıldı. Fiziksel cihaz, üretim firmware, gerçek müzik testi veya FastLED binary benchmark yok. Önceki belge korunur; yeni bulgular çelişen eski önerilere göre önceliklidir.

### 20.1 Çok bantlı onset karşılaştırması
120 farklı 12 saniyelik sentetik waveform (12 kategori ×10 seed 6100–6109), üç algoritma, 360 detector çalıştırması. Fs24k N512 H256 Hann. B0 §18.3 global log1p magnitude-squared flux + preceding94 frames median/MAD, RMS P20 gate, 100ms refractory. B1 dört bant [60,250,1000,3500,10000]Hz, normalized sum squared magnitude/(N*sum(w²)), log1p(P/1e-8), positive band differences, preceding94 median/MAD, min .35, P20 power ratio3 and min1e-7, per-band150ms/global100ms refractory. B2 adds fast EMA .2 and slow .01 updated before decision, current band power >1.8*max(fast,slow). B1/B2 normalized band feature is half-spectrum without factor2; constants specific to this definition, not absolute SPL.
Truth16 synthetic events per rhythmic clip, one-to-one nearest match within ±50ms, timestamp frame end. No musical truth on environment cases; amplitude changes are physical transients but not intended musical accent. Clip hard-clipped ±1; no calibrated mic overload model. Motor synthetic 100/200Hz tones with fade, not real fan recording.
| Category (10 clips) | B0 TP/FP/FN; F1; p95 signed delay ms | B1 same | B2 same |
|---|---|---|---|
|silence|0/0/0; N/A; —|0/0/0; N/A; —|0/0/0; N/A; —|
|stationary white noise|0/0/0; N/A; —|0/549/0; 0; —|0/368/0; 0; —|
|white step|0/60/0; 0; —|0/575/0; 0; —|0/381/0; 0; —|
|colored step|0/60/0; 0; —|0/584/0; 0; —|0/388/0; 0; —|
|colored ramp|0/34/0; 0; —|0/637/0; 0; —|0/407/0; 0; —|
|motor proxy|0/8/0; 0; —|0/220/0; 0; —|0/132/0; 0; —|
|gain step|0/60/0; 0; —|0/533/0; 0; —|0/345/0; 0; —|
|bass|160/0/0; 1; 13.33|136/432/24; .374; 12.00|160/28/0; .920; 13.33|
|continuous tone bed+pulses|160/0/0; 1; 12.00|143/417/17; .397; 13.20|160/26/0; .925; 14.67|
|long cymbal proxy|136/50/24; .786; 18.67|159/475/1; .401; 14.67|160/33/0; .907; 18.67|
|clipped pulses|160/0/0; 1; 10.67|144/430/16; .392; 17.13|160/28/0; .920; 14.67|
|music start proxy|160/0/0; 1; 12.00|142/422/18; .392; 13.33|160/28/0; .920; 14.67|
Precision=TP/(TP+FP), recall=TP/(TP+FN), F1=2TP/(2TP+FP+FN); undefined denominators N/A. Long cymbal B0 precision73.12%, recall85%, B2 precision82.90%, recall100%; stationary noise B2 368/120s=184 false/min, unacceptable. Delay percentiles signed timestamp errors, not acoustic or end-to-end latency.
**Reject B1/B2**: band-level multiple testing, low thresholds and adaptive random band power cause massive false positives; EMA gate insufficient. B0 reference only, six false/clip steps and long cymbal FP remain. Do not optimize F1 only on pulse categories. Next candidate: normalized robust aggregate with calibrated noise-only tail distribution and quiet/transition state. Calm render governor distinct from detector, preserves diagnostic events; not implemented/tested this round. Avoid unproductive tuning without real data.
Reproducible research Python (same executable logic):
```python
import numpy as np
from scipy.signal import lfilter
fs=24000;n=512;h=256;w=np.hanning(n+1)[:-1];fr=fs/h
edges=[60,250,1000,3500,10000];bins=np.fft.rfftfreq(n,1/fs)
def detect(x):
 a=np.lib.stride_tricks.sliding_window_view(x,n)[::h];p=abs(np.fft.rfft(a*w))**2
 rms=np.sqrt(np.mean(a*a,axis=1));flux=np.r_[0,np.maximum(np.diff(np.log1p(p),axis=0),0).sum(1)]
 bands=np.stack([p[:,(bins>=lo)&(bins<hi)].sum(1)/(w@w*n) for lo,hi in zip(edges,edges[1:])],axis=1)
 log=np.log1p(bands/1e-8);v=np.vstack([np.zeros(4),np.maximum(np.diff(log,axis=0),0)])
 hist=np.lib.stride_tricks.sliding_window_view(flux,94)[:-1];med=np.median(hist,1);mad=np.median(abs(hist-med[:,None]),1)
 floor=np.quantile(np.lib.stride_tricks.sliding_window_view(rms,94)[:-1],.2,axis=1)
 base=(flux[94:]>np.maximum(1,med+6*1.4826*mad))&(rms[94:]>np.maximum(.008,1.8*floor))
 vh=np.lib.stride_tricks.sliding_window_view(v,94,axis=0)[:-1];vm=np.median(vh,2);vd=np.median(abs(vh-vm[:,:,None]),2)
 bh=np.lib.stride_tricks.sliding_window_view(bands,94,axis=0)[:-1];bf=np.quantile(bh,.2,axis=2)
 cand=(v[94:]>np.maximum(.35,vm+6*1.4826*vd))&(bands[94:]>np.maximum(1e-7,3*bf))
 result=[]
 for mode in range(3):
  last=-1000;lastb=np.full(4,-1000);hits=[];fast=bands[0].copy();slow=fast.copy()
  for i in range(94,len(flux)):
   fast=.8*fast+.2*bands[i];slow=.99*slow+.01*bands[i]
   if mode==0:fire=base[i-94]
   else:
    cb=cand[i-94]&(i-lastb>=round(.15*fr))
    if mode==2:cb &= bands[i]>1.8*np.maximum(fast,slow)
    fire=cb.any()
   if fire and i-last>=round(.1*fr):
    hits.append(i);last=i
    if mode:lastb[cb]=i
  result.append((np.asarray(hits)*h+n)/fs)
 return result
def match(hits,truth):
 pairs=sorted((abs(a-b),i,j,b-a) for i,a in enumerate(truth) for j,b in enumerate(hits) if abs(a-b)<=.05)
 ua=set();ub=set();delays=[]
 for _,i,j,d in pairs:
  if i not in ua and j not in ub:ua.add(i);ub.add(j);delays.append(d*1000)
 return len(ua),len(hits)-len(ub),len(truth)-len(ua),delays
T=np.arange(fs*12)/fs;truth=np.arange(2,10,.5);out={}
for seed in range(6100,6110):
 rng=np.random.default_rng(seed);z=rng.normal(size=len(T));c=lfilter([1],[1,-.85],z);c/=c.std();bed=.025*np.sin(2*np.pi*440*T)
 cases={'silence':(np.zeros(len(T)),[]),'noise':(.025*z,[]),'white_step':(np.where(T<6,.003,.03)*z,[]),'colored_step':(np.where(T<6,.003,.03)*c,[]),'ramp':((.003+.027*np.clip((T-5)/2,0,1))*c,[]),'motor':(.003*z+np.clip((T-5)/.2,0,1)*(.04*np.sin(2*np.pi*100*T)+.015*np.sin(2*np.pi*200*T)),[]),'gain_step':(np.where(T<6,1,5)*(.003*z+bed),[]),'bass':(.003*z.copy(),truth),'bed':(.003*z+bed,truth),'cymbal':(.003*z.copy(),truth),'clip':(.003*z.copy(),truth),'music_start':(.003*z.copy(),truth)}
 for t in truth:
  i=round(t*fs);u=np.arange(1200)/fs;pulse=.3*np.sin(2*np.pi*100*u)*np.exp(-u/.012);noise=.15*rng.normal(size=len(u))*np.exp(-u/.02)
  for key,v in [('bass',pulse),('bed',pulse+noise),('clip',pulse*8+noise*8),('music_start',pulse+noise)]:cases[key][0][i:i+len(u)]+=v
  u=np.arange(12000)/fs;cases['cymbal'][0][i:i+len(u)]+=.15*rng.normal(size=len(u))*np.exp(-u/.18)
 cases['clip']=(np.clip(cases['clip'][0],-1,1),truth)
 cases['music_start'][0][:]+=bed*(T>=2)
 for k,(x,ref) in cases.items():
  for mode,hits in enumerate(detect(x)):
   tp,fp,fn,d=match(hits,ref);v=out.setdefault((k,mode),[0,0,0,[]]);v[0]+=tp;v[1]+=fp;v[2]+=fn;v[3]+=d
for k in cases:
 print(k,[(v[:3],round(2*v[0]/(2*v[0]+v[1]+v[2]),3) if 2*v[0]+v[1]+v[2] else None,round(float(np.percentile(v[3],95)),2) if v[3] else None) for v in [out[k,i] for i in range(3)]])
```

### 20.2 Real music datasets and tempo decision
Official [Groove MIDI](https://magenta.tensorflow.org/datasets/groove) and [Expanded Groove MIDI](https://magenta.tensorflow.org/datasets/e-gmd) CC BY 4.0 human drum performances with MIDI-aligned data, useful actual percussion reference. MIDI drum onsets not equal musical beat truth; use session/drummer-separated held-out split. [GiantSteps tempo](https://github.com/GiantSteps/giantsteps-tempo-dataset) 664 previews and annotations; [mirdata loader](https://github.com/mir-dataset-loaders/mirdata/blob/master/mirdata/datasets/giantsteps_tempo.py) warns audio unavailable; [new annotations](https://zenodo.org/records/3553625) separate audio rights. [Ballroom annotations](https://github.com/CPJKU/BallroomAnnotations) 698 files cited, audio rights separate. [IDMT-SMT-Drums](https://www.idmt.fraunhofer.de/en/publications/datasets/drums.html) additional candidate, verify dataset terms. [Beat This spectrograms](https://zenodo.org/records/13922116) feature-only alternative, cannot validate PCM input chain. [mshoxxDB](https://zenodo.org/records/15881577) CC BY-NC-SA 4.0, not presumed commercial permission.
Actual attempt curl -IL --max-time 5 https://storage.googleapis.com/magentadata/datasets/groove/groove-v1.0.0-midionly.zip returned curl (6) Could not resolve host storage.googleapis.com. MIDI-only URL access test, not successful audio download. No real audio or annotations obtained; no real music benchmark or confidence/phase-tracker experiment in this revision. Prior §19 periodicity-only estimates retained. Defer automatic musical BPM until held-out audio+metrical truth available. Evaluate precision/coverage, calibrated probability only if meaningful, strict vs alternate metrical accuracy separately, CML/AML continuity, onset precision/recall/F1; split before tuning.

### 20.3 FastLED CQ numerical proxy and precision
[fft_precision.h](https://github.com/FastLED/FastLED/blob/aa58b0e62b7b8a6ae484c2b72ac3c8f4c3b1eb33/src/third_party/cq_kernel/fft_precision.h) blob 21a420b4517fe645cb7f40ca8de9877c4de8494e: default FIXED16, float/double configurable; FIXED16 uses double internal math macros. Previous threshold5000 Q15-specific, float mode requires audit. Source _mag r*r+i*i in native promoted arithmetic: both components -32768 imply 2147483648 > INT32_MAX2147483647 (calculated); reachability not established, no confirmed upstream defect. Widen intermediate or safe magnitude. Fixed scaling cast/truncation/saturation and sparse accumulator need actual UBSan build.
Executed mathematical proxy, NOT actual KissFFT fixed-point transform, FastLED binary or measured host heap: centered Hamming/cosine kernel, NumPy rfft*32767/k, threshold5000. B16,N512,fmin30.
| Fs | Fmax | nnz by band | total | structural Q15 kernel payload (8B entry/header) |
|---:|---:|---|---:|---:|
|24000|10000|2,3,4,5,7,11,16,23,33,50,75,107,175,0,0,257|768|6272B|
|24000|14080|2,3,4,6,8,12,18,26,40,62,94,142,191,0,257,257|1122|9104B|
|44100|14080|2,2,3,5,7,11,16,23,35,56,85,135,257,0,257,257|1151|9336B|
Proxy shows potential degenerate/zero/dense kernels. Counts NOT actual NNZ; no final allocation budget. Integer scaling/rounding and cos phase affect actual. Earlier conservative bounds until instrumented build.
```python
import numpy as np
N=512;B=16
for fs,hi in [(24000,10000),(24000,14080),(44100,14080)]:
 s=[]
 for v in np.geomspace(30,hi,B):
  k=int(N*30/v);a=np.zeros(N);start=(N-k)//2
  a[start:start+k]=np.hamming(k);a*=np.cos(2*np.pi*v/fs*(np.arange(N)-N//2))
  z=np.fft.rfft(a)*32767/k;s.append(int(np.sum(abs(z)>5000)))
 print(fs,hi,s,sum(s),8*B+8*sum(s))
```
Actual host memory profiling not performed. §19.3 decimation and cache findings preserved, not remeasured. Target tests precision modes, allocation failure, thread ownership, alias sweep. ESP-DSP baseline remains.

### 20.4 Native audio sync reference — not approved wire format
Big endian, exact body80 + HMAC-SHA256 truncated16. No PCM/encryption; authenticated metadata still observable.
| Offset | Bytes | Field |
|---:|---:|---|
|0|4|magic LUMA|
|4|1|version1|
|5|1|flags 0 invalid,1 active,2 muted|
|6|2|length96|
|8|8|device ID|
|16|8|session epoch|
|24|8|seq (never wrap in session)|
|32|8|sender sample timestamp µs (mapped clock assumed)|
|40|8|onset event ID|
|48|16|bands|
|64|2|RMS quantized|
|66|2|peak quantized|
|68|2|tempo centi-BPM,0 absent|
|70|2|confidence permille|
|72|8|reserved zero|
|80|16|HMAC tag|
[RFC2104](https://datatracker.ietf.org/doc/html/rfc2104), [RFC8085](https://www.rfc-editor.org/info/rfc8085/), [RFC1982](https://datatracker.ietf.org/doc/html/rfc1982.html) reference; prototype uses u64 strictly increasing and session reset before wrap. Random per-session keys via authenticated control plane, constant-time compare, fixed-size/rate cap before HMAC, group shared key not member-specific identity. HMAC not confidentiality; reviewed DTLS/AEAD alternative.
Executed Python 21 assertions including 768 individual single-bit mutations rejected; malformed length, wrong device/epoch, duplicate/old seq, stale/future bounds, invalid flags/tempo/confidence/reserved, onset dedup, mute/expiry and state preservation. Test-only key bytes0..31. Mapped clocks assumed identical, no actual provisioning. Golden seq1,t100000,event1:
4c554d4101010060000000000000002a0000000000000007000000000000000100000000000186a00000000000000001000102030405060708090a0b0c0d0e0f03e807d0000000000000000000000000d1d0ae133efdede45b66c1bf5fc55c46
```python
import struct,hmac,random
F=struct.Struct('!4sBBHQQQQQ16sHHHH8s');KEY=bytes(range(32));EPOCH=7;DEVICE=42
assert F.size==80
def packet(seq,t,event=0,flags=1,epoch=EPOCH,device=DEVICE,bpm=0,conf=0,reserved=bytes(8)):
 b=F.pack(b'LUMA',1,flags,96,device,epoch,seq,t,event,bytes(range(16)),1000,2000,bpm,conf,reserved)
 return b+hmac.digest(KEY,b,'sha256')[:16]
class Receiver:
 def __init__(self):self.seq=-1;self.t=-1;self.event=0;self.last=None;self.active=False;self.fired=0
 def accept(self,p,now):
  if len(p)!=96 or not hmac.compare_digest(hmac.digest(KEY,p[:80],'sha256')[:16],p[80:]):return False
  magic,ver,flags,length,dev,epoch,seq,t,event,bands,rms,peak,bpm,conf,res=F.unpack(p[:80])
  if (magic,ver,length,dev,epoch,res)!=(b'LUMA',1,96,DEVICE,EPOCH,bytes(8)):return False
  if flags not in (0,1,2) or bpm>18000 or (bpm and bpm<6000) or (not bpm and conf) or conf>1000:return False
  if seq<=self.seq or t<self.t or not -10000<=now-t<=250000 or event<self.event:return False
  self.seq=seq;self.t=t;self.last=t;self.active=flags==1
  if self.active and event>self.event:self.fired+=1
  self.event=event
  return True
 def valid(self,now):return self.active and self.last is not None and 0<=now-self.last<=250000
r=Receiver();checks=[]
def ck(name,x):checks.append((name,bool(x)));assert x,name
p=packet(1,100000,1)
ck('valid',r.accept(p,110000));ck('duplicate',not r.accept(p,110001))
ck('older',not r.accept(packet(0,100000),110001))
ck('wrong epoch',not r.accept(packet(2,120000,epoch=8),130000))
ck('wrong device',not r.accept(packet(2,120000,device=43),130000))
ck('future',not r.accept(packet(2,150000),130000))
ck('stale',not r.accept(packet(2,120000),400000))
ck('timestamp regression',not r.accept(packet(2,90000,1),110000))
ck('event regression',not r.accept(packet(2,120000,0),130000))
ck('bad flags',not r.accept(packet(2,120000,1,flags=3),130000))
ck('invalid bpm',not r.accept(packet(2,120000,1,bpm=18100),130000))
ck('confidence without bpm',not r.accept(packet(2,120000,1,conf=1),130000))
ck('reserved',not r.accept(packet(2,120000,1,reserved=b'12345678'),130000))
ck('repeat event accepted no repeat flash',r.accept(packet(2,120000,1),130000) and r.fired==1)
ck('mute',r.accept(packet(3,140000,2,flags=2),150000) and not r.valid(150000))
ck('muted event not replayed',r.accept(packet(4,160000,2),170000) and r.fired==1)
ck('expiry',not r.valid(410001));ck('malformed length',not r.accept(p[:-1],110000))
ck('rejections no state mutation',r.seq==4)
p=packet(5,180000,3);count=0
for i in range(96*8):
 q=bytearray(p);q[i//8]^=1<<(i%8);count+=not r.accept(q,190000)
ck('all single bit mutations',count==768 and r.seq==4)
ck('valid after attacks',r.accept(p,190000) and r.fired==2)
print(len(checks),count,packet(1,100000,1).hex())
```
**Three actual counterexamples disprove safety despite green checks**:
```python
r=Receiver()
print(r.accept(packet(99,1000000,55),1010000),r.fired) # True,1: old event ID in fresh packet can trigger on join
print(r.accept(packet(100,1020000,56),1011000),r.valid(1011000),r.fired) # True,False,2: future event fired prematurely
print(Receiver().accept(packet(1,100000,1),110000)) # True: restart with reused session/key allows replay
```
Reject release protocol. Fix: explicit event timestamp (reserved8 in NEW version, not silently changing v1 semantics); first snapshot seeds watermark without flash; independent event expiry; future events queue only after authenticated mapping and deadline; clear on mute/fault/epoch; receiver restart fresh authenticated challenge/session key and epoch negotiation, old packets cannot authorize reset; sender reboot new epoch. Enforce muted/invalid semantic coherence and rate/auth budget. These are proposed, not tested fixes. Tests not cryptographic security proof.
50pps×96×8=38.4kbps payload, +28B IPv4 UDP overhead=49.6kbps/unicast, 4 peers198.4kbps IP aggregate excluding Wi-Fi airtime. Sim: independent Bernoulli loss, two peers,10000 samples/loss level, random.Random(6200), delay max(0,Gaussian(12,8)+70ms with .02 probability). Perfect clocks/render/no CPU. Both peers same sample on time:
| loss |20ms|40ms|80ms|
|---:|---:|---:|---:|
|0|6724|9598|9757|
|.05|6182|8686|8837|
|.10|5534|7764|7899|
```python
for loss in [0,.05,.10]:
 rng=random.Random(6200);N=10000
 delays=[[None if rng.random()<loss else max(0,rng.gauss(12,8)+(70 if rng.random()<.02 else 0)) for _ in range(N)] for _ in range(2)]
 for buf in [20,40,80]:
  both=sum(a is not None and b is not None and a<=buf and b<=buf for a,b in zip(*delays))
  total=sum(d is not None and d<=buf for peer in delays for d in peer)
  print(loss,buf,both,total)
```
Individual timely packets per20000:0% loss16423/19597/19756;5%15727/18640/18801;10%14836/17618/17772. Larger buffer cannot recover lost packets. Not actual device skew or sockets. Need drift/asymmetric delays, burst loss, queue overflow, scheduler and replay with actual receiver; no guaranteed20ms skew.

### 20.5 New pinned WLED/SDK source evidence
- [WLED main audio_source.h L257–282](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_source.h#L257-L282), blob 027bf61328ddcb954a83b37f9ffb93864a1b2820: sequential WS then SD short-circuit, SCK/MCLK allocated separately, early returns without rollback in local branches. Confirms partial-acquisition pattern, not whole caller lifecycle or every build failure. [Stable L247–306](https://github.com/wled/WLED/blob/v16.0.1/usermods/audioreactive/audio_source.h#L247-L306), blob 5afb83bd3ac7de569720525c6f5a38d7652a113c: MCLK allocation, driver install, uninstall on set_pin/set_clk failure, not full pin cleanup in excerpt. Luma transactional reverse release, driver stop/deinit before pin release, report failures. Full main diff/runtime reproduction open.
- [ESP-IDF v5.5.1 i2s_common.c L1349–1387](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_i2s/i2s_common.c#L1349-L1387) blob 05637081d08e09cf0f0be306c4d4e8a61c6c5fb2. **Important correction** timeout_ms used for semaphore and AGAIN for each queue receive, not one absolute whole-call deadline. Partial bytes possible; state change may exit loop. Prior §2 20ms is not guaranteed wall limit. Aligned small block, sole RX owner, external deadline, check short reads/status, no busy retry. Strict deadline avoid multiple descriptor waits or use notification + nonblocking/bounded remaining budget; actual SDK/stop behavior and RTOS tick quantization test. Rate tuning API follows L1388+, no blind mic clock changes.
- xLights additional source not fetched; §19.4 remains. Full source diff/dependency checks open.

### 20.6 Repository and remaining gates
Start HEAD 3a46543b1f52ad7aabbf5614f79454604b7ae151, blob 32bf2268330f8a041977774718d3abcb0c3736ee, 120038 chars. Directory unchanged; 68–77 absent. No new full re-read of all 13 reports; §19.6 latest targeted cross-check. New network model follows leader epoch/seq/expiry principle but not approved; safety veto always outranks audio. A6: reject both new detectors, no real music or MCU; A9: reference and simulation executed, 3 critical counterexamples; A3/A5: pin and timeout semantics reviewed, full diff open; A4: CQ proxy only, actual build memory/runtime open; A11: dataset/RFC sources checked, exhaustive link audit open; A10: directory checked, full cross-audit open. A1/A2/A7/A8 physical/supply unchanged. **INCOMPLETE** due actionable source/protocol/detector gaps. Next prioritize sync counterexamples and detector acceptance; explicitly defer unnecessary advanced features instead of endless tuning. Independent external reviewer/hardware required separately. No production firmware/flash. Prior content preserved; only assigned file changed.


## 21. Yedinci revizyon — V2 ses sync regresyonları, DSP kabul sınırı, I2S yaşam döngüsü ve kapsam matrisi
2026-12-12. **INCOMPLETE**. Başlangıç HEAD 54f5cf13278e898d07199ef89f59f6f698e12a0e, blob abbb9a4e69518ff6c365c7ca1fc3c78db49cc3e1. Önceki 140005 karakter korunur. İlk 15 alanlı kullanıcı talimatı (Pasted text.txt) yeniden okundu. Bu turda gerçek Python host testleri (NumPy2.3.5/SciPy1.17.0) yürütüldü. Üretim firmware, fiziksel test, gerçek FastLED binary ölçümü veya gerçek müzik korpusu yok. Aşağıdaki kodlar yalnız araştırma referansıdır.

### 21.1 Audio Sync V2: güvenlik modelinin düzeltilmesi
§20.4 V1 reddedildi. V2 yine 96B, aynı big endian alanlar; version=2, offset72–79 unsigned64 event timestamp (sender monotonic µs); HMAC16 aynı konum. Event ID0 iff timestamp0; event timestamp ≤ sample timestamp. İlk snapshot, mute sonrası ve timeout sonrası ilk snapshot yalnız watermark tohumlar; eski olay yakılmaz. Monotonic seq ve event ID; aynı ID farklı timestamp geçersiz. Mute/invalid feature payload zero, tempo/confidence sıfır (MVP). 
V2 referansında fixed presentation40ms+declared uncertainty; sample age250ms, event age150ms, late grace10ms, future tolerance10ms, clock uncertainty≤5ms, queue cap2 varsayılan/4 sim; bunlar test edilen tasarım değerleri, release guarantee değil. Local fault latch hemen kuyruğu siler; ağdan rearm yok. Hardware output enable bağımsız, bu Python modelinin dışındadır. Reset ve reconnect için güvenilen control plane fresh unique session key/epoch sağlamalı; veri paketi kendi oturumunu seçemez. Öneri: authenticated unicast pairing/control over pinned TLS veya reviewed DTLS, receiver fresh CSPRNG challenge≥128 bits, sender+receiver identities/epochs transcript'e bağlanır, standard HKDF-SHA256 ile direction/session-specific key, replay/renewal state authoritative; bu handshake **uygulanmadı**, security proof yok. HMAC şifreleme değil; shared group secret member impersonation engellemez. Grup başına değil peer key; grup fanout ölçülmeli. 
İlk V2 modelinde timeout sonrası active bayrağı eski kaldığı için recovery snapshot event queue'ya girebiliyordu. Freshness test was_active koşuluna eklendi. Eski regression stale-event senaryosu bundan sonra farklı branch'e düştü, test fixture t300000/event130000 olarak düzeltilip yeniden çalıştırıldı. Bu bir gerçek test başarısızlığı ve düzeltmesidir; model tüm durumları kapsamaz.
**Son çalışma: 29 assertion, bunların 28'i olumlu invariant, 1'i bilerek güvensiz aynı-key reset negatif kontrolü; 768 single bit mutations rejected.** Yeni key/epoch altında eski paket reddedildi; aynı key/epoch ile restart hâlâ kabul ediyor (constructor control plane'e güveniyor). Önceki üç hata receiver modelinde koşullu olarak giderildi, fakat session renewal güvenliği gerçek handshake olmadan kapalı sayılamaz. İlk join/resume watermark, future event schedule, stale event reject/drop, duplicate/reorder, malformed, wrong key, mute, fault, bounded queue, expiry, clock uncertainty rejection test edildi. No hardware fault lifecycle proof; external veto must survive receiver reset. 
Simülasyon 1000 sample×20ms, 100 event (every10 samples), 5% independent random loss + 5-packet burst per101, Gaussian(12ms,8ms)+70ms 2% outlier, reordered arrivals, scheduler1ms, seed7100. Declared uncertainty5ms, fixed offset estimate plus asymmetry, true local linear drift. Identical event IDs once at most. True ideal presentation event+40ms.
| drift ppm | offset bias ms | fired/100 | explicit drops | true error min..max ms |
|---:|---:|---:|---:|---|
|0|0|96|3|5..11|
|40|0|96|3|5..11|
|40|6|95|4|11..11|
|100|15|89|10|19..22|
First event intentionally seeded, not fired. Drops count queue/late/expiry in model, not all transport losses. 6/15ms bias exceeds declared uncertainty: counterexample to clock confidence, not real Wi-Fi result. No honest skew promise; bound needs actual authenticated four-timestamp exchanges, RTT filtering, asymmetry bounds, drift estimate, fresh uncertainty expiry; if bound unknown disable synchronized accent, retain local visuals. Network simulation uses one receiver, not measured inter-device skew. No retransmission of stale accent; if missing event cannot be recovered before deadline drop. Local frame rate/power safety remain separate.
Executed code (Python stdlib, fixtures only):
```python
import struct,hmac,random,heapq
F=struct.Struct('!4sBBHQQQQQ16sHHHHQ'); assert F.size==80
K=bytes(range(32)); K2=bytes(range(1,33)); D=42
def pkt(seq,t,event=0,et=0,flags=1,key=K,epoch=7,device=D):
 b=F.pack(b'LUMA',2,flags,96,device,epoch,seq,t,event,bytes(range(16)) if flags==1 else bytes(16),1000 if flags==1 else 0,2000 if flags==1 else 0,0,0,et)
 return b+hmac.digest(key,b,'sha256')[:16]
class RX:
 def __init__(self,key,epoch,offset=0,uncertainty=0,cap=2):
  self.key=key;self.epoch=epoch;self.offset=offset;self.u=uncertainty;self.cap=cap
  self.seq=-1;self.sample=-1;self.event=0;self.et=0;self.last=None;self.active=False;self.fault=False;self.q=[];self.fired=[];self.drop=0;self.now=-1
 def veto(self,now):
  self.tick(now,allow=False);self.fault=True;self.q.clear();self.active=False
 def tick(self,now,allow=True):
  assert now>=self.now;self.now=now
  if not allow or self.fault or not self.active or self.u>5000 or self.last is None or now-self.last+self.u>250000:
   self.q.clear();return
  while self.q and self.q[0][0]<=now:
   due,e,et=heapq.heappop(self.q)
   if now<=due+10000 and now-et+self.u<=150000:self.fired.append((e,now,due))
   else:self.drop+=1
 def accept(self,p,now):
  assert now>=self.now
  if len(p)!=96 or not hmac.compare_digest(hmac.digest(self.key,p[:80],'sha256')[:16],p[80:]):return False
  magic,v,flags,l,d,ep,s,t,e,b,r,pk,bpm,c,et=F.unpack(p[:80]);mt=t+self.offset;me=et+self.offset
  if (magic,v,l,d,ep)!=(b'LUMA',2,96,D,self.epoch) or flags not in (0,1,2):return False
  if flags!=1 and (any(b) or r or pk or bpm or c):return False
  if bpm!=0 or c!=0:return False
  if s<=self.seq or t<self.sample or e<self.event or (e==0)!=(et==0) or et>t:return False
  if e==self.event and et!=self.et or e>self.event and et<self.et:return False
  if self.u>5000 or not -10000+self.u<=now-mt<=250000-self.u:return False
  first=self.seq<0;was_active=self.active and self.last is not None and now-self.last+self.u<=250000
  self.seq=s;self.sample=t;self.last=mt;new=e>self.event;self.event=e;self.et=et;self.active=flags==1 and not self.fault
  if not self.active or not was_active:self.q.clear()
  elif new and not first:
   due=me+40000+self.u
   if now>due+10000 or now-me+self.u>150000 or len(self.q)>=self.cap:self.drop+=1
   else:heapq.heappush(self.q,(due,e,me))
  self.tick(now);return True
checks=[]
def ck(n,x):assert x,n;checks.append(n)
r=RX(K,7);ck('join seed',r.accept(pkt(1,100000,55,1000),110000) and not r.fired)
ck('future scheduled',r.accept(pkt(2,120000,56,120000),115000) and not r.fired)
r.tick(159999);ck('not early',not r.fired);r.tick(160000);ck('due',r.fired==[(56,160000,160000)])
ck('duplicate',not r.accept(pkt(2,120000,56,120000),160001));ck('reorder',not r.accept(pkt(1,100000,55,1000),160001))
ck('event timestamp conflict',not r.accept(pkt(3,165000,56,150000),165000))
ck('stale event in fresh sample',r.accept(pkt(3,300000,57,130000),300000) and len(r.fired)==1 and r.drop==1)
ck('new queued',r.accept(pkt(4,420000,58,420000),420000) and len(r.q)==1)
ck('mute cancels',r.accept(pkt(5,430000,58,420000,flags=2),430000) and not r.q);r.tick(460000);ck('mute no output',len(r.fired)==1)
ck('resume seed',r.accept(pkt(6,470000,59,470000),470000) and not r.q)
ck('fault queued',r.accept(pkt(7,480000,60,480000),480000) and r.q);r.veto(490000);ck('fault clear',not r.q)
ck('fault latched',r.accept(pkt(8,500000,61,500000),500000) and not r.active and not r.q)
rr=RX(K2,8);ck('old session restart',not rr.accept(pkt(8,500000,61,500000),500000));ck('wrong key',not rr.accept(pkt(1,510000,key=K,epoch=8),510000));ck('fresh session',rr.accept(pkt(1,510000,key=K2,epoch=8),510000))
p=pkt(2,520000,key=K2,epoch=8);n=0
for i in range(768):
 q=bytearray(p);q[i//8]^=1<<(i%8);n+=not rr.accept(q,520000)
ck('bit flips',n==768 and rr.seq==1);ck('short',not rr.accept(p[:-1],520000));ck('valid after invalid',rr.accept(p,520000))
r=RX(K,7);r.accept(pkt(1,100000),100000)
for i in range(2,5):r.accept(pkt(i,100000+i*1000,i,100000+i*1000),100000+i*1000)
ck('overflow bound',len(r.q)==2 and r.drop==1);r.tick(400000);ck('expiry clears',not r.q and not r.fired)
r=RX(K,7,uncertainty=6000);ck('bad clock',not r.accept(pkt(1,100000),100000));r=RX(K,7);ck('far future',not r.accept(pkt(1,120000),100000));ck('stale sample',not r.accept(pkt(1,100000),400001))
r=RX(K,7);r.accept(pkt(1,100000),100000);r.tick(400000);ck('recovery seeds after expiry',r.accept(pkt(2,420000,1,420000),420000) and not r.q);ck('recovery next event queues',r.accept(pkt(3,440000,2,440000),440000) and len(r.q)==1)
ck('same-key restart remains unsafe',RX(K,7).accept(pkt(1,100000),110000))
print('assertions',len(checks),'bit flips',n)
for drift,asym in [(0,0),(40,0),(40,6),(100,15)]:
 rng=random.Random(7100);packets=[];event=et=0
 for i in range(1000):
  t=100000+i*20000
  if i%10==0:event+=1;et=t
  if i%101 in range(40,45) or rng.random()<.05:continue
  delay=max(0,rng.gauss(12000,8000)+(70000 if rng.random()<.02 else 0))
  packets.append((int(t+delay),pkt(i,t,event,et)))
 r=RX(K,7,offset=asym*1000,uncertainty=5000,cap=4);packets.sort();j=0
 for now in range(100000,20400000,1000):
  local=int(now*(1+drift/1e6))
  while j<len(packets) and packets[j][0]<=now:r.accept(packets[j][1],local);j+=1
  r.tick(local)
 true_errors=[(fire/(1+drift/1e6)-(100000+(e-1)*200000+40000))/1000 for e,fire,due in r.fired]
 assert len({e for e,_,_ in r.fired})==len(r.fired)
 print('network',drift,asym,'fired',len(r.fired),'drop',r.drop,'minmax_ms',round(min(true_errors),2),round(max(true_errors),2))
```
Additional limitations: model accepts trusted timestamp mapping parameters, uses heapq/list allocations, not bounded embedded implementation; invalid packets don't advance time unless separate tick runs; scheduler mandatory regardless of packet arrival. No real parser fuzz sanitizer, handshake, session key storage, rate-limit or wall-clock reset implementation. Queue overflow drops newest event and advances watermark; explicit loss semantics, no guarantee every event. Nonzero event timestamp with zero event disallowed; do not use timestamp zero for real event if boot epoch0. Network code must not re-enable hardware veto. V2 remains optional P2 research proposal, not MVP dependency.

### 21.2 DSP independent reproduction and limited alternatives
Executed entire §20.1 code again, 120 fixtures ×3 =360 detector evaluations; all printed TP/FP/FN,F1,p95 rows match §20.1 exactly at recorded precision. Thus B1/B2 rejection stands.
New candidate B3: shape-normalized spectrum q[k]=(P[k]+eps)/(sum(P)+K*eps), bins2..213; shape novelty sum positive q difference, amplitude novelty positive log(RMS+1e-5) difference; score=shape+2*amplitude. Noise-only calibration independent seeds7000–7009 ×white/AR(1) ×amplitude .003/.03; 40 twelve-second clips, 41200 post-warmup frame scores; empirical 0.9999 quantile=1.138772076018598. Not a guaranteed tail probability because overlapping frames dependent and environments differ. Gate r>max(.008,1.5×prior P20). B4 adds simple .35s transition hold after accepted onset if preceding4 median RMS exceeds 2×max(.003,floor); not true musical classification.
Independent new synthetic test seeds7200–7209, same generator as §20.1, 120 clips ×3=360 evaluations. Table TP/FP/FN; p95 signed matched timestamp error ms in parentheses.
| Scenario | B0 | B3 | B4 |
|---|---|---|---|
|silence|0/0/0|0/0/0|0/0/0|
|noise|0/0/0|0/0/0|0/0/0|
|white step|0/60/0|0/10/0|0/10/0|
|colored step|0/60/0|0/10/0|0/10/0|
|ramp|0/36/0|0/0/0|0/0/0|
|motor proxy|0/9/0|0/0/0|0/0/0|
|gain step|0/60/0|0/10/0|0/10/0|
|bass|160/0/0 (13.33)|160/0/0 (10.67)|160/0/0 (10.67)|
|bed|160/0/0 (12)|160/0/0 (10.67)|160/0/0 (10.67)|
|cymbal proxy|140/50/20 (18.67)|160/0/0 (10.67)|160/0/0 (10.67)|
|clip|160/0/0 (10.67)|160/0/0 (10.67)|160/0/0 (10.67)|
|music start|160/0/0 (12)|160/0/0 (10.67)|160/0/0 (10.67)|
Aggregate pulse truth800: B0 TP780 FP50 FN20 -> P94.0%, R97.5%, F1=1560/1630≈.9571; B3/B4 800/0/0 -> P/R/F1=1 on these strong fixtures ONLY. Nonmusic FP B0=225, B3/B4=30; step one per clip, not zero. 
**Independent negative cases** seeds7400–7404 (15 additional clips,45 evaluations): weak .025 pulse amplitude in noise sigma.03, .5s period, 80 truth; quiet .015 pulse in .003 noise,80 truth; faster .3 pulse in .003 noise,.2s period,200 truth. B0/B3/B4 all 0/0/80 on weak and quiet, all 200/0/0 on fast. Therefore no evidence of sensitivity to low-amplitude sources and no benefit observed from B4 compared to B3. Reject B4 additional complexity; B3 experimental candidate, not production validated. B0 reference only. For MVP reliable continuous RMS/bands and controllable visual response are higher value; optional transient accents gated by sensitivity/calibration validation; no autonomous BPM, music recognition, adaptive suppression or source separation release claims. Avoid further blind synthetic threshold tuning: need real annotation evidence and actual microphone acoustic distribution. 
Reproducible code below: reuse exact §20.1 generator and match by executing that block with seed range7200–7209 and replacing detect definition with the code below (calibration executed before loop). It has same arithmetic as executed r7 script. The earlier generator's match returns four values tp/fp/fn/delays; printed output includes F1 if using unchanged §20.1 print. 
```python
def features(x):
 a=np.lib.stride_tricks.sliding_window_view(x,n)[::h];p=abs(np.fft.rfft(a*w))**2
 rms=np.sqrt(np.mean(a*a,1));f=np.r_[0,np.maximum(np.diff(np.log1p(p),axis=0),0).sum(1)]
 q=p[:,2:214];q=(q+1e-12)/(q.sum(1,keepdims=True)+q.shape[1]*1e-12)
 shape=np.r_[0,np.maximum(np.diff(q,axis=0),0).sum(1)]
 amp=np.r_[0,np.maximum(np.diff(np.log(rms+1e-5)),0)]
 return f,rms,shape,amp
T=np.arange(fs*12)/fs;cal=[]
for seed in range(7000,7010):
 rng=np.random.default_rng(seed);z=rng.normal(size=len(T));c=lfilter([1],[1,-.85],z);c/=c.std()
 for x in [z*.003,z*.03,c*.003,c*.03]:
  _,_,s,a=features(x);cal.extend((s+2*a)[94:])
th=float(np.quantile(cal,.9999));print('calibration',len(cal),th)
def detect(x):
 f,r,s,a=features(x);hist=np.lib.stride_tricks.sliding_window_view(f,94)[:-1];med=np.median(hist,1);mad=np.median(abs(hist-med[:,None]),1)
 floor=np.quantile(np.lib.stride_tricks.sliding_window_view(r,94)[:-1],.2,axis=1)
 b=(f[94:]>np.maximum(1,med+6*1.4826*mad))&(r[94:]>np.maximum(.008,1.8*floor))
 out=[]
 for mode in range(3):
  hits=[];last=-1000;transition=-1
  for i in range(94,len(f)):
   fire=b[i-94] if mode==0 else ((s[i]+2*a[i]>th) and r[i]>max(.008,1.5*floor[i-94]))
   if mode==2:
    if fire and i>=transition and i-last>=round(.1*fr):
     if np.median(r[i-3:i+1])>2*max(.003,floor[i-94]):transition=i+round(.35*fr)
    elif i<transition:fire=False
   if fire and i-last>=round(.1*fr):hits.append(i);last=i
  out.append((np.asarray(hits)*h+n)/fs)
 return out
# independent extra cases, §20.1 match returns tp,fp,fn,delays
for name,rate,amp,noise in [('weak',.5,.025,.03),('fast',.2,.3,.003),('quiet',.5,.015,.003)]:
 out_extra=np.zeros((3,3),int)
 for seed in range(7400,7405):
  rng=np.random.default_rng(seed);x=noise*rng.normal(size=len(T));ref=np.arange(2,10,rate)
  for t in ref:
   i=round(t*fs);u=np.arange(1200)/fs;x[i:i+1200]+=amp*np.sin(2*np.pi*100*u)*np.exp(-u/.012)
  for j,v in enumerate(detect(x)):out_extra[j]+=np.array(match(v,ref)[:3])
 print(name,out_extra.tolist())
```

### 21.3 Visual governor separate from detection
Executed timestamp-only event selection, Dynamic minimum spacing .10s, Calm .35s. Drop not defer; same input tuple unchanged, output subset. 
| Input | Raw | Dynamic | Calm | Algorithm added queue delay |
|---|---:|---:|---:|---:|
|20 accents 100ms apart|20|20|5|0ms|
|20 regular 120 BPM|20|20|20|0ms|
|20 regular 180 BPM|20|20|10|0ms|
|quiet|0|0|0|0ms|
Calm reduces dense accent counts75%, but halves regular180 BPM accents. This is aesthetic rate control, not improvement in onset detector precision or proof of photosensitive safety. No queue-induced delay, actual render/output latency separate. For actual implementation per-zone/global safety caps, brightness and contrast, reduced motion, hardware fault veto remain independent and mandatory. Dynamic .10s could permit10 accents/s, not safe flash rate guarantee; neither policy can bypass final anti-flash design. Prefer smooth envelope and limited contrast, avoid full-strip flashing. 
```python
def governor(events,spacing):
 selected=[]
 for e in events:
  if not selected or e-selected[-1]>=spacing-1e-9:selected.append(e)
 return tuple(selected)
for name,ev in [('burst',tuple(np.arange(20)*.1)),('regular120',tuple(np.arange(20)*.5)),('regular180',tuple(np.arange(20)/3)),('quiet',())]:
 before=tuple(ev);dynamic=governor(ev,.1);calm=governor(ev,.35)
 assert ev==before and set(calm)<=set(ev) and set(dynamic)<=set(ev)
 print('governor',name,len(ev),len(dynamic),len(calm),'added_delay_ms',0)
```

### 21.4 I2S ownership and shutdown — source evidence and state machine
ESP-IDF v5.5.1 [i2s_common.c](https://github.com/espressif/esp-idf/blob/v5.5.1/components/esp_driver_i2s/i2s_common.c) blob 05637081d08e09cf0f0be306c4d4e8a61c6c5fb2. L394–410 callback IRAM/context internal when configured, registration takes mutex portMAX_DELAY and requires state<RUNNING; L417–442 per-target sample size/active slots/alignment; L605–609 &690–695 overflow callback and queued DMA pointer, GDMA vs legacy; L1050+ delete only if state<RUNNING, clocks/APLL/PM lock/GPIO ownership freed; L1182–1205 enable takes mutex, start then state RUNNING, reset RX queue; L1212–1243 disable takes mutex portMAX_DELAY, changes state READY then waits binary portMAX_DELAY before resetting DMA pointer and stopping hardware. §20 L1349–1387 read timeout per wait. **New important finding**: disable API can wait indefinitely for read ownership; not a synchronous UI mute deadline guarantee. Stop/mute request invalidates publication immediately via epoch+veto, single capture owner exits bounded read, disables, confirms hardware stopped, then delete, then release app pin lease. Do not delete channel concurrently with reader or report hardware OFF after merely setting software boolean. On driver stop/delete failure retain resources/quarantine, mark status DEGRADED/FAULT and hardware actual state UNKNOWN unless verified; supervisor recovery bounded, independent power switch for strong privacy. DMA callback notification/counter only, no lock/heap/PCM queue; gap invalidates analysis history. On successful enable discard startup data per datasheet state/clock, not just software queue.
Abstract host model six acquisition failure positions, all reverse release; four disable/delete status combinations, generation stale publication blocked, 512+512 bytes produces one aligned1024 block, 7B unaligned and timeout rejected, re-enable new generation, no old sample use. Model assumes short read contiguous while status OK; overflow/gap event must reset and timestamp sequence. No real ESP-IDF concurrency. Illustrative per-wait 19+19+19=57ms despite timeout20ms, not measured runtime. 
```python
RES=('ws','sd','sck','channel','config','enabled')
def acquire(fail):
 owned=[];released=[]
 for r in RES:
  if r==fail:
   while owned:released.append(owned.pop())
   return owned,released
  owned.append(r)
 return owned,released
for i,r in enumerate(RES):
 a,b=acquire(r);assert not a and b==list(reversed(RES[:i]))
assert acquire(None)[0]==list(RES)
class Capture:
 def __init__(self):self.gen=0;self.active=False;self.owned=[];self.buf=b'';self.pub=[];self.visible=False;self.fault=False
 def start(self):
  assert not self.owned and not self.fault;self.gen+=1;self.owned=list(RES);self.active=True;self.visible=True;return self.gen
 def read(self,gen,p,status='ok'):
  if gen!=self.gen or not self.active:return False
  if status!='ok' or len(p)%8 or len(p)>1024 or len(self.buf)+len(p)>1024:self.buf=b'';return False
  self.buf+=p
  if len(self.buf)==1024:self.pub.append((gen,self.buf));self.buf=b''
  return True
 def stop(self,disable_ok=True,delete_ok=True):
  self.active=False;self.gen+=1;self.pub.clear();self.buf=b''
  if not disable_ok:self.fault=True;return False
  self.visible=False;self.owned.remove('enabled')
  if not delete_ok:self.fault=True;return False
  self.owned.clear();return True
for d in [True,False]:
 for e in [True,False]:
  c=Capture();g=c.start();assert c.read(g,bytes(512));assert not c.pub;assert c.read(g,bytes(512));assert len(c.pub)==1;assert not c.read(g,bytes(7));assert not c.read(g,bytes(8),'timeout');assert not c.buf
  result=c.stop(d,e);assert result==(d and e);assert not c.pub and not c.read(g,bytes(1024));assert bool(c.owned)==(not result);assert c.visible==(not d)
  if result:
   g2=c.start();assert g2!=g and not c.read(g,bytes(1024)) and c.read(g2,bytes(1024));assert c.stop()
print('resource failure cases',len(RES),'stop combinations',4,'passed')
waits=[19,19,19];assert sum(waits)>20;print('illustrative total wait',sum(waits),'ms, not measured')
```
Model limitations: lists retain memory, no zeroization proof, visible flag models capture-running acknowledgment only, not actual current/clock measurement; actual UI ternary OFF/ON/UNKNOWN plus pending/error status. Abstract acquisition failure cleanup assumes successful undo; physical cleanup failure requires quarantine, not falsely released. Need test stop vs ISR race, DMA descriptor overwrite/cache, allocation failure at each actual SDK step, task ownership and supervisor watchdog HIL. No production code.

### 21.5 Access blockers and cross-project audit
Repeated actual host attempts: curl -IL --max-time 6 https://storage.googleapis.com/magentadata/datasets/groove/groove-v1.0.0-midionly.zip -> DNS error curl(6), git ls-remote https://github.com/FastLED/FastLED.git HEAD -> DNS failure. FastLED repo read via connector available but source build/dependency tree not locally obtained; no actual host heap/compiled measurement. No real audio obtained; annotated real music and calibration remain blocked in runtime. Prior numeric CQ proxies not reclassified as measurements. 
All 13 other reports and INDEX retrieved again pinned at starting HEAD; sha unchanged. Targeted extracts: 04 L121 no FFT per effect and audio fallback; 05 L51/70 old GPIO example caution, 48–57 §54.2 and audio §19 supersede; 06 L33/18–27 L17 audio P2 conflicts with original audio core (MVP capture+RMS+band contract, not advanced); 08–17 L41 immutable owner; 18–27 L246 audio optional opt-in; 28–37 L156 no stale offline command replay; 38–47 L71/L78 bounded queues, leaderEpoch; 58–67 L66/122/127 safety reset and 40KiB/24KiB reserve. §19.6 decisions stand. No new 68–77 file in directory. Full independent verification of every external citation not performed, no change to other files. 07 old license metadata for athom fork unverified; do not import code based on that report alone. Full WLED stable/main diff and actual SDK integration tests still open.

### 21.6 First request coverage matrix and decisive gates
Coverage means a section exists, not full validation. Physical/external prerequisites distinguished from desk-research gaps.
| Original area | Report sections | Desk research result | Remaining verification |
|---|---|---|---|
|1 INMP441 hardware|1,17.3|datasheet and lifecycle risk covered|supplier written PCN/PDN, lots, electrical/acoustic V01/05/18|
|2 ESP32 integration|2,16.2,20.5,21.4|modern/legacy sizing, timeout/stop ownership, host model|pin/SDK matrix and actual driver HIL; full SDK audit|
|3 electronics/PCB|3,19.6|candidate wiring reconciled; power/EMI/acoustic risks|chosen module/schematic, scope/acoustic, HIL|
|4 WLED/competitors|4,16.1,17–20|stable/main and comparator source review|full diff, exact dependencies/license, actual benchmark|
|5 DSP|5,17–21|methods, reproducible tests, rejects B1/B2/B4; B3 candidate|real noise/audio, filter/backend precision, gain/calibration|
|6 FFT|6,16.3,19.3/5,20.3|42 calculations, window oracle, CQ proxy|actual target cycles/memory, license/versions; host FastLED blocked|
|7 advanced music|7,17–21|onset/periodicity alternatives, failure evidence|real annotated corpus blocked; tempo/ML/HPSS deferred|
|8 effects|8,21.3|15 concrete concepts, visual governor host|render/perceptual A/B, photosensitive safety review|
|9 architecture|9,19.6,21.4|single owner, snapshots, conditional priorities/budgets|stack/DMA/heap/WCET and resource interactions HIL|
|10 calibration|10,18–21|quiet floor, wizard, fault states and weak-event failures|actual acoustic distribution, gain/clip/quiet tests|
|11 UI/UX|11,19.6|basic/advanced/expert, bounded telemetry|schema/UX/accessibility performance and actual status test|
|12 multi-device sync|12,20–21|V2 candidate, replay/scheduler regression, clock counterexample|authenticated renewal, clock uncertainty, real network, WLED wire fixtures|
|13 privacy/security|13,21.1/4|local-only PCM, mute/fault/epoch contract|actual capture stop/power switch, network/dump test, independent review|
|14 performance/test|14,16–21|V01–V18 and executed host tests|actual target benchmarks and real recordings|
|15 decisions|15,19–21|20 outputs mapped, conditional choices|cross-owner agreement and unresolved research below|
20 requested outputs mapping: 1 mic §1;2 wiring §3/19.6;3 I2S §2/21.4;4 Fs §6;5 FFT/hop §6;6 DSP §5;7 bands §7;8 beat/BPM §7/17–19/21;9 RTOS §9;10 budgets §6/9;11 effects §8/21.3;12 calibration §10;13 UI §11;14 sync §12/20–21;15 privacy §13;16 fault tolerance §10/21.4;17 accept/reject §15/17–21;18 MVP/future §15/21.7;19 test plan §14/21;20 measurable acceptance §14/21.7. All have report counterparts; no claim each subtopic fully validated.
### 21.7 Final decision consolidation and stop rule
MVP P0: INMP441 board profile, opt-in capture and actual state, bounded driver owner, robust RMS/bands from single ESP-DSP STFT 24k/512/H256 Hann, calibrated sensitivity and quiet behavior, VU/spectrum/bass envelope/ambient/mapping, safe render clamp, diagnostic drop/clip/heap/timing, immutable snapshot, no raw recording/network. Onset accents optional experimental until low-level and real-noise gates met. P1: actual target performance, calibrated onset and UX. P2: native sync after audited authenticated session lifecycle, clock bound, wire fixtures and HIL; WLED compatibility isolated opt-in; automatic BPM only after real annotated data; no ML, CQT, HPSS, source separation or stereo claim unless strong evidence justifies. Calm/Dynamic proposed aesthetics independent of safety.
Desk-work priority remaining: (1) source-link audit and full critical stable/main and driver lifecycle diff, pin SDK/dependency commit/license matrix; (2) independent review of V2 control-plane session renewal and clock confidence failure model, or formally defer native sync implementation with exact acceptance gates; (3) verify original all subtopic traceability and consolidate contradictory sections rather than endless new algorithms. No need to endlessly tune B3 on synthetic fixtures; blocked real audio and hardware explicitly listed. Physical gate V01/V02 pins/clock/mute; V05/V10 acoustic/EMI; V11/V12/V13 CPU/RAM/latency/FPS; V14 secure actual network, replay and skew; V15 no PCM after stop; V16 calibration; V17 perceived visual safety and A/B; V18 supplier/lots. Target criteria from §14 and §19.6 remain provisional, include p95≤100ms initial/50ms stretch at300 LED, p99 DSP≤3ms/2ms stretch, 40KiB internal min, largest capability-specific block. Actual device tests not performed.
Open records A1 hardware/SDK matrix, A2 supplier, A3 full source diff, A4 actual comparative build/license, A5 SDK lifecycle/corner cases, A6 target backend/real data, A7 physical EMI/mute, A8 real music/UX, A9 control plane/clock/interop/network, A10 full cross-audit and absent68–77, A11 all link/literature review and external specialist. All not closed; research-phase blocker is access for actual FastLED and audio; other solvable source/architecture verification remains. **INCOMPLETE** overall, not COMPLETE WITH VALIDATION REQUIREMENTS. No production firmware/flash; this appendix added only to assigned Markdown. Readback/diff/HEAD checked by caller. 


## 22. Nihai konsolidasyon — uygulanabilir ses mimarisi ve doğrulama teslimi
Tarih 2026-12-12. **COMPLETE WITH VALIDATION REQUIREMENTS — masa başı MVP tasarım ve araştırma teslimi; üretim onayı DEĞİL.** Bu ifade yalnız bu bölümde tanımlanan kapsamlı karar seti için geçerlidir. Tüm fiziksel doğrulamalar, kapsamlı rakip build kıyası, bağımsız uzman incelemesi ve her harici bağlantının satır satır denetimi tamamlanmış değildir. Önceki INCOMPLETE kayıtları tarihsel denetim izidir, silinmez. §22 çelişen eski tavsiyelerde önceliklidir; önceki test sonuçları geçerlilik sınırlarıyla korunur. İleri özellikleri üretim için onaylamamak bir eksikliği başarıya çevirmek değildir: açık kapılar ilgili geliştirme öncesinde kapatılacaktır. Proje sahibi nihai board/BOM ve roadmap kararını vermelidir. 
Başlangıç HEAD 398f444d22741c10b9e6e0fd7c06a1d1bdb11dd9, blob 9e15a100a7cb04dec16566b996282f57696c404c; 168406 karakter, 1294 satır. Rapor tamamı connector ile alındı, başlık ve kritik karar/kanıt kayıtları tekrar tarandı, §1–15 ve önceki §16–21 kanıtları karşılaştırıldı. Bağımsız bir uzmanın her satır ve kaynak iddiasını yeniden denetlediği iddia edilmez. Özgün 435 satırlık Pasted text.txt (14460B) tekrar doğrudan okundu; aşağıdaki kapsam matrisi bu metindeki maddelerle oluşturuldu. Diğer 13 araştırma ve INDEX tekrar alındı; blob'lar değişmemiştir, 68–77 dosyası mevcut değil. 
**Karar türleri:** K = kaynakta gözlendi; H = hesap; E = gerçek host deneyi; T = öneri/hedef; V = dış/cihaz doğrulaması. Hiçbir E testi fiziksel cihaz sertifikasyonu değildir.

### 22.1 Tek otoritatif karar tablosu (20 çıktı)
| ID / özgün çıktı | Nihai tasarım önerisi | Geri çekilen veya koşullu eski öneri / kanıt |
|---|---|---|
| D01 mic | INMP441 mono şartı; 3.3V; 24-bit signed Philips I2S, 64 BCLK/frame; tedarik kontrolü | 24-bit gerçek ENOB, koşulsuz 33dBA üst sınırı, clipping dijital gain ile düzeltme yok. TDK NRND; PCN/PDN açık |
| D02 bağlantı | Classic WROOM-32E BCLK14/WS26/SD35, S3 WROOM-1 N16R8 15/16/17 aday; 100k SD pulldown, 100nF yakın VDD, L/R=GND, tanımlı CHIPEN varsa | §3 GPIO26/25/32 ve 4/5/6 geçersiz (encoder/button/LED çakışması); eski §05 strap GPIO15 örneği bağlayıcı değil; kart ve modül onayı şart |
| D03 I2S | Native ESP-IDF modern STD master RX, 32-bit stereo wire+DMA, sol slot seç, 6×128 frame başlangıç; tek owner, transactional pin/driver lifecycle | mono32 optimizasyonu, legacy/wrapper, portMAX_DELAY ve partial return göz ardı etme reddedildi; 20ms whole-call sınırı değil |
| D04 Fs | 24k başlangıç; 16k düşük profil, 48k yalnız ölçümle özel ihtiyaç | 22.05k geçersiz iddiası yanlış; 7 Fs tümü datasheet clock sınırında; fiziksel response/clock ölç |
| D05 FFT/H | 512/256 periodic Hann, 93.75 feature frame/s; 256/128 @16k düşük, 1024/512 @24k ayrıntı | 2048/4096 ve 48k default değil; 42 tablo hesapları, üretim WCET değil |
| D06 DSP | signed normalize, clip önce, 15Hz DC block, RMS/peak, ayrı düşük bant envelope, FFT power→band aggregation, feature-only bounded gain, attack/release | sert PCM gate/compressor, sınırsız AGC, B1/B2/B4/G1/G2 evrensel detector reddedildi; B3 deneysel, B0 oracle |
| D07 bant | 16 görsel log-benzeri bant, fiziksel çözünürlük etiketi; geniş bass/mid/treble ve hızlı IIR bass; Fmax=min(10000,0.423Fs,15000) | 16k'da 10k bandı yok; üst bandları disable/rebuild ve schema profileId; 60–100Hz dar bant bağımsız ton ayrımı iddiası yok |
| D08 tempo | P0 onset zorunlu değil; B3 yalnız deneysel, periodic pulse ≠ music BPM. P2 confidence+metric ambiguity, tap/manual ayrı | otomatik beat/PLL ve BPM erken üretim reddi; §17–21 negatif sonuçlar; yeni sentetik eşik taraması durduruldu |
| D09 RTOS | P0 tek audio worker; capture 128 sample blok, hop256, DSP aynı owner; render/StateOwner/network bağımsız; queue by value immutable features, latest overwrite; gap invalidation | Core/priority sayıları §9 sadece tuning başlangıcı (18/12/10/5–8/3); task suspend ile driver güvenli stop varsayımı yok |
| D10 bütçe | 31752B konservatif P0 planı (tempo history çıkarıldı), eski 35848B tüm adayların tahmini; 40KiB post-peak free reserve, ayrı largest capability block ve stack margin | FFT arrays ~11–12KiB tüm audio heap değil; nominal SRAM free RAM değil; 32KiB erken alarm; P1 split ayrı ring/stack |
| D11 efekt | VU, spectrum, bass envelope (onset gerektirmez), mirrored/energy wave, ambient, bounded mapping; power/fault clamp sonrası | gerçek stereo, kesin enstrüman sınıflandırması, yüksek kontrast strobe, bağımsız her efekt FFT reddi; beat orbit/particles onset sonrası |
| D12 calibration | explicit consent, warmup, quiet wizard P20/P50/P90, nonstationary reject, bounded gain/manual override, CRC/version save, no PCM persist | öğrenilmiş floor kesin gürültü/speech classifier değil; mutlak SPL otomatik garanti yok |
| D13 UI | Basic enable/status/sensitivity/calibrate/mute; Advanced bounded gate/attack/release/mapping; Expert diagnostics, profile; 10Hz latest features≤2 preview clients ortak bütçe | beat sensitivity hidden until supported; 4 clients stress only; pending/unknown≠OFF; 0 ≠ unavailable |
| D14 sync | P2 manual authenticated unicast master; V2 research-only, standard secure transport preferred, no production protocol acceptance | V1 rejected, V2 assumes authenticated session & bounded clock; WLED V1/V2 legacy isolated opt-in adapter after fixtures, no timestamp/auth; auto master election defer |
| D15 privacy | local processing; no PCM network, files, dumps/logs; explicit opt-in; immediate publication veto, real driver state, physical switch with backfeed-safe shutdown | software boolean/CHIPEN alone not verified physical power-off; features also sensitive, authorization and no unsolicited upload |
| D16 fault | generation/epoch, gap reset, bounded retry/backoff; stop/delete ACK before pin release, failure quarantine; supervisor and independent hardware safety veto | skip release errors, stale replay after mute/reboot, unbounded read/block, auto rearm rejected |
| D17 accept/reject | ESP-DSP float32 baseline, simple DSP, Hann, queue ownership; candidate profile filter benchmark | FastLED CQ/MIT dependency alone insufficient, ArduinoFFT GPL issue, KissFFT alternative only, CMSIS Xtensa not native, HPSS/CQT/ML no MVP |
| D18 phases | P0 core local audio/diagnostics/effects; P1 actual calibrated transient, UX and performance; P2 optional sync, BPM, timeline and typed graph sophistication | 06 and 18–27 audio P2 roadmap conflicts with user core requirement; base audio P0 supersedes only for proposal, other reports unmodified |
| D19 tests | V01–V18 in §22.6, HIL trace & controlled datasets; host oracles separately | no fabricated hardware results; no raw recordings from consumer firmware |
| D20 acceptance | P0 p95 audio-to-light≤100ms / stretch50ms (300px 60Hz), p99 DSP≤3ms/stretch2ms, core budget≤15% provisional, min heap40KiB | no universal <30ms (1000 pixels wire alone30ms+reset), no claim measured p99/WCET, no baseline WLED superiority without A/B |
D01–D20 correspond one-for-one to original 20 numbered outputs. D01 physical part not replaced with different mic without user approval. P0 means development scope, not shipped status. Conditional fallback no silent profile change: UI reports actual profile and why; invalid hardware or resource admission leaves safe ambient/no audio.

### 22.2 P0 reference pipeline and budgets
Signal wire: INMP441 -> I2S DMA stereo32 -> sole capture owner staging -> select left word/sign extend (after logic trace) -> raw clip counter -> DC filter -> RMS/peak and fast bass envelope -> circular mono history -> shared Hann STFT -> finite one-sided power/bands -> bounded feature gain/attack/release -> snapshot{generation,seq,sampleTime,profileId,validity,quality,clip/drop,RMS,peak,bands} -> render at frame boundary -> current/power/flash safety clamp -> LED driver. Optional event fields reserved/invalid in MVP; no BPM validity bit set unless feature admitted. AudioBuffer and FrequencyAnalyzer preallocated, AudioCalibration explicit state machine, Diagnostics bounded counters. Snapshot no pointers to DMA buffers or mutable analyzer internals. StateOwner owns config generation, render consumes newest valid snapshot, network never blocks capture. Stop sequence publication invalid -> audio owner completes bounded read -> disable ACK -> delete ACK -> release GPIO -> verified OFF, on failure quarantine and UNKNOWN/FAULT. No PCM passed to renderer, UI, network, debug dump.
| Profile | Fs/N/H | Δf | window/hop ms | passband cutoff Hz | nominal planned incremental bytes |
|---|---|---:|---|---:|---:|
| Low |16000/256/128|62.5|16/8|6768|25608|
| Default |24000/512/256|46.875|21.33/10.67|10000|31752|
| Detail experimental |24000/1024/512|23.4375|42.67/21.33|10000|44040|
Bytes = 6144 DMA +1024 staging +24N+8 FFT/ring/model +2048 features/diag +6144 stack +4096 driver overhead =19456+24N+8. Removed §9 4096B tempo reserve because P0 excludes tempo. This is a planning estimate, not target memory/heap measurement, no extra backend FFT allocation included. Low DMA coverage nominal48ms (128 frames=8ms), default32ms, actual overflow margin smaller. 6×128×8 retained across profiles; descriptor/alignment actual check. Detail profile can be refused. For S3/Classic full system compare internal free at peak AFTER allocation (≥40960B), largest general block≥24576B plus separate DMA capability largest≥1.25×next required aligned allocation, not assume general heap satisfies DMA. Stack margin≥25% and≥512B after concurrent TLS/render/OTA stress. No PSRAM assumption for hot DMA/ISR. Fixed queue/staging budget prove with sizeof/link map and heap traces. CPU table §6 FFT-only cycles, not full DSP; all 42 combinations hardware-clock admissible nominally, only 3 candidate profiles proposed. 
Default: BCLK1.536MHz, WS24k, 32 clocks per half frame, group delay max0.717ms by mic filter formula; warmup4096 frames≈170.67ms (standby/power-down recovery separately). 300 RGB 9ms wire + selected strip reset ~0.3ms example. 1000 RGB 30ms + reset. p95 end-to-end includes capture, analysis, frame wait, rendering, output/latch and optics. Do not add unrelated p99 values and call guaranteed worst-case. P0 300px≥55fps target, 1000px≥29fps only if supported profile under load; otherwise declare reduced capability. 
Quiet: calibrated floor and hysteresis on visual amplitude, not universal classifier. If input invalid or stale, decay to safe ambient within configured interval, no replay. Reset filters/FFT history on gap; contiguous valid warmup before feature valid. Source health vs acoustic silence distinct; static zero can be true silence or disconnected, use UNKNOWN without independent proof. Calibration 2–5s RAM-only and consent; abort nonstationary, avoid clipping, manual sensitivity available. No unrestricted frequency boosts or adaptive AGC on untrusted transient. 

### 22.3 Source, dependency and standards audit
New retrieval uses GitHub connector and pinned commits. Two-file stable/main diff calculated via LCS of newline-separated lines, including terminal empty line; counts are not Git rename detection.
| WLED file | stable blob / lines | main blob / lines | LCS removed / added |
|---|---|---|---|
| audio_reactive.cpp |196fba353ccb6f2eed43cd519767efbb37c2da90 /2325|a654f13eaa8543966c8aa0843064e564d721d20c /2334|47 /56|
| audio_source.h |5afb83bd3ac7de569720525c6f5a38d7652a113c /793|027bf61328ddcb954a83b37f9ffb93864a1b2820 /1130|36 /373|
Stable immutable commit [29b389df](https://github.com/wled/WLED/tree/29b389df1c1aaec6ff53aea742d17063b985906c); main snapshot [bd325a45](https://github.com/wled/WLED/tree/bd325a45846fd5be1c95b877b299377d6a08be0e). Not a claim latest head at any future date. Source paths stable usermods/audioreactive, main usermods/audioreactive_v1. 
- [main audio_reactive.cpp L29–52,129–147,193–204,239–256](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L193-L256): default ArduinoFFT on classic/S3 (conditional overrides), integer variant if no hardware float, FFT priority default1, min cycle21ms, 22050Hz/512. AGC target sets112/144/164 and220/224/216, Kp .6/1.5/.65, Ki1.7/1.85/1.2, fast/slow coefficients; L996–1072 PI integrator limits/smoothing. Not equivalent to Luma's planned time-constant bounded feature gain; coefficients dependent on update cadence and normalization. [L494–553](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L494-L553) band averages depend on useBandPassFilter; 22.05k normal low bands1–2,2–3,3–5,5–7 etc and highest165–215 (approx7.1–9.26k); with filter165–205. Comments for old 10.24k mapping not current profile. Never copy fixed band index across Fs/N. L1361–1374 shared pointers include effect-written maxVol; L1686–1691 getUMData returns pointer; L1717–1741 OTA delay25ms then vTaskSuspend / resume, task stack argument3592 (comment words not proof of IDF units), core0 and priority macro. No task-safe stop ACK implied by delay. 
- [main audio_source.h L257–282,482–550](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_source.h#L482-L550): modern disable/delete results ignored, handle nulled and pins released. Legacy branch checks uninstall and returns on error. Modern rawBuf variable stack array, blocking read portMAX_DELAY, exact read length check, void return leaves caller no direct validity status. Main caller [L1480–1500](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/audio_reactive.cpp#L1480-L1500) init failure disables local processing but allows network-only fallback, does not undo local pin acquisition there. This supports Luma owner/quarantine/generation requirements; no claim all WLED boards exhibit failure or upstream exploit. Full alternate subclass/compile configurations/caller paths and race reproduction not exhaustive. 
- [main library.json](https://github.com/wled/WLED/blob/bd325a45846fd5be1c95b877b299377d6a08be0e/usermods/audioreactive_v1/library.json) blob9ac276df5055d8b745169a8737f2804e73d21949, arduinoFFT2.0.1 dependency with extraScript override_sqrt.py. Correct upstream tag v2.0.1, not 2.0.1.
| Source reference (immutable) | New re-read evidence | License/status for Luma |
|---|---|---|
| [ESP-IDF v5.5.1](https://github.com/espressif/esp-idf/tree/fcae32885b0296b32044cb99ecbdc50d98dddb83) | i2s_common.c blob05637081d08e09cf0f0be306c4d4e8a61c6c5fb2,1501 lines; i2s_std.c f2743b9f20ca4e203ad8b3568234ee0f2c4d1180,385 lines | Apache2 root license verified; candidate reference, transitive SBOM and exact production lock required |
| [ESP-IDF v4.4.8](https://github.com/espressif/esp-idf/tree/e499576efdb086551abe309a72899302f82077b7) | components/driver/i2s.c blob9f4b0eb2cc810ca7b60866ebbe502479e0098610,2323 lines; L740/747 DMA capability malloc | historical comparison, no legacy mixing |
| [Arduino ESP32 3.3.0](https://github.com/espressif/arduino-esp32/tree/dbaf6a3226317a7c5e452e7b8a15e54c86bc2b6a) | ESP_I2S.cpp blob6bf8089e48ade9627f8762546cef3ec5eaca451b,1072 lines; L24 default DMA6×240, L143–178 read transforms, L707–713 error-checked disable/delete | wrapper comparison only; library licensing separate, not selected |
| [ArduinoFFT v2.0.1](https://github.com/kosme/arduinoFFT/tree/3be858dd29992838a1e3cea7d795f1f13502225c) | LICENSE70566f2d0e526993b58e746bb8a2747c81668f3f GPL3; header e8e106970982e004a99111230703f0047fd174cc GPL3-or-later | reject dependency for MVP; no legal conclusion on arbitrary integration |
| [ESP-DSP snapshot](https://github.com/espressif/esp-dsp/tree/84c1e1abdc8cac1e72d788c7a21c4cb5817b04c4) | LICENSEd645695673349e3947e8e5ae42332d0ac3164cd7 Apache2; README3097cd54484788566e40ecbd18c8f5183d86a878 | baseline candidate; choose SDK-compatible tested release/commit, not automatically newest master |
| [KissFFT](https://github.com/mborgerding/kissfft/tree/de93ec32a1bed6360d6c37a71bea4d984394bb42) | COPYING6b4b622e7bd7053be8531deaf4242603bca4c85b, BSD license file b8d56812171eb511e50d06698700f8e8b5fb6c41 | BSD3 verified, fallback only |
| [CMSIS-DSP](https://github.com/ARM-software/CMSIS-DSP/tree/9f64ba31591e527c505951943b4b95b0eb2f834b) | LICENSE8dada3edaf50dbc082c9a125058f25def75e625a Apache2 | no native ARM SIMD benefit on Xtensa, no port selected |
| MoonModules WLED-MM + separate AR, atuline, LedFx, xLights | eight pinned source files §17/19 re-read, all listed blobs match | repo-level licenses/prior provenance, no copy/import, source-level licenses before any adoption |
| FastLED | 13 pinned source files §17–20 re-read, all listed blobs match; cq_kernel.h Apache2 vs repo MIT | reject unnecessary dependency, measured full build unavailable, retain conceptual comparison |
| TDK INMP441 | [official product page](https://product.tdk.com/en/search/sw_piezo/mic/mems-mic/info?part_no=INMP441) status Production(NRND), −26±3dBFS/94dBSPL/1k, 61dBA SNR, 120dB SPL overload at10%THD, 2.2mA typical; inventory not shown | datasheet §1 still governing technical source, status snapshot not PCN or stock guarantee |
| old Arduino docs link | GitHub master docs/en/api/i2s.rst returned 404 in this session | replace reference with [official rendered I2S documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/i2s.html) and immutable wrapper above; do not treat latest docs as 3.3.0 guarantee |
SDK additional details: modern common.c L83 capability allocation, L456–531 DMA desc/buffer calloc/free, cache sync conditional at512/522, RX invalidate593, overflow605–609/690–695; std.c L112–122 realloc on slot size change, L236 init, L347 reconfigure. Compare legacy allocation directly. §20/21 read/disable findings confirmed, do not assume cache-safe simply because allocation DMA-capable, verify ISR callback and memory caps with specific Kconfig/SoC. No driver code is copied.
Source-link audit limitations: initial automated inventory found 38 unique GitHub blob paths (before this appendix). First large batch exceeded tool-call limit; subsequent small batches retrieved critical WLED (5 files), SDK/Arduino (4), comparison (21), selected library sources/licenses and moving documentation. One old path 404 corrected. Some references were superseded with pinned equivalents rather than verifying moving branch equality. Full external hyperlink inventory, every anchor, every transitive license and paper figure not independently verified; old source references remain historical. Essential code findings above source-grounded; exhaustive comparator/optional dependency audit a prerequisite only if adopted. 68–77 external dependency unresolved; no contents invented.

### 22.4 Security and session renewal: standards and actual limited tests
[RFC5869](https://www.rfc-editor.org/rfc/rfc5869) §2/Appendix A; RFC Editor explicitly marks [RFC8446](https://www.rfc-editor.org/rfc/rfc8446) obsolete by [RFC9846](https://www.rfc-editor.org/info/rfc9846/) TLS1.3. RFC9846 §7.5 exporters and §8 replay: use regular exporter after authenticated handshake; no early exporter or 0-RTT for commands, session setup, keys or event activation. [RFC9147](https://datatracker.ietf.org/doc/html/rfc9147) DTLS1.3 updated by [RFC9853](https://datatracker.ietf.org/doc/html/rfc9853) return routability; standard secure transport preferred, verify implementation availability, no custom TLS/DTLS code. [RFC5905](https://datatracker.ietf.org/doc/html/rfc5905) four timestamps clock basis; cited NTP algorithm not secure time guarantee. Source retrieval alternate datatracker used when RFC Editor direct page failed. 
**P2 only**: authenticate mutually authorized device identity/pairing, pin trust; peer scope and user consent. Prefer DTLS records carrying feature/event schema; if separate datagram HMAC/AEAD transport justified, derive directional keys with standard TLS exporter and canonical nonempty context (version, sender/receiver IDs, session epoch, receiver-generated fresh ≥128-bit CSPRNG challenge, role/direction, application identity authorization; certificate/identity binding independently authenticated). Full handshake completed before install; one pending challenge consumed exactly once; invalidate old key before accepting new data, rotate on reboot/rejoin/role change, never derive from public nonce alone or reused static test key. No network command can clear hardware fault latch. No 0-RTT, downgrade/fallback or shared group key impersonation claims. HMAC not encrypted; prefer confidential standard transport; rate limits/auth CPU budget and replay windows verify. Zeroize keys on teardown, never log key/PCM.
Clock bound: t1 receiver sends, t2 sender receives, t3 sender replies, t4 receiver receives; assume same rates over exchange, nonnegative one-way delays, bounded timestamp error and no clock reset. Sender-minus-receiver offset θ in [t3−t4,t2−t1]. Midpoint estimate, radius half RTT excluding turnaround; inflate with timestamp error plus drift_bound×age and measured uncertainty, reject inconsistent/expired epochs. Do not subtract asymmetric delay by wishful assumption. One-way delays1/13ms and13/1ms yield midpoint errors−6/+6ms, radius7ms; with ≤5ms uncertainty admission these exchanges cannot be accepted for synchronized accents. Declared uncertainty without proof previously caused 22ms error (§21). Clock confidence fail => no synchronized accents, local fallback. Actual measured multi-device skew≤20ms p95 under specified workload, no unconditional guarantee.
Actual Python stdlib HKDF test: RFC5869 SHA256 Appendix A.1 PRK/OKM and A.3 OKM exactly matched; 32 fixed-context key variants distinct (not proof of cryptographic security). 54 combinations of offsets, nonnegative directional delay and reply turnaround satisfy bound; 3 explicit asymmetry examples printed. 
```python
import hmac,struct
from itertools import product
H=lambda k,m:hmac.digest(k,m,'sha256')
def hkdf(ikm,salt,info,n):
 p=H(salt or bytes(32),ikm);out=b'';t=b''
 for i in range(1,(n+31)//32+1):t=H(p,t+info+bytes([i]));out+=t
 return p,out[:n]
p,k=hkdf(bytes([11])*22,bytes(range(13)),bytes(range(240,250)),42)
assert p.hex()=='077709362c2e32df0ddc3f0dc47bba6390b6c73bb50f9c3122ec844ad7c2b3e5'
assert k.hex()=='3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865'
p,k=hkdf(bytes([11])*22,b'',b'',42)
assert k.hex()=='8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8'
root=bytes(range(32));keys=set()
for s,r,ep,ch,d in product([1,2],[3,4],[1,2],[bytes(16),bytes([1])*16],[0,1]):
 ctx=struct.pack('!QQQ16sB',s,r,ep,ch,d)
 keys.add(hkdf(root,b'Luma audio research v2',ctx,32)[1])
assert len(keys)==32
for off,a,b,p in product([-15000,0,15000],[0,1000,20000],[0,1000,20000],[0,1000]):
 t1=100000;t2=t1+a+off;t3=t2+p;t4=t3-off+b
 lo=t3-t4;hi=t2-t1;assert lo<=off<=hi;assert hi-lo==a+b
for a,b in [(1000,1000),(1000,13000),(13000,1000)]:print('asym',a,b,(a-b)/2,(a+b)/2)
```
Actual separate 14 assertion abstract receiver renewal test: unauthorized/incomplete/early/wrong challenge rejected, correct challenge accepted once, seq replay denied, renewal invalidates old packet, old challenge rejected, fresh authorized exporter accepts new packet, fault denies valid authenticated packet. **Booleans trusted inputs to model, not real TLS/auth or entropy tested**. Test-only fixed values, not production keys; key HMAC in model only, actual standard exporter API required. 
```python
class R:
 def __init__(self):self.pending=None;self.key=None;self.seq=-1;self.fault=False
 def begin(self,challenge):self.pending=challenge;self.key=None;self.seq=-1
 def finish(self,challenge,exporter,authorized,finished,early):
  if not (authorized and finished and not early and self.pending is not None and challenge==self.pending):return False
  self.key=H(exporter,b'Luma audio v2'+challenge);self.pending=None;return True
 def accept(self,msg,tag):
  if self.fault or self.key is None or not hmac.compare_digest(H(self.key,msg)[:16],tag):return False
  seq=struct.unpack('!Q',msg)[0]
  if seq<=self.seq:return False
  self.seq=seq;return True
r=R();a=bytes(16);b=bytes([1])*16;x=bytes([2])*32;y=bytes([3])*32;m=struct.pack('!Q',1);c=[]
def ck(v):assert v;c.append(v)
r.begin(a);ck(not r.finish(a,x,False,True,False));ck(not r.finish(a,x,True,False,False));ck(not r.finish(a,x,True,True,True));ck(not r.finish(b,x,True,True,False));ck(r.finish(a,x,True,True,False));old=H(r.key,m)[:16];ck(r.accept(m,old));ck(not r.accept(m,old));ck(not r.finish(a,x,True,True,False));r.begin(b);ck(not r.accept(m,old));ck(not r.finish(a,x,True,True,False));ck(r.finish(b,y,True,True,False));ck(not r.accept(m,old));new=H(r.key,m)[:16];ck(r.accept(m,new));r.fault=True;ck(not r.accept(struct.pack('!Q',2),H(r.key,struct.pack('!Q',2))[:16]));print(len(c))
```
Model lacks real challenge generator/lifetime/transport/peer auth/atomic install/power loss, assumes non-reused values, one authorized peer and initialized monotonic state. §21 V2 event scheduler test remains separate. Accept no sync until V14 security review, parser fuzz, restart/power loss, 0-RTT rejection, session transcript binding, actual clock bound, loss/jitter, authorized mute/fault and legacy isolated adapter tests passed. Deferred not unresolved P0 dependency. 

### 22.5 Final DSP validation and data access
Executed independent float32 numerical reference (not ESP-DSP firmware): SciPy1.17.0 rfft float32 input vs NumPy2.3.5 float64 rfft, 42 Fs/N profiles ×3 waveforms (bin-centered sine0.2, seeded noise .05, digital silence) =126 comparisons. All passed normalized maximum spectrum error<1e-4. Observed max 1.872371323181239e-07; max bin amplitude dB error5.177193818643528e-07. Error denominator max(1e-12,max(abs(reference))); not per-bin relative error near zero. fs labels used profile grid; same discrete sine bin k=N/8, not analog resampling response. 
```python
import numpy as np
from scipy.fft import rfft
rng=np.random.default_rng(8200);maxerr=0;maxdb=0;checks=0
for fs in [8000,16000,22050,24000,32000,44100,48000]:
 for n in [128,256,512,1024,2048,4096]:
  t=np.arange(n);w=.5-.5*np.cos(2*np.pi*t/n);k=n//8
  for x in [.2*np.sin(2*np.pi*k*t/n),rng.normal(0,.05,n),np.zeros(n)]:
   a=rfft((x*w).astype(np.float32));b=np.fft.rfft(x*w)
   err=np.max(abs(a-b))/max(1e-12,np.max(abs(b)));maxerr=max(maxerr,err);checks+=1;assert err<1e-4
  a=rfft((.2*np.sin(2*np.pi*k*t/n)*w).astype(np.float32))
  db=20*np.log10(2*abs(a[k])/w.sum()/.2);maxdb=max(maxdb,abs(db))
print(checks,maxerr,maxdb)
```
Prior B3: 800/800 strong pulse TP,0 FP on strong pulse clips,30 environmental FP vs225 B0; all160 weak/quiet truth missed. No reliable weak onset or musical tempo. No new threshold experiments; actual real recordings are next meaningful evidence. B4 adds no measured benefit; all failed variants retained. 
[E-GMD official](https://magenta.tensorflow.org/datasets/e-gmd) CC BY4.0, 44.1k/24bit re-recorded drums aligned within2ms, published train/test/validation splits, 43 kits and 1059 unique sequences; 90GB audio archive with published SHA256. Not actual mixed music/corpus for speech/noise classification; repeated kit recordings require same sequence not split across train/test, use predefined split and drummer/session grouping as feasible, reserve separate mixed-music beat annotated set and real device acoustic noise. Licensing annotation/audio distinct; document version/hash/attribution, resample anti-alias to target, preserve timestamps, include clipped/unclipped controlled SPL and environment. Pre-register onset P/R/F1≥.9, recall≥.95 in strong validated operating range, characterize weak operating boundary (do not guarantee outside), false events≤1/min stationary quiet defined, step≤1 accent and quiet recovery≤1s with music-start recall≥95%, ±50ms event matching; measure per-category not just pooled, confidence/coverage and p95 delay. Tempo strictly metrical accuracy versus alternate scores, abstention coverage, no automated claim without independent corpus. Actual repeated curl GMD MIDI-only endpoint failed DNS (6); git ls-remote FastLED also DNS failure. No dataset or source binary fetched into local runtime; no actual FastLED host build, memory/cycles or real audio benchmark. Do not retry identical inaccessible endpoint indefinitely; next work requires data/source transfer to environment or authorized lab. FFT library pin and actual ESP-DSP backend oracle remain V03/V04/V11.

### 22.6 Closure ledger A1–A11 and test handoff V01–V18
Desk decisions complete for P0; open records are not erased. Classification HIL=physical, EXT=external access/supplier, EXP=independent specialist, DEFER=non-MVP feature, IMP=implementation-level evidence. Some optional source audit remains DESK but not critical for chosen MVP, mandatory if dependency/feature adopted.
| A | Classification/status | Responsible expertise / equipment / closure proof |
|---|---|---|
| A1 | HIL+IMP | embedded+hardware; exact board revision and SDK lock, pin matrix, scope/logic analyzer, V01/V02/V09/V11 traces and concurrent peripheral admission |
| A2 | EXT+HIL | procurement+acoustic lab; authorized distributor/manufacturer PCN/PDN, genuine lots/incoming sample V18, documented alternatives only after user approval |
| A3 | critical desk source paths rechecked/diff; optional DESK+IMP | WLED auditor; all subclasses/build flags/race reproduction if importing or claiming compatibility, pin exact commits; V14 fixtures; no code copy |
| A4 | EXT+DEFER+EXP | dependency/legal+embedded; actual FastLED/LedFx comparator build and transitive licenses only before adoption or product superiority claim; pinned source accessible, local build DNS unavailable |
| A5 | critical SDK lifecycle source reviewed; IMP+HIL | firmware engineer; compile Kconfig matrix, fault injection, DMA descriptor/capability/cache trace and stop/ISR race, V01/V09/V11/V15 |
| A6 | E numerical reference passed, IMP+HIL | DSP/embedded; actual ESP-DSP float32 output and allocation/time traces, tested profile admission; no need to support all42 profiles unless product promises them |
| A7 | HIL+EXP | electrical/acoustic engineer; calibrated SPL source, chamber, scope/current meter, EMI/ESD lab, V02/V05/V10/V15 |
| A8 | EXT+HIL+EXP+DEFER | audio researcher and UX/safety; licensed held-out waveforms/annotations, room mic fixture, photodiode and perceptual review, V08/V17; automated BPM not P0 |
| A9 | DEFER+IMP+HIL+EXP | security/network specialist; standard authenticated session, replay/clock/loss tests, packet capture, 2+ devices and time reference, V14; no sync before signoff |
| A10 | source snapshot cross-check done, EXT+EXP | system owner; absent68–77, reconcile whole project when available, sign D01–D20 across reports; other reports untouched |
| A11 | critical selected source verified, partial DESK/EXP | bibliography and independent specialist; revalidate claims at implementation freeze, full external link/literature/third-party audit if required; no universal link or full-paper verification claim |
| Test | Scope / equipment | Acceptance and required artifact |
|---|---|---|
| V01 | HIL scope/LA BCLK/WS/SD, both L/R slots; injected known pattern | 64 clocks/frame, Philips delay, exact signed values, actual Fs/clock tolerance, no pin conflict; raw trace |
| V02 | HIL oscilloscope/current meter, VDD/CHIPEN/clock sequencing | startup discard, standby/off current datasheet/BOM, no backfeed; OFF only on verified stop, trace |
| V03 | IMP+HIL actual FFT backend with oracle | bin amplitude≤0.5dB error, normalized spectrum≤1e-4 on defined input, peak≤1 bin, golden outputs/flags; 126 host reference checks not backend pass |
| V04 | DSP/bench noise/PSD | integrated power≤0.5dB reference, white/pink/DC checks and defined floor; log and oracle |
| V05 | calibrated acoustic lab | at94dB SPL1k −29..−23dBFS per datasheet conditions, sweep60–15k only with sufficient Fs (48k), report response/tolerance and noise; no universal SPL guarantee |
| V06 | calibrated/host and HIL clipping/steps/quiet | known digital clip count exact, raw clipping flagged; gate criteria §22.5; separate musical accent tests if enabled |
| V07 | sweep/grid and filter response | ≥95% dominant resolved-band accuracy away boundaries; normalize band definition and label unresolved bass; CSV/scope |
| V08 | EXT real corpus and DSP validation | optional onset/BPM gates §22.5; ±50ms matching, strict/alternate tempo, report per category and abstention, no approval absent corpus |
| V09 | HIL fault injection for each resource step, stop/delete/ISR races | status unknown/degraded/fault within1s proposed, no unsafe reuse or stale generation, no reboot storm; retain resource on cleanup fail; traces |
| V10 | scope/EMI setup LED full-white/RGB patterns, Wi-Fi/TLS | controlled audio floor delta≤3dB goal, no extra false accents in admitted mode, physical power limits; spectrum and rail logs |
| V11 | ESP32 classic/S3, 24h stress supported profiles + OTA | no observed RX gaps within defined supported runtime workload (planned OTA pause explicitly logged), no unbounded heap loss, 40KiB free/24KiB largest plus DMA margin, stack≥25%/512B, DSP p99≤3ms/stretch2ms; map/heap/RTOS stats |
| V12 | electrical trigger→mic/sample→photodiode, ≥1000 events/profile | p95≤100ms/stretch50ms 300px 60Hz, p50/p95/p99/max and uncertainty; no universal <30ms; raw timestamps |
| V13 | LA/optical RGB render under load | 300px≥55FPS,1000px≥29FPS only if declared supported, no bit/color/latch error; output FPS not UI preview |
| V14 | optional sync, security lab and≥2 nodes | zero unauthorized event/replay in defined test matrix, no rearm, expiry/drop correct, p95 skew≤20ms controlled LAN after clock bound; authenticated transport audit, pcaps and timestamps |
| V15 | mic mute/power/dump/OTA/privacy audit | no raw PCM files/logs/network; after acknowledged OFF no capture/publish, pending/unknown distinguished; scope/current+pcap, independent privacy review |
| V16 | calibration wizard with quiet/noisy/music/clip/distances | bounded gain, abort nonstationary, no pumping, validated save/reboot/revert; labeled recordings and UI state trace |
| V17 | accessibility and perceptual testing | safe smooth defaults, reduced motion, no high-contrast flash by default, keyboard/mobile, independent photosensitivity assessment, blind A/B with equal hardware/sound/luminance; no medical safety claim |
| V18 | procurement + acoustic lot inspection | three representative lots where available, traceable supplier and authentic characteristics, datasheet and tolerance report, no fake stock or guarantee |
Actual physical test none. All thresholds are engineering acceptance targets to be frozen before validation, not contractual performance claims. If a test fails, reduce profile/feature set or fix, rerun and retain negative results; no lowering thresholds retrospectively to claim success without documented decision. For mandatory P0 gates V01–07,V09–13,V15–18 required as applicable, V08/V14 only for optional onset/tempo/sync except basic fault/noise tests remain P0. Never advertise unsupported capabilities. 

### 22.7 Detailed original scope traceability (grouped subitems, not just headings)
Each row explicitly maps the original list's grouped subitems to actual content and limitations. Dxx and Vxx above are closure criteria; coverage doesn't mean all experiments complete.
| Original # | Subitem mapping / evidence | Result/gap |
|---|---|---|
|1 | MEMS/ADC/filter/format/bit-depth/slot/L-R §1; voltage/current/tolerances/clock/Fs §1–2; frequency response/sensitivity/SNR/AOP/dynamic range/EIN §1; startup/shutdown §1/21.4; lifecycle/authentic modules §1/17.3/22.3 | D01/V01,V02,V05,V18; manufacturer confirmation and lab missing |
|2 | standard mode, modern/legacy, Arduino §2/16.2/20.5/21.4/22.3; GPIO matrix and I2S+LED/RMT/LCD/DMA/Wi-Fi/PSRAM §2/19.6; DMA descriptors/ring/ISR callbacks §2/22.3; scheduling/affinity §9; alignment/24/32/sign/endian/clip §2; jitter/overrun/underrun/continuous capture and latency §2/9/21.4 | D02,D03,D09; clock and resource HIL not measured |
|3 | GPIO diagram/table §3 superseded by D02; 3.3V/decoupling/ground/filters/pulls/length/integrity §3; EMI/ESD/RF/LED PSU/ground bounce §3/V10; port/placement/case resonance/vibration/protection/module vs bare PCB §3; alternative mic §1; validation §14/22.6 | mechanical land-pattern/schematic/layout product-specific, no final PCB |
|4 | source/driver/acquisition/FFT/AGC/suppression/GEQ/smoothing/sync/shared data/task scheduling §4/16/17/20.5/22.3; effects §8 and shared indices; RAM/CPU models §6/9/19.3; comparators WLED-MM/SR/LedFx/FastLED §17–20; issues §17.2 | direct pinned source evidence, targeted critical diff; all effect internals and actual comparative CPU/RAM not exhaustive, no code copied |
|5 | DC/HP/LP/BP/FIR/IIR/biquad/gate/floor/suppression/AGC/compressor/limiter/RMS/peak/envelope/attack-release/normalization/EMA/adaptive smoothing/clip/silence §5 table/math/pseudocode; counterexamples §17–21; budgets §6/9 | simple baseline chosen; costs are arithmetic estimates and qualitative quality, not per-method target CPU/visual benchmark |
|6 | FFT/DFT/Goertzel/filterbank/STFT/CQT/Mel/wavelet §6; ESP-DSP/ArduinoFFT/KissFFT/CMSIS-DSP §6/16/22.3; 7×6 Fs/N plus overlap/memory/window/cycle/hop §6; window independent recalculation §19.5; oracles §16/22.5; cutoff and fallback D04/05/07 | all42 formula rows, 126 new float32 reference tests; actual backend runtime open |
|7 | bass/mid/treble/log/octave/subbass and percussion proxy §7; onset/flux/centroid/rolloff/energy/transient/beat/BPM/rhythm §7/17–21; HPSS/section changes/silence/start/speech/music/noise §7/17.4/19.5/20–21 | explicit feasibility and failures, no semantic source recognition; advanced deferred |
|8 | competitor UX §17.3/18.5/19.4; 15 concrete effect algorithms §8 incl spectrum/VU/bass/beat/mirror/wave/particles/plasma/color/palette/percussion/ambient/director/mapping/layers; §21.3 governor; rhythm transitions/automatic adaptation via scene director, silence fade | inputs/parameters/O(P)/benefit/criteria present; no verified aesthetic superiority, no true stereo, all adaptive/beat effects gated |
|9 | 11 named modules §9, D09/22.2; one-worker/split/SPSC/immutable/queue/double buffer/atomic/triple buffer comparison §9; task/core/CPU/RAM/DMA/PSRAM/stack/latency §6/9 | initial model, target measurement and formal WCET missing |
|10 | auto gain/sensitivity/floor/EQ/quiet/loud/distance/clip/stuck/fault/save/manual override §10/18–21, D12/D16 | clipping can't be undone; true acoustic calibration and quiet confidence open |
|11 | meters/spectrum/gain/gate/attack-release/beat sensitivity/band editor/wizard/calibration/test/diagnostics/Basic-Advanced-Expert §11/D13; telemetry costs and backpressure §11/19.6 | beat controls gated, UI schema/actual performance/UX open |
|12 | master/slave/features/timestamps/clock/jitter/UDP/loss/recovery/election/WLED compatibility/raw vs features §12/20/21/22.4 | candidate tested only host; all network advanced P2; no raw audio |
|13 | local/no storage/no internet/no mandatory cloud/disable/active indicator, hardware vs software §13/21.4/D15; threat model/OTA/replay/fault §22.4 | actual physical privacy, key/session security and independent review open |
|14 | all listed FFT/sine/noise/levels/clip/bands/beat/silence/fault/EMI/overrun/Wi-Fi/LED/latency/FPS/CPU/RAM/DMA/long-run §14 V01–18 and §22.6; actual host tests §16–22 | explicit physical evidence pending |
|15 | outputs1–20 = D01–D20, §22.1, budgets, gates and source table §22.2–6 | consolidated design, not unconditional hardware approval |
Other research cross-check: 01 historical release/feature context; 02 realtime owner and current estimate separate from measurement; 03 per-client auth/role/no global unlock; 04 L121 shared audio and no per-effect FFT; 05 L51/70 pin and peripheral constraints; 06 L33 and 18–27 L17 P2 conflict D18; 07 fork provenance not sufficient license; 08–17 L41/224/238 ownership/heap; 18–27 L246/274/276 DSP and latency; 28–37 L822/956/966 admission/fault/read-only telemetry; 38–47 L78/321 epoch/queues; 48–57 L252–266 pin map and physical safety; 58–67 L122/127/318 reserve and independent veto. All 14 existing other Markdown entries retrieved at start HEAD, no new files. No inference about missing 68–77. Cross-owner approval remains external.
### 22.8 Final status and next stage
For local INMP441 MVP desk decisions, no remaining critical question requires another speculative research cycle. This research delivery is **COMPLETE WITH VALIDATION REQUIREMENTS**, strictly scoped to the documented design and evidence boundaries. It is NOT COMPLETE for device/product validation or literal exhaustive source/license/link audit. The open records above remain explicit, and the original advanced subtopics without real-data evidence are intentionally deferred with gates, not marked passed. User can require deeper source audit later for adoption, but not a condition to endlessly tune optional features before prototype. Do not call this firmware implemented, released, production safe, or better than WLED by measured evidence. 
Next distinct work phase requires selected real board, mic module/lot, LED strip SKU/count/power, actual firmware test authorization and/or real licensed dataset. User prohibited production code/flash in this task; none written/flashed. No changes to INDEX or other docs. Append-only preservation verified by caller after commit, no previous result deleted. This is the final research-stage consolidation, not a claim of 100% error-free knowledge. 
