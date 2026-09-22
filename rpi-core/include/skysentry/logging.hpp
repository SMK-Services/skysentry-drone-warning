#pragma once
// skysentry/logging.hpp - tiny leveled stderr logger.
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>

namespace sky {

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3 };

inline const char *levelName(LogLevel l) {
  switch (l) {
  case LogLevel::Debug: return "DBG";
  case LogLevel::Info: return "INF";
  case LogLevel::Warn: return "WRN";
  case LogLevel::Error: return "ERR";
  }
  return "?";
}

class Logger {
public:
  static Logger &instance() {
    static Logger g;
    return g;
  }

  void setLevel(LogLevel l) {
    std::lock_guard<std::mutex> lk(mtx_);
    level_ = l;
  }

  LogLevel level() const {
    std::lock_guard<std::mutex> lk(mtx_);
    return level_;
  }

  void setQuiet(bool q) {
    std::lock_guard<std::mutex> lk(mtx_);
    quiet_ = q;
  }

  void log(LogLevel l, const char *tag, const char *fmt, ...) {
    if (static_cast<int>(l) < static_cast<int>(levelFlag()))
      return;
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    std::lock_guard<std::mutex> lk(mtx_);
    if (quiet_)
      return;
    std::time_t t = std::time(nullptr);
    std::tm tmv{};
#if defined(_WIN32)
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    std::fprintf(stderr, "[%02d:%02d:%02d] [%s] [%s] %s\n", tmv.tm_hour,
                 tmv.tm_min, tmv.tm_sec, levelName(l), tag, msg);
    std::fflush(stderr);
  }

private:
  LogLevel levelFlag() {
    std::lock_guard<std::mutex> lk(mtx_);
    return level_;
  }
  mutable std::mutex mtx_;
  LogLevel level_ = LogLevel::Info;
  bool quiet_ = false;
};

#define SKY_DEBUG(...) sky::Logger::instance().log(sky::LogLevel::Debug, "core", __VA_ARGS__)
#define SKY_INFO(...) sky::Logger::instance().log(sky::LogLevel::Info, "core", __VA_ARGS__)
#define SKY_WARN(...) sky::Logger::instance().log(sky::LogLevel::Warn, "core", __VA_ARGS__)
#define SKY_ERROR(...) sky::Logger::instance().log(sky::LogLevel::Error, "core", __VA_ARGS__)

} // namespace sky
