#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "fingerprint.h"

using vibra::Fingerprint;
using vibra::GenerateFingerprint;
using vibra::GenerateFingerprintFromLowQualityPcm;
using vibra::LowQualityTrack;

TEST(FingerprintTest, GeneratesFingerprintFromLowQualityPcm) {
  const LowQualityTrack samples(128, 0);
  const std::string prefix = "data:audio/vnd.shazam.sig;base64,";

  const Fingerprint fingerprint = GenerateFingerprint(samples, 0.0);

  EXPECT_EQ(fingerprint.sample_ms, 8u);
  EXPECT_EQ(fingerprint.uri.find(prefix), 0u);
}

TEST(FingerprintTest, GeneratesFingerprintFromPointerAndSampleCount) {
  const std::vector<std::int16_t> samples(128, 0);

  const Fingerprint fingerprint =
      GenerateFingerprintFromLowQualityPcm(samples.data(), samples.size(), 0.0);

  EXPECT_EQ(fingerprint.sample_ms, 8u);
}

TEST(FingerprintTest, RejectsNullPointerWithSamples) {
  EXPECT_THROW(GenerateFingerprintFromLowQualityPcm(nullptr, 1, 0.0),
               std::invalid_argument);
}
