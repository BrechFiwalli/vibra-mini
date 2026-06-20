#ifndef DAEMON_JSON_HELPERS_H_
#define DAEMON_JSON_HELPERS_H_

#include <string>
#include <cstdint>

namespace vibra {

enum class ProtocolRequestType {
  kInvalid,
  kPing,
  kRecognize,
};

struct RecognizeRequestFields {
  std::uint32_t frames = 0;
  std::uint32_t rate = 0;
  std::uint32_t channels = 0;
  std::uint32_t bits = 0;
};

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
std::string BuildErrorResponse(const std::string& error, int http_status = 0);
ProtocolRequestType ParseProtocolRequestType(const std::string& request);
bool ParseRecognizeRequestFields(const std::string& request,
                                 RecognizeRequestFields* fields);
ShazamParseResult ParseShazamResponse(const std::string& response);

}  // namespace vibra

#endif  // DAEMON_JSON_HELPERS_H_
