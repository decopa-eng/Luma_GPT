# Home Assistant entegrasyon mimarisi

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

F21 **P0 mandatory product support, optional activation**: MQTT Discovery + MQTT Light JSON schema; broker configured by user, no custom HA YAML/Python required for discovery. HA/broker/internet failure cannot disable local core. Same entities/semantics both targets. Native direct HA P2, optional limited WLED API adapter P1, no impersonation. Matter deferred; Thread/Zigbee outside scope. Luma Connect adapter only, no HA logic in render.

| Entity | Capability | Phase |
|---|---|---|
| light | ON/OFF, brightness, RGB, effect | P0 |
| select | preset | P0 |
| number | speed, energy, transition setting | P1 |
| select | palette | P1 |
| switch | audio-reactive request only, local consent veto | P1 |
| light | selected stable 1D segments | P1 |
| sensor | RSSI, uptime, firmware info, FPS/heap default disabled, estimated power labeled estimate | P1 |
| binary_sensor | fault | P1 |
| update/button | signed OTA, restart; explicit separate admin scope | P1 |

Transition only if supported/bounded, no flash advertised. No entity per every effect parameter; detailed UI in Studio. Device stable persisted random unique ID independent of IP/SSID/name, unique entity roles, stable segment IDs; canonical effect names from registry; localized display names separate, alias/migration. Shared device identifiers, user rename safe, multi-device collision tests. Factory reset/clone explicit identity and cleanup policy; broker offline cleanup pending and admin procedure. LWT offline and online after valid state/subscription; HA birth re-publish with jitter; state authoritative, nonoptimistic, requested/effective distinct, no optical claim. HA can't bypass privacy/mute or admin. P2 native integration tree integrations/home_assistant/custom_components/luma/{manifest.json,config_flow.py,__init__.py,light.py,sensor.py,select.py,number.py,diagnostics.py,translations/}, tests. mDNS discovery with verified trust, config flow/re-auth, local push/bounded subscriptions, redacted diagnostics. Core acceptance external not promised. MQTT/native exposure mutually selected for same logical entities; migration cleanup and user automation continuity tested, no promise HA entity_id unchanged across platforms. Pin supported HA and broker versions before claims. [MQTT Light](https://www.home-assistant.io/integrations/light.mqtt/), [MQTT Discovery](https://www.home-assistant.io/integrations/mqtt/) rechecked 2026-12-13; [contributor docs](https://developers.home-assistant.io/), [WLED](https://www.home-assistant.io/integrations/wled/), [38–47 §41](../research/38-47-network-automation-integrations.md). No HA device test.

P0 Light discovery explicitly sets transition=false (official schema defaults true); do not advertise unsupported modes. P0 MQTT Select uses stable wire tokens with reserved Manual, not mutable names; selection never silently energizes an off strip. [Operational contracts](OPERATIONAL_CONTRACTS.md) and [MQTT protocol](MQTT_PROTOCOL.md) define authority, replay limitations, identity and select semantics. HA26–34 expand negative tests; all remain NOT RUN.
