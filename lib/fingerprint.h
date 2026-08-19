#ifndef LIB_FINGERPRINT_H_
#define LIB_FINGERPRINT_H_

#include <cstddef>
#include <cstdint>
#include <string>

#include "audio/low_quality_track.h"

namespace vibra {

constexpr double kDefaultMaxSignatureSeconds = 12.0;

struct Fingerprint {
  std::string uri;
  unsigned int sample_ms;
};

Fingerprint GenerateFingerprint(const LowQualityTrack& pcm,
                                double max_time_seconds =
                                    kDefaultMaxSignatureSeconds);

Fingerprint GenerateFingerprintFromLowQualityPcm(
    const std::int16_t* samples, std::size_t sample_count,
    double max_time_seconds = kDefaultMaxSignatureSeconds);

}  // namespace vibra

#endif  // LIB_FINGERPRINT_H_
