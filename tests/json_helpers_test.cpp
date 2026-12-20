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
  ShazamTrack track;
  track.title = "Song";
  track.artist = "Artist";
  track.artwork_url = "https://example/cover.jpg";

  EXPECT_EQ(BuildNoMatchResponse(), "{\"ok\":true,\"matched\":false}");
  EXPECT_EQ(BuildErrorResponse("network_timeout"),
            "{\"ok\":false,\"error\":\"network_timeout\"}");
  EXPECT_EQ(BuildMatchedResponse(track),
            "{\"ok\":true,\"matched\":true,\"title\":\"Song\","
            "\"artist\":\"Artist\","
            "\"artwork_url\":\"https://example/cover.jpg\"}");
}

TEST(JsonHelpersTest, BuildsErrorResponseWithHttpStatus) {
  EXPECT_EQ(BuildErrorResponse("rate_limited", 429),
            "{\"ok\":false,\"error\":\"rate_limited\",\"http_status\":429}");
  EXPECT_EQ(BuildErrorResponse("http_error", 403),
            "{\"ok\":false,\"error\":\"http_error\",\"http_status\":403}");
  EXPECT_EQ(BuildErrorResponse("http_error", 406),
            "{\"ok\":false,\"error\":\"http_error\",\"http_status\":406}");
}

TEST(JsonHelpersTest, BuildsErrorResponseWithoutHttpStatusWhenZero) {
  EXPECT_EQ(BuildErrorResponse("network_error", 0),
            "{\"ok\":false,\"error\":\"network_error\"}");
  EXPECT_EQ(BuildErrorResponse("fingerprint_failed"),
            "{\"ok\":false,\"error\":\"fingerprint_failed\"}");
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

TEST(JsonHelpersTest, ParsesEmptyTrackAsMatch) {
  const auto result = ParseShazamResponse(R"({"track":{}})");

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, "");
  EXPECT_EQ(result.track.artist, "");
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

TEST(JsonHelpersTest, DecodesControlEscapesInShazamMetadata) {
  const auto result = ParseShazamResponse(
      R"({"track":{"title":"tab\tcarriage\rback\bform\f","subtitle":"Artist"}})");

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, "tab\tcarriage\rback\bform\f");
}

TEST(JsonHelpersTest, DecodesSurrogatePairsInShazamMetadata) {
  const auto result =
      ParseShazamResponse(R"({"track":{"title":"Smile \uD83D\uDE00"}})");

  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.title, std::string("Smile ") + "\xF0\x9F\x98\x80");
}

TEST(JsonHelpersTest, DistinguishesNoMatchAndParseError) {
  EXPECT_EQ(ParseShazamResponse(R"({"matches":[]})").status,
            ShazamParseStatus::kNoMatch);
  EXPECT_EQ(ParseShazamResponse("not-json").status,
            ShazamParseStatus::kParseError);
}

TEST(JsonHelpersTest, ParsesMatchOffsetTrackIdAndAlbum) {
  const std::string response =
      R"({"matches":[{"id":"687198309","offset":117.31190625,"timeskew":0.00013172626}],)"
      R"("track":{"key":"687198309","title":"Song","subtitle":"Artist",)"
      R"("sections":[{"type":"SONG","metadata":[{"title":"Album","text":"The Album"}]}]}})";
  const auto result = ParseShazamResponse(response);
  EXPECT_EQ(result.status, ShazamParseStatus::kMatched);
  EXPECT_EQ(result.track.track_id, "687198309");
  EXPECT_EQ(result.track.album, "The Album");
  EXPECT_NEAR(result.track.offset_s, 117.31190625, 1e-9);
  const std::string built = BuildMatchedResponse(result.track);
  EXPECT_TRUE(built.find("\"track_id\":\"687198309\"") != std::string::npos);
  EXPECT_TRUE(built.find("\"album\":\"The Album\"") != std::string::npos);
  EXPECT_TRUE(built.find("\"offset_s\":117.311906") != std::string::npos);
  // Shazam's timeskew is not forwarded: no consumer uses it.
  EXPECT_EQ(built.find("timeskew"), std::string::npos);
}

TEST(JsonHelpersTest, AbsentOffsetStaysAbsent) {
  const auto result =
      ParseShazamResponse(R"({"track":{"title":"Song","subtitle":"Artist"}})");
  EXPECT_EQ(result.track.offset_s, -1.0);
  EXPECT_EQ(BuildMatchedResponse(result.track).find("offset_s"),
            std::string::npos);
}
