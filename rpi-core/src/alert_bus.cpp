// skysentry/alert_bus.cpp
#include "skysentry/alert_bus.hpp"

#include <sstream>

namespace sky {

namespace {
std::string renderAlert(const Alert &a) {
  std::ostringstream oss;
  oss << "severity=" << severityName(a.severity)
      << " threat=" << a.threat
      << " conf=" << a.confidence;
  if (a.bearing_deg)
    oss << " bearing=" << static_cast<int>(*a.bearing_deg) << "deg";
  oss << " sources=[";
  for (size_t i = 0; i < a.sources.size(); ++i) {
    if (i)
      oss << ",";
    oss << a.sources[i];
  }
  oss << "] msg=\"" << a.msg << "\"";
  return oss.str();
}
} // namespace

// The dispatcher body is small; we keep sinks added externally from main.cpp.
// This TU exists so the library has a stable object here and to host helpers
// that main.cpp/tests link against.

std::string alertToString(const Alert &a) { return renderAlert(a); }

} // namespace sky
