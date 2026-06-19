#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "daemon/protocol.h"

using vibra::ProtocolResponse;
using vibra::ShazamRequest;
using vibra::VibraProtocol;

namespace {

std::string MatchedLookup(const ShazamRequest&) {
  return R"({"track":{"title":"Song","subtitle":"Artist","images":{"coverart":"https://example/cover.jpg"}}})";
}

std::string NoMatchLookup(const ShazamRequest&) { return R"({"matches":[]})"; }

std::string MakeRecognizeRequest(std::uint32_t frames) {
  return "{\"type\":\"recognize\",\"frames\":" + std::to_string(frames) +
         ",\"rate\":16000,\"channels\":1,\"bits\":16}";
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

TEST(ProtocolTest, RejectsTooShortRecognizeRequest) {
  const VibraProtocol protocol(MatchedLookup);

  const ProtocolResponse response =
      protocol.HandleRequest(MakeRecognizeRequest(16000), MakePcmPayload(16000));

  EXPECT_EQ(response.bytes, "{\"ok\":false,\"error\":\"too_short\"}\n");
  EXPECT_TRUE(!response.close_connection);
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
