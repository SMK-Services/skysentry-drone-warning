#pragma once
// skysentry/config.hpp - config + secret loading.
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace sky {

// Thresholds for the fusion + triage stages. Everything is tunable from
// /etc/skysentry/skysentry.json (see rpi-core/skysentry.json.example).
struct SensorThresholds {
  double acoustic_band_power = 0.35; // band_power above this = "acoustic hit"
  double acoustic_loudness = 0.15;   // floor for outlier suppression
  double rf_pkt_rate = 30.0;         // frames/sec above which RF is "active"
  double rf_rssi = -70.0;            // dBm "close" threshold
  double vib = 0.20;                 // micro:bit vibration energy
  long staleness_s = 15;             // sensor data older than this is ignored
};

struct FusionConfig {
  double alpha_acoustic = 0.55; // weights, sum to 1
  double beta_rf = 0.35;
  double gamma_vib = 0.10;
  double bearing_rssi_ref = -50.0; // reference RSSI for bearing math
  double bearing_power = 3.0;      // path-loss exponent-ish for bearing ratio
  bool bearing_enabled = true;
};

struct TriageConfig {
  double info_th = 0.20;
  double advisory_th = 0.45;
  double warning_th = 0.70;
  long cooldown_s = 60;     // min seconds between same-rule alerts
  long novelty_window_ms = 2000; // both sensors must fire within this window
};

struct ActorConfig {
  bool record_enabled = true;
  bool siren_enabled = false;
  std::string siren_min_severity = "critical";
  int siren_max_duration_s = 30;
  std::vector<std::string> siren_devices;
  std::string db_path = "/home/pi/skysentry/sky.db";
  std::string audit_path = "/home/pi/skysentry/sky_audit.log";

  // telegram/webhook are implemented as C++ actors too (future); kept here
  // for the config surface.
  std::string telegram_token;
  std::string telegram_chat;
  std::string webhook_url;
};

struct Config {
  SensorThresholds sensors;
  FusionConfig fusion;
  TriageConfig triage;
  ActorConfig actors;
  std::string broker_host = "127.0.0.1";
  int broker_port = 1883;
  std::string broker_user;
  std::string broker_pass;
};

// Load /etc/skysentry/skysentry.json (or SKY_CONFIG). Missing file -> defaults.
Config loadConfig(const std::string &pathOverride = "");
// Load secrets from /etc/skysentry/env into the config (best-effort).
void mergeSecrets(Config &cfg);

} // namespace sky
