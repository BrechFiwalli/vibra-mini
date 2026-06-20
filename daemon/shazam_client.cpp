#include "daemon/shazam_client.h"

#ifdef VIBRA_HAVE_CURL
#include <curl/curl.h>
#endif

#include <ctime>
#include <chrono>
#include <cstdint>
#include <random>
#include <sstream>

#include "daemon/logger.h"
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

std::mt19937 MakeRng() {
  std::random_device random;
  const auto now = static_cast<unsigned int>(
      std::chrono::high_resolution_clock::now().time_since_epoch().count());
  std::seed_seq seed{
      random(), random(), random(), random(), now,
      static_cast<unsigned int>(reinterpret_cast<std::uintptr_t>(&random))};
  return std::mt19937(seed);
}
}  // namespace

ShazamClient::ShazamClient() : rng_(MakeRng()) {}

ShazamRequest ShazamClient::BuildRequest(const Fingerprint& fingerprint) const {
  VIBRA_LOG(LogLevel::kSpam,
            "building Shazam request sample_ms=" << fingerprint.sample_ms
                                                 << " uri_bytes="
                                                 << fingerprint.uri.size());
  ShazamRequest request = {BuildShazamUrl(), BuildRequestBody(fingerprint),
                           PickUserAgent()};
  VIBRA_LOG(LogLevel::kSpam,
            "Shazam request built body_bytes=" << request.body.size()
                                               << " user_agent_bytes="
                                               << request.user_agent.size());
  return request;
}

std::string ShazamClient::PerformRequest(const ShazamRequest& request) const {
#ifdef VIBRA_HAVE_CURL
  VIBRA_LOG(LogLevel::kDebug, "starting Shazam HTTP request");
  VIBRA_LOG(LogLevel::kSpam,
            "Shazam HTTP request url_bytes=" << request.url.size()
                                             << " body_bytes="
                                             << request.body.size());
  CURL* curl = curl_easy_init();
  if (curl == nullptr) {
    VIBRA_LOG(LogLevel::kDebug, "curl_easy_init failed");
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
  curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE,
                   static_cast<long>(request.body.size()));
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
    VIBRA_LOG(LogLevel::kDebug, "Shazam HTTP request timed out");
    throw ShazamLookupError("network_timeout");
  }
  if (result != CURLE_OK) {
    VIBRA_LOG(LogLevel::kDebug, "Shazam HTTP request failed curl_code="
                                    << static_cast<int>(result));
    throw ShazamLookupError("network_error");
  }
  VIBRA_LOG(LogLevel::kDebug,
            "Shazam HTTP response http_status=" << http_code);
  if (http_code == 429) {
    VIBRA_LOG(LogLevel::kWarn, "Shazam HTTP request rate_limited http_status=429");
    throw ShazamLookupError("rate_limited", 429);
  }
  if (http_code != 200) {
    VIBRA_LOG(LogLevel::kWarn,
              "Shazam HTTP request rejected http_status=" << http_code);
    throw ShazamLookupError("http_error", static_cast<int>(http_code));
  }
  VIBRA_LOG(LogLevel::kDebug, "Shazam HTTP request succeeded");
  VIBRA_LOG(LogLevel::kSpam,
            "Shazam HTTP response bytes=" << response.size());
  return response;
#else
  (void)request;
  VIBRA_LOG(LogLevel::kDebug, "Shazam HTTP unavailable: libcurl not linked");
  throw ShazamLookupError("network_error");
#endif
}

std::string ShazamClient::BuildShazamUrl() const {
  std::string host =
      std::string(kShazamHost) + uuid4::Generate(&rng_) + "/" +
      uuid4::Generate(&rng_);
  host +=
      "?sync=true&"
      "webv3=true&"
      "sampling=true&"
      "connected=&"
      "shazamapiversion=v3&"
      "sharehub=true&"
      "video=v3";
  VIBRA_LOG(LogLevel::kSpam, "Shazam URL built");
  return host;
}

std::string ShazamClient::BuildRequestBody(const Fingerprint& fingerprint) const {
  std::uniform_real_distribution<double> dis_float(0.0, 1.0);

  const std::string timezone = PickTimezone();
  const double fuzz = dis_float(rng_) * 15.3 - 7.65;
  const auto timestamp = static_cast<unsigned long long>(time(nullptr)) * 1000ULL;

  std::stringstream json_buf;
  json_buf << "{";
  json_buf << "\"geolocation\":{";
  json_buf << "\"altitude\":" << dis_float(rng_) * 400 + 100 + fuzz << ",";
  json_buf << "\"latitude\":" << dis_float(rng_) * 180 - 90 + fuzz << ",";
  json_buf << "\"longitude\":" << dis_float(rng_) * 360 - 180 + fuzz;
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
  VIBRA_LOG(LogLevel::kSpam, "Shazam request body built");
  return json_buf.str();
}

std::string ShazamClient::PickUserAgent() const {
  std::uniform_int_distribution<> dis_useragent(0, kUserAgentsSize - 1);
  const int index = dis_useragent(rng_);
  VIBRA_LOG(LogLevel::kSpam, "selected user agent index=" << index);
  return kUserAgents[index];
}

std::string ShazamClient::PickTimezone() const {
  std::uniform_int_distribution<> dis_timezone(0, kEuropeTimezonesSize - 1);
  const int index = dis_timezone(rng_);
  VIBRA_LOG(LogLevel::kSpam, "selected timezone index=" << index);
  return kEuropeTimezones[index];
}

}  // namespace vibra
