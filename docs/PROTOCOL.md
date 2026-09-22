# SKYSENTRY — MQTT/Telemetry Protocol

Single communication channel: **MQTT** over the Pi's mosquitto broker.
Topics live under the `sky/` namespace to stay cleanly apart from the older
`tsn/` (wireless-tsn-configurator) topics they were derived from.

## Topics

| Topic | Dir | Payload | Purpose |
|-------|-----|---------|---------|
| `sky/status/<id>` | in | JSON | heartbeat: `{id,name,kind,ip,fw,rssi,ts}` |
| `sky/discover` | in | JSON | on-connect announcement `{id,name,kind,ip,fw}` |
| `sky/telemetry/<id>` | in | JSON | sensor readings (see below) |
| `sky/sensors/<id>` | in | JSON | sensor feed consumed by the dashboard |
| `sky/cmd/<id>/<cmd>` | out | JSON | commands (`status`, `ping`, `identify`, `actor`, `ota`, `reset`) |
| `sky/ack/<id>` | out | JSON | reply `{id, ok, ip?}` |
| `sky/alert` | in | JSON | **triaged alert** emitted by `sky-core` for the actor bus |
| `sky/incident` | in | JSON | recorded incident copy (audit trail / GUI) |
| `sky/lwt/<id>` | in | retained | last-will → node marked offline |

## Telemetry payload (per node)

Common envelope:

```json
{
  "id": "esp32-acoustic",
  "name": "ear-1",
  "kind": "acoustic",
  "ts": 1710000000,
  "sensors": [
    {"sensor_id": "band_power", "value": 0.42, "unit": "a.u."},
    {"sensor_id": "loudness",   "value": 0.12, "unit": "a.u."},
    {"sensor_id": "peak",       "value": 0.61, "unit": "a.u."},
    {"sensor_id": "variance",   "value": 0.03, "unit": "a.u."}
  ]
}
```

Node-specific sensor ids:

| Node | sensor_id | meaning |
|------|-----------|---------|
| acoustic | `band_power` | rotor-whine **band power (100–600 Hz)** — the prime signal |
| acoustic | `loudness` | broadband ADC variance (ambient loudness) |
| acoustic | `peak` | max sample in window |
| acoustic | `variance` | sample variance over window |
| sniffer   | `pkt_rate` | frames/sec seen in monitor sweep |
| sniffer   | `beacons`  | distinct beacon SSIDs seen |
| sniffer   | `rssi`     | strongest observed RSSI (dBm) |
| sniffer   | `chan`     | channel of strongest signal |
| handheld  | `vib`      | accelerometer vibration energy (rolling) |
| handheld  | `mic`      | onboard mic level |
| handheld  | `light`    | onboard light level |
| handheld  | `btn`      | button event code |

## Alert payload (published to `sky/alert`)

```json
{
  "ts": 1710000050,
  "severity": "warning",
  "threat": 0.71,
  "confidence": 0.8,
  "bearing_deg": 340.5,
  "sources": ["esp32-acoustic", "esp32-sniffer"],
  "msg": "2-sensor agreement: rotor band + RF near",
  "rule": "r1: novel_2sensor"
}
```

Severities: `info` → `advisory` → `warning` → `critical`.

## Commands (out)

| Command | Payload | Effect |
|---------|---------|--------|
| `status` | `{}` | node replies on `sky/status/<id>` |
| `identify` | `{}` | node blinks LED / beeps (find the board) |
| `actor` | `{actor:"siren", on:true, duration_ms:30000, reason}` | driver legal countermeasure GPIOs |
| `ota` | `{url, size, crc32}` | CRC-verified OTA (reuse `shared/wtsn_ota`) |
| `reset` / `reboot` / `factory` | `{}` | node lifecycle |

## Sensory hints for `sky-core` fusion

- `esp32-acoustic` publishes once a second **with its own RSSI** (from the
  WiFi link) — because both ESP32s sit at known separations, the Pi uses the
  **RSSI difference** between them for coarse bearing.
- For TDOA (Δ frame-arrival) the two nodes share the same broker with known
  topological separation (~ meters). At M3 the bearing is RSSI-based; TDOA
  arrival-time is a stretch goal once both nodes sync against the Pi's time.
