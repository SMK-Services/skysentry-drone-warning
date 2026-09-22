# SKYSENTRY on Linux Mint — quick start

Everything is designed to run on **Linux Mint (Ubuntu-based)** on your
Raspberry Pi 5 (or any x86_64 Linux box for dev).

No Python anywhere: ESP32 = C/ESP-IDF, rpi-core = C++20/CMake, webgui =
TypeScript/Node, micro:bit = MakeCode TypeScript.

## 1. Dependencies (one-time)

```bash
sudo apt update
sudo apt install -y build-essential cmake ninja-build \
  libmosquitto-dev mosquitto libsqlite3-dev sqlite3 \
  nodejs npm pkg-config git mosquitto-clients
```

## 2. Broker

```bash
# /etc/mosquitto/mosquitto.conf
listener 1883 0.0.0.0
allow_anonymous false
password_file /etc/mosquitto/passwd

sudo mosquitto_passwd -c /etc/mosquitto/passwd skynode
sudo systemctl restart mosquitto
```

## 3. rpi-core (fusion + triage + alert bus)

```bash
cd rpi-core
./build.sh            # produces build/sky-core + build/sky-tests
./build/sky-tests     # self-test

# config + secrets
sudo mkdir -p /etc/skysentry
sudo cp skysentry.json.example /etc/skysentry/skysentry.json
sudo cp systemd/sky-core.service /etc/systemd/system/
sudo systemctl daemon-reload && sudo systemctl enable --now sky-core
```

## 4. Web dashboard (TypeScript)

```bash
cd webgui
npm install
npm run build
SKY_BROKER=mqtt://127.0.0.1:1883 SKY_USER=skynode SKY_PASS=... npm start
# open http://<host>:8080
```

## 5. ESP32 nodes (needs ESP-IDF v5.x)

```bash
export IDF_PATH=~/esp/esp-idf
. $IDF_PATH/export.sh
idf.py -C esp32-acoustic build flash -p /dev/ttyUSB0 monitor
idf.py -C esp32-sniffer  build flash -p /dev/ttyUSB1 monitor
```

First boot opens the `WTSN-Setup-<id>` SoftAP portal at
`http://192.168.4.1/` — enter WiFi + broker URI once, done.

## 6. micro:bit

Flash `microbit-handheld/main.ts` via MakeCode. It publishes `s:<lvl>:<vib>:<sound>:<light>`
on radio group 77. (A small `rpi-radio-gateway` that bridges nRF24 radio →
MQTT is a follow-up; until then the handheld can report directly if the micro:bit
USB serial gateway is wired.)

## Logs / verify

```bash
journalctl -u sky-core -f
mosquitto_sub -h localhost -t 'sky/#' -u skynode -P '<pass>'   # watch everything
```
