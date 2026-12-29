# ADR 0002 — Modern C++20 + Native ESP-IDF

Date: 2026-12-13. Status: **Accepted by owner — design decision**. Implementation and target qualification NOT RUN. Refines ADR-D03/D07 and [ADR 0001](0001-lma2-modular-architecture-ha-p0.md).

## Context
Two equal 4 MiB platforms (ESP32 Xtensa LX6 and ESP32-C3 RV32 single-core without hardware FPU), WS2812B 1D, INMP441, offline-first, identical user feature contracts and LMA modularity. Need predictable resource ownership, mature native RMT/I2S/Wi-Fi/OTA drivers, small runtime and maintainable one-source firmware.

## Decision
Modern **C++20 + Native ESP-IDF** for first-party product firmware and portable host core. Native C driver APIs and small C adapters at low-level boundaries, FreeRTOS, CMake; optimized C++ effects, fixed-point math + ESP-DSP with actual backend qualification; HTML5/CSS/Vanilla JavaScript for embedded UI. Exceptions and RTTI disabled, bounded dynamic allocation, RAII and explicit Rust-inspired ownership/lifetime discipline. [Normative technology and coding policy](../architecture/TECHNOLOGY_STACK.md).

## Alternatives and rationale
| Criterion | C++20 + IDF | Rust + IDF | Rust no_std |
|---|---|---|---|
| CPU/RAM optimization potential | High | High | High |
| Flash | Optimize/measure | Optimize/measure | Optimize/measure |
| Memory safety | Manual discipline plus tools | Strong safe-Rust guarantees, unsafe/FFI boundaries remain | Same |
| Driver integration | Direct native SDK C API | Additional bindings/runtime/toolchain integration | Driver/target-dependent |
| Dual-platform engineering risk | Owner judges lower for this project | Additional integration risk | Higher driver/integration risk in current scope |

Qualitative owner engineering assessment, not comparative benchmarks. Rust is not rejected for poor performance; selected direction reduces integration complexity and perceived delivery risk. Arduino framework not selected; native ESP-IDF provides explicit driver/task/resource control. No claim C++ inherently smaller/faster, or Rust memory-safety guarantees reproduced by C++. Language/toolchain changes need ADR and owner approval, measured impact on both targets.

## Consequences and acceptance
ESP-IDF v5.5.6 remains a research anchor, not final release lock. Vendor docs default GNU C++23; explicitly select C++20 for first-party components, verify effective flags, no global vendor-language override. ESP-DSP version and actual implementation path/normalization/CPU/RAM/flash/license to qualify; no C3 optimization assumed. A05/A25/A26/A28/A30 and all previous gates retained. No new hardware, scope or feature phase. No production code, build, flash, eFuse or release authorized by this record.