# SKYSENTRY rpi-core (C++)

Fusion + triage + alert bus for the SKYSENTRY drone early-warning system.
Written in C++20. No Python anywhere in this repo.

## Requirements (Linux Mint / Raspberry Pi OS)

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build \
  libmosquitto-dev mosquitto libsqlite3-dev sqlite3 pkg-config
```

## Build & test

```bash
./build.sh
./build/sky-tests          # logic self-tests (no broker needed)
```

## Configure

Copy `skysentry.json.example` to `/etc/skysentry/skysentry.json` (or a local
`skysentry.json`) and tune thresholds. Secrets go in `/etc/skysentry/env`
(0600): `SKY_BROKER`, `SKY_USER`, `SKY_PASS`, `SKY_TG_TOKEN`, `SKY_TG_CHAT`,
`SKY_WEBHOOK_URL`.

## Run

```bash
./run.sh                   # uses skysentry.json(.example) if present
# or directly:
./build/sky-core /etc/skysentry/skysentry.json
```

## Layout

```
include/skysentry/   public headers (json, config, fusion, triage, alert_bus, logging, mqtt_topics, ring_buffer)
src/                 implementation + main.cpp (MQTT+SQLite sinks)
tests/               self-tests (run with build/sky-tests)
systemd/             sky-core.service unit
build.sh / run.sh    convenience
```
