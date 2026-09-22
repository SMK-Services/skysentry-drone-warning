#pragma once
// skysentry/fusion_engine.hpp - fuses per-node telemetry into a single
// threat score + optional bearing estimate.
//
// Inputs (from the sensor feed, see docs/PROTOCOL.md):
//   acoustic node:  band_power, loudness, peak, variance + rssi
//   sniffer node:   pkt_rate, beacons, chan + rssi
//   handheld node:  vib, mic, light + rssi
//
// Output:
//   threat ∈ [0,1]      weighted sum of per-modality hits, aged
//   bearing_deg         optional, from RSSI ratio of the 2 ESP32s
//   sources[]           which node ids contributed
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "skysentry/config.hpp"
#include "skysentry/json.hpp"

namespace sky {

struct Sample {
  double ts = 0.0;
  std::unordered_map<std::string, double> sensors; // sensor_id -> value
  double rssi = -100.0;
};

struct FusionResult {
  double threat = 0.0;
  double confidence = 0.0;
  std::optional<double> bearing_deg;
  std::vector<std::string> sources;
  std::string msg;
};

struct NodeState {
  std::string id;
  std::string kind; // "acoustic" | "sniffer" | "handheld"
  Sample latest;
  bool fresh = false;
  double smooth_band = 0.0;
  double smooth_pkt = 0.0;
  double smooth_rssi = -100.0;
  double smooth_vib = 0.0;
};

class FusionEngine {
public:
  FusionEngine(Config cfg) : cfg_(std::move(cfg)) {}

  void ingest(const std::string &nodeId, const Json &telem);
  FusionResult evaluate(double now);
  const std::unordered_map<std::string, NodeState> &nodes() const { return nodes_; }

private:
  double hit(const NodeState &n, double now) const;
  double bearingFromRssi() const;

  Config cfg_;
  std::unordered_map<std::string, NodeState> nodes_;
  mutable std::mutex mtx_;
};

} // namespace sky
