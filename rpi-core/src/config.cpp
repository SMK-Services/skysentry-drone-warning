// skysentry/config.cpp
#include "skysentry/config.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "skysentry/json.hpp"
#include "skysentry/logging.hpp"

namespace sky {

static std::string envOr(const char *k, const std::string &def) {
  const char *v = std::getenv(k);
  return v ? std::string(v) : def;
}

Config loadConfig(const std::string &pathOverride) {
  Config cfg;
  std::string path = pathOverride.empty() ? envOr("SKY_CONFIG", "/etc/skysentry/skysentry.json") : pathOverride;
  std::ifstream f(path);
  if (!f) {
    SKY_WARN("no config at %s, using defaults", path.c_str());
    return cfg;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  try {
    Json root = Json::parse(ss.str());
    if (root.has("broker"))
      cfg.broker_host = root.at("broker", Json(std::string(cfg.broker_host))).asStr();
    if (root.has("broker_port"))
      cfg.broker_port = static_cast<int>(root.at("broker_port").asInt());
    const auto &sens = root.at("sensors", Json(Json::Object{})).asObject();
    if (sens.count("acoustic_band_power"))
      cfg.sensors.acoustic_band_power = root.at("sensors").at("acoustic_band_power").asNumber();
    if (sens.count("rf_pkt_rate"))
      cfg.sensors.rf_pkt_rate = root.at("sensors").at("rf_pkt_rate").asNumber();
    const auto &fus = root.at("fusion", Json(Json::Object{})).asObject();
    if (fus.count("alpha_acoustic"))
      cfg.fusion.alpha_acoustic = root.at("fusion").at("alpha_acoustic").asNumber();
    const auto &tri = root.at("triage", Json(Json::Object{})).asObject();
    if (tri.count("cooldown_s"))
      cfg.triage.cooldown_s = static_cast<long>(root.at("triage").at("cooldown_s").asInt());
    const auto &act = root.at("actors", Json(Json::Object{})).asObject();
    if (act.count("db_path"))
      cfg.actors.db_path = root.at("actors").at("db_path").asStr();
    if (act.count("audit_path"))
      cfg.actors.audit_path = root.at("actors").at("audit_path").asStr();
  } catch (const std::exception &ex) {
    SKY_ERROR("config parse error: %s", ex.what());
  }
  return cfg;
}

void mergeSecrets(Config &cfg) {
  const char *v;
  if ((v = std::getenv("SKY_BROKER")))
    cfg.broker_host = v;
  if ((v = std::getenv("SKY_USER")))
    cfg.broker_user = v;
  if ((v = std::getenv("SKY_PASS")))
    cfg.broker_pass = v;
  if ((v = std::getenv("SKY_TG_TOKEN")))
    cfg.actors.telegram_token = v;
  if ((v = std::getenv("SKY_TG_CHAT")))
    cfg.actors.telegram_chat = v;
  if ((v = std::getenv("SKY_WEBHOOK_URL")))
    cfg.actors.webhook_url = v;
}

} // namespace sky
