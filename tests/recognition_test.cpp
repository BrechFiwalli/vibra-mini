#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "daemon/recognition.h"

using vibra::RecognitionResult;
using vibra::Fingerprint;
using vibra::recognize_low_quality_pcm;

namespace {
std::string MatchedLookup(const Fingerprint& fingerprint) {
  if (fingerprint.uri.find("data:audio/vnd.shazam.sig;base64,") != 0) {
    throw std::runtime_error("missing signature");
  }
  return R"({"track":{"title":"Song","subtitle":"Artist","images":{"coverart":"https://example/cover.jpg"}}})";
}

std::string NoMatchLookup(const Fingerprint&) { return R"({"matches":[]})"; }

std::string MalformedLookup(const Fingerprint&) { return "not-json"; }

std::string ThrowingLookup(const Fingerprint&) {
  throw std::runtime_error("network failed");
}

std::string TimeoutLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("network_timeout");
}

std::string RateLimitedLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("rate_limited", 429);
}

std::string ForbiddenLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("http_error", 403);
}

std::string NotAcceptableLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("http_error", 406);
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
  EXPECT_EQ(result.http_status, 0);
}

TEST(RecognitionTest, PreservesHttpStatusForRateLimit) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(),
                                RateLimitedLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "rate_limited");
  EXPECT_EQ(result.http_status, 429);
}

TEST(RecognitionTest, PreservesHttpStatusForForbidden) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(),
                                ForbiddenLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "http_error");
  EXPECT_EQ(result.http_status, 403);
}

TEST(RecognitionTest, PreservesHttpStatusForNotAcceptable) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult result =
      recognize_low_quality_pcm(samples.data(), samples.size(),
                                NotAcceptableLookup);

  EXPECT_TRUE(!result.ok);
  EXPECT_EQ(result.error, "http_error");
  EXPECT_EQ(result.http_status, 406);
}

TEST(RecognitionTest, HasNoHttpStatusForNonHttpErrors) {
  const std::vector<std::int16_t> samples(128, 0);

  const RecognitionResult network_result =
      recognize_low_quality_pcm(samples.data(), samples.size(), ThrowingLookup);
  const RecognitionResult timeout_result =
      recognize_low_quality_pcm(samples.data(), samples.size(), TimeoutLookup);

  EXPECT_EQ(network_result.http_status, 0);
  EXPECT_EQ(timeout_result.http_status, 0);
}
