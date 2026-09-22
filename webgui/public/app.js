// SKYSENTRY dashboard client.
// Plain JS (no build step) speaking to the TS server over WebSockets.
const wsProto = location.protocol === "https:" ? "wss" : "ws";
const ws = new WebSocket(`${wsProto}://${location.host}`);

const $ = (id) => document.getElementById(id);

let nodes = new Map();
let alerts = [];

function sevClass(sev) {
  return ["info", "advisory", "warning", "critical"].includes(sev) ? sev : "info";
}

function renderNodes() {
  const box = $("nodes");
  box.innerHTML = "";
  for (const n of nodes.values()) {
    const el = document.createElement("div");
    el.className = "node" + (n.online ? " on" : "");
    const sensors = Object.entries(n.sensors)
      .slice(0, 4)
      .map(([k, v]) => `<span>${k} <b>${fmt(v)}</b></span>`)
      .join(" · ");
    el.innerHTML = `
      <span class="kind">${esc(n.name ?? n.id)}</span>
      <span class="sub">${esc(n.kind ?? "")}${n.rssi != null ? ` · RSSI ${n.rssi}` : ""}${n.online ? "" : " · offline"}</span>
      <div class="sensors">${sensors}</div>`;
    box.appendChild(el);
  }
  if (!nodes.size) box.innerHTML = '<div class="fade">no nodes yet — flash the ESP32s</div>';
}

function renderAlerts() {
  const box = $("alerts");
  box.innerHTML = "";
  for (const a of alerts.slice(-40).reverse()) {
    const el = document.createElement("div");
    el.className = "alert " + sevClass(a.severity);
    el.innerHTML = `<span class="sev ${sevClass(a.severity)}">${esc(a.severity)}</span>
      <span><b>${fmt(a.threat)}</b> · conf ${fmt(a.confidence)}${a.bearingDeg != null ? ` · ${Math.round(a.bearingDeg)}°` : ""}</span>
      <span class="fade">${esc(a.msg ?? "")}</span>
      <span class="fade right">${timeStr(a.ts)}</span>`;
    box.appendChild(el);
  }
}

function renderThreat(alert) {
  const score = alert?.threat ?? 0;
  $("fused-score").textContent = score.toFixed(2);
  $("conf-score").textContent = (alert?.confidence ?? 0).toFixed(2);
  $("bearing-deg").textContent = alert?.bearingDeg != null ? Math.round(alert.bearingDeg) + "°" : "—";
  $("sources").textContent = alert?.sources?.length ? alert.sources.join(", ") : "—";
  const level = score > 0.7 ? "HIGH" : score > 0.35 ? "MED" : "LOW";
  const label = $("threat-label");
  label.textContent = level;
  label.className = "threat " + level;
  const ring = $("threat-ring");
  const size = 24 + score * 260;
  ring.style.width = size + "px";
  ring.style.height = size + "px";
  if (alert?.bearingDeg != null) {
    const line = document.querySelector("#bearing-line .line");
    line.style.transform = `rotate(${alert.bearingDeg}deg)`;
  }
}

function fmt(v) {
  const n = Number(v);
  if (Number.isInteger(n)) return String(n);
  if (Math.abs(n) < 1000) return n.toFixed(2);
  return n.toExponential(1);
}
function esc(s) {
  return String(s).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
}
function timeStr(ts) {
  const d = new Date(ts * 1000);
  return d.toLocaleTimeString();
}

function setConn(ok) {
  $("conn").classList.toggle("on", ok);
  $("conn-txt").textContent = ok ? "live" : "offline";
}

ws.onopen = () => setConn(true);
ws.onclose = () => setConn(false);

ws.onmessage = (e) => {
  let msg;
  try { msg = JSON.parse(e.data); } catch { return; }
  switch (msg.t) {
    case "snapshot":
      nodes = new Map(msg.d.nodes.map((n) => [n.id, n]));
      alerts = msg.d.alerts ?? [];
      renderNodes();
      renderAlerts();
      break;
    case "node":
      nodes.set(msg.d.id, { ...(nodes.get(msg.d.id) ?? {}), ...msg.d });
      renderNodes();
      break;
    case "telemetry": {
      const n = nodes.get(msg.d.id);
      if (n) { n.sensors = msg.d.sensors; n.rssi = msg.d.rssi; renderNodes(); }
      break;
    }
    case "alert":
      alerts.push(msg.d);
      if (alerts.length > 300) alerts.shift();
      renderAlerts();
      renderThreat(msg.d);
      break;
  }
};
