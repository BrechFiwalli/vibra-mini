#ifndef DAEMON_JSON_HELPERS_H_
#define DAEMON_JSON_HELPERS_H_

#include <string>

namespace vibra {

struct ShazamTrack {
  std::string title;
  std::string artist;
  std::string artwork_url;
};

enum class ShazamParseStatus {
  kMatched,
  kNoMatch,
  kParseError,
};

struct ShazamParseResult {
  ShazamParseStatus status;
  ShazamTrack track;
};

std::string JsonEscape(const std::string& value);
std::string BuildMatchedResponse(const ShazamTrack& track);
std::string BuildNoMatchResponse();
std::string BuildErrorResponse(const std::string& error);
ShazamParseResult ParseShazamResponse(const std::string& response);

}  // namespace vibra

#endif  // DAEMON_JSON_HELPERS_H_
