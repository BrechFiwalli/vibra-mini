#ifndef DAEMON_SHAZAM_CLIENT_H_
#define DAEMON_SHAZAM_CLIENT_H_

#include <string>
#include <stdexcept>

#include "fingerprint.h"

namespace vibra {

struct ShazamRequest {
  std::string url;
  std::string body;
  std::string user_agent;
};

class ShazamLookupError : public std::runtime_error {
 public:
  explicit ShazamLookupError(const std::string& error)
      : std::runtime_error(error), error_(error) {}

  const std::string& error() const { return error_; }

 private:
  std::string error_;
};

class ShazamClient {
 public:
  ShazamRequest BuildRequest(const Fingerprint& fingerprint) const;
  std::string PerformRequest(const ShazamRequest& request) const;

 private:
  static std::string BuildShazamUrl();
  static std::string BuildRequestBody(const Fingerprint& fingerprint);
  static std::string PickUserAgent();
  static std::string PickTimezone();
};

}  // namespace vibra

#endif  // DAEMON_SHAZAM_CLIENT_H_
