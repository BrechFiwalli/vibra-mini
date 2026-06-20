#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "daemon/protocol.h"
#include "daemon/shazam_client.h"

using vibra::Fingerprint;
using vibra::ProtocolResponse;
using vibra::ShazamLookupError;
using vibra::VibraProtocol;

namespace {

std::string MatchedLookup(const Fingerprint&) {
  return R"({"track":{"title":"Song","subtitle":"Artist","images":{"coverart":"https://example/cover.jpg"}}})";
}

std::string NoMatchLookup(const Fingerprint&) { return R"({"matches":[]})"; }

std::string RateLimitedLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("rate_limited", 429);
}

std::string ForbiddenLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("http_error", 403);
}

std::string NotAcceptableLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("http_error", 406);
}

std::string NetworkErrorLookup(const Fingerprint&) {
  throw vibra::ShazamLookupError("network_error");
}

std::string MakeRecognizeRequest(std::uint32_t frames) {
  return "{\"type\":\"recognize\",\"frames\":" + std::to_string(frames) +
         ",\"rate\":16000,\"channels\":1,\"bits\":16}";
}

std::string MakeRecognizeRequestWithFields(std::uint32_t frames,
                                           std::uint32_t rate,
                                           std::uint32_t channels,
                                           std::uint32_t bits) {
  return "{\"type\":\"recognize\",\"frames\":" + std::to_string(frames) +
         ",\"rate\":" + std::to_string(rate) +
         ",\"channels\":" + std::to_string(channels) +
         ",\"bits\":" + std::to_string(bits) + "}";
}

std::string MakePcmPayload(std::uint32_t frames) {
  std::vector<std::int16_t> samples(frames, 0);
  return std::string(reinterpret_cast<const char*>(samples.data()),
                     samples.size() * sizeof(std::int16_t));
}

}  // namespace

TEST(ProtocolTest, HandlesPing) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response = protocol.HandleRequest("{\"type\":\"ping\"}", "");

  EXPECT_EQ(response.bytes.find("{\"ok\":true,\"type\":\"pong\""), 0u);
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, RejectsBadJsonRequest) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response = protocol.HandleRequest("not-json", "");

  EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"bad_request\"}\n");
  EXPECT_TRUE(response.close_connection);
}

TEST(ProtocolTest, RejectsMalformedJsonRequest) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response =
      protocol.HandleRequest("{\"type\":\"ping\"", "");

  EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"bad_request\"}\n");
  EXPECT_TRUE(response.close_connection);
}

TEST(ProtocolTest, RejectsNegativeRecognizeFields) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      "{\"type\":\"recognize\",\"frames\":-1,"
      "\"rate\":16000,\"channels\":1,\"bits\":16}",
      "");

  EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"bad_request\"}\n");
  EXPECT_TRUE(response.close_connection);
}

TEST(ProtocolTest, RejectsWrongRecognizeAudioFields) {
  const VibraProtocol protocol(MatchedLookup);
  const struct {
    std::uint32_t rate;
    std::uint32_t channels;
    std::uint32_t bits;
  } cases[] = {
      {44100, 1, 16},
      {16000, 2, 16},
      {16000, 1, 32},
  };

  for (const auto& test_case : cases) {
    const ProtocolResponse response = protocol.HandleRequest(
        MakeRecognizeRequestWithFields(80000, test_case.rate,
                                       test_case.channels, test_case.bits),
        "");

    EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"bad_request\"}\n");
    EXPECT_TRUE(response.close_connection);
  }
}

TEST(ProtocolTest, RejectsTooShortRecognizeRequest) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response =
      protocol.HandleRequest(MakeRecognizeRequest(16000), MakePcmPayload(16000));

  EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"too_short\"}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, AcceptsExactFrameBoundaries) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse min_response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));
  const ProtocolResponse max_response = protocol.HandleRequest(
      MakeRecognizeRequest(320000), MakePcmPayload(320000));

  EXPECT_EQ(min_response.bytes,
            "{\"ok\":true,\"matched\":true,\"title\":\"Song\","
            "\"artist\":\"Artist\","
            "\"artwork_url\":\"https://example/cover.jpg\"}\n");
  EXPECT_TRUE(!min_response.close_connection);
  EXPECT_EQ(max_response.bytes,
            "{\"ok\":true,\"matched\":true,\"title\":\"Song\","
            "\"artist\":\"Artist\","
            "\"artwork_url\":\"https://example/cover.jpg\"}\n");
  EXPECT_TRUE(!max_response.close_connection);
}

TEST(ProtocolTest, RejectsPayloadTooLargeRecognizeRequest) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response =
      protocol.HandleRequest(MakeRecognizeRequest(320001), "");

  EXPECT_EQ(response.bytes,
            "{\"ok\":false,\"error\":\"payload_too_large\"}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, ClosesConnectionForPartialPayload) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response =
      protocol.HandleRequest(MakeRecognizeRequest(80000), "short");

  EXPECT_EQ(response.bytes, "");
  EXPECT_TRUE(response.close_connection);
}

TEST(ProtocolTest, ReportsExpectedPayloadSizeForValidRecognize) {
  const VibraProtocol protocol(MatchedLookup);
  std::size_t payload_bytes = 0;

  EXPECT_TRUE(protocol.ExpectedPayloadBytes(MakeRecognizeRequest(80000),
                                            &payload_bytes));
  EXPECT_EQ(payload_bytes, 160000u);
}

TEST(ProtocolTest, ReportsNoExpectedPayloadForInvalidRecognize) {
  const VibraProtocol protocol(MatchedLookup);
  std::size_t payload_bytes = 99;

  EXPECT_TRUE(!protocol.ExpectedPayloadBytes(MakeRecognizeRequest(16000),
                                             &payload_bytes));
  EXPECT_EQ(payload_bytes, 0u);
}

TEST(ProtocolTest, HandlesMatchedRecognizeRequestWithFakeLookup) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes,
            "{\"ok\":true,\"matched\":true,\"title\":\"Song\","
            "\"artist\":\"Artist\","
            "\"artwork_url\":\"https://example/cover.jpg\"}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, HandlesNoMatchRecognizeRequestWithFakeLookup) {
  const VibraProtocol protocol(NoMatchLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes, "{\"ok\":true,\"matched\":false}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, ReturnsRateLimitedWithHttpStatus429) {
  const VibraProtocol protocol(RateLimitedLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes,
            "{\"ok\":false,\"error\":\"rate_limited\",\"http_status\":429}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, ReturnsHttpErrorWithHttpStatus403) {
  const VibraProtocol protocol(ForbiddenLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes,
            "{\"ok\":false,\"error\":\"http_error\",\"http_status\":403}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, ReturnsHttpErrorWithHttpStatus406) {
  const VibraProtocol protocol(NotAcceptableLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes,
            "{\"ok\":false,\"error\":\"http_error\",\"http_status\":406}\n");
  EXPECT_TRUE(!response.close_connection);
}

TEST(ProtocolTest, ReturnsNetworkErrorWithoutHttpStatus) {
  const VibraProtocol protocol(NetworkErrorLookup);

  const ProtocolResponse response = protocol.HandleRequest(
      MakeRecognizeRequest(80000), MakePcmPayload(80000));

  EXPECT_EQ(response.bytes,
            "{\"ok\":false,\"error\":\"network_error\"}\n");
  EXPECT_TRUE(!response.close_connection);
}
