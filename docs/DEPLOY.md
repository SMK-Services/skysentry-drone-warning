# SKYSENTRY — Deployment

> Running on Linux Mint / Raspberry Pi OS? See
> [DEPLOY-LINUX-MINT.md](DEPLOY-LINUX-MINT.md) for the quick, Mint-specific
> path. This file is the general overview.

Everything runs on the Pi: MQTT broker, fusion core, alerters, web GUI.

## 1. Dependencies

```console
sudo apt update
sudo apt install -y build-essential cmake ninja-build \
  libmosquitto-dev mosquitto libsqlite3-dev sqlite3 \
  libssl-dev nodejs npm
```

## 2. Broker

```console
# mosquitto.conf: listener 1883 on 0.0.0.0, allow_anonymous false
# create a broker user for the nodes + services:
sudo mosquitto_passwd -c /etc/mosquitto/passwd skynode
```

## 3. rpi-core (C++)

```console
cmake -S rpi-core -B rpi-core/build -DCMAKE_BUILD_TYPE=Release
cmake --build rpi-core/build -j$(nproc)
sudo install -m 0755 rpi-core/build/sky-core /usr/local/bin/skysentry
```

Config lives in `/etc/skysentry/skysentry.json` (sensor thresholds,
cooldowns, per-rule toggles). Secrets in `/etc/skysentry/env` (0600):
`SKY_BROKER`, `SKY_USER`, `SKY_PASS`, `SKY_TG_TOKEN`, `SKY_TG_CHAT`,
`SKY_WEBHOOK_URL`.

systemd units in `rpi-core/systemd/`:
- `sky-core.service` — fusion/triage/bus
- `sky-webgui.service` — dashboard (npm start)

```console
sudo cp rpi-core/systemd/sky-*.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now sky-core sky-webgui
```

## 4. ESP32 nodes

Build with ESP-IDF v5.x (same workflow as wireless-tsn-configurator):

```console
idf.py -C esp32-acoustic build flash -p /dev/ttyUSB0 monitor
idf.py -C esp32-sniffer build flash -p /dev/ttyUSB1 monitor
```

First boot starts the `WTSN-Setup-<id>` SoftAP portal at `http://192.168.4.1/`
— enter WiFi creds + broker address once, done. OTA is CRC-verified via
`sky/cmd/<id>/ota`.

## 5. micro:bit handset

Flash `microbit-handheld/main.ts` via MakeCode (TypeScript). It reports its
probe readings over radio to the Pi's USB-nRF gateway or a nearby ESP32
(see `microbit-handheld/README.md`).

## 6. Dashboard

```console
cd webgui
npm install
npm run build && npm start     # http://<pi>:8080
```
