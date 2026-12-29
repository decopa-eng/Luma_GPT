> **Historical research — V5 supersession:** original evidence and conclusions below are preserved. For active requirements use [dual-platform baseline](DUAL_PLATFORM_BASELINE.md) and [92-topic audit](DUAL_RESEARCH_AUDIT.md). Older single-board/S3/PSRAM/2D/tier proposals are not binding; [original snapshot](https://github.com/decopa-eng/Luma/blob/e3919c19410512bd36c46628a38f047f77ffa17a/docs/research/18-27-effects-color-rendering.md).

# 18–27 — LUMA: Görsel efekt, renk bilimi ve grafik motoru araştırması

**Tarih:** 2026-12-12 | **Durum:** kaynak temelli mühendislik araştırması ve uygulanabilir tasarım önerisi; fiziksel performans/renk doğrulaması henüz yapılmadı.
**Hedef:** ESP32 üzerinde WS2812B; estetik, akıcı, düşük kaynak tüketimli, kullanıcı tarafından düzenlenebilir, yerel çalışan efekt motoru.
**Depo referansı:** main, araştırma başlangıcında 012d1fa74e22d38de38618c184570c614c98a76c. Bu çalışma yalnızca bu belgeyi ekler. Üretim kodu, indeks, firmware seçimi ve donanım yapılandırması değiştirilmez.

## 0. Yöntem, kapsam ve karar özeti

01–07, INDEX ve 28–37 belgelerinin ilgili içerikleri bu sabit ref üzerinden okundu. 02 ve 04'teki WLED segment render, geçiş ve per-segment state; 05'teki fiziksel veri hızı, mapping ve DMA; 06'daki bounded scheduler, buffer pool, ownership ve telemetry; 03'teki hata enjeksiyonu; 28–37'deki typed metadata, local preview, scene/timeline ve UI sözleşmeleri korunur. Önceki sohbetin eksiksiz araştırma çıktısına erişim olmadığından bu belge birebir birleştirme değil, yeniden oluşturulan bütünleşik araştırmadır. Hedef dosya başlangıç ve yazım öncesi kontrollerde bulunmadı.

Kanıt işaretleri: **K** doğrudan kaynak kod; **D** üretici/spec/teknik belge; **A** analitik hesap; **H** tasarım hipotezi veya hedef; **T** planlanan ama çalıştırılmamış test. Bir işlevin rakipte olması onun daha iyi veya daha hızlı olduğunu kanıtlamaz. Önerilen algoritmaların pseudocode'u özgün açıklamadır; upstream kod kopyalanmaz. İlgili lisanslar aşağıda ayrı verilir.

### Önerilen mimari

- P0: monotonic clock, immutable scene snapshot, bounded render scheduler, linear RGB16, per-output kalibrasyon, güç sınırı, mapping, çift TX buffer, solid ve palette.
- P1: perceptual palette bake, zaman tabanlı hareket, sinüs/noise, premultiplied alpha, katman maskesi, kesintisiz crossfade, deterministik seed, temel parçacık ve 1D heat.
- P2: 2D/sparse map, spatial antialiasing, güvenli typed DAG, I2S ses özellikleri, opsiyonel temporal dithering.
- P3: 3D koordinat haritası, fluid/reaction-diffusion düşük çözünürlükte, tempo takip, gelişmiş adaptif kalite ve harici renderer entegrasyonu.
- Şimdilik ele: sınırsız kullanıcı kodu, genel GPU shader çalıştırma, tam çözünürlükte Navier–Stokes, zorunlu float32 RGBA framebuffer, her pikselde OKLab dönüşümü, her kare flash yazma, zorunlu internet/AI üretimi.

Hedef WLED'den daha fazla efekt değil; renk tutarlılığı, hareket pürüzsüzlüğü, güvenli kaynak bütçesi ve düzenlenebilirlik. WLED 16'nın gerçek segment blend, partikül ve geçiş desteği vardır; bunlar Luma'ya özgü yenilik olarak sunulmaz.

### Semboller ve birimler

N = fiziksel piksel; V = ziyaret edilen mantıksal örnek; L = katman sayısı; P = aktif parçacık; K = noise oktavı; M = simülasyon hücresi; F = FFT uzunluğu; H = FFT hop (ses bölümü); D = DAG düğüm sayısı; E = kenar; B = ses bandı; C = işlenen kanal, burada üç; f = kare/s; dt = saniye. KiB = 1024 B. Her O() işlem ve ek çalışma belleği içindir; genel çıktı tamponları ayrıca bütçelenir. Sabit parametrelerde O(V) olması cihazda süre garantisi vermez. Tüm sayısal eşikler aksi belirtilmedikçe başlangıç hedefidir.

## 18. Renk bilimi, renk uzayları ve insan algısı

### 18.1 Renk gösterimleri ve sınırlar

| Model | Kullanım | Güçlü yön | Sakınca / karar |
|---|---|---|---|
| RGB8 (kod değerleri) | UI, protokol, TX | basit, 3 B/piksel | gamma/transfer belirsizse karıştırma yanlış; yalnız sınırda |
| Linear RGB | ışık karışımı, güç, framebuffer | toplamsal fizik, doğrusal blend | algısal adım eşit değil; ana motor |
| sRGB | web picker, CSS, PNG | standart D65 referans | WS2812B'nin fiziksel gamutu sRGB değildir |
| HSV | hue/saturation/value efekt parametresi | ucuz, kullanıcıya tanıdık | V algısal parlaklık değil; sarı/mavi eşit görünmez |
| HSL | UI ve temel renk düzenleme | L intuitif kontrol | L luminance/OKLab L değil |
| OKLab | algısal interpolasyon, palette edit | yaklaşık algısal uzaklık | gamut dışına çıkabilir; pikselde dönüşüm pahalı |
| OKLCH | hue/chroma/lightness edit | hue yolu kontrolü | C≈0 iken hue anlamsız; gamut mapping gerekli |
| CIE XYZ / Lab | ölçüm ve profil oluşturma | cihazdan bağımsız karşılaştırma | firmware hot path için gerekmez |

İnsan gözünün algıladığı parlaklık ortam adaptasyonu, spektrum, görüş açısı, difüzör, yaş ve komşu renklere bağlıdır. OKLab kusursuz bir görme modeli değildir; LED'in spektrumu bilinmeden ΔE garantisi verilemez. Linear sRGB Y = 0.2126R+0.7152G+0.0722B yalnız sRGB primarileri/D65 bağlamındaki bağıl luminance'dır; WS2812B için fotometrik kalibrasyonla ağırlıklar ölçülmelidir.

sRGB kodu s ∈ [0,1]:
- decode D(s)=s/12.92 (s≤0.04045), aksi halde ((s+0.055)/1.055)^2.4.
- encode E(l)=12.92l (l≤0.0031308), aksi halde 1.055l^(1/2.4)-0.055.
- D(0.5)≈0.214; E(0.5)≈0.735. Siyah-beyaz linear midpoint sRGB önizlemede yaklaşık 188, kod uzayında midpoint 128 ise yaklaşık %21.6 linear ışık.
- HSV için C=V*S, X=C*(1-|((h/60) mod 2)-1|), m=V-C. HSL için C=(1-|2L-1|)*S, m=L-C/2. Renk sektörlerinden (C,X,0) permütasyonu + m; üretim alanı açıkça sRGB veya linear olarak tag'lenir. H mod 360; negatif modulo düzeltilir.
- Hue interpolation shortest arc: d=((h1-h0+540) mod 360)-180, h=h0+t*d. Sabit tie policy; C≈0 için diğer ucun hue'su kullanılır. Hue sweep istenirse yön açık parametre.

OKLab dönüşümü: linear sRGB -> LMS (M1) -> eleman bazında işaret koruyan küpkök -> OKLab (M2); ters yönde M2⁻¹, küp, M1⁻¹. Matris katsayıları için [Ottosson](https://bottosson.github.io/posts/oklab/) ve [CSS Color 4](https://www.w3.org/TR/css-color-4/) referansı; sürüm sabitlenerek altın test vektörleri üretilecek. OKLCH: C=sqrt(a²+b²), h=atan2(b,a), a=C cos h, b=C sin h. Palet bake sırasında dönüşüm; frame içi LUT ve interpolasyon. Gamut mapping için hedef L,h sabit tutup C'yi [0,C_requested] arasında 10–14 adımlı bounded binary search ile indir; nötr bile hedef gamutta değilse L'yi güvenli aralığa sıkıştır. Basit kanal clipping yalnız son savunma, hue değişimi olabilir. Bu yöntem belirli gamutlarda ilk sınırı arayan yaklaşık tasarım; monotonluk/özel profiller test edilecek. CSS gamut algoritması ile eşdeğerlik iddia edilmez.

### 18.2 Fiziksel çıkış pipeline'ı

UI hex/sRGB -> decode -> linear sRGB D65 çalışma rengi -> palette bake (opsiyonel OKLab/OKLCH) -> katman blend -> tone/gamut -> brightness (linear) -> physical mapping (fan-out/overlap resolved) -> per-output kanal profili / inverse optical response -> total and per-port power governor -> quantize/dither -> RGB/GRB byte sıralama -> driver.

WS2812B kodu PWM duty ile yaklaşık ilişkili olduğundan, linear framebuffer'a tekrar standart sRGB encode uygulamak hatalıdır. LED kodu için ölçülmüş inverse electro-optical LUT kullan; profil yoksa yaklaşık linear duty, açıkça tahmin olarak. sRGB encode yalnız web preview/export için. Algısal brightness slider örneği b=u^2.2, bu kullanıcı kontrol eğrisi olup ikinci gamma correction değildir. User brightness ile power governor ayrı telemetri. Matrix calibration A: ölçümde RGB primarilerinden oluşturulan 3x3; negatif kanal fiziksel değil, constrained gamut çözümü gerekir. White balance daha basit diagonal gain ile başla. PWM frekansı/revizyon ve sıcaklık/voltaj değişimi ölçülmeden profil genellenmez.

Pseudocode:
    palette = bake(ui_stops, interpolation_space, device_gamut)
    for i in logical_samples:
        c = shade_linear16(i,t,palette)
        c = compose(c,layers)
        c = clamp_or_tone_map(c * user_linear_brightness)
        desired[i] = c  # per-output profile is applied after physical mapping
    physical = resolve_mapping_and_profiles(desired)  # count each actual LED once
    scale = solve_current_bound(physical, device_current_model)
    codes = quantize_bounded(physical, scale, dither_state, hard_budget)
    submit(swizzle(codes))

LUT: 256 RGB16 stop örneği 1536 B/palet; 3×256×2 B response LUT 1536 B/profil; opsiyonel 1024 nokta daha düzgün low end fakat 6 KiB. 256 entry tablosu + linear interpolasyon P0. LUT cache immutable, scene değişiminde worker üzerinde yapılır. RGB16 = 6 B/pixel (packed ve sizeof doğrulanmalı); uint32 ara çarpım ve rounding overflow test, additive için wider accumulator. Float referans host üzerinde tutulur.

### 18.3 Algoritma değerlendirmesi / kabul

| Yöntem | Özgün işlem özeti | Zaman / ek bellek | Alternatif / kabul hedefi |
|---|---|---|---|
| sRGB decode/encode LUT | tablo[code], encode yalnız preview | O(V), O(256) | float pow referans; tüm 256 code için doğruluk ≤1 LSB |
| RGB gradient | (1-t)a+t b | O(V), O(1) | OKLab palette; endpoint exact, monoton grayscale |
| OKLab/LCH palette | dönüştür, hue policy, gamut map, bake | O(S·I+V), O(S) | RGB/HSV; referans float ile L/a/b toleransı 1e-4 (float bake), gamut dışı yok |
| White balance | per-channel gain / profile matrix | O(V), O(1) | ölçülmüş LUT; nötr ramp, clipping raporla |
| Tone map | max-channel hue-preserving scale veya soft shoulder | O(V), O(1) | hard clamp; değer aralığı ve monotonluk |
| Brightness | perceptual slider -> linear scale | O(V), O(1) | linear slider; zero=0, max=1, ramp kesintisiz |

Ölçüm planı: kontrollü ortam ve sabit optik geometri; lux/renk ölçer, 0..255 kanal rampası, gri, primariler ve karışımlar; farklı sıcaklık, gerilim, LED lotu. Profil sonrası örnek ΔE00 median ≤3, max ≤8 başlangıç hedefi, gözlem ve cihaz yeterliliğine göre revize. ΔE00 CIE Lab metrik, OKLab Euclidean ile aynı değildir. Kamera otomatik pozlama/white balance ölçüm yerine geçmez. Gamut dışı renk UI'da yaklaşık preview ve uyarı.

## 19. Prosedürel efekt algoritmaları

### 19.1 Ortak matematik

u = koordinat (metre veya normalize; scene metadata ile sabit). t monotonic saniye. Faz φ = frac(k·u - f*t + phase0); sin(2πφ) veya periodic triangle wave. Fazı double/64-bit fixed veya modulo timebase ile sınırlamak uzun uptime float hassasiyet kaybını önler.
Hash(seed, cell) platformlar arası tanımlı unsigned aritmetik; random global state yerine instance seed + koordinat/step anahtarı. Hash deterministic ama kriptografik olmak zorunda değil. Aynı seed/time/params/mapping/profile ile reproducible efekt; fixed-point veya tolerant float test.

Value noise: hücre köşesi skaler hash -> interpolate. Gradient noise: köşe gradient dot displacement -> interpolate. Improved Perlin fade q(x)=6x^5-15x^4+10x^3; birinci VE ikinci türev iki uçta sıfır. Cubic smoothstep 3x²-2x³'ün birinci türevi sıfır, ikinci türevi sıfır değildir. 3D klasik gradient noise 8 köşe; 3D simplex dört köşe, 2D simplex üç köşe. Simplex her köşe için max(0,r²-||d||²)^4(g·d), normalize katsayı gradient setine göre; skew/unskew ve rank tie policy. Farklı noise implementation aralığı [-1,1] varsayılmaz; bound/test.

fBm: n_fbm(x)=Σ_{j=0..K-1} gain^j n(lacunarity^j x) / Σ gain^j. K 1–4, gain örn.0.5, lacunarity 2. Domain warp: q(x)=(n(x+o1),n(x+o2)); v=n(x+Aq(x)); 2D tek warp, tek oktav üç noise çağrısı; 3D q ile dört; fBm ve çoklu warp maliyeti çarpılır. Octave azaltma ve düşük çözünürlük noise grid alternatif.
Worley: komşu hücrede seed'li feature point; min F1, ikinci F2; standart 3×3 2D tarama yaklaşık/bounded sürüm, jitter/feature dağılımına bağlı kesin en yakın garantisi için arama genişletme/alt bound gerekir. Hücre sınırı F2-F1. SDF: circle length(p-c)-r; box norm(max(abs(p)-b,0))+min(max(qx,qy),0); soft coverage 1-smoothstep(-w,w,d) (w>0), sample spacing ile w. Nyquist kaba sınır: en yüksek spatial frekans 0.5 cycle/pixel altında, temporal < f_display/2; hareketli yoğun pattern için daha düşük güvenli sınır.

### 19.2 Algoritma kataloğu ve adaylar

Aşağıdaki pseudocode bir piksel/step içindir; loop V üzerinde aksi belirtilmedikçe. Kabul testleri host/determinism + HIL test planıdır.

| Aday ve denklem/pseudocode | Zaman / ek RAM | Görsel kullanım / alternatif / kabul |
|---|---|---|
| Solid / c=palette(0) | O(V)/O(1) | referans, fallback; tüm piksel aynı |
| Gradient / c=P(frac(k*u+phase)) | O(V)/O(1) | dekoratif; clamp/wrap seçimi, uçlar |
| Sine/plasma / s=(sin ax+sin by+sin(c(x+y)-ωt))/3; P((s+1)/2) | O(V)/O(1) | aurora; LUT sin vs libm; faz drift yok |
| Pulse/breath / b=(1+cos(2πft))/2 | O(V)/O(1) | sakin ışık; triangle alternatif; sıfır ve peak exact |
| Traveling wave / d=wrapped_distance(u,vt); b=exp(-d²/(2σ²)) | O(V)/O(1) | comet/ripple; smoothstep kernel; subpixel hareket |
| Value noise / lerp hashed corners | O(V·2^d)/O(1) | ucuz bulut; gradient noise; grid boundary continuous |
| Improved Perlin / dot gradients, quintic interpolation | O(V·2^d)/O(1) | doku/aurora; value; derivative seam test |
| Simplex / skew, rank, sum kernel(d+1 corners) | O(V·d²)/O(1) sabit d≤3 | yön artefaktı azaltma adayı; benchmark gerekli; boundary/negative coord |
| fBm / loop K octaves | O(VK)/O(1) | doğal ayrıntı; düşük K, alias ölçümü |
| Domain warp / q then n(u+Aq) | O(VK(d+1))/O(1) | sıvı/nebula; sabit warp amplitude, NaN yok |
| Worley F1/F2 / nearest over bounded neighborhood | O(V·J)/O(1), J komşu sayısı | hücresel desen; hash grid; referans geniş arama farkı raporla |
| SDF shapes / distance, smooth coverage | O(VS)/O(1), S şekil | neon/geometri; pre-baked mask; rotation ve subpixel |
| Voronoi color / color(hash(argmin seed)) | O(VJ)/O(1) | mozaik; static map cache; seam |
| Twinkle / hash(pixel,epoch), envelope phase | O(V)/O(1) | yıldız, shimmer; stateful particles; flash-rate sınırlı |
| Palette scrolling / P(frac(u+vt)) | O(V)/O(1) | renk bandı; non-periodic gradient; loop seam |
| Blue-noise sampled stars / precomputed threshold tile | O(V)/O(tile) | düşük yoğunlukta kümelenmeyi azaltma; hash; histogram + autocorrelation |
| Feedback trail / F←aF+(1-a)input | O(V)/O(V) | comet persistence; analytic trail; fps bağımsız decay |

Katalogda kalite 1–5, değer 1–5, CPU/bellek 1 düşük 5 yüksek olarak aşağıda mühendislik hipoteziyle puanlanır; kullanıcı testi veya ölçüm değildir. Her efekt kullanıcı amacı (ambient, accent, music, spatial, show) ve en az bir parametre aralığı ile sunulmalı. 1D şeritte 2D noise slice veya koordinat haritası; 2D yoksa uydurma derinlik değil açık 1D degrade.

## 20. Parçacıklar, fizik, ateş ve akış

### 20.1 Integrator ve depolama

Fixed simulation step h=1/120 s (başlangıç), frame render 30–60; accumulator += min(dt,0.1); max 8 substep/frame. Faz hatası ve catch-up drop telemetri. Stateful physics için her step'te semi-implicit Euler v+=a*h; x+=v*h; damping v*=exp(-λh). İsteğe göre Verlet (x_next=2x-x_prev+a*h²) pozisyon constraint; time-varying step için farklı formül gerekir. Lifetime saniye, spawn rate λ*saniye; spawn count floor(accumulator) + residual, seed'li jitter. SoA cache avantajı ölçülmeli. Örnek 2D Particle: x,y,vx,vy,age,life = 6 float =24 B; 100 adet 2400 B (~2.34 KiB), renk/id/flags eklenecekse sizeof ve alignment ayrı; 24 KB değildir. Pool fixed capacity, reuse free list, hiçbir frame malloc yok. Physics ve rasterization ayrı.

    acc += min(dt, 0.1)
    while acc >= h and steps < 8:
        spawn_from_rate_with_cap()
        for p in active_pool:
            p.v += acceleration(p)*h
            p.v *= decay
            p.x += p.v*h
            resolve_bounds_and_expire(p)
        acc -= h
    if acc >= h: log_overload_and_bound_backlog()
    draw_particles_interpolated()

1D splat: i=floor(x), w=frac(x), add weighted (1-w) to i and w to i+1; 2D bilinear four cells. Clip indices, conserve weights for internal pixels, edge policy discard or renormalize explicitly. Collision 1D/plane reflection v'=v-(1+e)(v·n)n if moving toward plane, e∈[0,1]; position projection. Pair collision brute force O(P²), spatial hash typical O(P+contacts), worst O(P²); impose cell occupancy and max contact checks. No physically realistic collision requirement for fireflies.

### 20.2 Simulation choices

| Yöntem ve step özeti | Zaman / ek RAM | Görsel sonuç / alternatif / kabul |
|---|---|---|
| Firefly / random drift + drag + life envelope | O(P+V)/O(P) | sakin shimmer; twinkle; lifetime histogram |
| Comet/meteor / velocity + soft splat + exponential trail | O(P+V)/O(P+V) | motion trails; analytic kernel; fps karşılaştırma |
| Gravity rain/snow / v+=g h; bounce or respawn | O(P+V)/O(P) | yağmur, kar; direct wave; sınırlar |
| Bouncing particles / reflect at wall | O(P)/O(P) | oyun/kinetik; analytic sine; enerji e=1 testi |
| Pair collisions / spatial buckets, bounded neighbor checks | O(P+contacts) typical / O(P+cells) | interaktif 2D; P² small; worst cap ve determinism |
| 1D heat fire / cool, advect upwards, diffuse, inject spark, heat palette | O(V)/O(V) | sıcak ateş; fBm; no underflow, fixed step |
| Ripple / z_next=2z-z_prev+c²h²∇²z- damping term | O(M)/O(M) | su dalgası; sine ring; CFL ve finite state |
| Reaction-diffusion / Gray-Scott Euler | O(M)/O(M) | organik desen; domain warp; stabilite/param sweep |
| Flow field / velocity derived from noise, advect P | O(PK+V)/O(P) | aurora/swarm; constant direction; seed |
| Semi-Lagrangian dye / backtrace x-hv, bilinear sample prior field, decay+source | O(M)/O(M) | duman/sıvı benzeri; warp; mass loss toleransı |
| Full fluid / advect, divergence, iterative pressure solve, projection | O(MI)/O(M) | yüksek maliyet; host external render; P3/ertelemeli |

Fire 1D özgün step: heat[i]←max(0,heat[i]-cool*h); old heat'ten upstream weighted sample, sonra spark impulse near base; double buffer veya traversal yönü tanımlı in-place. Palette siyah->kırmızı->amber->sıcak beyaz, hue/gamut tuning. WLED [mode_fire_2012](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L2157-L2205) ısı tamponu, cooling, drift, sparks ve palette kullanır; allocation fail static. Bu kanıt algoritma ailesine aittir; kodu yeniden kullanma önerisi değil.

Ripple 2D explicit 5-point Laplacian, eşit grid spacing dx için c*h/dx≤1/√2 (undamped klasik wave scheme); damping term ve sınır şartları için ayrıca doğrula. Absorbing veya reflecting sınır seç. Gray-Scott: U_t=D_u∇²U-U V²+F_feed(1-U); V_t=D_v∇²V+U V²-(F_feed+k)V. Explicit 2D diffusion için D*h/dx²≤1/4 gerekli ama reaction nedeniyle tek başına yeterli değil; step sweep ve positivity; clamp hatayı gizlememeli. Gray-Scott çift alan ×2 buffer ×float32 =16M B; 32×32=16 KiB, 64×64=64 KiB, 128×128=256 KiB. Ripple 2–3 alan ×float32=8–12M B. Dye 3 kanal ×2×float32=24M B + velocity 8M B; 32×32 ~32 KiB. Bilinear upsample render cost O(V). Düşük grid upscale iyi sonuç vermezse host render. Semi-Lagrangian stabilitesi doğruluk veya mass conservation garantisi değildir; full fluid için pressure iterations I sabit üst sınır, divergence residual test.

Kaynak adayları: [GPU Gems fluid chapter](https://developer.nvidia.com/gpugems/gpugems/part-vi-beyond-triangles/chapter-38-fast-fluid-dynamics-simulation-gpu), Jos Stam Stable Fluids SIGGRAPH 1999, Pearson Complex Patterns in a Simple System Science 1993 DOI 10.1126/science.261.5118.189 (orijinal makale ve denklem daha sonra Ek H'de doğrulandı). Uygulama özgün, simülasyon görselleştirme amaçlı, fiziksel doğruluk iddiası yok.

## 21. Animasyon, easing, geçiş ve zaman

Zaman: esp_timer monotonic microseconds -> scene time = (monotonic_us-start_us)/1e6 + seek offset. Wall clock/NTP değişimi animasyon hızına sıçrama yapmaz. Multi-device sync ayrı ağ araştırmasıyla, drift için bounded slew; local time fallback. Render deadlines absolute (next += period), gecikince catch-up render değil en güncel state; physics fixed-step ve time-based procedural ayrı. Ease t=clamp((now-start)/duration,0,1); duration=0 immediate. Long running phase reduce modulo; unsigned wrap test.

| Yöntem | Denklem / pseudocode | Zaman / bellek | Alternatif / kabul |
|---|---|---|---|
| Linear | w=t | O(1)/O(1) | en basit; endpoint |
| Smoothstep | w=3t²-2t³ | O(1)/O(1) | quintic; slope uçta 0 |
| Smootherstep | w=6t⁵-15t⁴+10t³ | O(1)/O(1) | cosine; slope ve curvature uçta 0 |
| Exponential smoothing | a=1-exp(-dt/τ); y+=a(x-y) | O(V)/O(V) veya param O(1) | fixed rate değil; τ sonrası %63.2 |
| Critically damped spring | y''+2ωy'+ω²(y-target)=0 | O(1)/O(1) per param | exact solution veya bounded step; overshoot policy |
| Crossfade | c=(1-w)cA+w cB in linear RGB | O(V)+both shaders / O(V) snapshot | fade-through-black yalnız fallback; no discontinuity |
| Parameter morph | lerp scalars, circular hue, log frequency, discrete step | O(params)/O(1) | dual render; schema compatible only |
| Spatial wipe | w=smoothstep(-σ,σ,progress - field(u)) | O(V)/O(1) | crossfade; endpoints forced |
| Keyframe/timeline | binary locate interval, ease, interpolate | O(log K)/O(K) track | sorted cursor O(1) forward; seek and loop |
| Feedback fade | old*=exp(-dt/τ) | O(V)/O(V) | analytic trail; dt test |

Interruptible transition: scene A→B, yeni C geldiğinde ekrana son gerçekten sunulan linear frame/snapshot baseline; yeni blend w=0 ile başlar. Snapshot maliyeti 6N B; ya iki canlı instance render + snapshot fallback ya frozen source + live destination. Frozen source hareket sürekliliğini azaltır ama color jump önler. Yetersiz RAM'de hazırlanan target'a bounded smooth dim/crossfade basitleştirme; asla siyah flash veya reset. Transition concurrent count en fazla bir global active pair veya admission control. Scene change transaction: validate/allocate off render -> frame boundary pointer swap -> old release TX complete after fence. Scene instance'in PRNG/state/timeline context'i bağımsız.

Acceptance: same timestamp'te 30/60 fps procedural frames referans ±1 LSB (linear quantization toleransı); physics state h ile aynı step sayısı, dropped steps raporlu. Interrupt frame linear farkı quantizer toleransı; sudden power protection exception explicit. 1000 rapid scene changes heap low watermark drift yok, no use-after-free, no freeze. UI 28–37 timeline/scene ile same parameter semantics, stable effect key.

## 22. Katman, maske, opacity ve compositing

Her katman renk C (straight), alpha a; premultiplied p=a*C. Source-over:
p_out=p_s+(1-a_s)p_d; a_out=a_s+(1-a_s)a_d. Çıkış opaque black üzerine compose ediliyorsa destination alpha 1, final RGB premul zaten fiziksel black composited renk. Mask m ve opacity o: p←p*m*o, a←a*m*o; alpha'yı iki kere çarpma. Transparent black ve opaque black farklıdır. W3C [Compositing & Blending](https://www.w3.org/TR/compositing-1/) general blend form: p_out=(1-a_s)p_d+(1-a_d)p_s+a_s*a_d*B(C_d,C_s); blend function straight colors üzerinde, alpha=0 bölme yok. Luma blend linear RGB domain, W3C CSS sRGB davranışıyla birebir görünüm garantisi yok. Multiply a*b; screen 1-(1-a)(1-b); add min(1,a+b) (veya HDR accumulator+tone map); max/min; overlay piecewise per destination (≤0.5: 2ab, else 1-2(1-a)(1-b)); use straight input to B. Additive physical lights için sum premul ve cap farklı bir blend semantiğidir; ayrı isim.

    frame = opaque_black
    for layer in ordered_layers:
        for i in coverage(layer):
            c, a = shader(i, scene_time, state)
            m = mask(i)
            frame[i] = source_over(c*a*m*opacity, a*m*opacity, frame[i])
    tone_map_and_power_limit(frame)

| Yöntem | Maliyet / ek RAM | Kullanım / alternatif / kabul |
|---|---|---|
| Normal source-over | O(sum V_layer)/O(1) streaming | default; alpha 0 identity, alpha 1 replace |
| Add light | O(sum V_layer)/O(1) wide accumulator | glow/music accents; clip, current limit |
| Multiply | O(sum V_layer)/O(1) | shadow/mask; white identity |
| Screen | O(sum V_layer)/O(1) | soft glow; black identity |
| Max/min | O(sum V_layer)/O(1) | overlapping peaks; source-over alternative |
| Mask rect/SDF | O(V)/O(1) | geometry; anti-alias edge |
| Raster mask | O(V)/O(V) bytes | image/logo; sparse RLE where useful |
| Group isolation | O(V)/O(8V) RGBA16 temp | advanced; off in MVP; nested depth cap |

Layer ordering deterministic (stable index + scene version), same region overlap explicit. Normal non-isolated simple group can stream; arbitrary mask/group isolation needs separate RGBA16 8V B buffer. Tile 32/64 sample if effects pure; stateful/history require full buffer or cached state. Layer state (per-instance) decoupled from pixel arrays. Fixed-point Q0.16 use uint32 products with safe rounded division by 65535, intermediate wide enough for sums; golden source-over red 0.5 over opaque blue = linear (0.5,0,0.5), alpha 1. Two half-alpha layers over transparent -> a=.75. Test reorder non-commutativity, mask 0, all black/white, nesting, NaN rejection.

Power: final linear additive clipping must happen before/with current limit; user brightness and layer opacity independent. Preview captures post-power logical or physical (explicit mode); never promise physical perceived color from uncalibrated browser.

## 23. No-code node ve parametric effect engine

Tercih: P1 metadata driven curated effects; P2 typed bounded DAG. Her efekt stable string ID, version, input/output space, parameters (type, unit, default, bounds, UI semantic), resource estimate, dimensions, deterministic flag, fallback. JSON graph persistent format, canonicalization; schema migrations retain old preset or safe fallback. Browser edit/compile preview, device authoritative validation. No native code, eval, recursion, dynamic allocation, network/file access, arbitrary loops. Script import not enabled.

Example graph: Coord -> Scale -> Noise -> Palette -> Brightness; Time -> LFO -> Scale modulation; AudioBand -> AttackRelease -> Opacity; MaskSDF -> LayerBlend. Types Scalar, Bool, Vec2, Vec3, LinearColor, Mask, AudioFeature, event; frame-uniform vs per-pixel domain. Explicit converters; no implicit color code/linear conversion. Parameters edge range propagation. Delay/feedback as special state node with previous frame read, current frame write; temporal edge excluded from same-frame topo only through explicit safe delay. No arbitrary cycles.

    validate_sizes_schema(graph)
    validate_nodes_types_params_and_cost(graph)
    order = topological_sort(same_frame_edges)
    reject_if_cycle_or_exceeds_budget()
    fold_constants_and_frame_uniforms()
    allocate_fixed_registers_by_liveness()
    generate_bounded_instruction_sequence()
    admission_check(cycles_estimate, scratch, states, target, output)
    commit_at_frame_boundary_or_keep_old_scene()

O(D+E) compile topology, liveness bounded; runtime O(V·D_pixel+D_uniform) plus explicitly costed noise/neighbor operations. Memory O(D+E) graph, O(live registers) per tile or sample, per-state nodes declared. Do not materialize V×D matrix. Example caps as proposals: nodes 32 basic /64 S3 after benchmark; edges 96/192; depth 16; params 64; max 4 layers; 1–2 feedback nodes; graph JSON ≤16 KiB; op budget calculated against board. Cap each expensive node (noise K≤4, bounded particle P), total rather than just node count. Runtime watchdog at tile boundary, no partially rendered frame submission. Unknown node/version reject atomically; keep last safe frame. CPU estimate calibration actual p99, not static instruction count alone.

| Architecture | Value / risk | Decision |
|---|---|---|
| C++ curated effect registry | predictable, quick MVP | yes |
| typed DAG -> interpreter | user customization, sandboxable | P2 yes, bounded |
| bytecode compiler (no JIT) | reduced dispatch, complexity | evaluate after profile |
| shader DSL custom compiler | expressive, verification expensive | defer |
| Lua/JS/WASM general runtime | unbounded memory/latency, toolchain | no device MVP; host only after security analysis |
| external renderer stream | PC GPU power, network latency/dependency | optional integration, local effects independent |

Graph acceptance: cycle detection, unknown IDs, NaN/Inf, oversized payload, integer overflow, pathological graph, feedback lifetime; fuzz parser and graph compiler on ASan/UBSan; no allocation after activation; deterministic golden output for seeded graphs. UI graph editor must present estimated capacity and rejection reasons, undo/redo, preview lower res explicit. Browser preview is approximate if device uses different precision, audio or calibration. Versioned JSON export, offline, no mandatory cloud.

## 24. FFT, DSP, müzik senkronizasyonu

I2S digital mic (board/pin/clock/format profile), DMA ring bounded, producer audio task and renderer consume immutable timestamped features. Mic optional opt-in, no raw recording/upload, local privacy. High pass DC removal y[n]=x[n]-x[n-1]+r*y[n-1], r=exp(-2πfc/fs) or validated biquad. Clip counter, saturation, silence detection; convert signed mic sample correct bit alignment. fs=24k or 16k starting; 24k F=512 H=256 => 21.33 ms window, 10.67 ms hop, bin 46.875 Hz. F=1024 =>42.67 ms window, 23.4375 Hz bin; fs16k F512=>32 ms,31.25 Hz, hop16 ms. Nyquist fs/2; no resolution claim below bins; low bass Goertzel/longer window as alternative. FFT window length is not FFT CPU runtime. A causal window has data age distribution; center timestamp roughly F/(2fs) behind end. End-to-end latency depends input buffering, hop, DSP, scheduling, transfer/latch, smoothing.

Hann w[n]=0.5-0.5 cos(2πn/(F-1)); periodic variant denominator F for STFT with matching library convention. X[k]=Σ x[n]w[n]exp(-j2πkn/F). One-sided magnitude/amplitude compensate coherent gain sum(w); DC/Nyquist not double. For power density S[k]=|X[k]|²/(fs Σw²), double interior bins; integrate band via Δf, use fractional bin weights or mel/log filters. Don't confuse amplitude 20log10 with power 10log10. RMS sqrt(mean x²), dBFS 20 log10(max(rms,ε)/reference) with full-scale convention and calibration stated.

AGC: envelope estimate e(t) with fast attack and slow release, a=1-exp(-dt/τ); τ_attack 20–50ms, release 0.3–1.5s as tunable start. Target gain=clamp(target/(e+ε),gmin,gmax); apply separate gain slew and noise gate/hysteresis; silence freeze/decay, avoid boosting room noise; clipping measured. Band normalization per-band adaptive baseline capped. Spectral flux O[k]=Σ_k max(0,log(ε+mag[k])-log(ε+prev[k])); median/MAD or running adaptive threshold, local peak plus refractory e.g. 80ms; local peak adds one hop latency. Onset ≠ beat; beat tracking candidate lag autocorrelation onset envelope: BPM=60/(lag*hop_s); e.g. 60–180 BPM -> relevant lags; multi-second history, peak confidence relative second peak/baseline, ambiguity 2x/0.5x, consistency. Phase-locked predictor bounded corrections; low confidence fall back on energy, not false beat. Music/speech/silence/noise modes; no claim beat always correct.

    pcm = ring.read_hop()
    filter_dc_and_update_rms(pcm)
    frame = latest_F_samples * hann
    fft = rfft(frame)
    power = normalized_one_sided_power(fft)
    bands = integrate(power, band_weights)
    features = envelope_agc_gate(bands, rms, dt)
    onset = spectral_flux_and_threshold(mag, previous_mag)
    tempo = bounded_autocorrelation_and_phase_lock(onset_history)
    publish(features, onset, tempo, confidence, sample_timestamp)
    render: interpolate_features_or_decay_if_stale()

| Algorithm | Cost / extra state | Alternative / acceptance |
|---|---|---|
| RMS/envelope | O(H)/O(1) | peak; calibrated sine -3.01 dBFS RMS relative peak full scale |
| Hann + RFFT | O(F log F)/O(F) | Goertzel for few bands; bin tone & leakage test |
| Bands / mel | O(F+B) sparse contiguous weights / O(F+B) | linear bands; correct summation/power |
| AGC/attack-release | O(B)/O(B) | fixed gain; silence not flash, bounded gain |
| Spectral flux | O(F)/O(F) | band derivative; synthetic transient threshold |
| BPM autocorr | O(history·lags) bounded low-rate / O(history) | host librosa reference; 60/90/120/180 BPM, low-confidence noise |
| Phase predictor | O(1)/O(1) | direct onset; max drift, recovery test |

DSP memory illustrative F512: PCM ring 1024 int16 samples=2048 B, float window 2048 B, complex interleaved FFT buffer 4096 B (full complex F), power/mag/prev arrays each 257×4 ~1028 B, twiddle/library table and I2S DMA descriptors separately. ~11.0 KiB explicit arrays before tables, bands/history, stack/DMA. A real-FFT API may use less; verify actual allocation and license. ESP-DSP example [FFT](https://github.com/espressif/esp-dsp/blob/master/examples/fft/main/dsps_fft_main.c), [docs](https://docs.espressif.com/projects/esp-dsp/en/latest/esp32/esp-dsp-examples.html); [librosa spectral flux](https://librosa.org/doc/1.0.1/api/generated/librosa.onset.onset_strength.html) and [beat tracking](https://librosa.org/doc/main/api/generated/librosa.beat.beat_track.html) host references, not MCU dependencies.

Latency budget hypothesis: F512 24k frame 21.3 ms, hop 10.7 ms, DSP p99≤3 ms on target (not measured), render wait ≤16.7 ms at 60fps, TX 300 LEDs ~9.3 ms; these are not independent additive worst bounds for all onset alignment, group delay and smoothing add effect-dependent latency. Instrument microphone timestamp, feature publish, frame submit, latch, photodiode using impulse. Local music onset-to-light median≤60ms p95≤100ms initial 300-pixel 60fps target; target revise after HIL. BPM confidence warmup and speech/noise rejection separate. If I2S/resource conflict or disconnect, fade audio features to zero and keep ambient scene; no blocking render.

Audio effects: bass pulse (envelope×palette, attack-release), spectral bars (log bands, width mapping), spectral waterfall (history ring M=B*T, scroll using time), beat confetti (onset event spawn rate cap), ambient melody hues (band centroid smoothed), stereo spatial pan only if actual stereo input. Costs O(V+B+P) except history O(BT) RAM; don't infer stereo from mono. User controls sensitivity, smoothing, selected band, palette, silence behavior; strobe off by default and separate safety cap (see section 27).

## 25. 1D, 2D, 3D mapping ve virtual canvas

Physical output = (port id, pixel index), logical pixel has normalized coordinate or real unit, region tags, orientation; mapping independent shader. Coordinate convention x right, y up/down explicitly, z forward, origin documented; relative dimensions not stretched silently. 1D u=i/(N-1) if N>1 else 0; periodic strip use i/N avoiding duplicate endpoint. Regular rectangular W×H raster row-major index yW+x; serpentine i=yW+(y%2?W-1-x:x). With origin flips/rotation, apply transform first, validate resulting dimensions. Example W=4,H=3:
 row0 0 1 2 3; row1 7 6 5 4; row2 8 9 10 11.
Sparse map holes=-1, physical destinations unique unless explicit fan-out; alias collisions rejected or explicit deterministic compositor. Multiple virtual canvases can address same physical LED only through ordered blend. Reverse map physical→logical optional for diagnostics. Invalid indexes, integer overflow W*H, duplicate port index, missing port, max sizes, malformed JSON validated before activation. Default unmapped pixels black; config update frame atomic. Group/spacing/remap tags separate from scene effects.

| Mapping / algorithm | Cost / extra RAM | Alternative / acceptance |
|---|---|---|
| 1D analytic u | O(V)/O(1) | LUT; N=0,1, reversed |
| regular/serpentine | O(V)/O(1) | index lookup; 4x3 golden |
| arbitrary lookup | O(V)/O(V) index uint16/32 | formula; bounds, holes, duplicate |
| XY transform | O(V)/O(1) | precompute; corners, rotation/flip |
| 2D sparse coordinate | O(V)/O(V) | compact list; no W×H allocation if sparse |
| 3D point cloud | O(V)/O(V) | parametric helix; no voxel volume by default |
| virtual canvas resample | O(V) bilinear / O(M) grid | direct shader at coords; aspect + AA |
| graph/geodesic path | O(V+E) BFS or Dijkstra O((V+E)log V) precompute | Euclidean; disconnected handling, cache |

3D quantized coordinates uint16 per axis (6V B), uint16 destination index if physical count≤65535 (2V B), uint8 port may add alignment; 2048*8=16 KiB only for exact packed 8 B record with combined port/index scheme, validate actual layout. 2D signed fixed or normalized floats; large installations calibrate meters. Index 0xFFFF sentinel means usable range <=65534; use uint32 or separate validity mask otherwise. Spatial neighbor effects: grid adjacency, sparse graph precompute CSR, max degree and memory budget; no all-pairs matrix. For 2D sample grid virtual M, output V arbitrary points; bilinear interpolation four reads. 3D trilinear 8, voxel memory O(WHD) not default. Transform changes can rebuild mapping worker; avoid per-frame search.

Preview: send bounded low-res post-composite stream and mapping revision; regular vs sparse dots canvas; 3D browser view optional no heavy MCU WebGL. Browser visual match approximate gamut. Test physical channel order with red/green/blue, walking pixel, each port; all indexes mapped once, holes black, 90/180/270°, rectangular dims swapped; zero-length output rejected or disabled. Distances and motion speed measured in chosen coordinate unit.

## 26. Temporal dithering, low brightness ve banding

WS2812B 8-bit each channel, 256 codes. Extra internal precision cannot create extra instantaneous PWM levels. Temporal dithering alternates adjacent codes across successfully displayed frames to approximate mean; perceived result depends refresh, PWM carrier, observer, motion and exposure. PWM carrier not application frame rate. V5 variants advertised higher PWM than old generations; exact lot/profile verify. For a constant desired d∈[0,255], error accumulator:
    base=floor(d); fraction=d-base
    e += fraction
    out=base
    if e>=1: out+=1; e-=1
    out=min(out,255)
For fixed-point fractional denominator Q, e=(e+frac) mod Q; carry output; at endpoints force e=0. Over K successful equal-duration frames cumulative error <1 code (initial e∈[0,1)); long-term mean correct. d=10.25 gives 10,10,10,11 with zero initial phase. Per-channel 8 or 16-bit e: 3N or 6N B; initialize spatially hashed phase to reduce correlated flicker, seed deterministic. Actual time-weighted duty differs if frames delayed; for MVP require nearly constant displayed intervals, reset/disable on stalls, do not advance error on dropped frame. More complex duration-weighted controller may use bounded error in code·seconds and future hold estimate, but future duration unknown; evaluate not claim exact.

Spatial ordered dithering thresholds / blue-noise tile compare fraction to threshold; improves spatial average, but single LED remains 8-bit and decor can show grain. Error diffusion across pixels can preserve spatial aggregate but noisy edges and direction artifacts, inappropriate for arbitrary sparse map unless validated. Stochastic rounding via hash(index, frame, seed) unbiased expected value, finite variance and visible twinkle near black. Quantization without dither deterministic rounded code; default for low frame rates / camera mode / POV. FastLED [dithering wiki](https://github.com/FastLED/FastLED/wiki/FastLED-Temporal-Dithering) documents disabling for POV. No copying implementation.

| Technique | Time / extra RAM | Benefit / failure / acceptance |
|---|---|---|
| Round nearest | O(N)/O(1) | baseline; low-end banding |
| Temporal accumulator | O(N)/O(3N) | mean accurate; flicker; exact sequence + no dropped-state update |
| Ordered temporal threshold | O(N)/O(tile) | cheap phase staggering; periodic artifacts |
| Spatial blue noise | O(N)/O(tile) | less correlated grain; uniform tile statistics |
| Stochastic rounding | O(N)/O(1) | expected mean; variance/twinkle; seeded |
| Spatial diffusion | O(N)/O(row) | image gradient; directional artifacts, defer |
| Minimum visibility floor | O(N)/O(1) | avoids near-black pop if calibrated; crush blacks; optional |

60fps alternating 0/1 is 30Hz pattern, 4-frame period 15Hz; 120fps still can be visibly modulated. Do not label 60fps dither flicker-free. Default auto OFF for very low refresh, camera/POV, stale frames; experimental high-refresh enable after photodiode and user test, allow opt-out, never claim safety certification. Quantizer power budget: rounded/dithered ceil values may exceed target; conservative reserve headroom or per-frame integer token allocation; do not compensate denied carries by future large bursts. Dither state advancement transactional with TX success. Black/off immediate, no residual glowing. Test 0,1,254,255 boundaries, d=0.1/0.5/10.25, all-channel power cap, jitter/drop simulation, synchronized phase artifact, photodiode FFT low-frequency modulation. Low-brightness quality compare same mean lux, not merely visual camera auto-exposure.

## 27. Adaptif, parametric, generative sistem; aday eleme ve tasarım

### 27.1 Parametric/generative

Shared modulators: sine/triangle LFO; envelope attack-release; ramp/keyframe; seeded noise; audio features; time of day (wall clock explicitly for scheduling, not motion); device/environment inputs opt-in; parameter mapping curve and bounds. Signal type + units; destination min/max and slew. Example p=clamp(base+depth*m(t),lo,hi); positive speed interpolation logarithmic when both >0; hue circular. For time-varying speed integrate phase ∫f dt not f(t)*t; accumulator modulo one. PRNG stream per effect instance (e.g. PCG32 algorithm, unsigned overflow defined), seed stored in scene version, no global rand coupling. Deterministic generative preset = grammar over safe nodes/params with seed and resource admission, never arbitrary user code. Evolving palette: choose constrained OKLCH keyframes, bounded lightness/chroma/hue drift, gamut check; crossfade. Genetic search, ML synthesis, LLM effect execution not required; offline suggestions may export validated graph later.

| Aday | Pseudocode / cost | Karar ve test |
|---|---|---|
| LFO | phase+=f dt; wave(phase), O(1) state | P1; drift and range |
| Seeded palette evolution | interpolate stable keys, bake when changes bounded, O(SI) | P1/2; gamut, no flash |
| Modulation matrix | sum bounded sources per param, O(edges) | P2; conflict order/units |
| Generative grammar | seed->safe nodes/params->validate | P2; same seed same graph, resource cap |
| Automatic exposure | bounded AGC brightness using visual or audio features, O(V) | P2 optional; avoid brightness pumping |
| Context scenes | schedule triggers -> transition state | P2 with local automation; manual override |
| Adaptive quality | p99 budget + hysteresis + ordered degrade | P1 basic; no oscillation |
| AI/ML generation | external offline graph proposal | defer; no MCU arbitrary execution |

Quality controller: observe render p95/p99, driver queue age, underrun, free internal DMA heap, temp/voltage if sensor available, input audio stale, dropped frame ratio. Evaluate every 1s, reduce quality after e.g. 3 consecutive over-budget windows, restore after 15 below 60% budget; cooldown 10s, bounded one level. Degrade in order: secondary noise octaves, sim grid/particle cap, costly layers/preview bandwidth, render FPS to supported profile. Maintain physical driver constraints, user brightness safety, effect time and mapping. No dynamic allocations midframe; choose preallocated profiles or scene admission. Thermal/electrical safety not ordinary quality knob: immediate limit from board sensors where available and verified, independent hardware protection. On render fail hold last safe frame briefly then bounded fallback (solid/dim/off according to explicitly configured fail policy); don't show stale unsafe data. Record quality reason, effect cost and active limit in UI.

### 27.2 Candidate prioritization (engineering hypothesis)

Scoring Q visual, U user value 1–5 high desirable; CPU,RAM 1–5 low desirable. P0 essential infrastructure separate from formula; for others score =2Q+2U-CPU-RAM, initial priors, then physical measurements and user testing override. Safety, license, deterministic deadline are mandatory gates not weighted away. Several variants above form a broad candidate pool, not an invented claim of exhaustive idea generation.

| Candidate | Q | U | CPU | RAM | Score | Decision |
|---|---:|---:|---:|---:|---:|---|
| Linear RGB + calibrated palette |5|5|2|2|16|P0/P1|
| OKLab bake |5|4|1|2|15|P1|
| Solid, gradient, palette scrolling |4|5|1|1|16|P0/P1|
| Time-based easing / interrupt |5|5|2|2|16|P1|
| Normal compositing / masks |5|5|2|2|16|P1|
| Noise aurora / value or Perlin |5|4|2|1|15|P1|
| SDF / wave / plasma |4|4|2|1|13|P1|
| Twinkle / comet / trails |4|4|2|2|12|P1|
| 1D heat/fire |4|4|2|2|12|P1|
| 2D/sparse mapping |5|4|2|2|14|P2|
| Typed graph / modulation |5|5|3|3|14|P2|
| Audio RMS + bands |4|4|3|3|10|P2|
| Onset and confidence BPM |4|3|3|3|8|P2/P3|
| fBm / bounded warp |5|4|4|1|13|P2 quality profile|
| Temporal dithering |3|3|2|2|8|conditional|
| 3D points |4|3|2|3|9|P3|
| Reaction-diffusion / dye |5|2|4|4|6|P3 low grid|
| Dense pairwise collision |3|2|5|3|2|defer|
| Full fluid, arbitrary shader |4|2|5|5|2|host only|
| Unbounded script runtime |3|2|5|5|0|reject|
| Mandatory AI generation |2|1|5|5|-4|reject|

Curated effect set candidate names: Calm Gradient, Warm Ember, Aurora Veil, Ocean Drift, Soft Pulse, Fireflies, Comet Trail, Rain, Candle Heat, Ripple, Neon Geometry, Color Orbit, Spectral Bloom, Bass Glow, Beat Confetti, Flow Field, Cellular Glass, Nebula, Ink Diffusion. These are combinations of algorithms, not claims of implemented effects. Default ambient presets slower motion, restrained saturation/contrast, consistent palette, no strobe. Expert controls normalized speed in cycles/s or physical units, density in particles/unit, softness in pixels/unit, palette, direction, phase, scale. Avoid duplicate effects that differ only by palette; presets rather than new code.

### 27.3 Safety and comfort

Bright rapidly alternating patterns can be uncomfortable and dangerous for photosensitive viewers. Default no strobe; avoid rapid high-contrast flashes, especially full-strip red/white. Explicit separate warning and enable for any flash effect, hard caps derived from safety review; low-rate example ≤3 flashes/sec is a conservative UI design target, not a guarantee of safety for physical installations. [WCAG 2.2 three flashes criterion](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html) applies to web content; physical LED intensity/field of view/distance/PWM differ. No marketing claim of medical safety. Reduced-motion preference for UI and optional scene presets, accessible disable, turn-off immediate even under load. Full current estimate, fuse/thermal/power architecture from hardware research separate; software never substitutes hardware protection.

## Ek A. ESP32 / WS2812B resource model (cross-cutting)

### A.1 Physical serialization

Nominal RGB WS2812B 800 kbit/s, 24 bits =30 μs/pixel. Reset low duration varies by revision: V5/W source index reports >280 μs; older parts often >50 μs. Adopt 300 μs illustrative design margin, exact pulse widths/tolerances and reset verify actual lot; this document is not hardware sign-off. [Worldsemi V5/W datasheet link](https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf) indexed text available; direct producer-host retrieval failed initially; the complete V6.0 and V6.1 archived manufacturer PDFs were subsequently retrieved and relevant pages visually checked (Ek G). Independent [WS2812Tester findings](https://github.com/cpldcpu/WS2812Tester/blob/master/docs/findings.md) supports revision-specific test approach. No exact lot PWM rate guaranteed. Assume simultaneous balanced lanes, no overhead except reset: T_wire_ms=0.03*ceil(N/lanes)+0.3. f_wire=1000/T_wire. Serial unpipelined adds render+map+driver overhead; ideal overlapped double buffering period≥max(T_render,T_wire), plus overhead/fences. Don't sum theoretical FPS across lanes unless actual parallel controller capability confirmed.

| Total pixels | 1 lane ms / max fps | 2 lanes ms / max fps | 4 lanes ms / max fps | 60fps lanes min* | 30fps lanes min* |
|---:|---:|---:|---:|---:|---:|
|60|2.10 /476.2|1.20 /833.3|0.75 /1333.3|1|1|
|300|9.30 /107.5|4.80 /208.3|2.55 /392.2|1|1|
|600|18.30 /54.6|9.30 /107.5|4.80 /208.3|2|1|
|1000|30.30 /33.0|15.30 /65.4|7.80 /128.2|2|1|
|2048|61.74 /16.2|31.02 /32.2|15.66 /63.9|4|2|

* wire-only balanced math; no guarantee hardware can provide lanes or that render meets deadline. 60fps wire max 545 pixels/lane, 30fps 1101/lane with above assumptions; reserve render/driver/jitter margin. 1000 on 2 lanes at 60fps leaves 1.37ms unpipelined; 2048 on 4 lanes leaves 1.01ms. Pipelining desirable, verify parallel starts and skew with logic analyzer. Long chain propagation delay not included; check far-end. Driver transport errors visible as corrupted colors or wrong latch; count detection where possible, monitor HIL camera/logic analyzer. WS2812B no readback/ACK.

### A.2 MCU targets and driver decisions

| Target | CPU / memory class | Driver consideration |
|---|---|---|
| classic ESP32 | typically dual Xtensa LX6 up to 240 MHz, on-chip SRAM 520 KiB nominal | RMT without DMA; ISR latency under Wi-Fi; possible I2S parallel driver (specific implementation verify) |
| ESP32-S2 | single Xtensa LX7 up to 240 MHz, SRAM 320 KiB nominal | no dual-core isolation; RMT DMA not assume; I2S alternative per driver |
| ESP32-S3 | dual Xtensa LX7 up to 240 MHz, SRAM 512 KiB nominal, PSRAM module-dependent | RMT DMA supported by suitable channels/driver; LCD/parallel option evaluate; vector/DSP capabilities |
| ESP32-C3 | single RV32 up to 160 MHz, SRAM 400 KiB nominal | no RMT DMA per target capabilities; tighter ISR/scheduling; lower quality/short lanes |
| ESP32-C6 | RV32 HP up to 160 MHz + LP core, SRAM 512 KiB nominal HP | LP not second general render core; verify target RMT/DMA/SPI support; initial optional |

Nominal SRAM != free heap, IRAM/data/RTOS/Wi-Fi and fragmentation reduce available. PSRAM not universal DMA source, memory capability allocate according to SDK/target; internal DMA buffers and hot state preferred. No unsupported claim all variants dual-core/DMA. [Espressif RMT FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/rmt.html), [S3 RMT driver](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html), [led_strip component](https://github.com/espressif/idf-extra-components/blob/master/led_strip/docs/src/index.md) explain target-dependent DMA and Wi-Fi interrupt timing; [issue 11907](https://github.com/espressif/esp-idf/issues/11907) example, not proof every board fails. ESP32-S3 proposed reference, classic ESP32 compatibility profile; no board purchase/selection finalized. Check SOC_RMT_SUPPORT_DMA / peripheral capabilities in chosen ESP-IDF version, board pin ownership and I2S conflicts. RMT DMA channels limited; 4 simultaneous lanes not implied. SPI encoded stream alternative requires reset and peripheral ownership; RAM cost 3× or more depending encoding. Direct 24 symbols ×4 bytes per pixel naive RMT symbol expansion =96N B (2048 ~192 KiB), not required for every streaming driver; count actual encoder and DMA allocation.

Render task sole owner of mutable effect state, network validates requests and posts bounded queue, audio publishes features, TX driver asynchronous retains buffer until fence. Render core affinity where dual available; prioritize measured timing rather than rigid core number. ISR minimal, no heap/log/block; memory barriers via RTOS synchronization. Queue at most latest pending frame; drop superseded visual frames, never control commands silently. Preview lower priority, max 10–20fps and bounded clients; no copy of mutable TX while busy. A stalled LED bus cannot block network/OTA indefinitely; controlled fault, release resources only after driver stop. Clock/governor timing profiling includes Wi-Fi bursts, HTTP, scene editing, flash/NVS/OTA; do not write flash every frame. No FPS guarantees without measurements.

### A.3 Explicit memory budget

Example base: composite linear RGB16 6N B; scratch one layer RGBA16 8N B (if needed); frozen transition snapshot 6N B; TX double RGB8 6N B; dither residual uint8 3N B. Total 29N B, excluding maps, calibration, state, driver DMA, audio, task stacks, Wi-Fi and other system. Minimal streaming single shader 12N B (composite+TX double), optional features admitted individually. 4 independent full RGBA layers add 32N B instead of one 8N; avoid when possible.

| N | Minimal 12N B | Example 29N B | Dither 3N B included | Naive RMT 96N B extra if used |
|---:|---:|---:|---:|---:|
|60|720|1740|180|5760|
|300|3600|8700|900|28800|
|600|7200|17400|1800|57600|
|1000|12000|29000|3000|96000|
|2048|24576|59392|6144|196608|

Additional palette LUTs e.g. 4×1536=6144B; calibration table 1536B; 100 particle basic 2400B; 32² reaction grid 16384B; FFT explicit ~11KiB plus tables/DMA; map 2–8N B; queues/stacks measured. Worst concurrent transition two state instances, old and new snapshots and audio enabled. Memory admission: budget by capability (internal, DMA, PSRAM), checked multiplication, align, compare largest contiguous free block, leave minimum reserve (initial internal free low watermark 32 KiB and DMA largest block board-specific; tune test), allocate at scene prepare; fallback deny rather than reboot. Heap fragmentation and per-effect allocation lifetime must be measured. RGB16 actual sizeof static_assert, no packing assumption across structs.

### A.4 CPU and latency analytical model

At 240MHz and 60fps one core has 4.0M cycles/frame nominal; 160MHz 2.667M. Reserving 40% for non-render/interrupt headroom illustrative render 2.4M /1.6M cycles. At 1000 samples, 2400 or 1600 cycles/sample for all effects, composition, map etc.; 2048 ~1172 or 781. Not benchmarks; dual-core does not double usable render cycles unless parallelized and measured. L layers over V_i, estimated T_render=sum_i(V_i*c_shader_i+c_state_i)+c_comp*ΣV_i+c_map*N+c_quant*N+c_overhead all divided by clock, plus preemption. fBm K multipliers and noise dim; FFT independent task deadline H/fs, priority stress. Float vs Q16 LUT evaluate compiled optimized release, bit-exactness/tolerance; avoid premature assembly. Timing p50/p95/p99/max, min effective FPS, jitter distribution, CPU idle, no starvation. Device timestamp monotonic -> stats rings.

Analytic power example at assumed 60mA/pixel full RGB white (not universal current; actual revision may lower) 60 LEDs *0.06A=3.6A, 5V*3.6A=18W; 300 LEDs=18A/90W, 600=36A/180W, 1000=60A/300W, 2048=122.88A/614.4W under assumption. These are model examples, not PSU recommendations. Actual idle+channel currents measured per lot. I_est=I_controller+N*I_idle+Σ_{i,c} k_c*duty_ic; if full-white model already includes idle, avoid double count. Solve scale≤(I_limit-I_fixed)/I_dynamic, clamp [0,1], reserve error/quantization margin, apply to duty calibrated space; no division by zero. At low budget below unavoidable idle: disable output/power via safe hardware if supported, alert. Per-port limits and total PSU, avoid clipping one segment only unless policy says. Supply, injection, connector, cable, fuse sizing independent hardware study.

## Ek B. Rakip ve kaynak kod karşılaştırması

Public code/source observations on 2026-12-12. Stable WLED v16.0.1 and FastLED 3.9.15 used for reproducibility; these are chosen references, not claimed latest versions. Other moving default refs identified by observed blob SHA where read. License summary is not legal advice; dependency-level notices and file headers review before adopting. Luma independent architecture proposed, not copied code.

| Reference | Evidence / license | Transferable idea | What not to transplant |
|---|---|---|---|
| WLED v16.0.1 | [FX_fcn.cpp show L1677+](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp#L1677-L1740) blob 31c23f84dcd1daaad6f14f98147c353408ec146e; [Fire](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp#L2157-L2205) blob 99ded1b928ecdbf4ae1419bc206feb7c68175bc6; [LICENSE](https://github.com/wled/WLED/blob/v16.0.1/LICENSE) EUPL 1.2 or later | segment buffer blend, fallback, palette, bus abstraction, transitions; show gamma/mapping as existing design | code-derived work without EUPL review; global mutable context and gamma pipeline assumptions |
| FastLED 3.9.15 | [noise.cpp](https://github.com/FastLED/FastLED/blob/3.9.15/src/noise.cpp) blob 3d1d5e2afff74d6675dd4293565a6b67b2d452fd, gradient/permutation table code inspected; [LICENSE](https://github.com/FastLED/FastLED/blob/3.9.15/LICENSE) MIT, blob ebe476330b11a015fbbbf7f81f9feb013558d940 | integer noise/palettes, low-level math, temporal dither optional | assume latest branch same license; copy code without notice; unbounded stack scratch |
| Pixelblaze | [language reference](https://electromage.com/docs/language-reference/) version v3.30/v2.24 as described; beforeRender(delta), render/render2D/render3D documented. Firmware source/license not verified | per-frame preparation and coordinate shade, user params | proprietary runtime implementation, assume open-source rights |
| LedFx | [audio.py](https://github.com/LedFx/LedFx/blob/main/ledfx/effects/audio.py) blob 8b48cdc3d7a2aab3c3d1702acee8dbf78e9f7adf first 70 lines, audio input, numpy/aubio, filter, melbanks, callbacks; [LICENSE](https://github.com/LedFx/LedFx/blob/main/LICENSE.txt) GPL-3.0 text | separate feature extraction, log bands, attack-release, external renderer | desktop Python dependencies and GPL source without compatibility analysis |
| xLights | [repo](https://github.com/xLightsSequencer/xLights), [render docs](https://github.com/xLightsSequencer/manual/blob/main/chapters/chapter-four-sequencer/rendering.md), [License.txt](https://github.com/xLightsSequencer/xLights/blob/master/License.txt) GPL-3.0 text blob 4aacc02aa540c75e9631ff37da667ef17f1c7ab4. Docs describe grid buffer render | model/submodel, timeline, layered show, offline compile | desktop full sequencer on MCU; see Ek F for targeted source inspection |
| Hyperion.ng | [LinearColorSmoothing.cpp](https://github.com/hyperion-project/hyperion.ng/blob/master/libsrc/hyperion/LinearColorSmoothing.cpp) blob 5627f249c949216022fdcd308966fcfee8730888 first 75 lines, settling/update/dither settings; [README license](https://github.com/hyperion-project/hyperion.ng/blob/master/README.md) MIT | image-to-zone mapping, smoothing, input priorities | desktop capture dependencies, raw frame buffering |
| OpenRGB | [SDK](https://github.com/CalcProgrammer1/OpenRGB/blob/master/Documentation/OpenRGBSDK.md) zones and device capability; [LICENSE](https://github.com/CalcProgrammer1/OpenRGB/blob/master/LICENSE) GPLv2 text blob 1b6155ac872217759f2fc697e0e23da8bbc3548e, project mirror of GitLab | capability schema, logical zones, external control | hardware-specific drivers and GPL code; per-file version terms need review; see Ek F for controller source; separate effect plugin source not audited |
| Shader practice | [GPU Gems improved Perlin](https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-26-implementing-improved-perlin-noise), [Three.js SimplexNoise](https://threejs.org/docs/pages/SimplexNoise.html) | pure coordinate/time shaders, SDF, compositing, reuse constants | GPU throughput assumptions, shader gallery code licensing (per author) |
| Professional graphics concepts | W3C blend spec, xLights timeline docs, CSS color; Blender/TouchDesigner-inspired graph/timeline as conceptual comparison only | typed graph, non-destructive editing, preview, color management | their runtime/asset formats or source without specific research/license |

WLED observations checked directly: show() clears/composites active segments, optional gamma32, map index and BusManager show, some buses asynchronous. Fire2012 allocates per virtual strip heat bytes and static fallback. FastLED noise source read includes table and stack allocation macros (not a performance conclusion). LedFx imports filter/Melbanks and callback-driven audio; exact DSP behavior beyond excerpt not inferred. Hyperion snippet exposes settling/update/decay/dithering keys; do not assume Luma has identical curve. Targeted xLights and OpenRGB source follow-up is recorded in Ek F; exhaustive audits of all effects/plugins and commercial tools remain out of scope. No license inference from star count or popularity. For any dependency pin version SHA, record SPDX and copyright notices, transitive licenses, CVE audit, distribution model; legal review of EUPL/GPL if deriving. Public algorithm descriptions and independent implementation safer than copying reference code; patent/third-party rights not exhaustively cleared.

## Ek C. Uygulama sözleşmeleri, test ve kabul matrisi

Recommended module boundaries (research pseudocode, not committed firmware):
- SceneSnapshot: id, revision, graph/layers, mapping/profile refs, seed, parameters, transition policy.
- EffectDescriptor: id, version, dimensions, params schema, estimate(board,V), prepare(arena), update(time,features), shade(coord), release. Runtime state separate.
- ColorPipeline: palette cache, linear compose, device profile, user brightness, power limit, quantizer.
- Mapping: validated immutable map, optional procedural formula, port descriptors.
- RenderScheduler: monotonic deadlines, resource admission, last safe frame, quality mode, telemetry.
- PixelBus: prepare/acquire/submit/fence, buffer ownership; transport-independent; capabilities.
- AudioFeatures: timestamp, RMS, bands, onset, tempo/confidence, validity; optional.
- Preview: bounded sample of actually accepted frames, map/profile revision, mode and approximate colors; separate clients.
- Scene editor: stable JSON schema, graph compilation, revision ACK, undo/redo, atomic save; no credentials in graph/preset.

Test levels: host reference float and fixed point, sanitizers and fuzz, target release compile, bench on board, HIL logic analyzer and photodiode, user evaluation. Production firmware tests, fixed-point target tests and HIL not executed; independent mathematical reference checks executed in Ek F/G. Do not mark research hypotheses as accepted product behavior. Acceptance thresholds provisional and subject to target board/hardware.

| ID | Test and measurable criterion | Gate |
|---|---|---|
| C01 | all 256 sRGB codes round-trip; 0.5 decode ~0.214, linear midpoint encode ~0.735 | host |
| C02 | OKLab round-trip reference matrix 1e-4 float, palette in gamut, near-neutral hue and wraps | host |
| C03 | alpha vectors and masks incl transparent, red half over blue, 2 half layers a=.75 | host |
| C04 | monotonic brightness, 0 exact black, no double gamma; measured ramps per lot | host/HIL |
| C05 | calibration lux/chromaticity repeatability, ΔE00 target after measured profile | lab |
| E01 | same seed/time + mapping -> repeatable outputs; noise negative coords and boundaries | host |
| E02 | quintic finite-difference derivatives, simplex continuity, fBm bounded output, warp cost | host |
| E03 | 30/60 fps same absolute-time procedural reference; long uptime phase drift | host/HIL |
| E04 | 1000 interrupted transitions, no unplanned jumps/alloc leaks | HIL |
| E05 | particle integration, collision bounds, lifetime rate, splat sum; fixed step catch-up limit | host |
| E06 | heat/ripple/reaction-diffusion stress sweep, finite/bounded values, CFL rejection | host |
| E07 | malformed graph, cycles, overflow, unknown node, NaN, oversized, graph timeout no reset | fuzz/HIL |
| E08 | graph accepted cost within board budget; refused scene keeps old | target |
| M01 | serpentine 4×3 golden; transforms all origins, singleton, sparse holes and duplicates | host |
| M02 | 1D/2D/3D path tests, walking pixel verifies physical map/port/color order | HIL |
| A01 | FFT single bin sine, RMS reference, window and normalization; DC, Nyquist, overflow | host/target |
| A02 | impulse onset, click tracks 60/90/120/180, silence/noise/speech low confidence; latency distribution | HIL |
| A03 | mic disconnected/stale, DMA overrun, gain bounds, no raw network recording | target |
| D01 | dither 10.25 sequence, residual range, zero/full scale, held/dropped frame and power | host |
| D02 | photodiode modulation spectra and camera/POV mode, opt-out; no low-frequency claim without test | lab |
| P01 | 60/300/600/1000/2048 pixels lane plans; actual wire/reset on analyzer; max fps table hypothesis | HIL |
| P02 | selected S3 profile 300 LEDs 60fps, 10 min stress: rendered p99≤10ms, effective displayed fps≥59, drop≤0.5%; adapt per hardware | HIL |
| P03 | classic/C3 profile 300 LEDs 30fps: no visible wire corruption under Wi-Fi load, p99≤20ms proposed | HIL |
| P04 | 1000/2048 multi-lane tests only on actual capable board; measure skew and resource limit | HIL |
| P05 | no watchdog/brownout/heap leak in 24h soak Wi-Fi, audio, preview, transitions | HIL |
| P06 | allocation fail at every prepare step, driver busy/stall, flash write stress, retain safe frame | fault |
| P07 | power limit bound incl integer rounding and dither; measured current at several brightness/palettes | lab |
| P08 | overload triggers degrade and recovery hysteresis; no oscillation/time reset | target |
| U01 | compare visual A/B same hardware, brightness, palette, duration, blinded and randomized; preference + usability | user |
| U02 | graph edit, preview, scene save/restore, accessibility/reduced motion, power/quality reason | user |
| S01 | parser fuzz ASan/UBSan, max size, concurrent update, no arbitrary execution, auth integration | host/HIL |
| S02 | dependency pinned, notices and license compatibility reviewed before code reuse | release |

Benchmark matrix: MCU classic/S3/C3 (actual module/flash/PSRAM and clock documented); SDK version, compiler flags, optimization level, driver backend and lane count; N=60/300/600/1000/2048 where feasible; 1/2/4 layers, palette/noise K1/K4/particles/FFT/transition/dither; idle Wi-Fi vs burst/streaming/reconnect; audio optional; cold boot and 24h soak; p50/p95/p99/max render/update/TX, effective fps, drops, memory high-water largest internal/DMA block, current and measured latency. Baseline WLED same physical hardware, comparable settings and visual content; do not equate two different effects because names match. Test sample sizes initially 10000 frames/profile, note correlations and environmental conditions. Photodiode and logic analyzer timestamps together; phone camera qualitative only.

User study proposed: compare 6 curated scene families vs equivalent WLED presets on same strip/diffuser, matched average lux and speed, order random, anonymous 15–30 participants exploratory (not representative), ask smoothness/color comfort/preference/task success, record qualitative, publish raw anonymized scores and uncertainty. No participant data collected. Do not advertise superiority until evidence.

## Ek D. Decision log and open gates

1. Independent render architecture over code copying proposed, consistent with 06; actual repo license/framework decision not finalized.
2. Linear RGB16 internal, OKLab palette bake, separate LED calibration and UI sRGB; verify hardware response.
3. S3 reference profile, classic compatibility, C3 lower load; final module and lane budget after HIL. No automatic board assumption.
4. Curated effects P0/P1 before graph P2; no general scripting; strict size/compute caps.
5. Audio feature pipeline optional; no microphone mandatory or cloud.
6. Dithering off/conditional until flicker test, 8-bit physical limitation accepted.
7. Performance headroom and power safety absolute; graceful quality degrade and diagnostics.
8. Full physics/PC GPU/advanced timeline offloaded or deferred, physical LED constraints respected.

Open work not resolvable from documentary sources alone: actual installed LED lot identification and waveform validation (archived V6.1 document visually checked, Ek G), board/driver capability and DMA buffer measurements, calibrated spectra/current/LUT, prototype firmware host tests and HIL, comparative user study, exact SDK/dependency and per-file license clearance. See Ek F for additional xLights/OpenRGB source inspection. Entire competitor source trees and proprietary firmware are not audited; architecture comparison does not imply exhaustive source audit. These are explicit acceptance gates, not hidden completion claims. No user intervention needed for research delivery; hardware access needed for eventual experimental validation.

## Ek E. Source index

- [Luma baseline docs](https://github.com/decopa-eng/Luma/tree/012d1fa74e22d38de38618c184570c614c98a76c/docs/research): 01–07, INDEX, 28–37.
- [WLED v16.0.1](https://github.com/wled/WLED/tree/v16.0.1), [FX.h](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.h), [FX_fcn.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX_fcn.cpp), [FX.cpp](https://github.com/wled/WLED/blob/v16.0.1/wled00/FX.cpp), [license](https://github.com/wled/WLED/blob/v16.0.1/LICENSE).
- [FastLED 3.9.15](https://github.com/FastLED/FastLED/tree/3.9.15), [noise source](https://github.com/FastLED/FastLED/blob/3.9.15/src/noise.cpp), [dithering wiki](https://github.com/FastLED/FastLED/wiki/FastLED-Temporal-Dithering).
- [Ottosson OKLab](https://bottosson.github.io/posts/oklab/), [CSS Color 4](https://www.w3.org/TR/css-color-4/), [W3C compositing](https://www.w3.org/TR/compositing-1/).
- [Ken Perlin, Implementing Improved Noise, GPU Gems 2](https://developer.nvidia.com/gpugems/gpugems2/part-iii-high-quality-rendering/chapter-26-implementing-improved-perlin-noise), [Three.js SimplexNoise docs](https://threejs.org/docs/pages/SimplexNoise.html) (Gustavson 2005 reference).
- [Pixelblaze language reference](https://electromage.com/docs/language-reference/); [LedFx source](https://github.com/LedFx/LedFx/blob/main/ledfx/effects/audio.py), [xLights repo](https://github.com/xLightsSequencer/xLights), [xLights render docs](https://github.com/xLightsSequencer/manual/blob/main/chapters/chapter-four-sequencer/rendering.md), [Hyperion smoothing source](https://github.com/hyperion-project/hyperion.ng/blob/master/libsrc/hyperion/LinearColorSmoothing.cpp), [OpenRGB SDK](https://github.com/CalcProgrammer1/OpenRGB/blob/master/Documentation/OpenRGBSDK.md).
- [ESP RMT FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/rmt.html), [ESP32-S3 RMT](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/rmt.html), [ESP LED strip driver](https://github.com/espressif/idf-extra-components/blob/master/led_strip/docs/src/index.md), [RMT/Wi-Fi issue](https://github.com/espressif/esp-idf/issues/11907).
- [ESP-DSP examples](https://docs.espressif.com/projects/esp-dsp/en/latest/esp32/esp-dsp-examples.html), [ESP FFT source](https://github.com/espressif/esp-dsp/blob/master/examples/fft/main/dsps_fft_main.c), [librosa onset](https://librosa.org/doc/1.0.1/api/generated/librosa.onset.onset_strength.html), [librosa beat](https://librosa.org/doc/main/api/generated/librosa.beat.beat_track.html).
- [Worldsemi V5/W manufacturer URL (direct fetch unavailable; complete archived V6.1 in Ek G)](https://www.world-semi.com/web/userfiles/productfile/WS2812B_V5WDatasheet_V6.1_EN.pdf), [WS2812Tester](https://github.com/cpldcpu/WS2812Tester/blob/master/docs/findings.md).
- [WCAG 2.2 flashes guidance (web context)](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html).
- Stam 1999, Pearson 1993 and GPU Gems chapter 38 primary-source follow-up: Ek H. Source-specific license terms must be reviewed before any code reuse.

**Sonuç:** 18–27 kapsamı için uygulanabilir bir araştırma ve tasarım temeli; tüm on alan, adaylar, algoritma modeli, karmaşıklık, tercih/alternatif, risk, kaynak ve test kriterleri kaydedildi. Fiziksel doğrulama ve açık kaynak denetim derinliği kapıları yukarıda ayrılmıştır. Bu belge bir firmware uygulaması veya ölçülmüş üstünlük iddiası değildir.

## Ek F. İkinci doğrulama: eşzamanlı araştırmalar, ek kaynak kod ve hesap kontrolü

### F.1 Sonraki depo referansıyla uyum

İlk commit'in parent'ı bef468b584e2fe347b123ad9557bbc910fd66c80 üzerinde diğer araştırma oturumları yeni belgeler eklemiş veya güncellemiştir. Bu parent'ın docs/research listesi ve aşağıdaki dört dosyanın ilgili içerikleri ayrıca okundu. İlk çalışma başlangıç ref'i üstte korunur; diğer oturumların dosyalarına müdahale edilmedi.

| Belge | Uyum / çözülmesi gereken fark |
|---|---|
| [08–17 firmware](https://github.com/decopa-eng/Luma/blob/bef468b584e2fe347b123ad9557bbc910fd66c80/docs/research/08-17-firmware-architecture-performance.md) | ESP-IDF bağımsız firmware, S3 referans, P0 tek RMT output ve tek render/output owner ile uyum. Grafik P0 çift TX buffer bir seçenek; fiziksel driver tek buffer + synchronous completion gerektiriyorsa ilk sürümde tek owner, sonra ölçümle çiftleme. P2 ses/graph araştırma içi sıra, ürün yol haritasında firmware kapasite kapısı sonrasına (P3 olabilir) alınır. 32 KiB internal low-water ve DMA largest block +25% reserve firmware referans hedefi. |
| [28–37 UI/UX](https://github.com/decopa-eng/Luma/blob/bef468b584e2fe347b123ad9557bbc910fd66c80/docs/research/28-37-ui-ux-web-application.md) | Typed metadata, bounded timeline, simülasyon/dijital frame/fiziksel deneme ayrı. Ortak ilk preview varsayılanı 128 RGB örnek 10Hz, 2 abonelik, queue=1; overload 32/5Hz. Grafik belgesindeki 10–20fps aralığından 20Hz yalnız ölçümle seçilen opt-in profil, varsayılan değil. UI p99 render overhead ≤%5 hedefi ayrıca ölçülür. |
| [38–47 network](https://github.com/decopa-eng/Luma/blob/bef468b584e2fe347b123ad9557bbc910fd66c80/docs/research/38-47-network-automation-integrations.md) | StateOwner/revision, monotonic clock, group applyAt, seed, engineVersion, stream lease. Harici RGB8 payload için açık colorSpace/profile semantics (legacy protokol varsayımları adaptörde; normalize et), power/thermal/off her kaynak için son savunma. Mapping ve stream source owner açık; ACK accepted/applied/TX complete farklı, TX complete fiziksel doğrulama değil. |
| [58–67 reliability](https://github.com/decopa-eng/Luma/blob/bef468b584e2fe347b123ad9557bbc910fd66c80/docs/research/58-67-security-reliability-quality.md) | Graph parser/preview/stream auth, bounded fault telemetry, safe state, no per-frame flash, update rollback, boot safety ve physical off. Açılış/kalıcı hata davranışı güvenlik profilinin otoritesinde, görsel fallback bu kuralları geçersiz kılamaz. |

Araştırma içi P0/P1/P2/P3 ayrımı uygulama taahhüdü değildir; proje düzeyi ADR ve firmware gate önce gelir. Graph schema ve color profile version ortak API tasarımında sabitlenecek, şimdilik wire standardı ilan edilmez.

### F.2 Rakip kaynak denetimini derinleştirme

- **xLights PlasmaEffect.cpp**, [L1–180](https://github.com/xLightsSequencer/xLights/blob/master/src-core/effects/PlasmaEffect.cpp#L1-L180), blob d8efe7bbf35f3095f798ba5a00b73ac09efa6b5a: metadata defaults ve speed aralığı, timeline value curve, frame period tabanlı time, frame-uniform sin/cos hesapları, sekiz renk sınırı, gerçek buffer allocation'a clamp, 4096 örnek blokları ve parallel ISPC kernel görülür. Luma sonucu: frame uniform'ları önceden hesapla, gerçek allocation sınırından render et, metadata paramlarını validate et. Desktop period/SIMD yaklaşımını MCU zaman/CPU kapasitesine doğrudan aktarma.
- **xLights RenderableEffect.h**, [L1–150](https://github.com/xLightsSequencer/xLights/blob/master/src-core/effects/RenderableEffect.h#L1-L150), blob e86fb1b6ff2bc9c8c9582e43c2a12b778a2a8543: immutable draw-state, pure/stateful/snapshottable frame parallelism ve default conservative stateful. Luma EffectDescriptor'a execution class ekle: Pure (timestamp/seed/coord), Stateful (ordered step), SnapshotDraw (advance state then immutable draw); feedback/layer dependencies conservative. Pure graph tile execution ve seek mümkün; Stateful scene seek için restart/seed/fast-forward bounded veya snapshot gerekir. Source header GPL license URL'yi belirtir; bağımsız sözleşme, kod aktarımı değil.
- **OpenRGB RGBController.h**, [L1–200](https://github.com/CalcProgrammer1/OpenRGB/blob/master/RGBController/RGBController.h#L1-L200), blob 5fc7377694b289fca3bdb4aa65314a8043941092: controller/zone/segment, matrix map dimensions/data, mode brightness/speed limits, flags. Luma capability query schema aynı kavramları bağımsız olarak kullanabilir; pointer tabanlı mutable erişim yerine validated immutable snapshot.
- **OpenRGB RGBController_Virtual.cpp**, [L1–140](https://github.com/CalcProgrammer1/OpenRGB/blob/master/RGBController/RGBController_Virtual.cpp#L1-L140), blob ccf99127de1965425a0c817610f889c3c613a38c: setup LED/zone/mode tables, function-pointer plugin hooks, metadata replace under lock, change notification outside lock. Luma virtual output/mapping adapter için versioned descriptor ve post-commit notification; native plugin pointer callback modelini MCU sandbox olarak kullanma. Her iki dosyanın header SPDX GPL-2.0-or-later; repo license text alone version suffix'ı belirlemiyordu. Bu iki kaynak için or-later doğrulandı, ayrı effect plugin kodu henüz incelenmedi.
- **Hyperion.ng** [LICENSE](https://github.com/hyperion-project/hyperion.ng/blob/master/LICENSE) ayrıca doğrudan okundu: MIT, Hyperion Project 2014–2026. README'deki MIT beyanı ile uyumlu.

Bu inceleme temsilî kaynaklar içindir. Tüm rakip fonksiyonlarını tek tek audit etme veya ticari firmware kaynağına erişim iddiası yoktur.

### F.3 Analitik hesaplar için çalıştırılan bağımsız sayısal kontrol

Bu oturumda JavaScript ile aşağıdaki aritmetik kontroller gerçekten çalıştırıldı. Bunlar firmware testi, cihaz benchmark'ı, renk ölçümü veya HIL değildir.

- Wire tablosu: 0.03*ceil(N/lanes)+0.3 formülü, N=60,300,600,1000,2048 ve lanes=1,2,4 için tekrar hesaplandı. Sonuçlar: 60: 2.10 ms/476.2 fps, 1.20 ms/833.3 fps, 0.75 ms/1333.3 fps; 300: 9.30 ms/107.5 fps, 4.80 ms/208.3 fps, 2.55 ms/392.2 fps; 600: 18.30 ms/54.6 fps, 9.30 ms/107.5 fps, 4.80 ms/208.3 fps; 1000: 30.30 ms/33.0 fps, 15.30 ms/65.4 fps, 7.80 ms/128.2 fps; 2048: 61.74 ms/16.2 fps, 31.02 ms/32.2 fps, 15.66 ms/63.9 fps.
- Minimal/örnek buffer hesabı: 60: 720/1740 B; 300: 3600/8700 B; 600: 7200/17400 B; 1000: 12000/29000 B; 2048: 24576/59392 B.
- sRGB 256 kod float64 decode/encode round-trip: 0 kod >1e-9 hata; maksimum mutlak code farkı 2.842e-14 (floating point). Bu sadece matematiksel referans fonksiyonları için; fixed-point MCU LUT henüz test edilmedi.
- Error accumulator d=10.25 başlangıç residual=0, sekiz adım: 10, 10, 10, 11, 10, 10, 10, 11; ortalama 10.25; final residual 0. Gerçek cihaz flicker ve güç davranışı çıkarılmaz.
- 100×24 B =2400 B; 60×0.06 A×5 V=18 W varsayımsal güç. Mevcut rapordaki sayılarla uyumlu.

### F.4 Delivery record

İlk ekleme commit'i [952f3963745272d54e72d8f05b7181a8c70843ba](https://github.com/decopa-eng/Luma/commit/952f3963745272d54e72d8f05b7181a8c70843ba): GitHub commit metadata ve immutable ref üzerinden yeniden okuma ile kontrol edildi; yalnız bu dosya, 526 eklenen satır, 0 silme. Bu ek doğrulama aynı dosyanın revizyonudur, diğer araştırma belgeleri ve INDEX değiştirilmemiştir. Güncel commit ayrıca dışarıdan doğrulanır; kendi SHA'sı belgeye yazılmaz (self-referential hash problemi).

## Ek G. Son karşıt denetim, veri sayfası ve çalıştırılmış referans testleri

**Denetim kapsamı:** 12 Aralık 2026, önceki doğrulanmış blob d0ee3e1b363623b82eec4f758950238269f62829. Belge içi matematiksel tutarlılık, kaynakların erişilebilirliği, renk uzayı sözleşmesi, elektriksel model ve çalışma zamanı sınırları tekrar incelendi. Önceki açık veri sayfası engeli arşiv kopyasıyla giderildi. Fiziksel ürün doğrulaması bundan ayrı kalır.

### G.1 Veri sayfası ve sürücü uyumsuzluğu

- Worldsemi WS2812B-V5/W [V6.0, 2021-12-02, TME arşivi](https://www.tme.eu/Document/83abb3faee82fb745a9fc1c574c0a8a3/WS2812B-V5W%20Datasheet_V6.0_EN.pdf) ve [V6.1, 2022-09-08, LEDYi arşivi](https://media.ledyi.com/ws2812b-v5w-datasheet_01e61408de6271e685fe51d9b5c05fa85edd5ae53082284f8d9e2c57782c29b8.pdf), her biri 8 sayfa, metin ve sayfa 1,3,4,8 görselleri kontrol edildi. Üretici URL doğrudan açılmadı; arşiv dosyalarının üreticiye ait görünümü ve revision record birbiriyle uyumlu, üretici-host dosyasıyla byte/hash eşliği doğrulanmadı.
- İki sürümde de 800 kbit/s nominal, 24 bit GRB MSB-first, 8 bit/kanal, reset >280 µs, belirtilen 2 kHz tarama; uygulama frame rate ile karıştırılmaz. V6.1 s.3 idle 0.6 mA merkez değer ve optik test 12 mA koşulu; bunlar garantili tam beyaz maksimum akım değil. V6.1 s.8 revision record çalışma/depolama sıcaklıklarının eklendiğini belirtir.
- V6.1 s.3 bit aralıkları: T0H 220–380 ns, T0L 580–1000 ns, T1H 580–1000 ns, T1L 580–1000 ns (V6.0 da aynı, son değer görselde teyit edildi). Bu değerler eski WS2812B zamanlamalarıyla aynı değildir; yayın tablosundaki olası tutarsızlık sessizce düzeltilmez. Gerçek şerit/lot doğrulaması şart.
- [ESP-IDF v5.5.1 örnek encoder](https://github.com/espressif/esp-idf/blob/v5.5.1/examples/peripherals/rmt/led_strip/main/led_strip_encoder.c), blob 243c4273ed76dbf2b60b21d98391660a33c98e7e, Apache-2.0 header: T0H/L 0.3/0.9 µs, T1H/L 0.9/0.3 µs, reset 50 µs. V5/W belgesindeki T1L ve reset aralığını karşılamaz. Bu doğrudan kaynak karşılaştırmasıdır, örnek sürücünün gerçek LED'de mutlaka başarısız olduğu iddiası değildir. Örnek kodu profile bakmadan kullanma.
- [Espressif FAQ](https://docs.espressif.com/projects/esp-faq/en/latest/software-framework/peripherals/rmt.html) ve [S3 v5.3 RMT](https://docs.espressif.com/projects/esp-idf/en/release-v5.3/esp32s3/api-reference/peripherals/rmt.html) non-DMA/interrupt riskini ve target-dependent DMA'yı teyit eder.
- S3/klasik sürücü seçiminde actual datasheet profile + tested pulse counts: 20MHz örnek çözünürlükte tick 50ns; V6.1 tablosu ve 1.25 µs nominal per-bit period ile kesişen *hesap örneği* 0-bit 0.30/0.95 µs, 1-bit 0.65/0.60 µs, reset 300 µs. Bu bir uygulanmış veya doğrulanmış hardware preset değil; gerçek osiloskop ölçümü, worst-case tick/clock, first/last LED, voltage/temp ve vendor clarification sonrası onaylanır. Eski profil ile aynı değerleri körlemesine kullanma. TX waveform, level shifter, power supply ve fuse kararları donanım araştırmasıyla alınır.
- 300 ns belirtilen DIN→DOUT max delay ile kaba üst sınır 2047 hop için 0.6141 ms; bağımsız frame periyoduna otomatik eklenen bir sabit değildir (stream pipeline). Far-end latch/çoklu lane skew ve actual propagation ayrı ölçülür. İlk FPS tablosu nominal wire-only model olarak geçerli, actual clock farklıysa yeniden hesaplanır.

### G.2 Renk, güç ve zaman sözleşmesinin kesinleştirilmesi

1. Çalışma uzayı açık olarak linear sRGB/D65; calibrated LED primaries ayrı fiziksel uzay. Palette OKLab conversion yalnız linear sRGB (veya XYZ D65 üzerinden) yapılır; LED duty triplet'ini sRGB sanma. Device gamut check ölçülmüş profille, profil yokken nominal sRGB preview ve approximation etiketi.
2. Fiziksel fan-out, overlap ve port mapping final power hesabından **önce** çözülür; aynı logical pixel birden çok physical output'a kopyalanıyorsa hepsi ayrı akım sayılır. Dither residual physical port/index/channel kimliğiyle tutulur; remap, profile change veya power-off'ta reset. Profile conversion only once per physical output. Port and global caps must both hold.
3. RGB16 Q0.16 için 65535×65535=4294836225 unsigned32'e sığar; ancak summed products/accumulators ve rounding için 64-bit veya ispatlı staged saturating arithmetic. Float ref ve MCU fixed point ayrı. Palette entries color tags and revision; crossfade snapshot final post-composite linear, **pre-brightness/pre-power** domain unless capture explicitly inverses scale (which may not be invertible). Master off/current protection immediately overrides transition. Avoid double-application of brightness.
4. Dither with safety cap: floor weighted physical codes first; optional +1 carries only when both port and total integer weighted budgets permit. Rounding reserve, hard cap on modeled average current, no future debt accumulation; clipping counters; current calibration uncertainty and instantaneous PWM phase/transients mean software estimate is not an electrical safety guarantee. On driver failure residual commit only with accepted completion and invalidate after ambiguous output; no LED acknowledgment.
5. Clock: scene revision and monotonic time separate; time-dependent parameters integrated in phase. Crossfade interrupted while frame pending must refer to last completed frame estimate rather than queued frame. No physical display confirmation without optical readback. Fixed-step backlog policy explicit: discard whole excess steps or carry bounded residual, count missed simulation time; pure effects remain absolute-time.
6. Gamut mapper binary search assumes contiguous in-gamut interval along tested chroma ray. For arbitrary device profiles, first boundary detect by bounded coarse scan then local bisection; disconnected regions and numerical tolerance test. Do not claim full CSS gamut algorithm equivalence. Calibration matrix maps device primaries to XYZ with a constrained inverse, measured whitepoint/response; use forward model for preview.
7. Pin primary color source references: [Ottosson original, matrices updated 2021-01-25](https://bottosson.github.io/posts/oklab/), [CSS Color 4 CRD 2026-12-07 §19](https://www.w3.org/TR/2026/CRD-css-color-4-20261207/#color-conversion-code), [W3C Compositing CRD 2024-03-21](https://www.w3.org/TR/2024/CRD-compositing-1-20240321/), [Perlin GPU Gems ch.5](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-5-implementing-improved-perlin-noise), [Pixelblaze language reference](https://electromage.com/docs/language-reference/) (public render lifecycle docs; proprietary implementation not inferred). These were accessed this pass.

### G.3 Executed independent numerical checks

JavaScript float64 reference calculations were actually executed for the following cases, separate from firmware. The earlier Ek F checks are retained. These checks do not establish production implementation correctness.

| Check | Result | Observed |
|---|---|---|
| OKLab round trip 4913 linear RGB samples | PASS | max 2.612846e-7 |
| hue wrapping | PASS | 350→10 = +20°, 10→350 = −20° |
| quintic fade | PASS | 10001 monotone samples, endpoints 0 and 1 |
| premultiplied compositing | PASS | {"A":[[0.5,0,0.5],1],"B":[[0.25,0.5,0],0.75]} |
| 4x3 serpentine | PASS | 0, 1, 2, 3, 7, 6, 5, 4, 8, 9, 10, 11 |
| DAG topology | PASS | valid DAG, cycle, self-loop, out-of-range |
| dither prefix error | PASS | max 0.996093750 code-frames; 1531×256=391936 |
| Hann + DFT reference (not FFT benchmark) | PASS | peak 32 (1500 Hz), amplitude 1.000000000, integrated power 0.500000000, RMS 0.707106781 |
| conservative integer code budget | PASS | 1000/1000 modeled frames within bound; equal channel weights, not electrical test |
| semi-implicit Euler constant acceleration | PASS | x=1.008333333, v=2.000000000, analytic discrete x=1+1/120 |
| exponential smoothing time consistency | PASS | 60 steps vs closed form, y=0.864664717 |

Reproduction notes: OKLab uses Ottosson updated published M1/M2 and inverse matrices, 17 uniformly spaced linear values/axis. Dither enumerates all integer codes 0–255 and six fractional numerators 0,1,64,127,128,255 /256, skips impossible code255 fractions; 256 steps each. DFT is direct complex sum, F512, fs24k, sinusoid 1500Hz, periodic Hann (denominator F); peak amplitude normalized by sum(window), one-sided PSD by fs*sum(w²), integrate Δf. Power check uses synthetic 12 equal-weight codes, floor after uniform scale; no measurement of amps. Graph check Kahn topological ordering and bounds. Euler constant a=2, h=1/120 for 120 steps. Tests only representative reference functions; no source code was placed outside this Markdown.

### G.4 Kapanış ve gerçek doğrulama sınırı

- 18–27 kapsamı belgesel düzeyde karşılandı; tüm ana alanlar, alternatifler, karmaşıklıklar, uygulama sırası, bağımlılıklar ve ölçülebilir kabul kapıları tanımlı. Previous deep research text unavailable, integrated original replacement retained. Full proprietary competitor source, every open-source effect and every dependency license not exhaustively audited.
- Research can be used as input to architecture ADR and prototype; it is not a release sign-off. Actual board model, SDK commit, WS2812B strip lot and calibrated power/optical response require hardware access. No claim of zero errors or experimentally proven performance. Necessary user-side gate later: provide/choose representative hardware or grant access to actual lab measurements when implementation/validation starts. No additional user action required merely for committing documentary research.
- Only target research file modified. Repo changes verified by commit metadata and reading immutable ref plus main after write.

## Ek H. Kapanış denetimi: orijinal yayınlar ve ek referans deneyleri

Tarih 2026-12-12. Başlangıç blob'u 9642c848bd8c866964032e5ec5c77e49392b5451. Önceki teslim [92aa1d662866c168a61cbf32099420e520094e2f](https://github.com/decopa-eng/Luma/commit/92aa1d662866c168a61cbf32099420e520094e2f) main üzerinde yeniden okundu; bu tur da yalnızca aynı dosyayı değiştirir.

### H.1 Birincil kaynakların tamamlanması

- [John E. Pearson, Complex Patterns in a Simple System, arXiv:patt-sol/9304003v1](https://arxiv.org/pdf/patt-sol/9304003), 1993. PDF 16 sayfa; üçüncü PDF sayfasındaki denklem (2) görselden de kontrol edildi. Gray–Scott için U,V iki ayrı alan, feed/kill, periyodik sınır ve sonlu genlikli başlangıç pertürbasyonu doğrulandı. Makale 256×256 mesh ile Euler kullanıyor; düşük çözünürlüklü Luma deneyi bu yayının desenlerini veya fiziksel çözünürlüğünü birebir yeniden üretme iddiası taşımaz.
- [Jos Stam, Stable Fluids, SIGGRAPH 1999](https://www.josstam.com/_files/ugd/cf1fd6_898fe9b63df946689101b8d074f8efba.pdf), yazarın [yayın sayfası](https://www.josstam.com/publications) üzerinden 8 sayfalık PDF. Bölüm 2.2 ve üçüncü PDF sayfasındaki görsel denklem denetlendi: kuvvet ekleme, geriye izlemeli advection, implicit diffusion, projection. Yazarın tartıştığı sayısal dissipation nedeniyle görsel stabilite fiziksel doğruluk anlamına gelmez. Luma için düşük çözünürlüklü dye advection veya noise flow öncelikli, tam solver yalnız kapasite testi/host.
- [Mark J. Harris, GPU Gems ch.38](https://developer.nvidia.com/gpugems/gpugems/part-vi-beyond-triangles/chapter-38-fast-fluid-dynamics-simulation-gpu): 2D Cartesian alan, advection, diffusion, Poisson pressure projection, iteratif Jacobi ve sınır koşulları. Önceki kısa/yanlış NVIDIA URL'si kanonik adresle değiştirildi. GPU'nun paralel Jacobi performansı MCU varsayımı değildir.
- [OpenRGB Effects Plugin resmî belge](https://openrgb.org/plugin_effects.html), Release 1.1 (2026-10-16), plugin API v5. Kullanıcıya sunulan GLSL editörü, audio visualization, ambient screen/matrix mapping ve device/zone başına eşzamanlı efektler doğrulandı. Luma karşılığı: typed graph, harici GPU/PC stream, logical zones; general GLSL interpreter MCU'da yok. [Plugin repo](https://gitlab.com/OpenRGBDevelopers/OpenRGBEffectsPlugin) açıldı, ancak NoiseMap kaynak ve LICENSE blob/raw uçları içerik vermedi. Bu nedenle ayrı plugin için SPDX veya uygulama ayrıntısı doğrulanmış sayılmaz, kod aktarımı önerilmez; ana OpenRGB controller kaynak kanıtı Ek F'de ayrı. Closed-source firmware ve erişilemeyen plugin kaynakları dış erişim sınırı.
- Açık literatürde algoritmayı açıklayan denklemler ile kaynak kodun lisansı ayrıdır. Bu rapor hiçbir dependency seçip üretime bağlamaz; gerçek bağımlılık seçimi ve SBOM/lisans kapısı uygulama aşamasında zorunlu.

### H.2 Ek sayısal referans deneyleri (gerçekten çalıştırıldı, JavaScript Float64)

| Check | Result | Observed |
|---|---|---|
| Q16 normalized multiply | PASS | 65536 combinations; max error 0.498039216 LSB |
| weighted quantization budget, two ports | PASS | 1000 frames; 0 bound violations |
| Gray-Scott 32×32 reference | PASS | 2000 steps, periodic boundary, Du=.16 Dv=.08 F=.035 k=.06 h=1 dx=1; min=0.00000000, max=1.00000000, negative=0; no clamping |
| damped ripple 32×32 reference | PASS | 1000 steps, periodic, c*h/dx=.5, damping coefficient .02, max /z/=0.73000000; no clamp |

Reproduction: Q16 a,b=0,257,...,65535, round(a*b/65535) using integer numerator +32767; compare mathematical reference. Weighted budget: two ports, 12 channels, weights 1/2/3, deterministic varying desired codes and port/global budgets; one uniform scale then floor, then grant at most one extra integer code per channel when both bounds permit; a safety arithmetic test, not an unbiased temporal dither or physical current test. Gray–Scott: U=1,V=0 initially; central 6×6 U=.5,V=.25, periodic four-neighbor Laplacian, old→new ping-pong arrays, parameters in table; 2000 iterations; no clamp. This is dimensionless grid-unit test, not a physical seconds/length model or a validated visual preset. Ripple: 32×32, initially current and previous center=1, others=0, periodic 5-point Laplacian (dx normalized), next=2*curr-prev+.25*lap-.02*(curr-prev). Observed boundedness for one parameter set does not prove all settings stable. Actual firmware C/C++ implementation, performance, fixed point physics and appearance still untested. Earlier numerical checks Ek F/G remain valid.

### H.3 Final gates / scope closure

Belgesel kapsam (18–27) tamamlandı; araştırma aşaması mimari ADR/prototip için kullanılabilir. No assertion of universal correctness. Açık kalan doğrulamaların sahipliği:
- Donanım geliştiricisi: actual board/SoC/PSRAM, SDK configuration, strip revision/lot, power profile, waveform/photodiode/calibration. No actual device attached to this research session.
- Firmware geliştiricisi: build, host sanitizers/fuzz, fixed-point port, resource admission, driver timing/stress/soak, power and failure injection. No production firmware was authored by this research task.
- Product/UX: matched hardware A/B study, actual scene preference, flicker/comfort, graph usability.
- Dependency selection/release owner: chosen version, full dependency licenses/SPDX notices; inaccessible third-party source if adoption is proposed. Avoid adopting unavailable code.
No additional documents/index or production code changed. These gates are prerequisites to implementation/release validation, not grounds for endlessly adding untested claims to a completed documentary scope. User action is needed only if insisting on actual hardware validation now: provide access to a representative board/strip and measurements or the corresponding bench setup. Merely recording the research requires no user action.
