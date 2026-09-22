// skysentry/triage_engine.cpp
#include "skysentry/triage_engine.hpp"

#include <algorithm>
#include <mutex>
#include <sstream>

#include "skysentry/logging.hpp"

namespace sky {

Severity TriageEngine::severityFor(double threat) const {
  const TriageConfig &t = cfg_.triage;
  if (threat >= t.warning_th)
    return Severity::Critical;
  if (threat >= (t.warning_th + t.advisory_th) / 2.0)
    return Severity::Warning;
  if (threat >= t.advisory_th)
    return Severity::Advisory;
  return Severity::Info;
}

std::optional<Alert> TriageEngine::evaluate(const FusionResult &fr, double now) {
  std::lock_guard<std::mutex> lk(mtx_);

  if (fr.threat < cfg_.triage.info_th) {
    lastFired_.clear();
    return std::nullopt;
  }

  Severity sev = severityFor(fr.threat);
  std::string rule = "r1: novel_" + std::to_string(fr.sources.size()) + "sensor";

  double last = 0.0;
  auto it = lastFired_.find(rule);
  if (it != lastFired_.end())
    last = it->second;
  if (sev == Severity::Info || sev == Severity::Advisory) {
    // info/advisory always emit (they're cheap) so the dashboard shows motion
    // even without cooldown; cooldown applies to warning/critical.
  } else {
    if (now - last < static_cast<double>(cfg_.triage.cooldown_s)) {
      SKY_DEBUG("cooldown active for %s (%.0fs)", rule.c_str(), now - last);
      return std::nullopt;
    }
  }
  lastFired_[rule] = now;

  Alert a;
  a.rule = rule;
  a.severity = sev;
  a.threat = fr.threat;
  a.confidence = fr.confidence;
  a.bearing_deg = fr.bearing_deg;
  a.sources = fr.sources;
  a.msg = fr.msg;
  return a;
}

} // namespace sky
