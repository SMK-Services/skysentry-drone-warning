#pragma once
// skysentry/triage_engine.hpp - turns fused threat into severity + alert.
// Encapsulates the "threat level" policy (thresholds -> severity) plus
// per-rule cooldowns so a sustained signal doesn't spam the alert bus.
#include <string>
#include <unordered_map>

#include "skysentry/config.hpp"
#include "skysentry/fusion_engine.hpp"

namespace sky {

enum class Severity { Info = 0, Advisory = 1, Warning = 2, Critical = 3 };

inline std::string severityName(Severity s) {
  switch (s) {
  case Severity::Info: return "info";
  case Severity::Advisory: return "advisory";
  case Severity::Warning: return "warning";
  case Severity::Critical: return "critical";
  }
  return "info";
}

struct Alert {
  std::string rule;
  Severity severity = Severity::Info;
  double threat = 0.0;
  double confidence = 0.0;
  std::optional<double> bearing_deg;
  std::vector<std::string> sources;
  std::string msg;
};

class TriageEngine {
public:
  explicit TriageEngine(Config cfg) : cfg_(std::move(cfg)) {}

  // Decide: should we emit an alert for this fused result right now?
  // Returns an empty optional if cooldown / below-threshold suppresses it.
  std::optional<Alert> evaluate(const FusionResult &fr, double now);

private:
  Severity severityFor(double threat) const;

  Config cfg_;
  std::unordered_map<std::string, double> lastFired_; // rule -> wall time
  mutable std::mutex mtx_;
};

} // namespace sky
