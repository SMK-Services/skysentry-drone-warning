#pragma once
// skysentry/mqtt_topics.hpp - centralised topic layout (shared with docs and
// firmware). Keeps every component agreeing on names without string drift.
#include <string>

namespace sky {

inline std::string statusTopic(const std::string &id) { return "sky/status/" + id; }
inline std::string discoverTopic() { return "sky/discover"; }
inline std::string telemetryTopic(const std::string &id) { return "sky/telemetry/" + id; }
inline std::string sensorTopic(const std::string &id) { return "sky/sensors/" + id; }
inline std::string cmdTopic(const std::string &id, const std::string &cmd) {
  return "sky/cmd/" + id + "/" + cmd;
}
inline std::string ackTopic(const std::string &id) { return "sky/ack/" + id; }
inline std::string alertTopic() { return "sky/alert"; }
inline std::string incidentTopic() { return "sky/incident"; }
inline std::string lwtTopic(const std::string &id) { return "sky/lwt/" + id; }

// wildcards for subscribing
inline std::string statusAllTopic() { return "sky/status/#"; }
inline std::string telemetryAllTopic() { return "sky/telemetry/#"; }
inline std::string sensorAllTopic() { return "sky/sensors/#"; }

} // namespace sky
