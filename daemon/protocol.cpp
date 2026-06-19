#include "daemon/protocol.h"

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <sstream>

#include "daemon/json_helpers.h"

#ifndef VIBRA_VERSION
#define VIBRA_VERSION "0.0.0"
#endif

namespace vibra {
namespace {

ProtocolResponse JsonLine(const std::string& json, bool close_connection) {
  return {json + "\n", close_connection};
}

ProtocolResponse BadRequest(bool close_connection = true) {
  return JsonLine(BuildErrorResponse("bad_request"), close_connection);
}

std::string ExtractStringField(const std::string& json,
                               const std::string& field) {
  const std::string quoted_field = "\"" + field + "\"";
  const std::size_t field_pos = json.find(quoted_field);
  if (field_pos == std::string::npos) {
    return "";
  }

  const std::size_t colon_pos = json.find(':', field_pos + quoted_field.size());
  if (colon_pos == std::string::npos) {
    return "";
  }

  std::size_t value_pos = colon_pos + 1;
  while (value_pos < json.size() &&
         std::isspace(static_cast<unsigned char>(json[value_pos]))) {
    ++value_pos;
  }
  if (value_pos >= json.size() || json[value_pos] != '"') {
    return "";
  }
  ++value_pos;

  std::string value;
  bool escaped = false;
  for (; value_pos < json.size(); ++value_pos) {
    const char ch = json[value_pos];
    if (escaped) {
      value.push_back(ch);
      escaped = false;
    } else if (ch == '\\') {
      escaped = true;
    } else if (ch == '"') {
      return value;
    } else {
      value.push_back(ch);
    }
  }
  return "";
}

bool ExtractUintField(const std::string& json, const std::string& field,
                      std::uint32_t* out) {
  const std::string quoted_field = "\"" + field + "\"";
  const std::size_t field_pos = json.find(quoted_field);
  if (field_pos == std::string::npos) {
    return false;
  }

  const std::size_t colon_pos = json.find(':', field_pos + quoted_field.size());
  if (colon_pos == std::string::npos) {
    return false;
  }

  std::size_t value_pos = colon_pos + 1;
  while (value_pos < json.size() &&
         std::isspace(static_cast<unsigned char>(json[value_pos]))) {
    ++value_pos;
  }
  if (value_pos >= json.size() ||
      !std::isdigit(static_cast<unsigned char>(json[value_pos]))) {
    return false;
  }

  unsigned long value = 0;
  while (value_pos < json.size() &&
         std::isdigit(static_cast<unsigned char>(json[value_pos]))) {
    value = value * 10 + static_cast<unsigned long>(json[value_pos] - '0');
    if (value > std::numeric_limits<std::uint32_t>::max()) {
      return false;
    }
    ++value_pos;
  }

  *out = static_cast<std::uint32_t>(value);
  return true;
}

bool LooksLikeJsonObject(const std::string& line) {
  std::size_t pos = 0;
  while (pos < line.size() &&
         std::isspace(static_cast<unsigned char>(line[pos]))) {
    ++pos;
  }
  return pos < line.size() && line[pos] == '{';
}

std::string RecognitionResponseJson(const RecognitionResult& result) {
  if (!result.ok) {
    return BuildErrorResponse(result.error);
  }
  if (!result.matched) {
    return BuildNoMatchResponse();
  }
  return BuildMatchedResponse({result.title, result.artist, result.artwork_url});
}

}  // namespace

VibraProtocol::VibraProtocol(ShazamLookup lookup) : lookup_(lookup) {}

ProtocolResponse VibraProtocol::HandleRequest(
    const std::string& request_line, const std::string& payload) const {
  if (request_line.size() > kMaxRequestLineBytes ||
      !LooksLikeJsonObject(request_line)) {
    return BadRequest();
  }

  const std::string type = ExtractStringField(request_line, "type");
  if (type == "ping") {
    return HandlePing();
  }
  if (type == "recognize") {
    return HandleRecognize(request_line, payload);
  }
  return BadRequest();
}

bool VibraProtocol::ExpectedPayloadBytes(const std::string& request_line,
                                         std::size_t* payload_bytes) const {
  if (payload_bytes == nullptr) {
    return false;
  }

  if (ExtractStringField(request_line, "type") != "recognize") {
    *payload_bytes = 0;
    return false;
  }

  std::uint32_t frames = 0;
  std::uint32_t rate = 0;
  std::uint32_t channels = 0;
  std::uint32_t bits = 0;
  if (!ExtractUintField(request_line, "frames", &frames) ||
      !ExtractUintField(request_line, "rate", &rate) ||
      !ExtractUintField(request_line, "channels", &channels) ||
      !ExtractUintField(request_line, "bits", &bits) ||
      rate != kProtocolSampleRate || channels != 1 || bits != 16 ||
      frames < kMinRecognizeFrames || frames > kMaxRecognizeFrames) {
    *payload_bytes = 0;
    return false;
  }

  *payload_bytes = static_cast<std::size_t>(frames) * sizeof(std::int16_t);
  return true;
}

ProtocolResponse VibraProtocol::HandlePing() const {
  return JsonLine(std::string("{\"ok\":true,\"type\":\"pong\",\"version\":\"") +
                      JsonEscape(VIBRA_VERSION) + "\"}",
                  false);
}

ProtocolResponse VibraProtocol::HandleRecognize(
    const std::string& request_line, const std::string& payload) const {
  std::uint32_t frames = 0;
  std::uint32_t rate = 0;
  std::uint32_t channels = 0;
  std::uint32_t bits = 0;
  if (!ExtractUintField(request_line, "frames", &frames) ||
      !ExtractUintField(request_line, "rate", &rate) ||
      !ExtractUintField(request_line, "channels", &channels) ||
      !ExtractUintField(request_line, "bits", &bits) ||
      rate != kProtocolSampleRate || channels != 1 || bits != 16) {
    return BadRequest();
  }

  if (frames < kMinRecognizeFrames) {
    return JsonLine(BuildErrorResponse("too_short"), false);
  }
  if (frames > kMaxRecognizeFrames) {
    return JsonLine(BuildErrorResponse("payload_too_large"), false);
  }

  const std::size_t payload_bytes =
      static_cast<std::size_t>(frames) * sizeof(std::int16_t);
  if (payload.size() < payload_bytes) {
    return {"", true};
  }
  if (payload.size() != payload_bytes) {
    return BadRequest();
  }

  const auto* samples =
      reinterpret_cast<const std::int16_t*>(payload.data());
  const RecognitionResult result =
      recognize_low_quality_pcm(samples, frames, lookup_);
  return JsonLine(RecognitionResponseJson(result), false);
}

}  // namespace vibra
