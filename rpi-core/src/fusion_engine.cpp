// skysentry/fusion_engine.cpp
#include "skysentry/fusion_engine.hpp"

#include <algorithm>
#include <cmath>

#include "skysentry/logging.hpp"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace sky {

void FusionEngine::ingest(const std::string &nodeId, const Json &telem) {
  std::lock_guard<std::mutex> lk(mtx_);
  NodeState &n = nodes_[nodeId];
  n.id = nodeId;
  n.kind = telem.at("kind", Json(std::string("unknown"))).asStr();
  Sample s;
  s.ts = static_cast<double>(telem.at("ts", Json(int64_t{0})).asInt());
  s.rssi = telem.at("rssi", Json(-100.0)).asNumber();
  const Json::Array &sensors = telem.at("sensors", Json(Json::Array{})).asArray();
  for (const auto &m : sensors) {
    std::string id = m.at("sensor_id", Json(std::string{})).asStr();
    if (!id.empty())
      s.sensors[id] = m.at("value", Json(0.0)).asNumber();
  }
  n.latest = s;

  double a = 0.3;
  // On the first sample, seed the smoothers with the raw value instead of
  // ramping up from zero.
  bool first = !n.fresh;
  auto sm = [&](double &cur, double next) {
    cur = first ? next : (cur * (1 - a) + next * a);
  };
  if (s.sensors.count("band_power"))
    sm(n.smooth_band, s.sensors["band_power"]);
  if (s.sensors.count("pkt_rate"))
    sm(n.smooth_pkt, s.sensors["pkt_rate"]);
  sm(n.smooth_rssi, s.rssi);
  if (s.sensors.count("vib"))
    sm(n.smooth_vib, s.sensors["vib"]);
  n.fresh = true;
}

double FusionEngine::hit(const NodeState &n, double now) const {
  const SensorThresholds &th = cfg_.sensors;
  if (!n.fresh)
    return 0.0;
  if (now - n.latest.ts > static_cast<double>(th.staleness_s))
    return 0.0;

  double score = 0.0;
  if (n.kind == "acoustic") {
    if (n.smooth_band > th.acoustic_band_power) {
      score = std::min(1.0, (n.smooth_band - th.acoustic_band_power) / 0.5 + 0.3);
      if (n.smooth_band > th.acoustic_loudness)
        score = std::min(1.0, score + 0.1);
    }
  } else if (n.kind == "sniffer") {
    if (n.smooth_pkt > th.rf_pkt_rate) {
      score = std::min(1.0, (n.smooth_pkt - th.rf_pkt_rate) / 60.0 + 0.4);
      if (n.smooth_rssi > th.rf_rssi && score > 0)
        score = std::min(1.0, score + 0.15);
    }
  } else if (n.kind == "handheld") {
    if (n.smooth_vib > th.vib)
      score = std::min(1.0, (n.smooth_vib - th.vib) / 0.4 + 0.3);
  }
  return score;
}

double FusionEngine::bearingFromRssi() const {
  // Two fixed nodes (acoustic, sniffer) at a known separation. RSSI
  // difference maps to a coarse bearing. This is deliberately simple:
  // node 0 sits at angle 0, node 1 at 180; stronger RSSI pulls the estimate
  // toward that node. Full TDOA is a stretch goal.
  std::vector<double> weights;
  for (auto &kv : nodes_) {
    const NodeState &n = kv.second;
    if (n.kind != "acoustic" && n.kind != "sniffer")
      continue;
    if (!n.fresh)
      continue;
    double w = std::min(1.0, std::max(0.0, (n.smooth_rssi - cfg_.fusion.bearing_rssi_ref) / -30.0));
    weights.push_back(w);
  }
  if (weights.size() < 2)
    return -1.0;
  double x = weights[0] - weights[1]; // node0 = 0°, node1 = 180°
  double y = 0.0;
  // y from a small cross term to keep it stable (no perpendicular axis known)
  double deg = std::atan2(y, x) * 180.0 / M_PI;
  if (deg < 0)
    deg += 360.0;
  return deg;
}

FusionResult FusionEngine::evaluate(double now) {
  std::lock_guard<std::mutex> lk(mtx_);
  FusionResult res;
  double total = 0.0;
  for (auto &kv : nodes_) {
    NodeState &n = kv.second;
    double c = hit(n, now);
    if (c > 0)
      res.sources.push_back(n.id);
    total += c;
  }
  double weight = 3.0;
  res.threat = std::min(1.0, total / weight);
  res.confidence = std::min(0.95, res.threat * 0.7 + 0.2);
  if (cfg_.fusion.bearing_enabled && nodes_.size() >= 2) {
    double b = bearingFromRssi();
    if (b >= 0)
      res.bearing_deg = b;
  }
  res.msg = res.threat > 0.7    ? "2-sensor agreement: high threat"
            : res.threat > 0.35 ? "sensor activity detected"
                                : "background monitoring";
  return res;
}

} // namespace sky
