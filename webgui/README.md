# SKYSENTRY Web GUI (TypeScript)

Live dashboard: radar/bearing view, node list, telemetry, incident/alert feed.
Pure TypeScript — **no Python** anywhere in this repo.

## Run (Linux Mint / Pi)

```bash
npm install
npm run build            # tsc -> dist/
SKY_BROKER=mqtt://127.0.0.1:1883 \
SKY_USER=skynode SKY_PASS=... \
npm start                # http://<host>:8080
```

For dev with auto-reload: `npm run dev` (uses `tsx`).

## Env

| var | default | meaning |
|-----|---------|---------|
| `SKY_BROKER` | `mqtt://127.0.0.1:1883` | mosquitto URI |
| `SKY_USER` / `SKY_PASS` | unset | broker auth |
| `SKY_HOST` | `0.0.0.0` | bind address |
| `SKY_PORT` | `8080` | HTTP + WS port |

## What it listens to

- `sky/status/#` — node heartbeats → node list, online/offline
- `sky/telemetry/#` — sensor feed → sparklines + live values
- `sky/alert` / `sky/incident` — triaged alerts → incident feed + threat ring
- outbound: `sky/cmd/<id>/status`/`identify` (ping/identify buttons)

`public/index.html` + `public/app.js` are the SPA (plain JS, no build step).
