#include "daemon/protocol.h"

#include <cstdlib>

#include "daemon/json_helpers.h"
#include "daemon/logger.h"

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
    return BuildErrorResponse(result.error, result.http_status);
  }
  if (!result.matched) {
    return BuildNoMatchResponse();
  }
  ShazamTrack track;
  track.title = result.title;
  track.artist = result.artist;
  track.artwork_url = result.artwork_url;
  track.track_id = result.track_id;
  track.album = result.album;
  track.offset_s = result.offset_s;
  return BuildMatchedResponse(track);
}

}  // namespace

VibraProtocol::VibraProtocol(ShazamLookup lookup) : lookup_(lookup) {}

ProtocolResponse VibraProtocol::HandleRequest(
    const std::string& request_line, const std::string& payload) const {
  VIBRA_LOG(LogLevel::kSpam,
            "handling request line_bytes=" << request_line.size()
                                           << " payload_bytes="
                                           << payload.size());
  if (request_line.size() > kMaxRequestLineBytes) {
    VIBRA_LOG(LogLevel::kDebug, "rejecting oversized request line");
    return BadRequest();
  }

  switch (ParseProtocolRequestType(request_line)) {
    case ProtocolRequestType::kPing:
      VIBRA_LOG(LogLevel::kDebug, "handling ping request");
      return HandlePing();
    case ProtocolRequestType::kRecognize:
      VIBRA_LOG(LogLevel::kDebug, "handling recognize request");
      return HandleRecognize(request_line, payload);
    case ProtocolRequestType::kInvalid:
      VIBRA_LOG(LogLevel::kDebug, "rejecting invalid request");
      return BadRequest();
  }
  std::abort();
}

bool VibraProtocol::ExpectedPayloadBytes(const std::string& request_line,
                                         std::size_t* payload_bytes) const {
  if (payload_bytes == nullptr) {
    return false;
  }

  if (ParseProtocolRequestType(request_line) != ProtocolRequestType::kRecognize) {
    *payload_bytes = 0;
    VIBRA_LOG(LogLevel::kSpam, "request has no binary payload");
    return false;
  }

  RecognizeRequestFields fields;
  if (!ParseRecognizeRequestFields(request_line, &fields) ||
      fields.rate != kProtocolSampleRate || fields.channels != 1 ||
      fields.bits != 16 || fields.frames < kMinRecognizeFrames ||
      fields.frames > kMaxRecognizeFrames) {
    *payload_bytes = 0;
    VIBRA_LOG(LogLevel::kSpam, "recognize request has no readable payload");
    return false;
  }

  *payload_bytes = static_cast<std::size_t>(fields.frames) *
                   sizeof(std::int16_t);
  VIBRA_LOG(LogLevel::kSpam,
            "expected recognize payload bytes=" << *payload_bytes);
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
    VIBRA_LOG(LogLevel::kDebug, "recognize request failed field validation");
    return BadRequest();
  }
  VIBRA_LOG(LogLevel::kDebug,
            "recognize fields frames=" << fields.frames
                                       << " rate=" << fields.rate
                                       << " channels=" << fields.channels
                                       << " bits=" << fields.bits);

  if (fields.frames < kMinRecognizeFrames) {
    VIBRA_LOG(LogLevel::kDebug, "recognize request rejected as too_short");
    return JsonLine(BuildErrorResponse("too_short"), false);
  }
  if (fields.frames > kMaxRecognizeFrames) {
    VIBRA_LOG(LogLevel::kDebug,
              "recognize request rejected as payload_too_large");
    return JsonLine(BuildErrorResponse("payload_too_large"), false);
  }

  const std::size_t payload_bytes =
      static_cast<std::size_t>(fields.frames) * sizeof(std::int16_t);
  if (payload.size() < payload_bytes) {
    VIBRA_LOG(LogLevel::kDebug, "recognize payload was partial");
    return {"", true};
  }
  if (payload.size() != payload_bytes) {
    VIBRA_LOG(LogLevel::kDebug, "recognize payload had unexpected size");
    return BadRequest();
  }

  const auto* samples =
      reinterpret_cast<const std::int16_t*>(payload.data());
  const RecognitionResult result =
      recognize_low_quality_pcm(samples, fields.frames, lookup_);
  if (result.ok && result.matched) {
    VIBRA_LOG(LogLevel::kInfo,
              "recognized: \"" << JsonEscape(result.title) << "\" by \""
                               << JsonEscape(result.artist) << "\"");
  } else if (result.ok) {
    VIBRA_LOG(LogLevel::kDebug, "recognize: no match");
  } else {
    VIBRA_LOG(LogLevel::kWarn, "recognize failed: " << result.error);
  }
  return JsonLine(RecognitionResponseJson(result), false);
}

}  // namespace vibra
