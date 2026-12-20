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
  // Match position and catalog identity, when Shazam provides them.
  std::string track_id;    // track.key
  std::string album;       // sections[] metadata "Album", when present
  double offset_s = -1.0;  // matches[0].offset; -1 = absent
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
