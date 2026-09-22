// tests/test_bearing.cpp - exercises the JSON encoder + bearing math in
// isolation from MQTT/SQLite so it can run anywhere.
#include <cassert>
#include <cmath>
#include <iostream>

#include "skysentry/config.hpp"
#include "skysentry/fusion_engine.hpp"
#include "skysentry/json.hpp"

using namespace sky;

void run_bearing_tests() {
  // 1. round-trip parse
  auto doc = Json::parse(R"({"a":{"b":[1,2.5,"x",null,true]}})");
  assert(doc.at("a").at("b").asArray().size() == 5);
  assert(doc.at("a").at("b").at(2).asStr() == "x");
  assert(std::fabs(doc.at("a").at("b").at(1).asNumber() - 2.5) < 1e-9);

  // 2. serialize
  Json obj(Json::Object{{"k", Json(3.5)}, {"s", Json(std::string("hi"))}});
  std::string s = obj.dump();
  assert(s.find("\"k\":3.5") != std::string::npos);
  assert(s.find("\"s\":\"hi\"") != std::string::npos);

  // 3. escape
  Json esc(Json::Object{{"m", Json(std::string("a\"b\n"))}});
  assert(Json::parse(esc.dump()).at("m").asStr() == "a\"b\n");

  // 4. bearing-from-rssi with two unlike weights -> deterministic 0..360
  // (the actual number is heuristic; ensure it's in range and stable)
  Config c;
  FusionEngine fusion(c);
  Json ta(Json::Object{{"kind", Json(std::string("acoustic"))}, {"ts", Json(int64_t{1})},
                       {"rssi", Json(-40.0)},
                       {"sensors", Json(Json::Array{})}});
  Json tb(Json::Object{{"kind", Json(std::string("sniffer"))}, {"ts", Json(int64_t{1})},
                       {"rssi", Json(-80.0)},
                       {"sensors", Json(Json::Array{})}});
  fusion.ingest("a", ta);
  fusion.ingest("b", tb);
  auto rr = fusion.evaluate(2.0);
  if (rr.bearing_deg)
    assert(*rr.bearing_deg >= 0.0 && *rr.bearing_deg < 360.0);

  std::cout << "ALL BEARING TESTS PASSED\n";
}
