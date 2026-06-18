#include "fingerprint.h"

#include <stdexcept>

#include "algorithm/signature_generator.h"

namespace vibra {

Fingerprint GenerateFingerprint(const LowQualityTrack& pcm,
                                double max_time_seconds) {
  SignatureGenerator generator;
  generator.FeedInput(pcm);
  generator.set_max_time_seconds(max_time_seconds);

  const Signature signature = generator.GetNextSignature();
  return {signature.EncodeBase64(),
          signature.num_samples() * 1000 / signature.sample_rate()};
}

Fingerprint GenerateFingerprintFromLowQualityPcm(
    const std::int16_t* samples, std::size_t sample_count,
    double max_time_seconds) {
  if (samples == nullptr && sample_count != 0) {
    throw std::invalid_argument("samples must not be null");
  }

  LowQualityTrack pcm;
  if (sample_count != 0) {
    pcm.assign(samples, samples + sample_count);
  }
  return GenerateFingerprint(pcm, max_time_seconds);
}

}  // namespace vibra
