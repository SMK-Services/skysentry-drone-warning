# SKYSENTRY

> **Passive drone early-warning & legal-countermeasure mesh** built entirely
> from WiFi-enabled dev boards you already own — two ESP32 devkits, a
> Raspberry Pi 5, and a micro:bit v2. No SDR, no camera, no ML dataset,
> no cloud.

Multi-modal fusion of **acoustic rotor-whine**, **passive RF controller
sniffing**, and a **handheld micro:bit probe** (accelerometer-as-vibration
pickup + onboard mic) into **bearing / distance / threat triage** — with
legal deterrence (siren/strobe/operator warning + evidence audit trail),
never RF jamming.

## Why unique

- Two cheap WiFi radios form a **bearing/RSSI array** from dev kits.
- Rotor-whine **band power** instead of requiring an audio ML dataset.
- Passive **promiscuous-mode WiFi** instead of an RTL-SDR.
- **Legal-by-default** countermeasures only; deauth/jam is banned.
- Everything local; dashboard written in **TypeScript** (no Python).

## Stack (no Python anywhere)

- **ESP32 firmware** — C / ESP-IDF v5.x (`esp32-acoustic`, `esp32-sniffer`)
- **rpi-core** — C++20 / CMake / libmosquitto / SQLite — the fusion + triage + alert bus
- **webgui** — TypeScript / Node (mqtt.js + ws) SPA dashboard
- **microbit-handheld** — MakeCode TypeScript

## Repo layout

```
esp32-acoustic/    ESP32 #1 firmware (C, ESP-IDF): electret mic -> band power -> MQTT
esp32-sniffer/     ESP32 #2 firmware (C, ESP-IDF): promiscuous WiFi -> pkt_rate/rssi -> MQTT
rpi-core/          Raspberry Pi/Linux Mint fusion+triage (C++20, CMake, libmosquitto, SQLite)
webgui/            Dashboard (TypeScript + Node + mqtt.js), radar/bearing view
microbit-handheld/ micro:bit v2 probe (MakeCode TypeScript): vib/mic probe, radio alerts
shared/            ESP-IDF components: provisioning portal + wifi boot + version
docs/              ARCHITECTURE, PROTOCOL, DEPLOY (-LINUX-MINT)
```

## Quick start (hardware)

1. Flash `esp32-acoustic` and `esp32-sniffer` (ESP-IDF v5.x), provide WiFi +
   broker via the `WTSN-Setup` SoftAP portal on first boot.
2. On the Pi: start mosquitto, build `rpi-core`, run `sky-core`.
3. `npm start` in `webgui/` → open http://<pi>:8080.
4. Flash `microbit-handheld` for the patrol indicator.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design and
[docs/DEPLOY.md](docs/DEPLOY.md) for full setup.

## License

MIT
