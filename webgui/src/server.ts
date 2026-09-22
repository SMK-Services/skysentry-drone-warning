// SKYSENTRY dashboard server.
//
// Pure TypeScript (Node). Bridges the local mosquitto broker to a browser SPA
// over WebSockets:
//   - subscribes to sky/status/#, sky/telemetry/#, sky/alert, sky/incident
//   - serves the static dashboard from ../public
//   - proxies "arm/disarm" and "ping" commands to sky/cmd/<id>/...
//
// Config via env:  SKY_BROKER (default mqtt://127.0.0.1:1883),
//                  SKY_USER, SKY_PASS, SKY_HOST, SKY_PORT.
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import { extname, join, normalize } from "node:path";
import { fileURLToPath } from "node:url";
import { dirname } from "node:path";
import mqtt from "mqtt";
import { WebSocketServer, WebSocket as WSWebSocket } from "ws";

const __dirname = dirname(fileURLToPath(import.meta.url));
const PUBLIC_DIR = normalize(join(__dirname, "..", "public"));
const BROKER = process.env.SKY_BROKER ?? "mqtt://127.0.0.1:1883";
const SKY_USER = process.env.SKY_USER ?? "";
const SKY_PASS = process.env.SKY_PASS ?? "";
const HOST = process.env.SKY_HOST ?? "0.0.0.0";
const PORT = Number(process.env.SKY_PORT ?? 8080);

// --- state forwarded to browsers ---
interface SensorPoint {
  ts: number;
  value: number;
}
interface NodeSnapshot {
  id: string;
  name?: string;
  kind?: string;
  fw?: string;
  rssi?: number;
  lastSeen?: number;
  online: boolean;
  sensors: Record<string, number>;
  history: Record<string, SensorPoint[]>;
}
interface Alert {
  ts: number;
  severity: string;
  threat: number;
  confidence: number;
  bearingDeg?: number;
  msg?: string;
  sources?: string[];
}

const nodes = new Map<string, NodeSnapshot>();
const alerts: Alert[] = [];
const MAX_HISTORY = 300;
const MAX_ALERTS = 300;

function seedNode(id: string): NodeSnapshot {
  const n: NodeSnapshot = {
    id,
    online: false,
    sensors: {},
    history: {},
  };
  nodes.set(id, n);
  return n;
}

function pushHistory(n: NodeSnapshot, key: string, ts: number, value: number) {
  (n.history[key] ??= []).push({ ts, value });
  if (n.history[key].length > MAX_HISTORY) {
    n.history[key].shift();
  }
}

// --- MQTT ingest ---
const client = mqtt.connect(BROKER, {
  username: SKY_USER || undefined,
  password: SKY_PASS || undefined,
  clientId: "skysentry-webgui",
  clean: true,
});

client.on("connect", () => {
  client.subscribe(["sky/status/#", "sky/telemetry/#", "sky/alert", "sky/incident"]);
  console.log(`[webgui] connected to ${BROKER}`);
});

client.on("message", (topic, payload) => {
  const text = payload.toString();
  let data: any;
  try {
    data = JSON.parse(text);
  } catch {
    return;
  }
  const ts = Math.floor(Date.now() / 1000);

  if (topic.startsWith("sky/status/")) {
    const id = topic.split("/").pop() ?? "?";
    const n = nodes.get(id) ?? seedNode(id);
    n.online = true;
    n.lastSeen = ts;
    if (data.name) n.name = data.name;
    if (data.kind) n.kind = data.kind;
    if (data.fw) n.fw = data.fw;
    if (typeof data.rssi === "number") {
      n.rssi = data.rssi;
      pushHistory(n, "rssi", ts, data.rssi);
    }
    broadcast("node", { ...n, id });
  } else if (topic.startsWith("sky/telemetry/")) {
    const id = topic.split("/").pop() ?? "?";
    const n = nodes.get(id) ?? seedNode(id);
    n.online = true;
    n.lastSeen = ts;
    for (const s of data.sensors ?? []) {
      const key: string = s.sensor_id;
      n.sensors[key] = Number(s.value);
      pushHistory(n, key, ts, Number(s.value));
    }
    if (typeof data.rssi === "number") n.rssi = data.rssi;
    broadcast("telemetry", { id, sensors: n.sensors, rssi: n.rssi });
  } else if (topic === "sky/alert" || topic === "sky/incident") {
    const a: Alert = {
      ts: data.ts ?? ts,
      severity: data.severity ?? "info",
      threat: data.threat ?? 0,
      confidence: data.confidence ?? 0,
      bearingDeg: data.bearing_deg,
      msg: data.msg,
      sources: data.sources,
    };
    alerts.push(a);
    if (alerts.length > MAX_ALERTS) alerts.shift();
    broadcast("alert", a);
  }
});

function pruneOffline() {
  const now = Math.floor(Date.now() / 1000);
  for (const [id, n] of nodes) {
    const gone = n.lastSeen !== undefined && now - n.lastSeen > 30;
    if (gone !== !n.online) {
      n.online = !gone;
      broadcast("node", { ...n, id });
    }
  }
}
setInterval(pruneOffline, 5000);

// --- websocket bridges + http static ---
const server = createServer(async (req, res) => {
  const url = new URL(req.url ?? "/", `http://${req.headers.host}`);
  let path = decodeURIComponent(url.pathname);
  if (path === "/") path = "/index.html";
  const filePath = normalize(join(PUBLIC_DIR, path));
  if (!filePath.startsWith(PUBLIC_DIR)) {
    res.writeHead(403);
    res.end("forbidden");
    return;
  }
  try {
    const buf = await readFile(filePath);
    const type =
      {
        ".html": "text/html",
        ".js": "application/javascript",
        ".css": "text/css",
        ".json": "application/json",
        ".svg": "image/svg+xml",
      }[extname(filePath)] ?? "application/octet-stream";
    res.writeHead(200, { "content-type": type });
    res.end(buf);
  } catch {
    res.writeHead(404);
    res.end("not found");
  }
});

const wss = new WebSocketServer({ server });
const clients = new Set<WSWebSocket>();
function broadcast(type: string, data: unknown) {
  const msg = JSON.stringify({ t: type, d: data });
  for (const c of clients) {
    if (c.readyState === 1) c.send(msg);
  }
}

wss.on("connection", (ws) => {
  clients.add(ws);
  // initial snapshot
  ws.send(
    JSON.stringify({
      t: "snapshot",
      d: {
        nodes: [...nodes.values()],
        alerts: alerts.slice(-50),
        now: Date.now(),
      },
    })
  );
  ws.on("message", (raw) => {
    let msg: any;
    try {
      msg = JSON.parse(raw.toString());
    } catch {
      return;
    }
    if (!msg) return;
    if (msg.cmd === "ping" && typeof msg.id === "string") {
      client.publish(`sky/cmd/${msg.id}/status`, "{}");
    }
    if (msg.cmd === "identify" && typeof msg.id === "string") {
      client.publish(`sky/cmd/${msg.id}/identify`, "{}");
    }
  });
  ws.on("close", () => clients.delete(ws));
});

server.listen(PORT, HOST, () => {
  console.log(`[webgui] dashboard on http://${HOST}:${PORT}`);
});
