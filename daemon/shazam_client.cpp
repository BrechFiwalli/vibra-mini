#include "daemon/shazam_client.h"

#ifdef VIBRA_HAVE_CURL
#include <curl/curl.h>
#endif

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

#ifdef VIBRA_HAVE_CURL
std::size_t WriteCallback(void* contents, size_t size, size_t nmemb,
                          void* userp) {
  auto* buffer = reinterpret_cast<std::string*>(userp);
  const std::size_t real_size = size * nmemb;
  buffer->append(reinterpret_cast<char*>(contents), real_size);
  return real_size;
}
#endif
}  // namespace

ShazamRequest ShazamClient::BuildRequest(const Fingerprint& fingerprint) const {
  return {BuildShazamUrl(), BuildRequestBody(fingerprint), PickUserAgent()};
}

std::string ShazamClient::PerformRequest(const ShazamRequest& request) const {
#ifdef VIBRA_HAVE_CURL
  CURL* curl = curl_easy_init();
  if (curl == nullptr) {
    throw ShazamLookupError("network_error");
  }

  std::string response;
  struct curl_slist* headers = nullptr;
  headers = curl_slist_append(headers, "Accept-Encoding: gzip, deflate, br");
  headers = curl_slist_append(headers, "Accept: */*");
  headers = curl_slist_append(headers, "Connection: keep-alive");
  headers = curl_slist_append(headers, "Content-Type: application/json");
  headers = curl_slist_append(headers, "Content-Language: en_US");

  curl_easy_setopt(curl, CURLOPT_URL, request.url.c_str());
  curl_easy_setopt(curl, CURLOPT_POST, 1L);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, request.user_agent.c_str());
  curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request.body.c_str());
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "gzip, deflate, br");
  curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 8L);

  const CURLcode result = curl_easy_perform(curl);

  long http_code = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

  curl_slist_free_all(headers);
  curl_easy_cleanup(curl);

  if (result == CURLE_OPERATION_TIMEDOUT) {
    throw ShazamLookupError("network_timeout");
  }
  if (result != CURLE_OK) {
    throw ShazamLookupError("network_error");
  }
  if (http_code == 429) {
    throw ShazamLookupError("rate_limited");
  }
  if (http_code != 200) {
    throw ShazamLookupError("http_error");
  }
  return response;
#else
  (void)request;
  throw ShazamLookupError("network_error");
#endif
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
