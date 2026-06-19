#ifndef DAEMON_LOGGER_H_
#define DAEMON_LOGGER_H_

#include <sstream>
#include <string>

namespace vibra {

enum class LogLevel {
  kError = 0,
  kWarn = 1,
  kInfo = 2,
  kDebug = 3,
  kSpam = 4,
};

bool SetLogLevelFromString(const std::string& level);
void SetLogLevel(LogLevel level);
LogLevel GetLogLevel();
bool ShouldLog(LogLevel level);
void Log(LogLevel level, const std::string& message);
const char* LogLevelName(LogLevel level);

}  // namespace vibra

#define VIBRA_LOG(level, message)                       \
  do {                                                  \
    if (::vibra::ShouldLog(level)) {                    \
      std::ostringstream vibra_log_stream;              \
      vibra_log_stream << message;                      \
      ::vibra::Log(level, vibra_log_stream.str());      \
    }                                                   \
  } while (false)

#endif  // DAEMON_LOGGER_H_
