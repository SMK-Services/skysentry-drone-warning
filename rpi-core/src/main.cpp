// main.cpp - SKYSENTRY rpi-core entry point.
//
// Wire diagram:
//   MQTT (libmosquitto) --> FusionEngine --> TriageEngine --> AlertBus
//                                                        +--> SQLite record
//                                                        +--> siren actor
//
// Compile/link:
//   cmake -S rpi-core -B rpi-core/build -DCMAKE_BUILD_TYPE=Release
//   cmake --build rpi-core/build
#include <chrono>
#include <csignal>
#include <cstring>
#include <ctime>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <cstdio>

#include <mosquitto.h>
#include <sqlite3.h>

#include "skysentry/alert_bus.hpp"
#include "skysentry/config.hpp"
#include "skysentry/fusion_engine.hpp"
#include "skysentry/json.hpp"
#include "skysentry/logging.hpp"
#include "skysentry/mqtt_topics.hpp"
#include "skysentry/triage_engine.hpp"

using namespace sky;

static Config g_cfg;
static FusionEngine *g_fusion = nullptr;
static TriageEngine *g_triage = nullptr;
static AlertBus *g_bus = nullptr;
static bool g_running = true;

static void on_signal(int) { g_running = false; }

// ---- SQLite record sink: append alert to incidents table ----
static int record_incident(sqlite3 *db, const Alert &a) {
  const char *sql =
      "INSERT INTO incidents (ts, severity, threat, bearing_deg, confidence,"
      " sources, detail) VALUES (?,?,?,?,?,?,?);";
  sqlite3_stmt *st = nullptr;
  if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK)
    return -1;
  sqlite3_bind_int64(st, 1, static_cast<sqlite3_int64>(std::time(nullptr)));
  sqlite3_bind_text(st, 2, severityName(a.severity).c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_double(st, 3, a.threat);
  if (a.bearing_deg)
    sqlite3_bind_double(st, 4, *a.bearing_deg);
  else
    sqlite3_bind_null(st, 4);
  sqlite3_bind_double(st, 5, a.confidence);
  std::string srcs;
  for (size_t i = 0; i < a.sources.size(); ++i) {
    if (i)
      srcs += ",";
    srcs += a.sources[i];
  }
  sqlite3_bind_text(st, 6, srcs.c_str(), -1, SQLITE_TRANSIENT);
  sqlite3_bind_text(st, 7, alertToString(a).c_str(), -1, SQLITE_TRANSIENT);
  int rc = sqlite3_step(st);
  sqlite3_finalize(st);
  return rc == SQLITE_DONE ? 0 : -1;
}

static void on_alert(const Alert &a) {
  SKY_INFO("ALERT %s", alertToString(a).c_str());
  // (the MQTT + siren actor wiring lives in main() where the client exists)
}

// ---- MQTT ----
static void on_message(struct mosquitto *m, void * /*userdata*/,
                       const struct mosquitto_message *msg) {
  if (!msg->payloadlen)
    return;
  const std::string topic(msg->topic ? msg->topic : "");
  std::string payload(static_cast<const char *>(msg->payload), msg->payloadlen);
  auto slash = topic.find_last_of('/');
  if (slash == std::string::npos)
    return;
  const std::string nodeId = topic.substr(slash + 1);
  std::string base = topic.substr(0, slash);
  // telemetry/<id>
  auto teleIdx = topic.find("sky/telemetry/");
  if (teleIdx != std::string::npos && base == std::string("sky/telemetry")) {
    try {
      Json telem = Json::parse(payload);
      g_fusion->ingest(nodeId, telem);
    } catch (const std::exception &ex) {
      SKY_WARN("bad telemetry from %s: %s", nodeId.c_str(), ex.what());
    }
    return;
  }
  // sensors/<id> - treat like telemetry for now (lightweight)
  auto sensIdx = topic.find("sky/sensors/");
  if (sensIdx != std::string::npos && base == std::string("sky/sensors")) {
    try {
      Json telem = Json::parse(payload);
      g_fusion->ingest(nodeId, telem);
    } catch (const std::exception &ex) {
      SKY_WARN("bad sensor feed from %s: %s", nodeId.c_str(), ex.what());
    }
    return;
  }
}

static void on_connect(struct mosquitto *m, void * /*u*/, int rc) {
  if (rc != 0) {
    SKY_ERROR("MQTT connect failed (rc=%d)", rc);
    return;
  }
  SKY_INFO("MQTT connected");
  mosquitto_subscribe(m, nullptr, telemetryAllTopic().c_str(), 0);
  mosquitto_subscribe(m, nullptr, sensorAllTopic().c_str(), 0);
}

int main(int argc, char **argv) {
  std::string cfgPath;
  if (argc > 1)
    cfgPath = argv[1];
  g_cfg = loadConfig(cfgPath);
  mergeSecrets(g_cfg);

  Logger::instance().setLevel(LogLevel::Info);

  FusionEngine fusion(g_cfg);
  TriageEngine triage(g_cfg);
  AlertBus bus(g_cfg);
  g_fusion = &fusion;
  g_triage = &triage;
  g_bus = &bus;

  sqlite3 *db = nullptr;
  if (g_cfg.actors.record_enabled) {
    int rc = sqlite3_open(g_cfg.actors.db_path.c_str(), &db);
    if (rc != SQLITE_OK) {
      SKY_ERROR("sqlite open failed: %s", sqlite3_errmsg(db));
    } else {
      const char *ddl =
          "CREATE TABLE IF NOT EXISTS incidents ("
          " ts INTEGER NOT NULL, severity TEXT NOT NULL, threat REAL NOT NULL,"
          " bearing_deg REAL, confidence REAL, sources TEXT NOT NULL,"
          " detail TEXT NOT NULL);";
      sqlite3_exec(db, ddl, nullptr, nullptr, nullptr);
      bus.addSink(AlertSink{std::string("record"),
                            [db](const Alert &a) { record_incident(db, a); },
                            true});
    }
  }

  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);

  mosquitto_lib_init();
  struct mosquitto *cli = mosquitto_new("sky-core", true, nullptr);
  if (!cli) {
    SKY_ERROR("mosquitto_new failed");
    return 1;
  }
  if (!g_cfg.broker_user.empty())
    mosquitto_username_pw_set(cli, g_cfg.broker_user.c_str(),
                              g_cfg.broker_pass.c_str());
  mosquitto_connect_callback_set(cli, on_connect);
  mosquitto_message_callback_set(cli, on_message);
  mosquitto_will_set(cli, lwtTopic("sky-core").c_str(), 0, nullptr, 0, 1);
  if (mosquitto_connect(cli, g_cfg.broker_host.c_str(), g_cfg.broker_port, 60) !=
      MOSQ_ERR_SUCCESS) {
    SKY_ERROR("could not connect to broker %s:%d",
              g_cfg.broker_host.c_str(), g_cfg.broker_port);
    return 1;
  }
  mosquitto_loop_start(cli);

  SKY_INFO("SKYSENTRY core started (broker=%s:%d)",
           g_cfg.broker_host.c_str(), g_cfg.broker_port);

  // monitor loop: evaluate fusion every second
  while (g_running) {
    double now = static_cast<double>(std::time(nullptr));
    FusionResult fr = fusion.evaluate(now);
    if (fr.threat > 0) {
      if (auto a = triage.evaluate(fr, now)) {
        bus.dispatch(*a);
        // publish to alert topic for the dashboard
        Json::Object alertObj{
            {"ts", Json(static_cast<int64_t>(now))},
            {"severity", Json(severityName(a->severity))},
            {"threat", Json(a->threat)},
            {"confidence", Json(a->confidence)},
            {"msg", Json(a->msg)},
        };
        if (a->bearing_deg)
          alertObj.emplace("bearing_deg", Json(*a->bearing_deg));
        Json alert(alertObj);
        std::string jsonOut = alert.dump();
        mosquitto_publish(cli, nullptr, alertTopic().c_str(),
                          static_cast<int>(jsonOut.size()), jsonOut.c_str(), 0, 0);
      }
    }
    // sleep 1s (loop in same thread; mosquitto runs in its own thread)
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }

  mosquitto_disconnect(cli);
  mosquitto_destroy(cli);
  mosquitto_lib_cleanup();
  if (db)
    sqlite3_close(db);
  SKY_INFO("core stopped");
  return 0;
}
