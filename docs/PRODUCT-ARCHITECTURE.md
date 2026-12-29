# Ürün ve mimari başvuru

Referans: upstream c58c97656f242bb959449073ae957992fd2adf31. Bu belge bağımsız sentezdir; güncel upstream ADR ve sözleşmeler üstün gelir.

LUMA: bağımsız, local-first, 1D WS2812B akıllı aydınlatma ve görsel efekt platformu. Effect Engine, Color Engine, Audio Engine, Composer, Signature, Effect Studio; Home Assistant/MQTT entegrasyonu. WLED karşılaştırma referansıdır, ölçülmüş üstünlük yok.

- 92 araştırma başlığı, 51 özellik kararı (P0 21, P1 12, P2 7, P3 1, reddedilen 10), 25 ortak yetenek, 16 WP ve 225 görev, 80 ADR.
- ADR0080: iki fiziksel ESP32-D0WD-V3 rev3.1/rev3.0, tek esp32 build target, 4 MiB; Full/Lite, 2D/3D/matrix yok. INMP441 iki kartta yerel opt-in, HA MQTT P0 destek zorunlu/aktivasyon isteğe bağlı. C3 kayıtları tarihsel.
- Native ESP-IDF 6.1.1, GCC 15.2.0, Picolibc, ESP-DSP 1.8.2 aday; C++20, exceptions/RTTI kapalı. Nihai bağımlılık kilidi ve ürün yeterliliği açık.
- Hedefler: 300 LED/60 Hz, missed frames <0.1%, DSP p99 <=3 ms, ses-ışık p95 <=100 ms, postpeak dahili heap >=40 KiB, 24 saat soak. Bunlar ürün ölçümü değildir.

## Kod akışı ve sözleşmeler

| Katman | Kaynak / rol |
|---|---|
| Komut | runtime_control.hpp, light_intent_owner.hpp, light_scene_owner.hpp: niyet, yetki, geçerli sahne, revision/epoch |
| Bileşim | runtime_root.hpp, runtime_scheduler.hpp: tek çalışma zamanı, frame scheduling, güvenli kapanma |
| Efekt | domain/linear_color.hpp, palette.hpp, effects/basic_effects.hpp, registry.hpp: Linear RGB16, solid/gradient/pulse/noise |
| Render | frame_pacer.hpp, frame_slot.hpp, output_coordinator.hpp, power_governor.hpp: zamanlama, immutable TX, son RGB8 güç tahmini |
| Ses | audio_ingress.hpp, stream_window.hpp, reference_fft.hpp, audio_modulation.hpp: Q15, ortak özellikler, ayrı spektral backend adayı |
| Kaynak | exclusive_lease.hpp, reservation_ledger.hpp, callback_fence.hpp: proof-gated release, kaynak kredisi, kapanma |
| MQTT | mqtt_bootstrap.hpp, mqtt_publication.hpp, mqtt_native_receive.hpp: sınırlı yayın, ACK/epoch, native retirement, güvenli yeniden senkronizasyon |
| Depolama | preset_store.hpp, preset_history.hpp, history_checkpoint.hpp: nesil ve geçmiş sürekliliği |
| OTA | ota_admission.hpp, ota_install.hpp, signed_ota_handoff.hpp, intent_journal.hpp, release_journal.hpp: doğrulama ve kurtarma politikası |

Kritik ayrım: qualification app fiziksel LED/mikrofon/Wi-Fi başlatmaz. [CMake](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/firmware/CMakeLists.txt#L3-L4) yalnız qualification modunu kabul eder. [Giriş noktası](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/firmware/main/qualification_main.cpp#L76-L89) referans kontrolü çalıştırır. Üretim adaptörleri ve HIL tamamlanmış değildir.

Kaynak otoritesi: [LMA anayasası](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/architecture/ARCHITECTURE_CONSTITUTION.md), [donanım baseline](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/research/DUAL_PLATFORM_BASELINE.md), [özellik kararları](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/research/FEATURE_DECISIONS.md), [efekt vizyonu](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/research/LUMA_EFFECT_ENGINE_VISION.md), [HA](https://github.com/decopa-eng/Luma/blob/c58c97656f242bb959449073ae957992fd2adf31/docs/architecture/HOME_ASSISTANT_INTEGRATION.md).
