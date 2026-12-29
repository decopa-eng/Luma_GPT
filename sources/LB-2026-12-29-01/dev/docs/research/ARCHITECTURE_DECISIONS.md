# Mimari karar kayıtları — V5 (two physical boards)

> **ADR0080 active scope correction:** both DEV-01 and DEV-02 are ESP32-D0WD-V3 rev3.1/rev3.0, one IDF `esp32` target, independent board qualifications. Original C3 research is retained as historical evidence.

> **LMA 2.0 (2026-12-13):** [Mimari indeks](../architecture/README.md) / [HA](../architecture/HOME_ASSISTANT_INTEGRATION.md) kullanıcı onaylı ek karardır: F21/A20 P0, MQTT opt-in, local core broker bağımsız, her iki hedef eşit. V5 donanım, güvenlik ve kabul kapıları korunur. Ürün testleri NOT RUN.
Kaynak temeli: [V5](DUAL_PLATFORM_BASELINE.md), [92 konu](DUAL_RESEARCH_AUDIT.md), [bütçe](DUAL_RESOURCE_BUDGET.md), [test](DUAL_PLATFORM_TEST_PLAN.md). Kullanıcı kapsam kararları bağlayıcı; teknik seçenekler hedefte doğrulanacak. Tarihsel S3/PSRAM/tek kart kararları superseded. 

| ID | Decision / rejected alternative | Basis and gate |
|---|---|---|
| ADR-D01 | DEV-01 ve DEV-02 eşit first-class; bir ürün, kaynak, UI, stable IDs/schema, ortak esp32 binary adayı, her kart için ayrı fiziksel yeterlilik. Reject primary/secondary/Lite/Full/Pro hardware tiers. | Owner scope; A28 |
| ADR-D02 | 1D WS2812B + INMP441 on both. No matrix/2D/3D, no mandatory PSRAM/FPU/dual core/S3. | Owner; A02–A06 |
| ADR-D03 | Modern C++20 + Native ESP-IDF (owner choice; ADR 0002), v6.1.1 preferred qualification candidate (ADR 0003); v5.5.6 historical/comparison anchor; release lock only after evidence. Active esp32 min-revision 3.0 candidate, header must cover rev3.0/rev3.1 and both profiles; former C3 min101/ECO7 non-normative. | SDK Kconfig/ROM; A26/A30 |
| ADR-D04 | Board identity and pin leases explicit; DEV-01 prior candidates, DEV-02 no GPIO until verified. No flash/strap/USB/JTAG collisions. | A01/A29 |
| ADR-D05 | One-lane non-DMA RMT candidate both; ESP32 64-word blocks (candidate), bounded refill. Dedicated SPI-DMA experimental alternative; no I2S LED parallel consuming mic peripheral. GDMA presence not RMT DMA. | A02/A25 |
| ADR-D06 | Single StateOwner; render/output and AudioOwner leases; immutable snapshots, bounded queue and quiesce ACK. Portable no mandatory core affinity; extra core optional measured optimization, no core1 hardcoding. | A08/A25 |
| ADR-D07 | Shared audio contract, fixed-point DSP + ESP-DSP selected subject to backend qualification, Q15 initial candidate; float/fixed oracle equivalence, same feature schema/quality, no artificial catalogue difference. Actual backend/CPU measured. | 18 host model cases; A04/A05 |
| ADR-D08 | Linear RGB16 composition 1D, RGB8 double output buffer, LUT; calibrated final code current cap, no frame allocation or per-pixel OKLab. | A03/A14/A21 |
| ADR-D09 | Common 4MiB candidate, two 1792KiB signed A/B slots, active esp32 boot offset 0x1000 candidate, no factory third slot, local eligible recovery. Reject larger-flash requirement. | A09/A10/A30 |
| ADR-D10 | Identical compressed local UI assets, streaming/bounded transport, one preview subscriber initial both, TLS trust bootstrap gate, no plaintext admin. | A07/A11/A15/A28 |
| ADR-D11 | Capability-specific allocations; 40KiB free post-peak/24KiB largest initial common; DMA margin/stack; optional QoS bounded and visible, no feature removal by chip name. Flash maintenance quiesces unqualified timing path. | A25 |
| ADR-D12 | Local opt-in capture, no raw PCM export/log, actual stop/delete ACK, invalid/stale features never reused; hardware OFF not same as boolean. | A06 |
| ADR-D13 | P0/P1/P2 development phases common to both, bounded playlist F51 P1, safe import/integrations gated; no board-based SKU. | A16/A18/A28 |
| ADR-D14 | Per-device backup/target/revision/profile manifest, signed OTA mismatch reject; no automatic eFuse/flash/erase; isolated private backups. | A10/A29/A30 |
| ADR-D15 | WLED user-reported working is matched reference not proof; A27 on each board before final quality acceptance; no superiority marketing until measured. | Test plan |
| ADR-D16 | Active-target CI and both independent physical gates; failure on either means shared feature not complete. No invented PASS or safety waivers. | A26/A28/A30 |

## Primary evidence and known limits
- [ESP-IDF pinned 880a203](https://github.com/espressif/esp-idf/tree/880a203ae603d08a94d06aa01e0d6761958e5e9e): C3 [soc_caps.h](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/soc/esp32c3/include/soc/soc_caps.h#L132-L260), RMT [rmt_tx.c](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_rmt/src/rmt_tx.c#L103-L154), [I2S common](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_driver_i2s/i2s_common.c), [C3 Kconfig](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_hw_support/port/esp32c3/Kconfig.hw_support#L1-L56), [ROM linkage](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/esp_rom/CMakeLists.txt#L287-L299), [boot offsets](https://github.com/espressif/esp-idf/blob/880a203ae603d08a94d06aa01e0d6761958e5e9e/components/bootloader/Kconfig.projbuild#L7-L14). Source reviewed for particular decisions, not compiled; no universal compatibility claim.
- [ESP32-C3 datasheet](https://www.espressif.com/sites/default/files/documentation/esp32-c3_datasheet_en.pdf) variant table: FH4AZ listed v0.4, FH4X v1.1. Text retrieval v2.5 and page render v2.4; same relevant table. AZ string alone does not identify the commercial part. Keep electronic revision reported, require raw device evidence. [C3 errata](https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32c3/index.html). AR2024-009 index describes ROM changes/old binary issue; full advisory access failed, do not claim complete review. Pinned Kconfig/ROM evidence separate. 
- [WLED pinned source](https://github.com/wled/WLED/tree/29b389df1c1aaec6ff53aea742d17063b985906c) supports specific driver/task/FFT/heap observations in test plan. No copied implementation or measured advantage.
- Remaining exact strip/mic lot, electrical ratings, independently qualified ESP32 board identities and image header, both actual heap/size/timing, TLS trust, security provisioning, SDK/third-party license/advisory/actual builds and tests open. No C3 physical pin assumption. No target result implied by source or model. See [risk register](RISK_REGISTER.md).

[ADR 0001 LMA 2.0/HA P0](../adr/0001-lma2-modular-architecture-ha-p0.md) extends V5. 15 groups, 32-edge graph, state/ownership/resource contracts, P0 MQTT opt-in.

[ADR 0002 — C++20 + Native ESP-IDF](../adr/0002-cpp20-native-esp-idf.md) and [technology policy](../architecture/TECHNOLOGY_STACK.md) refine ADR-D03/D07 without changing scope or claiming a selected SDK patch/build or qualified DSP backend.

[ADR 0003](../adr/0003-sdk6-toolchain-qualification.md) updates SDK candidate priority, not existing C++20 or hardware constraints. [Qualification](../architecture/TOOLCHAIN_QUALIFICATION.md) verifies v6.1.1 upstream C3 min101/ECO7 source and toolchain manifest; actual artifact still NOT RUN.
