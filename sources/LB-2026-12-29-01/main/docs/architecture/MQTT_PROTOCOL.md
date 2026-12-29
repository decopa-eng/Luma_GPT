# MQTT v1 protokolü

2026-12-13 · LMA 2.0 · Kullanıcı onaylı tasarım; uygulama/ürün doğrulaması NOT RUN. [Ana mimari indeks](README.md).

Synthetic demo01, real stable random ID validated; configurable discovery prefix default homeassistant.

| Topic | Retain / QoS candidate |
|---|---|
| luma/demo01/v1/light/set | false/1 |
| luma/demo01/v1/light/state | true/1 |
| luma/demo01/v1/preset/set | false/1 |
| luma/demo01/v1/preset/state | true/1 |
| luma/demo01/v1/availability | true/1 |
| luma/demo01/v1/diagnostics | false/0 |
| homeassistant/status | subscribe HA birth |
| homeassistant/light/luma-demo01/light/config | retained/1 candidate |
| homeassistant/select/luma-demo01/preset/config | retained/1 candidate |

Example discovery (not live schema-tested; omit prior unverified flash config key, reject flash commands):
```json
{
  "name": "LED Strip",
  "unique_id": "luma-demo01-light",
  "schema": "json",
  "command_topic": "luma/demo01/v1/light/set",
  "state_topic": "luma/demo01/v1/light/state",
  "availability_topic": "luma/demo01/v1/availability",
  "payload_available": "online",
  "payload_not_available": "offline",
  "brightness": true,
  "brightness_scale": 255,
  "supported_color_modes": [
    "rgb"
  ],
  "effect": true,
  "effect_list": [
    "Solid",
    "Aurora Borealis",
    "Living Ember",
    "Ocean Dynamics"
  ],
  "optimistic": false,
  "transition": false,
  "retain": false,
  "qos": 1,
  "device": {
    "identifiers": [
      "luma-demo01"
    ],
    "name": "Luma Controller",
    "manufacturer": "Luma",
    "model": "Luma ESP32"
  }
}
```
Command {"state":"ON","brightness":180,"effect":"Aurora Borealis"}. State {"state":"ON","brightness":180,"color_mode":"rgb","color":{"r":255,"g":80,"b":12},"effect":"Aurora Borealis"}. Actual committed/effective values, canonical names, RGB8; animating color means base configured color, not instantaneous pixel. Brightness 0=off, preserve last nonzero; contradictory commands explicit validation/OFF priority; HA partial payload semantics tested before freeze. Preset options stable and validated. 4096B/depth8/32 ops candidate for commands; check complete fragmented message size, discovery effect catalog measured separately; bounded streaming/build, no silent truncation. Standard HA messages lack unique requestId: absolute set is idempotent only for repeated same current state. An interleaved A→B→A replay cannot always be distinguished from legitimate A. No restart for unchanged state, no toggle. Native requestId/epoch optional scoped API.

Clean session/non-durable commands, MQTT5 expiry0 if supported; no retained commands, reject retained replay on subscription where visible. MQTT3.1.1 clears RETAIN on live delivery, so filtering alone insufficient: broker ACL/rules if supported, publisher retain=false, admin cleanup, no offline queued replay. QoS1 at-least-once not exactly-once. Delayed live commands without timestamp cannot always be detected, never override safety latch. Reconnect publish offline when connected, subscribe with retained/replay fence, obtain valid snapshot, publish discovery/state and wait for broker PUBACK before online; bounded retry+jitter and state coalesce, no command outbox replay. LWT retained offline, graceful offline, HA birth refresh, removed discovery empty retained message. Device availability not optical output proof. Never feed state into set. Outbox finite bytes/count/age; diag≤1Hz candidate, optional default off; no pixel/PCM streaming. Production TLS verify broker hostname/CA, no downgrade. Per-device ACL own /set and HA birth subscribe, own /state/availability/diag and approved discovery publish; HA inverse necessary scope only, no broad admin/#. [Official MQTT](https://www.home-assistant.io/integrations/mqtt/) and [Light](https://www.home-assistant.io/integrations/light.mqtt/).

## P0 preset discovery example
Synthetic values, no real device identifiers. Single component discovery on homeassistant/select/luma-demo01/preset/config (same device identity as light). HA options are strings; the stable wire tokens below are not mutable labels. Manual is reserved and represents no matching preset, including empty catalog. P0 selecting a preset while off does not turn on the strip.
```json
{
  "name": "Preset",
  "unique_id": "luma-demo01-preset",
  "command_topic": "luma/demo01/v1/preset/set",
  "state_topic": "luma/demo01/v1/preset/state",
  "availability_topic": "luma/demo01/v1/availability",
  "payload_available": "online",
  "payload_not_available": "offline",
  "options": [
    "Manual",
    "preset-0001",
    "preset-0002"
  ],
  "optimistic": false,
  "retain": false,
  "qos": 1,
  "device": {
    "identifiers": [
      "luma-demo01"
    ],
    "name": "Luma Controller",
    "manufacturer": "Luma",
    "model": "Luma ESP32"
  }
}
```
Raw UTF-8 command and state option, not a JSON object. Manual is a defined no-activation operation; clear association without changing applied scene. Native UI maps IDs to names. Renaming never changes the option token. On deletion update state to Manual and discovery options in a bounded sequence; HA transient UI behavior must be tested. HA source: [MQTT Select](https://www.home-assistant.io/integrations/select.mqtt/). 

Availability means integration ready; command subscription is disabled or fenced until initial publication succeeds. Broker may retain online if broker crashes before will publication; clean session alone doesn't establish freshness. Test abrupt disconnect, stale online, broker restart and explicit offline cleanup; no stale command may override protective latch. Use actual broker keepalive and version-specific expiry behavior, do not promise instant offline. P0 no transition or flash; HA JSON schema transition default true so explicit false in discovery. See [operational semantics](OPERATIONAL_CONTRACTS.md) and HA26–34.

SDK6 dependency note: ESP-MQTT is now managed espressif/mqtt; pin compatible source version/hash via Component Manager before build. cJSON (if selected) is espressif/cjson, not implicitly built-in; parser remains bounded and validated. Test MQTT TLS/HA and WebSocket handshake/lifecycle with pinned versions; no changes to HA wire contract or P0. [Qualification](../architecture/TOOLCHAIN_QUALIFICATION.md).
