#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "daemon/recognition.h"

using vibra::RecognitionResult;
using vibra::ShazamRequest;
using vibra::recognize_low_quality_pcm;

namespace {
std::string MatchedLookup(const ShazamRequest& request) {
  if (request.body.find("data:audio/vnd.shazam.sig;base64,") ==
      std::string::npos) {
    throw std::runtime_error("missing signature");
  }
  return R"({"track":{"title":"Song","subtitle":"Artist","images":{"coverart":"https://example/cover.jpg"}}})";
}

std::string NoMatchLookup(const ShazamRequest&) { return R"({"matches":[]})"; }

std::string MalformedLookup(const ShazamRequest&) { return "not-json"; }

std::string ThrowingLookup(const ShazamRequest&) {
  throw std::runtime_error("network failed");
}

std::string TimeoutLookup(const ShazamRequest&) {
  throw vibra::ShazamLookupError("network_timeout");
}
}  // namespace

TEST(RecognitionTest, ReturnsMatchedTrack) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(), MatchedLookup);

  EXPECT_TRUE(result.ok);
  EXPECT_TRUE(result.matched);
  EXPECT_EQ(result.title, "Song");
  EXPECT_EQ(result.artist, "Artist");
  EXPECT_EQ(result.artwork_url, "https://example/cover.jpg");
}

TEST(RecognitionTest, ReturnsNoMatch) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(), NoMatchLookup);

  EXPECT_TRUE(result.ok);
  EXPECT_TRUE(!result.matched);
}

TEST(RecognitionTest, MapsParseError) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(), MalformedLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "parse_error");
}

TEST(RecognitionTest, MapsLookupExceptionToNetworkError) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(), ThrowingLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "network_error");
}

TEST(RecognitionTest, PreservesTypedLookupError) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(), TimeoutLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "network_timeout");
}

TEST(RecognitionTest, MapsFingerprintException) {
  const RecognitionResult result =
      recognize_low_quality_pcm(nullptr, 1, MatchedLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "fingerprint_failed");
}
