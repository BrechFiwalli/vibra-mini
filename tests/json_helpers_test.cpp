#include <gtest/gtest.h>

#include <string>

#include "daemon/json_helpers.h"

using vibra::BuildErrorResponse;
using vibra::BuildMatchedResponse;
using vibra::BuildNoMatchResponse;
using vibra::JsonEscape;
using vibra::ParseShazamResponse;
using vibra::ShazamParseStatus;
using vibra::ShazamTrack;

TEST(JsonHelpersTest, EscapesJsonStringContent) {
  EXPECT_EQ(JsonEscape("line\n\"quoted\""), "line\\n\\\"quoted\\\"");
}

TEST(JsonHelpersTest, BuildsProtocolResponses) {
  const ShazamTrack track = {"Song", "Artist", "https://example/cover.jpg"};

  EXPECT_EQ(BuildNoMatchResponse(), "{\"ok\":true,\"matched\":false}");
  EXPECT_EQ(BuildErrorResponse("network_timeout"),
            "{\"ok\":false,\"error\":\"network_timeout\"}");
  EXPECT_EQ(BuildMatchedResponse(track),
            "{\"ok\":true,\"matched\":true,\"title\":\"Song\","
            "\"artist\":\"Artist\","
            "\"artwork_url\":\"https://example/cover.jpg\"}");
}

TEST(JsonHelpersTest, ParsesMatchedShazamResponse) {
  const std::string response =
      R"({"track":{"title":"Song","subtitle":"Artist","images":{"coverart":"https://example/cover.jpg"}}})";

  const auto result = ParseShazamResponse(response);

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, "Song");
  EXPECT_EQ(result.track.artist, "Artist");
  EXPECT_EQ(result.track.artwork_url, "https://example/cover.jpg");
}

TEST(JsonHelpersTest, ParsesMatchedResponseWithoutArtwork) {
  const auto result =
      ParseShazamResponse(R"({"track":{"title":"Song","subtitle":"Artist"}})");

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, "Song");
  EXPECT_EQ(result.track.artist, "Artist");
  EXPECT_EQ(result.track.artwork_url, "");
}

TEST(JsonHelpersTest, DecodesEscapedShazamMetadata) {
  const auto result = ParseShazamResponse(
      R"({"track":{"title":"AC\/DC\nLive","subtitle":"Caf\u00e9","images":{"coverart":"https:\/\/example\/cover.jpg"}}})");

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, "AC/DC\nLive");
  EXPECT_EQ(result.track.artist, std::string("Caf") + "\xC3\xA9");
  EXPECT_EQ(result.track.artwork_url, "https://example/cover.jpg");
}

TEST(JsonHelpersTest, DistinguishesNoMatchAndParseError) {
  EXPECT_EQ(ParseShazamResponse(R"({"matches":[]})").status,
            ShazamParseStatus::kNoMatch);
  EXPECT_EQ(ParseShazamResponse("not-json").status,
            ShazamParseStatus::kParseError);
}
