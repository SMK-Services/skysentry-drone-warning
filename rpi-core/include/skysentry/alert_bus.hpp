#pragma once
// skysentry/alert_bus.hpp - dispatch alerts to actors (record + siren + hooks).
#include <functional>
#include <string>
#include <vector>

#include "skysentry/config.hpp"
#include "skysentry/triage_engine.hpp"

namespace sky {

// helper implemented in alert_bus.cpp
std::string alertToString(const Alert &a);

// A sink that receives the formatted alert. Real sinks (SQLite record,
// mosquitto publish for siren) are implemented on top of these callbacks so
// main.cpp can wire them without a plugin system.
struct AlertSink {
  std::string name;
  std::function<void(const Alert &)> on_alert; // record / publish
  bool enabled = true;
};

class AlertBus {
public:
  explicit AlertBus(Config cfg) : cfg_(std::move(cfg)) {}

  void addSink(AlertSink s) { sinks_.push_back(std::move(s)); }
  void dispatch(const Alert &a) {
    for (auto &s : sinks_)
      if (s.enabled && s.on_alert)
        s.on_alert(a);
  }
  const std::vector<AlertSink> &sinks() const { return sinks_; }

private:
  Config cfg_;
  std::vector<AlertSink> sinks_;
};

} // namespace sky
