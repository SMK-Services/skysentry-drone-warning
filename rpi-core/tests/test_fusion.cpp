// tests/test_fusion.cpp - minimal logic tests for the fusion + triage engines.
// Builds and runs without mosquitto/sqlite, so it can run in CI or on a devbox.
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

#include "skysentry/config.hpp"
#include "skysentry/fusion_engine.hpp"
#include "skysentry/json.hpp"
#include "skysentry/triage_engine.hpp"

using namespace sky;

void run_bearing_tests();

static Config makeCfg() {
  Config c;
  c.sensors.acoustic_band_power = 0.3;
  c.sensors.rf_pkt_rate = 20.0;
  c.sensors.staleness_s = 15;
  c.triage.info_th = 0.2;
  c.triage.advisory_th = 0.45;
  c.triage.warning_th = 0.7;
  c.triage.cooldown_s = 60;
  return c;
}

static Json telem(const std::string &kind, const std::string &sid, double v) {
  return Json(Json::Object{
      {"kind", Json(kind)},
      {"ts", Json(int64_t{100})},
      {"rssi", Json(-55.0)},
      {"sensors", Json(Json::Array{
                Json(Json::Object{{"sensor_id", Json(sid)}, {"value", Json(v)}})})},
  });
}

int main() {
  run_bearing_tests();

  Config cfg = makeCfg();
  FusionEngine fusion(cfg);

  // 1. nothing -> no threat
  FusionResult r = fusion.evaluate(200.0);
  assert(r.threat == 0.0);

  // 2. single acoustic hit
  fusion.ingest("epa", telem("acoustic", "band_power", 0.9));
  r = fusion.evaluate(110.0);
  assert(r.threat > 0.3);

  // 3. two nodes -> bearing definitely present vas one rssi
  fusion.ingest("epr", telem("sniffer", "pkt_rate", 80.0));
  r = fusion.evaluate(110.0);
  assert(r.threat > 0.45);

  // 4. stale data (ts=100, now=200 -> 100s stale) suppressed
  FusionEngine fusion2(cfg);
  fusion2.ingest("epa", telem("acoustic", "band_power", 0.9));
  FusionResult stale = fusion2.evaluate(500.0);
  assert(stale.threat == 0.0);

  // 5. triage -> warning severity
  TriageEngine triage(cfg);
  auto alert = triage.evaluate(r, 150.0);
  assert(alert.has_value());
  assert(alert->severity >= Severity::Advisory);

  // 6. cooldown suppresses immediate repeat
  auto alert2 = triage.evaluate(r, 170.0); // < 60s later, same threat
  assert(!alert2.has_value());

  std::cout << "ALL FUSION TESTS PASSED\n";
  return 0;
}
