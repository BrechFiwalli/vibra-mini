#ifndef DAEMON_SHAZAM_CLIENT_H_
#define DAEMON_SHAZAM_CLIENT_H_

#include <string>

#include "fingerprint.h"

namespace vibra {

struct ShazamRequest {
  std::string url;
  std::string body;
  std::string user_agent;
};

class ShazamClient {
 public:
  ShazamRequest BuildRequest(const Fingerprint& fingerprint) const;

 private:
  static std::string BuildShazamUrl();
  static std::string BuildRequestBody(const Fingerprint& fingerprint);
  static std::string PickUserAgent();
  static std::string PickTimezone();
};

}  // namespace vibra

#endif  // DAEMON_SHAZAM_CLIENT_H_
