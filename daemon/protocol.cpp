#include "daemon/protocol.h"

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
  if (request_line.size() > kMaxRequestLineBytes) {
    return BadRequest();
  }

  switch (ParseProtocolRequestType(request_line)) {
    case ProtocolRequestType::kPing:
      return HandlePing();
    case ProtocolRequestType::kRecognize:
      return HandleRecognize(request_line, payload);
    case ProtocolRequestType::kInvalid:
      return BadRequest();
  }
  return BadRequest();
}

bool VibraProtocol::ExpectedPayloadBytes(const std::string& request_line,
                                         std::size_t* payload_bytes) const {
  if (payload_bytes == nullptr) {
    return false;
  }

  if (ParseProtocolRequestType(request_line) != ProtocolRequestType::kRecognize) {
    *payload_bytes = 0;
    return false;
  }

  RecognizeRequestFields fields;
  if (!ParseRecognizeRequestFields(request_line, &fields) ||
      fields.rate != kProtocolSampleRate || fields.channels != 1 ||
      fields.bits != 16 || fields.frames < kMinRecognizeFrames ||
      fields.frames > kMaxRecognizeFrames) {
    *payload_bytes = 0;
    return false;
  }

  *payload_bytes = static_cast<std::size_t>(fields.frames) *
                   sizeof(std::int16_t);
  return true;
}

ProtocolResponse VibraProtocol::HandlePing() const {
  return JsonLine(std::string("{\"ok\":true,\"type\":\"pong\",\"version\":\"") +
                      JsonEscape(VIBRA_VERSION) + "\"}",
                  false);
}

ProtocolResponse VibraProtocol::HandleRecognize(
    const std::string& request_line, const std::string& payload) const {
  RecognizeRequestFields fields;
  if (!ParseRecognizeRequestFields(request_line, &fields) ||
      fields.rate != kProtocolSampleRate || fields.channels != 1 ||
      fields.bits != 16) {
    return BadRequest();
  }

  if (fields.frames < kMinRecognizeFrames) {
    return JsonLine(BuildErrorResponse("too_short"), false);
  }
  if (fields.frames > kMaxRecognizeFrames) {
    return JsonLine(BuildErrorResponse("payload_too_large"), false);
  }

  const std::size_t payload_bytes =
      static_cast<std::size_t>(fields.frames) * sizeof(std::int16_t);
  if (payload.size() < payload_bytes) {
    return {"", true};
  }
  if (payload.size() != payload_bytes) {
    return BadRequest();
  }

  const auto* samples =
      reinterpret_cast<const std::int16_t*>(payload.data());
  const RecognitionResult result =
      recognize_low_quality_pcm(samples, fields.frames, lookup_);
  return JsonLine(RecognitionResponseJson(result), false);
}

}  // namespace vibra
