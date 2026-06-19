#include <gtest/gtest.h>

#include <cctype>
#include <string>
#include <vector>

#include "daemon/shazam_client.h"

using vibra::Fingerprint;
using vibra::ShazamClient;
using vibra::ShazamRequest;

namespace {

bool IsUuid4Segment(const std::string& value) {
  if (value.size() != 36) {
    return false;
  }
  const int hyphen_positions[] = {8, 13, 18, 23};
  for (const int position : hyphen_positions) {
    if (value[static_cast<std::size_t>(position)] != '-') {
      return false;
    }
  }
  if (value[14] != '4') {
    return false;
  }
  if (value[19] != '8' && value[19] != '9' && value[19] != 'a' &&
      value[19] != 'b') {
    return false;
  }
  for (const char ch : value) {
    if (ch != '-' && !std::isxdigit(static_cast<unsigned char>(ch))) {
      return false;
    }
  }
  return true;
}

std::vector<std::string> UrlPathSegments(const std::string& url) {
  std::vector<std::string> segments;
  std::size_t start = 0;
  while (start < url.size()) {
    const std::size_t slash = url.find('/', start);
    const std::size_t end = slash == std::string::npos ? url.size() : slash;
    if (end > start) {
      segments.push_back(url.substr(start, end - start));
    }
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }
  return segments;
}

}  // namespace

TEST(ShazamClientTest, BuildsRecognitionRequestUrl) {
  const ShazamClient client;
  const ShazamRequest request =
      client.BuildRequest({"data:audio/vnd.shazam.sig;base64,abc", 8000});

  EXPECT_EQ(
      request.url.find(
          "https://amp.shazam.com/discovery/v5/fr/FR/android/-/tag/"),
      0u);
  ASSERT_NE(request.url.find("shazamapiversion=v3"), std::string::npos);
  ASSERT_NE(request.url.find("webv3=true"), std::string::npos);
}

TEST(ShazamClientTest, BuildsUrlWithTwoUuid4Segments) {
  const ShazamClient client;
  const ShazamRequest request =
      client.BuildRequest({"data:audio/vnd.shazam.sig;base64,abc", 8000});

  const std::vector<std::string> segments = UrlPathSegments(request.url);

  EXPECT_GT(segments.size(), 1u);
  if (segments.size() < 2u) {
    return;
  }
  EXPECT_TRUE(IsUuid4Segment(segments[segments.size() - 2]));
  EXPECT_TRUE(IsUuid4Segment(segments[segments.size() - 1].substr(0, 36)));
}

TEST(ShazamClientTest, ConsecutiveRequestsUseDifferentUrls) {
  const ShazamClient client;
  const Fingerprint fingerprint = {"data:audio/vnd.shazam.sig;base64,abc", 8000};

  const ShazamRequest first = client.BuildRequest(fingerprint);
  const ShazamRequest second = client.BuildRequest(fingerprint);

  EXPECT_TRUE(first.url != second.url);
}

TEST(ShazamClientTest, BuildsRecognitionRequestBody) {
  const ShazamClient client;
  const Fingerprint fingerprint = {"data:audio/vnd.shazam.sig;base64,abc", 8000};

  const ShazamRequest request = client.BuildRequest(fingerprint);

  ASSERT_NE(request.body.find(R"("signature")"), std::string::npos);
  ASSERT_NE(request.body.find(R"("samplems":8000)"), std::string::npos);
  ASSERT_NE(request.body.find(fingerprint.uri), std::string::npos);
  ASSERT_NE(request.body.find(R"("timezone")"), std::string::npos);
}

TEST(ShazamClientTest, BuildsRecognitionRequestBodyWithGeolocation) {
  const ShazamClient client;

  const ShazamRequest request =
      client.BuildRequest({"data:audio/vnd.shazam.sig;base64,abc", 8000});

  ASSERT_NE(request.body.find(R"("geolocation")"), std::string::npos);
  ASSERT_NE(request.body.find(R"("altitude":)"), std::string::npos);
  ASSERT_NE(request.body.find(R"("latitude":)"), std::string::npos);
  ASSERT_NE(request.body.find(R"("longitude":)"), std::string::npos);
}

TEST(ShazamClientTest, PicksUserAgent) {
  const ShazamClient client;
  const ShazamRequest request =
      client.BuildRequest({"data:audio/vnd.shazam.sig;base64,abc", 8000});

  EXPECT_GT(request.user_agent.size(), 0u);
}
