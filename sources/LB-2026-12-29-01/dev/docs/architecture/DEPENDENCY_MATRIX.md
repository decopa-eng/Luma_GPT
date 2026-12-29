# Bağımlılık matrisi

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

A→B public direct build dependency; transitif private header erişimi yok. Runtime port wiring app'te. SDK external dependencies ayrı allowlist/ADR ile; owning platform/adapters only. [Machine policy](dependency-policy.json).

| Grup | İzin verilen doğrudan Luma bağımlılıkları |
|---|---|
| contracts | — |
| domain | contracts |
| effects | contracts, domain |
| audio_dsp | contracts, domain |
| render | contracts, domain, effects |
| control | contracts, domain |
| resources | contracts |
| lifecycle | contracts |
| storage | contracts |
| security | contracts |
| network | contracts |
| transport_adapters | contracts |
| platform | contracts |
| diagnostics | contracts |
| app | contracts, domain, effects, audio_dsp, render, control, resources, lifecycle, storage, security, network, transport_adapters, platform, diagnostics |

Bu tur DFS ile 15 düğüm, 32 kenar, DAG PASS; contracts→domain, domain→effects, render→app üç karşı örnek 3/3 döngü reddedildi. Gerçek CMake/source/CI test edilmedi.
