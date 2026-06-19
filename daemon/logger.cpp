#include "daemon/logger.h"

#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>

namespace vibra {
namespace {

LogLevel g_log_level = LogLevel::kInfo;

std::string Timestamp() {
  const std::time_t now = std::time(nullptr);
  std::tm local_time = {};
#if defined(_WIN32)
  localtime_s(&local_time, &now);
#else
  localtime_r(&now, &local_time);
#endif

  char buffer[32] = {};
  std::strftime(buffer, sizeof(buffer), "%d-%b-%y %H:%M:%S", &local_time);
  return buffer;
}

}  // namespace

bool SetLogLevelFromString(const std::string& level) {
  if (level == "error") {
    SetLogLevel(LogLevel::kError);
    return true;
  }
  if (level == "warn") {
    SetLogLevel(LogLevel::kWarn);
    return true;
  }
  if (level == "info") {
    SetLogLevel(LogLevel::kInfo);
    return true;
  }
  if (level == "debug") {
    SetLogLevel(LogLevel::kDebug);
    return true;
  }
  if (level == "spam") {
    SetLogLevel(LogLevel::kSpam);
    return true;
  }
  return false;
}

void SetLogLevel(LogLevel level) { g_log_level = level; }

LogLevel GetLogLevel() { return g_log_level; }

bool ShouldLog(LogLevel level) {
  return static_cast<int>(level) <= static_cast<int>(g_log_level);
}

void Log(LogLevel level, const std::string& message) {
  if (!ShouldLog(level)) {
    return;
  }
  std::cerr << Timestamp() << ": [" << LogLevelName(level) << "] " << message
            << '\n';
}

const char* LogLevelName(LogLevel level) {
  switch (level) {
    case LogLevel::kError:
      return "ERROR";
    case LogLevel::kWarn:
      return "WARN";
    case LogLevel::kInfo:
      return "INFO";
    case LogLevel::kDebug:
      return "DEBUG";
    case LogLevel::kSpam:
      return "SPAM";
  }
  std::abort();
}

}  // namespace vibra
