#include "daemon/recognition.h"

#include <exception>

#include "daemon/json_helpers.h"
#include "daemon/logger.h"

namespace vibra {
namespace {

RecognitionResult ErrorResult(const std::string& error, int http_status = 0) {
  RecognitionResult result;
  result.ok = false;
  result.error = error;
  result.http_status = http_status;
  return result;
}

RecognitionResult NoMatchResult() {
  RecognitionResult result;
  result.ok = true;
  result.matched = false;
  return result;
}

RecognitionResult MatchedResult(const ShazamTrack& track) {
  RecognitionResult result;
  result.ok = true;
  result.matched = true;
  result.title = track.title;
  result.artist = track.artist;
  result.artwork_url = track.artwork_url;
  result.track_id = track.track_id;
  result.album = track.album;
  result.offset_s = track.offset_s;
  return result;
}

}  // namespace

RecognitionResult recognize_low_quality_pcm(const std::int16_t* samples,
                                            std::size_t sample_count,
                                            const ShazamLookup& lookup) {
  VIBRA_LOG(LogLevel::kDebug,
            "recognition started sample_count=" << sample_count);
  Fingerprint fingerprint;
  try {
    fingerprint = GenerateFingerprintFromLowQualityPcm(samples, sample_count);
  } catch (const std::exception&) {
    VIBRA_LOG(LogLevel::kWarn, "fingerprint generation failed");
    return ErrorResult("fingerprint_failed");
  }
  VIBRA_LOG(LogLevel::kSpam,
            "fingerprint generated sample_ms=" << fingerprint.sample_ms
                                               << " uri_bytes="
                                               << fingerprint.uri.size());

  std::string response;
  try {
    VIBRA_LOG(LogLevel::kDebug, "submitting fingerprint lookup");
    response = lookup(fingerprint);
  } catch (const ShazamLookupError& error) {
    VIBRA_LOG(LogLevel::kDebug,
              "lookup returned typed error=" << error.error());
    return ErrorResult(error.error(), error.http_status());
  } catch (const std::exception&) {
    VIBRA_LOG(LogLevel::kDebug, "lookup failed with network_error");
    return ErrorResult("network_error");
  }
  VIBRA_LOG(LogLevel::kSpam,
            "lookup response received bytes=" << response.size());

  const ShazamParseResult parsed = ParseShazamResponse(response);
  if (parsed.status == ShazamParseStatus::kMatched) {
    VIBRA_LOG(LogLevel::kDebug, "recognition matched track");
    return MatchedResult(parsed.track);
  }
  if (parsed.status == ShazamParseStatus::kNoMatch) {
    VIBRA_LOG(LogLevel::kDebug, "recognition completed with no match");
    return NoMatchResult();
  }
  VIBRA_LOG(LogLevel::kDebug, "recognition response parse_error");
  return ErrorResult("parse_error");
}

}  // namespace vibra
