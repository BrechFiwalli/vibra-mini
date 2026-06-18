#include <gtest/gtest.h>

#include <string>

#include "daemon/shazam_client.h"

using vibra::Fingerprint;
using vibra::ShazamClient;
using vibra::ShazamRequest;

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

TEST(ShazamClientTest, BuildsRecognitionRequestBody) {
  const ShazamClient client;
  const Fingerprint fingerprint = {"data:audio/vnd.shazam.sig;base64,abc", 8000};

  const ShazamRequest request = client.BuildRequest(fingerprint);

  ASSERT_NE(request.body.find(R"("signature")"), std::string::npos);
  ASSERT_NE(request.body.find(R"("samplems":8000)"), std::string::npos);
  ASSERT_NE(request.body.find(fingerprint.uri), std::string::npos);
  ASSERT_NE(request.body.find(R"("timezone")"), std::string::npos);
}

TEST(ShazamClientTest, PicksUserAgent) {
  const ShazamClient client;
  const ShazamRequest request =
      client.BuildRequest({"data:audio/vnd.shazam.sig;base64,abc", 8000});

  EXPECT_GT(request.user_agent.size(), 0u);
}
