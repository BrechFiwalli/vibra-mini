#include "daemon/shazam_client.h"

#include <ctime>
#include <random>
#include <sstream>

#include "daemon/timezones.h"
#include "daemon/user_agents.h"
#include "daemon/uuid4.h"

namespace vibra {
namespace {
const char* const kShazamHost =
    "https://amp.shazam.com/discovery/v5/fr/FR/android/-/tag/";
}  // namespace

ShazamRequest ShazamClient::BuildRequest(const Fingerprint& fingerprint) const {
  return {BuildShazamUrl(), BuildRequestBody(fingerprint), PickUserAgent()};
}

std::string ShazamClient::BuildShazamUrl() {
  std::string host =
      std::string(kShazamHost) + uuid4::Generate() + "/" + uuid4::Generate();
  host +=
      "?sync=true&"
      "webv3=true&"
      "sampling=true&"
      "connected=&"
      "shazamapiversion=v3&"
      "sharehub=true&"
      "video=v3";
  return host;
}

std::string ShazamClient::BuildRequestBody(const Fingerprint& fingerprint) {
  std::mt19937 gen(std::random_device{}());
  std::uniform_real_distribution<double> dis_float(0.0, 1.0);

  const std::string timezone = PickTimezone();
  const double fuzz = dis_float(gen) * 15.3 - 7.65;
  const auto timestamp = static_cast<unsigned long long>(time(nullptr)) * 1000ULL;

  std::stringstream json_buf;
  json_buf << "{";
  json_buf << "\"geolocation\":{";
  json_buf << "\"altitude\":" << dis_float(gen) * 400 + 100 + fuzz << ",";
  json_buf << "\"latitude\":" << dis_float(gen) * 180 - 90 + fuzz << ",";
  json_buf << "\"longitude\":" << dis_float(gen) * 360 - 180 + fuzz;
  json_buf << "},";
  json_buf << "\"signature\":{";
  json_buf << "\"samplems\":" << fingerprint.sample_ms << ",";
  json_buf << "\"timestamp\":" << timestamp << ",";
  json_buf << R"("uri":")" << fingerprint.uri << "\"";
  json_buf << "},";
  json_buf << "\"timestamp\":" << timestamp << ",";
  json_buf << "\"timezone\":"
           << "\"" << timezone << "\"";
  json_buf << "}";
  return json_buf.str();
}

std::string ShazamClient::PickUserAgent() {
  std::mt19937 gen(std::random_device{}());
  std::uniform_int_distribution<> dis_useragent(0, kUserAgentsSize - 1);
  return kUserAgents[dis_useragent(gen)];
}

std::string ShazamClient::PickTimezone() {
  std::mt19937 gen(std::random_device{}());
  std::uniform_int_distribution<> dis_timezone(0, kEuropeTimezonesSize - 1);
  return kEuropeTimezones[dis_timezone(gen)];
}

}  // namespace vibra
