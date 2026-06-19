#include "daemon/recognition.h"

#include <exception>

#include "daemon/json_helpers.h"
#include "fingerprint.h"

namespace vibra {
namespace {

RecognitionResult ErrorResult(const std::string& error) {
  RecognitionResult result;
  result.ok = false;
  result.error = error;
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
  return result;
}

}  // namespace

RecognitionResult recognize_low_quality_pcm(const std::int16_t* samples,
                                            std::size_t sample_count,
                                            const ShazamLookup& lookup) {
  Fingerprint fingerprint;
  try {
    fingerprint = GenerateFingerprintFromLowQualityPcm(samples, sample_count);
  } catch (const std::exception&) {
    return ErrorResult("fingerprint_failed");
  }

  const ShazamClient client;
  const ShazamRequest request = client.BuildRequest(fingerprint);

  std::string response;
  try {
    response = lookup(request);
  } catch (const ShazamLookupError& error) {
    return ErrorResult(error.error());
  } catch (const std::exception&) {
    return ErrorResult("network_error");
  }

  const ShazamParseResult parsed = ParseShazamResponse(response);
  if (parsed.status == ShazamParseStatus::kMatched) {
    return MatchedResult(parsed.track);
  }
  if (parsed.status == ShazamParseStatus::kNoMatch) {
    return NoMatchResult();
  }
  return ErrorResult("parse_error");
}

}  // namespace vibra
