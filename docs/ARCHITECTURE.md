# SKYSENTRY — Architecture

> Passive drone early-warning system built from **nothing but WiFi-enabled
> dev boards**: two ESP32 devkits, a Raspberry Pi 5, and a micro:bit v2.
> No camera, no SDR, no GPS, no cloud. Instead: **multi-modal sensor fusion**
> of acoustics + RF sniffing + a handheld vibration/mic probe, fused on the Pi
> into **bearing, distance and threat triage**, with **legal** countermeasures
> (siren/strobe/warning + evidence audit), never RF jamming.

## Why this is not "yet another GitHub drone detector"

| Most drone-detection repos            | SKYSENTRY                                    |
|--------------------------------------|----------------------------------------------|
| Need an RTL-SDR + antennas           | Passive **ESP32 promiscuous-mode WiFi scan** only |
| Need a drone-aircraft audio dataset  | **Band-power** of rotor whine (100–600 Hz), no ML dataset |
| Need a camera (AI)                   | ESP32 **WROOM devkits** — no camera required |
| Ship "deauth/jam" jank               | **Legal deterrence**: siren/strobe + operator warning + audit trail |
| Single sensor                        | **Two-node RSSI/bearing array** from cheap nodes |

## Hardware mapping

| Node            | Board          | Sensor                                      | Role |
|-----------------|----------------|---------------------------------------------|------|
| `esp32-acoustic`| ESP32 WROOM #1 | electret mic (MAX4466/MAX9814) on ADC       | rotor-whine band-power + loudness |
| `esp32-sniffer` | ESP32 WROOM #2 | **promiscuous-mode WiFi** (monitor sniff)   | controller-RF presence, packet rate, RSSI |
| `sky-pi`        | Raspberry Pi 5 | — (fuses everything)                        | fusion + triage + alerts + dashboard |
| `microbit-handheld`| micro:bit v2  | accelerometer (vibration), mic, light, radio| roaming "drone buzz" probe + perimeter alert |

## Logical data flow

```
 [mic] ESP32-acoustic             [WiFi RX] ESP32-sniffer
   │ band_power/var/peak               │ pkt_rate/rssi/beacons
   └─────────┬─────────────────────────┴─── suit, published to broker
              ▼
        MQTT broker (mosquitto on Pi)
              │
              ▼
        rpi-core (C++)
   ┌───────────────────────────┐
   │ fusion_engine             │  RSSI(2 nodes) → bearing ∈ [0,360)
   │   - aging per sensor      │  TDOA(Δ arrival) → coarse range
   │   - novelty (2-sensor     │  fused score = α·acoustic + β·rf + γ·vib
   │      agreement)           │  → threat ∈ [0,1]
   └───────────┬───────────────┘
               ▼
        triage_engine
   id→ severity (info/advisory/warning/critical), one-shot msgs,
   cooldowns per rule (derived from policy engine of W-TSN)
               │
               ▼
        actor bus → record(db+log) | alarm(siren/strobe) | telegram/webhook
               │
               ▼
        webgui (TypeScript + mqtt.js)
   radar/bearing view, live telemetry, incident table, arming switch
```

## Unique & defensible by design

1. **Two-node bearing array from dev kits.** Two cheap Wi-Fi radios at known
   positions give a bearing estimate (RSSI ratio / TDOA). No SDR hardware, no
   directional antennas.
2. **No ML dataset required.** Rotor whine band-power + RF packet-rate
   baselines are tuned with live thresholds (config), not trained on a corpus.
3. **Zero cloud.** All inference and storage stays on the Pi.
4. **Legal-by-default.** "Shutdown" = siren/strobe deterrent + operator
   warning + incident evidence log. No deauth/jam code anywhere.
5. **Handheld probe role for micro:bit.** Accelerometer-as-vibration-pickup +
   mic + light in one pocket-sized perimiter/patrol device.

## Stack

- **ESP32 firmware** — C / ESP-IDF v5.x (reuses `shared/` provisioning/OTA).
- **rpi-core** — C++20, CMake, `libmosquitto`, SQLite3. Headless `sky-core`
  binary.
- **webgui** — TypeScript + Node (`mqtt.js`, `ws`), no Python.
- **microbit-handheld** — MakeCode TypeScript (`*.ts`).

## Reuse from `wireless-tsn-configurator`

| Former component                          | SKYSENTRY counterpart |
|-------------------------------------------|------------------------|
| MQTT topic/command layout (`tsn/…`)       | `sky/…` namespace (same shape) |
| Policy engine (rules + cooldowns + source)| triage_engine |
| C11 MVC core (SQLite)                      | C++ rpi-core |
| Web GUI SPA (stdlib python)               | TypeScript SPA |
| micro:bit UART + CRC link                 | microbit-handheld radio/UART |
| `wtsn_prov` zero-touch portal             | copied + renamed component |
| `wtsn_ota` CRC-verified OTA               | copied + renamed component |

## Roadmap (milestones)

> Status: M1–M5 are scaffolded in this repo and awaiting hardware testing;
> M6 (CI + deployment polish) is next.

1. **M1** — `esp32-acoustic`: ADC capture → band-power → `sky/telemetry`.
2. **M2** — `esp32-sniffer`: promiscuous scan → pkt_rate/rssi → telemetry.
3. **M3** — `rpi-core` fusion + triage + record actor + SQLite.
4. **M4** — webgui dashboard (radar, live strips, incident table).
5. **M5** — micro:bit handheld probe + alarm/siren actor + Telegram/webhook.
6. **M6** — OTA, provisioning polish, deployment scripts, CI.

## Security & privacy notes

- Broker auth + optional TLS everywhere (`SKY_USER`/`SKY_PASS`, TLS CA).
- Actor secrets (Telegram token, webhook keys) live only in `/etc/skysentry/env`
  (0600) — never in the repo.
- The `siren` actor has a hard `max_duration_s` cap so a stuck alert can't
  leave the siren running.
- Promiscuous sniffing only logs **packet counts + RSSI**, not payloads.
